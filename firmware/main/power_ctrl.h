#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PBP_RAIL_USB_5V = 0,
    PBP_RAIL_MX_24V = 1,
} pbp_rail_t;

typedef struct {
    uint8_t usb_on_mask;     /* bits 0..4: 1 = ON, 0 = OFF */
    uint8_t usb_err_mask;    /* bits 0..4: 1 = FAULT, 0 = OK */
    uint8_t mx24v_on_mask;   /* bits 0..4: 1 = ON, 0 = OFF */
    uint8_t mx24v_err_mask;  /* bits 0..4: 1 = FAULT, 0 = OK */
} pbp_power_state_t;

typedef void (*pbp_power_change_cb_t)(const pbp_power_state_t *state);

esp_err_t power_ctrl_init(void);
esp_err_t power_ctrl_set_port(pbp_rail_t rail, uint8_t port_id_1based, bool enable);
void power_ctrl_get_state(pbp_power_state_t *out_state);
bool power_ctrl_poll(void);
void power_ctrl_register_change_cb(pbp_power_change_cb_t cb);

#ifdef __cplusplus
}
#endif
