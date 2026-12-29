#pragma once

#include "esp_err.h"
#include "power_ctrl.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t web_server_start(void);
void web_server_broadcast_power(const pbp_power_state_t *state);

#ifdef __cplusplus
}
#endif
