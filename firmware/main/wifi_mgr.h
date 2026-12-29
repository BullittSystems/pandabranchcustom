#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "cJSON.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t wifi_mgr_init(void);
esp_err_t wifi_mgr_set_sta(const char *ssid, const char *password);
esp_err_t wifi_mgr_set_ap_enabled(bool enabled);
esp_err_t wifi_mgr_factory_reset(void);

/* Performs a blocking Wi-Fi scan and returns a cJSON array of {ssid, rssi, auth}. Caller must cJSON_Delete(). */
cJSON *wifi_mgr_scan_json(void);

bool wifi_mgr_is_sta_connected(void);
bool wifi_mgr_is_ap_enabled(void);
void wifi_mgr_get_sta_ip(char *buf, size_t len);
void wifi_mgr_get_sta_ssid(char *buf, size_t len);
void wifi_mgr_get_ap_ssid(char *buf, size_t len);

#ifdef __cplusplus
}
#endif
