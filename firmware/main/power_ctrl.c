#include "power_ctrl.h"
#include "board_pins.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "power_ctrl";

static const gpio_num_t s_usb_en_pins[PBP_USB_PORT_COUNT] = {
    PBP_USB1_EN_GPIO, PBP_USB2_EN_GPIO, PBP_USB3_EN_GPIO, PBP_USB4_EN_GPIO, PBP_USB5_EN_GPIO,
};

static const gpio_num_t s_usb_fault_pins[PBP_USB_PORT_COUNT] = {
    PBP_USB1_FAULT_GPIO, PBP_USB2_FAULT_GPIO, PBP_USB3_FAULT_GPIO, PBP_USB4_FAULT_GPIO, PBP_USB5_FAULT_GPIO,
};

static const gpio_num_t s_mx24v_en_pins[PBP_MX24V_PORT_COUNT] = {
    PBP_24V1_EN_GPIO, PBP_24V2_EN_GPIO, PBP_24V3_EN_GPIO, PBP_24V4_EN_GPIO, PBP_24V5_EN_GPIO,
};

static const gpio_num_t s_mx24v_fault_pins[PBP_MX24V_PORT_COUNT] = {
    PBP_24V1_FAULT_GPIO, PBP_24V2_FAULT_GPIO, PBP_24V3_FAULT_GPIO, PBP_24V4_FAULT_GPIO, PBP_24V5_FAULT_GPIO,
};

static SemaphoreHandle_t s_lock = NULL;
static pbp_power_state_t s_state = {0};
static pbp_power_state_t s_last_reported = {0xFF, 0xFF, 0xFF, 0xFF};
static int64_t s_last_toggle_us = 0;
static pbp_power_change_cb_t s_change_cb = NULL;

static uint64_t make_pin_mask(const gpio_num_t *pins, size_t count)
{
    uint64_t mask = 0;
    for (size_t i = 0; i < count; i++) {
        mask |= (1ULL << pins[i]);
    }
    return mask;
}

esp_err_t power_ctrl_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) {
        return ESP_ERR_NO_MEM;
    }

    /* Configure all 10 control pins as INPUT_OUTPUT so gpio_get_level reads back output state */
    gpio_config_t en_cfg = {
        .pin_bit_mask = make_pin_mask(s_usb_en_pins, PBP_USB_PORT_COUNT) |
                        make_pin_mask(s_mx24v_en_pins, PBP_MX24V_PORT_COUNT),
        .mode = GPIO_MODE_INPUT_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&en_cfg));

    /* Configure all 10 fault pins as INPUT with internal pull-up (active-low nFAULT) */
    gpio_config_t fault_cfg = {
        .pin_bit_mask = make_pin_mask(s_usb_fault_pins, PBP_USB_PORT_COUNT) |
                        make_pin_mask(s_mx24v_fault_pins, PBP_MX24V_PORT_COUNT),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&fault_cfg));

    /* Default all ports ON at boot */
    for (int i = 0; i < PBP_USB_PORT_COUNT; i++) {
        gpio_set_level(s_usb_en_pins[i], 1);
    }
    for (int i = 0; i < PBP_MX24V_PORT_COUNT; i++) {
        gpio_set_level(s_mx24v_en_pins[i], 1);
    }

    power_ctrl_poll();
    ESP_LOGI(TAG, "Initialized 5x 5V Type-C and 5x 24V MX3.0 channels (all ON)");
    return ESP_OK;
}

esp_err_t power_ctrl_set_port(pbp_rail_t rail, uint8_t port_id_1based, bool enable)
{
    if (port_id_1based < 1 || port_id_1based > 5) {
        return ESP_ERR_INVALID_ARG;
    }

    gpio_num_t pin = (rail == PBP_RAIL_USB_5V)
                         ? s_usb_en_pins[port_id_1based - 1]
                         : s_mx24v_en_pins[port_id_1based - 1];

    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = gpio_set_level(pin, enable ? 1 : 0);
    s_last_toggle_us = esp_timer_get_time();
    xSemaphoreGive(s_lock);

    ESP_LOGI(TAG, "Set %s port %u (GPIO %d) -> %s",
             rail == PBP_RAIL_USB_5V ? "5V-USB" : "24V-MX3.0",
             port_id_1based, (int)pin, enable ? "ON" : "OFF");
    return err;
}

void power_ctrl_get_state(pbp_power_state_t *out_state)
{
    if (!out_state) {
        return;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *out_state = s_state;
    xSemaphoreGive(s_lock);
}

bool power_ctrl_poll(void)
{
    pbp_power_state_t cur = {0};

    for (int i = 0; i < PBP_USB_PORT_COUNT; i++) {
        bool is_on = gpio_get_level(s_usb_en_pins[i]) != 0;
        if (is_on) {
            cur.usb_on_mask |= (1U << i);
            /* Active-low fault: only valid while output is ON (matches stock WebUI) */
            if (gpio_get_level(s_usb_fault_pins[i]) == 0) {
                cur.usb_err_mask |= (1U << i);
            }
        }
    }

    for (int i = 0; i < PBP_MX24V_PORT_COUNT; i++) {
        bool is_on = gpio_get_level(s_mx24v_en_pins[i]) != 0;
        if (is_on) {
            cur.mx24v_on_mask |= (1U << i);
            /* TPS1H100A-Q1 pulls ST low when port is OFF; mask fault while OFF */
            if (gpio_get_level(s_mx24v_fault_pins[i]) == 0) {
                cur.mx24v_err_mask |= (1U << i);
            }
        }
    }

    bool changed = false;
    pbp_power_change_cb_t cb = NULL;

    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_state = cur;

    /* Match stock 500 ms settle window after port toggles before notifying */
    int64_t now_us = esp_timer_get_time();
    if ((now_us - s_last_toggle_us) >= 500000) {
        if (cur.usb_on_mask != s_last_reported.usb_on_mask ||
            cur.usb_err_mask != s_last_reported.usb_err_mask ||
            cur.mx24v_on_mask != s_last_reported.mx24v_on_mask ||
            cur.mx24v_err_mask != s_last_reported.mx24v_err_mask) {
            s_last_reported = cur;
            changed = true;
            cb = s_change_cb;
        }
    }
    xSemaphoreGive(s_lock);

    if (changed && cb) {
        cb(&cur);
    }
    return changed;
}

void power_ctrl_register_change_cb(pbp_power_change_cb_t cb)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_change_cb = cb;
    xSemaphoreGive(s_lock);
}
