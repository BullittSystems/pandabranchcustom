#include "power_ctrl.h"
#include "web_server.h"
#include "wifi_mgr.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

static const char *TAG = "pbp_main";

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(power_ctrl_init());
    power_ctrl_register_change_cb(web_server_broadcast_power);

    ESP_ERROR_CHECK(wifi_mgr_init());
    ESP_ERROR_CHECK(web_server_start());

    ESP_LOGI(TAG, "Panda Branch Plus custom firmware running");

    while (1) {
        power_ctrl_poll();
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}
