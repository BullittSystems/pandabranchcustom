#include "web_server.h"
#include "board_pins.h"
#include "power_ctrl.h"
#include "wifi_mgr.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"

static const char *TAG = "web_server";
static httpd_handle_t s_server = NULL;

static const char INDEX_HTML[] =
    "<!DOCTYPE html><html lang='en'><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Panda Branch Plus</title>"
    "<style>"
    ":root{--bg:#0f172a;--card:#1e293b;--bd:#334155;--tx:#f8fafc;--mut:#94a3b8;--ok:#10b981;--err:#ef4444;--acc:#3b82f6}"
    "*{box-sizing:border-box}body{font-family:system-ui,-apple-system,sans-serif;background:var(--bg);color:var(--tx);margin:0;padding:1rem;max-width:860px;margin:auto}"
    "header{display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:.5rem;margin-bottom:1rem;border-bottom:1px solid var(--bd);padding-bottom:.75rem}"
    "h1{font-size:1.25rem;margin:0}.pill{font-size:.78rem;padding:.25rem .6rem;border-radius:999px;background:var(--card);border:1px solid var(--bd);color:var(--mut)}"
    ".tabs{display:flex;gap:.5rem;margin-bottom:1rem}.tab{padding:.5rem 1rem;border-radius:8px;border:1px solid var(--bd);background:var(--card);color:var(--tx);cursor:pointer;font-weight:600}"
    ".tab.active{background:var(--acc);border-color:var(--acc)}.panel{display:none}.panel.active{display:block}"
    ".sec-hdr{display:flex;justify-content:space-between;align-items:center;margin:1rem 0 .6rem}"
    "h2{font-size:.95rem;color:var(--mut);margin:0;text-transform:uppercase;letter-spacing:.04em}"
    ".grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(148px,1fr));gap:.75rem}"
    ".card{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:.9rem;text-align:center}"
    ".card.err{border-color:var(--err);background:#3b161c}"
    ".pname{font-weight:700;font-size:.95rem}.spec{font-size:.75rem;color:var(--mut);margin:.15rem 0 .4rem}"
    ".stat{font-size:.75rem;font-weight:600;margin-bottom:.55rem}.stat.ok{color:var(--ok)}.stat.err{color:var(--err)}"
    "button{padding:.5rem .75rem;border:0;border-radius:8px;cursor:pointer;font-weight:600;font-size:.85rem}"
    ".btn-port{width:100%}.on{background:var(--ok);color:#042f2e}.off{background:#475569;color:var(--tx)}"
    ".btn-sm{padding:.3rem .65rem;font-size:.78rem;background:var(--card);color:var(--tx);border:1px solid var(--bd)}"
    ".btn-pri{background:var(--acc);color:#fff}.btn-dan{background:var(--err);color:#fff}"
    ".box{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:1rem;margin-bottom:1rem}"
    "label{display:block;font-size:.82rem;color:var(--mut);margin:.6rem 0 .25rem}"
    "input,select{width:100%;padding:.55rem;border-radius:8px;border:1px solid var(--bd);background:var(--bg);color:var(--tx);font-size:.9rem}"
    ".row{display:flex;gap:.5rem;margin-top:.8rem;flex-wrap:wrap}progress{width:100%;height:12px;margin-top:.6rem}"
    "</style></head><body>"
    "<header><h1>Panda Branch Plus</h1><span id='ws_pill' class='pill'>Connecting...</span></header>"
    "<div class='tabs'>"
    "<button class='tab active' onclick='showTab(\"power\",this)'>Power Outputs</button>"
    "<button class='tab' onclick='showTab(\"wifi\",this)'>Wi-Fi</button>"
    "<button class='tab' onclick='showTab(\"sys\",this)'>System / OTA</button>"
    "</div>"
    "<div id='tab_power' class='panel active'>"
    "<div class='sec-hdr'><h2>5V Type-C Outputs</h2><div><button class='btn-sm' onclick='setAll(\"usb\",1)'>All ON</button> <button class='btn-sm' onclick='setAll(\"usb\",0)'>All OFF</button></div></div>"
    "<div id='usb' class='grid'></div>"
    "<div class='sec-hdr'><h2>24V MX3.0 Outputs</h2><div><button class='btn-sm' onclick='setAll(\"mx24v\",1)'>All ON</button> <button class='btn-sm' onclick='setAll(\"mx24v\",0)'>All OFF</button></div></div>"
    "<div id='mx24v' class='grid'></div>"
    "</div>"
    "<div id='tab_wifi' class='panel'>"
    "<div class='box'><div><strong>STA Status:</strong> <span id='sta_info'>...</span></div>"
    "<div style='margin-top:.35rem'><strong>AP Hotspot:</strong> <span id='ap_info'>...</span></div>"
    "<div class='row'><button class='btn-sm' onclick='toggleAp(1)'>Enable AP</button><button class='btn-sm' onclick='toggleAp(0)'>Disable AP</button></div></div>"
    "<div class='box'><div class='sec-hdr' style='margin-top:0'><h2>Connect to Wi-Fi</h2><button class='btn-sm' id='btn_scan' onclick='scanWifi()'>Scan</button></div>"
    "<label>Scanned Networks</label><select id='net_list' onchange='if(this.value)document.getElementById(\"ssid\").value=this.value'><option value=''>-- Click Scan --</option></select>"
    "<label>SSID</label><input id='ssid' placeholder='Wi-Fi network name'>"
    "<label>Password</label><input id='pass' type='password' placeholder='Wi-Fi password'>"
    "<div class='row'><button class='btn-pri' onclick='saveWifi()'>Save & Connect</button></div><div id='wifi_msg' class='spec' style='margin-top:.5rem'></div></div>"
    "</div>"
    "<div id='tab_sys' class='panel'>"
    "<div class='box'><h2 style='margin-bottom:.5rem'>OTA Firmware Update</h2>"
    "<input id='ota_file' type='file' accept='.bin'>"
    "<div class='row'><button class='btn-pri' onclick='uploadOta()'>Upload & Flash .bin</button></div>"
    "<progress id='ota_prog' value='0' max='100' style='display:none'></progress>"
    "<div id='ota_msg' class='spec' style='margin-top:.5rem'></div></div>"
    "<div class='box'><h2 style='margin-bottom:.5rem'>Device Actions</h2>"
    "<div class='row'><button class='btn-sm' onclick='rebootDev()'>Reboot</button>"
    "<button class='btn-dan' onclick='factoryReset()'>Factory Reset Wi-Fi</button></div></div>"
    "</div>"
    "<script>"
    "let ws;const specs={usb:['5V / 1.5A','5V / 1.5A','5V / 1.5A','5V / 1.5A','5V / 5.0A'],mx24v:['24V / 2A','24V / 2A','24V / 2A','24V / 2A','24V / 2A']};"
    "function showTab(id,btn){document.querySelectorAll('.panel').forEach(p=>p.classList.remove('active'));document.querySelectorAll('.tab').forEach(t=>t.classList.remove('active'));document.getElementById('tab_'+id).classList.add('active');btn.classList.add('active');}"
    "function renderCtrl(ctrl){for(const [k,lbl] of [['usb','5V-OUT'],['mx24v','24V-OUT']]){const el=document.getElementById(k);if(!ctrl[k])continue;el.innerHTML='';ctrl[k].forEach((p,i)=>{const d=document.createElement('div');d.className='card'+(p.err?' err':'');d.innerHTML=`<div class='pname'>${lbl} ${p.id}</div><div class='spec'>${specs[k][i]}</div><div class='stat ${p.err?'err':'ok'}'>${p.err?'OVERCURRENT FAULT':'NORMAL'}</div><button class='btn-port ${p.on?'on':'off'}' onclick='setPort(\"${k}\",${p.id},${p.on?0:1})'>${p.on?'ON':'OFF'}</button>`;el.appendChild(d);});}}"
    "function setPort(k,id,on){if(ws&&ws.readyState===1)ws.send(JSON.stringify({[k]:{id,on}}));else fetch('/api/port',{method:'POST',body:JSON.stringify({type:k,id,on})}).then(refreshStatus);}"
    "function setAll(k,on){for(let i=1;i<=5;i++)setPort(k,i,on);}"
    "function refreshStatus(){fetch('/api/status').then(r=>r.json()).then(d=>{if(d.control)renderCtrl(d.control);document.getElementById('sta_info').textContent=d.wifi_connected?`${d.sta_ssid} (${d.ip})`:(d.sta_ssid?`Disconnected (${d.sta_ssid})`:'Not configured');document.getElementById('ap_info').textContent=`${d.ap_ssid} (${d.ap_enabled?'ON':'OFF'})`;});}"
    "function connectWs(){ws=new WebSocket(`ws://${location.host}/ws`);ws.onopen=()=>{document.getElementById('ws_pill').textContent='Connected';refreshStatus();};ws.onmessage=e=>{try{const j=JSON.parse(e.data);if(j.control)renderCtrl(j.control);}catch(_){}};ws.onclose=()=>{document.getElementById('ws_pill').textContent='Reconnecting...';setTimeout(connectWs,2000);};}"
    "function scanWifi(){const b=document.getElementById('btn_scan');b.textContent='Scanning...';b.disabled=true;fetch('/api/wifi/scan').then(r=>r.json()).then(list=>{const s=document.getElementById('net_list');s.innerHTML='<option value=\"\">-- Select network --</option>';list.forEach(n=>{const o=document.createElement('option');o.value=n.ssid;o.textContent=`${n.ssid} (${n.rssi} dBm)`;s.appendChild(o);});}).finally(()=>{b.textContent='Scan';b.disabled=false;});}"
    "function saveWifi(){const ssid=document.getElementById('ssid').value.trim(),password=document.getElementById('pass').value;if(!ssid)return;fetch('/api/wifi/connect',{method:'POST',body:JSON.stringify({ssid,password})}).then(r=>r.json()).then(()=>{document.getElementById('wifi_msg').textContent='Saved! Connecting...';setTimeout(refreshStatus,4000);});}"
    "function toggleAp(on){fetch('/api/wifi/ap',{method:'POST',body:JSON.stringify({on})}).then(r=>r.json()).then(d=>{document.getElementById('wifi_msg').textContent=d.ok?'AP updated':(d.err||'Cannot disable AP while STA is disconnected');refreshStatus();});}"
    "function uploadOta(){const f=document.getElementById('ota_file').files[0];if(!f)return;const p=document.getElementById('ota_prog'),m=document.getElementById('ota_msg');p.style.display='block';p.value=0;m.textContent='Uploading...';const x=new XMLHttpRequest();x.open('POST','/ota',true);x.upload.onprogress=e=>{if(e.lengthComputable)p.value=Math.round(e.loaded*100/e.total);};x.onload=()=>{m.textContent=x.status===200?'Success! Rebooting...':'OTA failed ('+x.status+')';};x.onerror=()=>{m.textContent='Upload error';};x.send(f);}"
    "function rebootDev(){if(confirm('Reboot Panda Branch Plus?'))fetch('/api/reboot',{method:'POST'});}"
    "function factoryReset(){if(confirm('Erase Wi-Fi credentials and reboot?'))fetch('/api/factory_reset',{method:'POST'});}"
    "connectWs();setInterval(refreshStatus,10000);"
    "</script></body></html>";

static cJSON *build_control_json(const pbp_power_state_t *st)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *ctrl = cJSON_AddObjectToObject(root, "control");
    cJSON *usb_arr = cJSON_AddArrayToObject(ctrl, "usb");
    cJSON *mx_arr = cJSON_AddArrayToObject(ctrl, "mx24v");

    for (int i = 0; i < PBP_USB_PORT_COUNT; i++) {
        cJSON *item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "id", i + 1);
        cJSON_AddNumberToObject(item, "on", (st->usb_on_mask >> i) & 1);
        cJSON_AddNumberToObject(item, "err", (st->usb_err_mask >> i) & 1);
        cJSON_AddItemToArray(usb_arr, item);
    }

    for (int i = 0; i < PBP_MX24V_PORT_COUNT; i++) {
        cJSON *item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "id", i + 1);
        cJSON_AddNumberToObject(item, "on", (st->mx24v_on_mask >> i) & 1);
        cJSON_AddNumberToObject(item, "err", (st->mx24v_err_mask >> i) & 1);
        cJSON_AddItemToArray(mx_arr, item);
    }

    return root;
}

static esp_err_t send_json(httpd_req_t *req, cJSON *obj)
{
    char *json = cJSON_PrintUnformatted(obj);
    cJSON_Delete(obj);
    if (!json) {
        return httpd_resp_send_500(req);
    }
    httpd_resp_set_type(req, "application/json");
    esp_err_t err = httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
    free(json);
    return err;
}

static cJSON *recv_json_body(httpd_req_t *req)
{
    if (req->content_len <= 0 || req->content_len > 512) {
        return NULL;
    }
    char *buf = calloc(1, req->content_len + 1);
    if (!buf) {
        return NULL;
    }
    int received = 0;
    while (received < req->content_len) {
        int r = httpd_req_recv(req, buf + received, req->content_len - received);
        if (r <= 0) {
            free(buf);
            return NULL;
        }
        received += r;
    }
    cJSON *root = cJSON_Parse(buf);
    free(buf);
    return root;
}

static esp_err_t handle_index(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, INDEX_HTML, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t handle_captive_redirect(httpd_req_t *req)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "/");
    return httpd_resp_sendstr(req, "Redirecting to Panda Branch Plus...");
}

static esp_err_t handle_404(httpd_req_t *req, httpd_err_code_t err)
{
    return handle_captive_redirect(req);
}

static esp_err_t handle_api_status(httpd_req_t *req)
{
    pbp_power_state_t st;
    power_ctrl_get_state(&st);
    cJSON *root = build_control_json(&st);

    char ip[16], sta_ssid[33], ap_ssid[33];
    wifi_mgr_get_sta_ip(ip, sizeof(ip));
    wifi_mgr_get_sta_ssid(sta_ssid, sizeof(sta_ssid));
    wifi_mgr_get_ap_ssid(ap_ssid, sizeof(ap_ssid));

    cJSON_AddBoolToObject(root, "wifi_connected", wifi_mgr_is_sta_connected());
    cJSON_AddBoolToObject(root, "ap_enabled", wifi_mgr_is_ap_enabled());
    cJSON_AddStringToObject(root, "ip", ip);
    cJSON_AddStringToObject(root, "sta_ssid", sta_ssid);
    cJSON_AddStringToObject(root, "ap_ssid", ap_ssid);
    return send_json(req, root);
}

static esp_err_t handle_api_port(httpd_req_t *req)
{
    cJSON *root = recv_json_body(req);
    if (!root) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid json");
    }

    const cJSON *type = cJSON_GetObjectItem(root, "type");
    const cJSON *id = cJSON_GetObjectItem(root, "id");
    const cJSON *on = cJSON_GetObjectItem(root, "on");

    esp_err_t err = ESP_ERR_INVALID_ARG;
    if (cJSON_IsString(type) && cJSON_IsNumber(id) && cJSON_IsNumber(on)) {
        if (strcmp(type->valuestring, "usb") == 0) {
            err = power_ctrl_set_port(PBP_RAIL_USB_5V, (uint8_t)id->valueint, on->valueint != 0);
        } else if (strcmp(type->valuestring, "mx24v") == 0) {
            err = power_ctrl_set_port(PBP_RAIL_MX_24V, (uint8_t)id->valueint, on->valueint != 0);
        }
    }
    cJSON_Delete(root);

    if (err != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid port params");
    }
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

static esp_err_t handle_api_wifi_scan(httpd_req_t *req)
{
    cJSON *list = wifi_mgr_scan_json();
    return send_json(req, list);
}

static esp_err_t handle_api_wifi_connect(httpd_req_t *req)
{
    cJSON *root = recv_json_body(req);
    if (!root) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid json");
    }
    const cJSON *ssid = cJSON_GetObjectItem(root, "ssid");
    const cJSON *pass = cJSON_GetObjectItem(root, "password");
    esp_err_t err = ESP_ERR_INVALID_ARG;
    if (cJSON_IsString(ssid) && ssid->valuestring[0]) {
        err = wifi_mgr_set_sta(ssid->valuestring, cJSON_IsString(pass) ? pass->valuestring : "");
    }
    cJSON_Delete(root);
    if (err != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid ssid");
    }
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
}

static esp_err_t handle_api_wifi_ap(httpd_req_t *req)
{
    cJSON *root = recv_json_body(req);
    if (!root) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid json");
    }
    const cJSON *on = cJSON_GetObjectItem(root, "on");
    esp_err_t err = ESP_ERR_INVALID_ARG;
    if (cJSON_IsNumber(on)) {
        err = wifi_mgr_set_ap_enabled(on->valueint != 0);
    }
    cJSON_Delete(root);
    httpd_resp_set_type(req, "application/json");
    if (err == ESP_ERR_INVALID_STATE) {
        return httpd_resp_sendstr(req, "{\"ok\":false,\"err\":\"Connect STA Wi-Fi before disabling AP\"}");
    }
    return httpd_resp_sendstr(req, err == ESP_OK ? "{\"ok\":true}" : "{\"ok\":false}");
}

static esp_err_t handle_api_reboot(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"ok\":true}");
    vTaskDelay(pdMS_TO_TICKS(300));
    esp_restart();
    return ESP_OK;
}

static esp_err_t handle_api_factory_reset(httpd_req_t *req)
{
    wifi_mgr_factory_reset();
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"ok\":true}");
    vTaskDelay(pdMS_TO_TICKS(300));
    esp_restart();
    return ESP_OK;
}

static void process_ws_json(const char *payload)
{
    cJSON *root = cJSON_Parse(payload);
    if (!root) {
        return;
    }

    cJSON *usb = cJSON_GetObjectItem(root, "usb");
    if (cJSON_IsObject(usb)) {
        cJSON *id = cJSON_GetObjectItem(usb, "id");
        cJSON *on = cJSON_GetObjectItem(usb, "on");
        if (cJSON_IsNumber(id) && cJSON_IsNumber(on)) {
            power_ctrl_set_port(PBP_RAIL_USB_5V, (uint8_t)id->valueint, on->valueint != 0);
        }
    }

    cJSON *mx24v = cJSON_GetObjectItem(root, "mx24v");
    if (cJSON_IsObject(mx24v)) {
        cJSON *id = cJSON_GetObjectItem(mx24v, "id");
        cJSON *on = cJSON_GetObjectItem(mx24v, "on");
        if (cJSON_IsNumber(id) && cJSON_IsNumber(on)) {
            power_ctrl_set_port(PBP_RAIL_MX_24V, (uint8_t)id->valueint, on->valueint != 0);
        }
    }

    cJSON *wifi = cJSON_GetObjectItem(root, "wifi");
    if (cJSON_IsObject(wifi)) {
        cJSON *ssid = cJSON_GetObjectItem(wifi, "ssid");
        cJSON *pass = cJSON_GetObjectItem(wifi, "password");
        if (cJSON_IsString(ssid)) {
            wifi_mgr_set_sta(ssid->valuestring, cJSON_IsString(pass) ? pass->valuestring : "");
        }
    }

    cJSON *ap = cJSON_GetObjectItem(root, "ap");
    if (cJSON_IsObject(ap)) {
        cJSON *on = cJSON_GetObjectItem(ap, "on");
        if (cJSON_IsNumber(on)) {
            wifi_mgr_set_ap_enabled(on->valueint != 0);
        }
    }

    cJSON *settings = cJSON_GetObjectItem(root, "settings");
    if (cJSON_IsObject(settings)) {
        cJSON *fr = cJSON_GetObjectItem(settings, "factory_reset");
        cJSON *rst = cJSON_GetObjectItem(settings, "reset");
        if (cJSON_IsNumber(fr) && fr->valueint) {
            wifi_mgr_factory_reset();
            esp_restart();
        } else if (cJSON_IsNumber(rst) && rst->valueint) {
            esp_restart();
        }
    }

    cJSON_Delete(root);
}

static esp_err_t handle_ws(httpd_req_t *req)
{
    if (req->method == HTTP_GET) {
        return ESP_OK;
    }

    httpd_ws_frame_t frame = {.type = HTTPD_WS_TYPE_TEXT};
    esp_err_t ret = httpd_ws_recv_frame(req, &frame, 0);
    if (ret != ESP_OK || frame.len == 0 || frame.len > 1024) {
        return ret;
    }

    uint8_t *buf = calloc(1, frame.len + 1);
    if (!buf) {
        return ESP_ERR_NO_MEM;
    }
    frame.payload = buf;
    ret = httpd_ws_recv_frame(req, &frame, frame.len);
    if (ret == ESP_OK && frame.type == HTTPD_WS_TYPE_TEXT) {
        process_ws_json((const char *)buf);
    }
    free(buf);
    return ret;
}

static esp_err_t handle_ota(httpd_req_t *req)
{
    const esp_partition_t *update_part = esp_ota_get_next_update_partition(NULL);
    if (!update_part) {
        return httpd_resp_send_500(req);
    }

    esp_ota_handle_t ota_handle = 0;
    esp_err_t err = esp_ota_begin(update_part, OTA_WITH_SEQUENTIAL_WRITES, &ota_handle);
    if (err != ESP_OK) {
        return httpd_resp_send_500(req);
    }

    char *buf = malloc(4096);
    if (!buf) {
        esp_ota_abort(ota_handle);
        return httpd_resp_send_500(req);
    }

    int remaining = req->content_len;
    while (remaining > 0) {
        int to_read = remaining < 4096 ? remaining : 4096;
        int r = httpd_req_recv(req, buf, to_read);
        if (r <= 0) {
            free(buf);
            esp_ota_abort(ota_handle);
            return httpd_resp_send_500(req);
        }
        if (esp_ota_write(ota_handle, buf, r) != ESP_OK) {
            free(buf);
            esp_ota_abort(ota_handle);
            return httpd_resp_send_500(req);
        }
        remaining -= r;
    }
    free(buf);

    if (esp_ota_end(ota_handle) != ESP_OK || esp_ota_set_boot_partition(update_part) != ESP_OK) {
        return httpd_resp_send_500(req);
    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"ok\":true,\"rebooting\":true}");
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_restart();
    return ESP_OK;
}

void web_server_broadcast_power(const pbp_power_state_t *state)
{
    if (!s_server || !state) {
        return;
    }

    cJSON *root = build_control_json(state);
    char *json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) {
        return;
    }

    size_t fds = 8;
    int client_fds[8];
    if (httpd_get_client_list(s_server, &fds, client_fds) == ESP_OK) {
        httpd_ws_frame_t frame = {
            .type = HTTPD_WS_TYPE_TEXT,
            .payload = (uint8_t *)json,
            .len = strlen(json),
        };
        for (size_t i = 0; i < fds; i++) {
            if (httpd_ws_get_fd_info(s_server, client_fds[i]) == HTTPD_WS_CLIENT_WEBSOCKET) {
                httpd_ws_send_frame_async(s_server, client_fds[i], &frame);
            }
        }
    }
    free(json);
}

esp_err_t web_server_start(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 14;
    cfg.lru_purge_enable = true;

    esp_err_t err = httpd_start(&s_server, &cfg);
    if (err != ESP_OK) {
        return err;
    }

    static const httpd_uri_t uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = handle_index},
        {.uri = "/generate_204", .method = HTTP_GET, .handler = handle_captive_redirect},
        {.uri = "/api/status", .method = HTTP_GET, .handler = handle_api_status},
        {.uri = "/api/port", .method = HTTP_POST, .handler = handle_api_port},
        {.uri = "/api/wifi/scan", .method = HTTP_GET, .handler = handle_api_wifi_scan},
        {.uri = "/api/wifi/connect", .method = HTTP_POST, .handler = handle_api_wifi_connect},
        {.uri = "/api/wifi/ap", .method = HTTP_POST, .handler = handle_api_wifi_ap},
        {.uri = "/api/reboot", .method = HTTP_POST, .handler = handle_api_reboot},
        {.uri = "/api/factory_reset", .method = HTTP_POST, .handler = handle_api_factory_reset},
        {.uri = "/ota", .method = HTTP_POST, .handler = handle_ota},
        {.uri = "/ws", .method = HTTP_GET, .handler = handle_ws, .is_websocket = true},
    };
    for (size_t i = 0; i < sizeof(uris) / sizeof(uris[0]); i++) {
        httpd_register_uri_handler(s_server, &uris[i]);
    }
    httpd_register_err_handler(s_server, HTTPD_404_NOT_FOUND, handle_404);

    ESP_LOGI(TAG, "HTTP/WebSocket/OTA server started on port %d", cfg.server_port);
    return ESP_OK;
}
