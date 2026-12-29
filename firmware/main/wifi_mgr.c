#include "wifi_mgr.h"
#include "board_pins.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "lwip/ip4_addr.h"
#include "nvs.h"

static const char *TAG = "wifi_mgr";
static const char *NVS_NS = "pbp_wifi";

static esp_netif_t *s_sta_netif = NULL;
static esp_netif_t *s_ap_netif = NULL;
static bool s_sta_connected = false;
static bool s_ap_enabled = true;
static int s_sta_retries = 0;
static char s_sta_ip[16] = "0.0.0.0";
static char s_sta_ssid[33] = {0};
static char s_ap_ssid[33] = {0};

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_sta_ssid[0]) {
            esp_wifi_connect();
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_sta_connected = false;
        snprintf(s_sta_ip, sizeof(s_sta_ip), "0.0.0.0");
        if (s_sta_ssid[0] && s_sta_retries < 10) {
            s_sta_retries++;
            ESP_LOGW(TAG, "STA disconnected, retry %d/10...", s_sta_retries);
            esp_wifi_connect();
        } else {
            ESP_LOGW(TAG, "STA disconnected (AP remains active at 192.168.254.1)");
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *evt = (ip_event_got_ip_t *)data;
        snprintf(s_sta_ip, sizeof(s_sta_ip), IPSTR, IP2STR(&evt->ip_info.ip));
        s_sta_connected = true;
        s_sta_retries = 0;
        ESP_LOGI(TAG, "STA connected! IP: %s", s_sta_ip);
    }
}

esp_err_t wifi_mgr_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    s_sta_netif = esp_netif_create_default_wifi_sta();
    s_ap_netif = esp_netif_create_default_wifi_ap();
    esp_netif_set_hostname(s_sta_netif, PBP_DEFAULT_HOSTNAME);

    /* Configure fallback AP IP to 192.168.254.1 (matches stock firmware) */
    esp_netif_dhcps_stop(s_ap_netif);
    esp_netif_ip_info_t ip_info = {0};
    IP4_ADDR(&ip_info.ip, 192, 168, 254, 1);
    IP4_ADDR(&ip_info.gw, 192, 168, 254, 1);
    IP4_ADDR(&ip_info.netmask, 255, 255, 255, 0);
    esp_netif_set_ip_info(s_ap_netif, &ip_info);
    esp_netif_dhcps_start(s_ap_netif);

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    /* Build default AP SSID: Panda_Branch_Plus_<MAC> */
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf(s_ap_ssid, sizeof(s_ap_ssid), "%s%02X%02X%02X",
             PBP_DEFAULT_AP_PREFIX, mac[3], mac[4], mac[5]);

    wifi_config_t ap_cfg = {0};
    strncpy((char *)ap_cfg.ap.ssid, s_ap_ssid, sizeof(ap_cfg.ap.ssid) - 1);
    ap_cfg.ap.ssid_len = strlen(s_ap_ssid);
    strncpy((char *)ap_cfg.ap.password, PBP_DEFAULT_AP_PASS, sizeof(ap_cfg.ap.password) - 1);
    ap_cfg.ap.channel = 1;
    ap_cfg.ap.max_connection = 4;
    ap_cfg.ap.authmode = WIFI_AUTH_WPA2_PSK;

    /* Load saved STA credentials from NVS if present */
    wifi_config_t sta_cfg = {0};
    bool has_sta = false;
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        size_t slen = sizeof(sta_cfg.sta.ssid);
        size_t plen = sizeof(sta_cfg.sta.password);
        if (nvs_get_str(h, "ssid", (char *)sta_cfg.sta.ssid, &slen) == ESP_OK && slen > 1) {
            nvs_get_str(h, "pass", (char *)sta_cfg.sta.password, &plen);
            snprintf(s_sta_ssid, sizeof(s_sta_ssid), "%s", (char *)sta_cfg.sta.ssid);
            has_sta = true;
        }
        nvs_close(h);
    }

    s_ap_enabled = true;
    /* Always enable APSTA so scanning works even before STA is configured */
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));
    if (has_sta) {
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
    }
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Wi-Fi started | AP: %s (192.168.254.1) | STA: %s",
             s_ap_ssid, has_sta ? s_sta_ssid : "<unconfigured>");
    return ESP_OK;
}

esp_err_t wifi_mgr_set_sta(const char *ssid, const char *password)
{
    if (!ssid || !ssid[0]) {
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t h;
    ESP_ERROR_CHECK(nvs_open(NVS_NS, NVS_READWRITE, &h));
    ESP_ERROR_CHECK(nvs_set_str(h, "ssid", ssid));
    ESP_ERROR_CHECK(nvs_set_str(h, "pass", password ? password : ""));
    ESP_ERROR_CHECK(nvs_commit(h));
    nvs_close(h);

    snprintf(s_sta_ssid, sizeof(s_sta_ssid), "%s", ssid);
    s_sta_retries = 0;

    wifi_config_t sta_cfg = {0};
    strncpy((char *)sta_cfg.sta.ssid, ssid, sizeof(sta_cfg.sta.ssid) - 1);
    if (password) {
        strncpy((char *)sta_cfg.sta.password, password, sizeof(sta_cfg.sta.password) - 1);
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(s_ap_enabled ? WIFI_MODE_APSTA : WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
    esp_wifi_disconnect();
    return esp_wifi_connect();
}

esp_err_t wifi_mgr_set_ap_enabled(bool enabled)
{
    /* Refuse to disable AP if STA is not connected so user can never lock themselves out */
    if (!enabled && !s_sta_connected) {
        ESP_LOGW(TAG, "Refusing to disable AP while STA is disconnected");
        return ESP_ERR_INVALID_STATE;
    }
    s_ap_enabled = enabled;
    return esp_wifi_set_mode(enabled ? WIFI_MODE_APSTA : WIFI_MODE_STA);
}

esp_err_t wifi_mgr_factory_reset(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_all(h);
        nvs_commit(h);
        nvs_close(h);
    }
    s_sta_ssid[0] = '\0';
    return ESP_OK;
}

cJSON *wifi_mgr_scan_json(void)
{
    cJSON *arr = cJSON_CreateArray();
    wifi_scan_config_t scan_cfg = {
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
    };

    if (esp_wifi_scan_start(&scan_cfg, true) != ESP_OK) {
        return arr;
    }

    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);
    if (ap_count > 20) {
        ap_count = 20;
    }
    if (ap_count == 0) {
        return arr;
    }

    wifi_ap_record_t *recs = calloc(ap_count, sizeof(wifi_ap_record_t));
    if (!recs) {
        return arr;
    }

    if (esp_wifi_scan_get_ap_records(&ap_count, recs) == ESP_OK) {
        for (uint16_t i = 0; i < ap_count; i++) {
            if (recs[i].ssid[0] == '\0') {
                continue;
            }
            cJSON *item = cJSON_CreateObject();
            cJSON_AddStringToObject(item, "ssid", (const char *)recs[i].ssid);
            cJSON_AddNumberToObject(item, "rssi", recs[i].rssi);
            cJSON_AddNumberToObject(item, "auth", recs[i].authmode);
            cJSON_AddItemToArray(arr, item);
        }
    }
    free(recs);
    return arr;
}

bool wifi_mgr_is_sta_connected(void) { return s_sta_connected; }
bool wifi_mgr_is_ap_enabled(void) { return s_ap_enabled; }

void wifi_mgr_get_sta_ip(char *buf, size_t len) { snprintf(buf, len, "%s", s_sta_ip); }
void wifi_mgr_get_sta_ssid(char *buf, size_t len) { snprintf(buf, len, "%s", s_sta_ssid); }
void wifi_mgr_get_ap_ssid(char *buf, size_t len) { snprintf(buf, len, "%s", s_ap_ssid); }
