#include "member_settings.h"
#include "member_config.h"
#include "member_enrollment.h"
#include "hotspot_dns.h"
#include "settings_reset.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "lwip/sockets.h"
#include "mbedtls/sha256.h"
#include "nvs.h"

extern const char local_page_start[] asm("_binary_local_page_html_start");
extern const char local_css_start[] asm("_binary_workspace_css_start");
extern const char local_js_start[] asm("_binary_local_settings_js_start");

static esp_netif_t *ap;
static int64_t boot, joined_until, pin_wait;
static unsigned bad_pins;
static atomic_bool stopped;
static portMUX_TYPE timing_lock = portMUX_INITIALIZER_UNLOCKED;
static struct pin_record { uint8_t salt[16], hash[32]; } pin;
static atomic_bool pin_set, name_set;
static bool wifi_succeeded;

static bool valid_name(const char *name)
{
    if (!name || !*name || *name == ' ' || strlen(name) >= TF_DISPLAY_NAME_SIZE) return false;
    const unsigned char *p = (const unsigned char *)name;
    unsigned count = 0;
    while (*p) {
        unsigned code = *p++, following = 0, minimum = 0;
        if (code >= 0xc2 && code <= 0xdf) { code &= 0x1f; following = 1; minimum = 0x80; }
        else if (code >= 0xe0 && code <= 0xef) { code &= 0x0f; following = 2; minimum = 0x800; }
        else if (code >= 0xf0 && code <= 0xf4) { code &= 7; following = 3; minimum = 0x10000; }
        else if (code >= 0x80) return false;
        while (following--) {
            if ((*p & 0xc0) != 0x80) return false;
            code = (code << 6) | (*p++ & 0x3f);
        }
        if (++count > 48 || code < minimum || code < 0x20 || (code >= 0x7f && code <= 0x9f) ||
            (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff) return false;
    }
    return p[-1] != ' ';
}

static bool read_name(char name[TF_DISPLAY_NAME_SIZE])
{
    nvs_handle_t store;
    if (nvs_open("tinyfax", NVS_READONLY, &store) != ESP_OK) return false;
    size_t size = TF_DISPLAY_NAME_SIZE;
    bool ok = nvs_get_str(store, "display-name", name, &size) == ESP_OK && valid_name(name);
    nvs_close(store);
    return ok;
}

bool tf_settings_display_name(char name[TF_DISPLAY_NAME_SIZE])
{
    return name_set && read_name(name);
}

static bool save_name(const char *name)
{
    if (!valid_name(name)) return false;
    nvs_handle_t store;
    if (nvs_open("tinyfax", NVS_READWRITE, &store) != ESP_OK) return false;
    bool ok = nvs_set_str(store, "display-name", name) == ESP_OK && nvs_commit(store) == ESP_OK;
    nvs_close(store);
    if (ok) name_set = true;
    return ok;
}

static bool local_address(httpd_req_t *request, struct sockaddr_in *address)
{
    struct sockaddr_storage raw;
    socklen_t length = sizeof(raw);
    if (getsockname(httpd_req_to_sockfd(request), (struct sockaddr *)&raw, &length)) return false;
    if (raw.ss_family == AF_INET) {
        memcpy(address, &raw, sizeof(*address));
        return true;
    }
#if CONFIG_LWIP_IPV6
    if (raw.ss_family == AF_INET6) {
        const struct sockaddr_in6 *v6 = (const struct sockaddr_in6 *)&raw;
        if (IN6_IS_ADDR_V4MAPPED(&v6->sin6_addr)) {
            address->sin_family = AF_INET;
            memcpy(&address->sin_addr, (const uint8_t *)&v6->sin6_addr + 12, 4);
            return true;
        }
    }
#endif
    return false;
}

static bool on_hotspot(httpd_req_t *request)
{
    struct sockaddr_in address;
    esp_netif_ip_info_t ip;
    return !stopped && ap && esp_netif_get_ip_info(ap, &ip) == ESP_OK &&
           local_address(request, &address) && address.sin_addr.s_addr == ip.ip.addr;
}

static bool direct_host(httpd_req_t *request)
{
    struct sockaddr_in address;
    char host[40], ip[INET_ADDRSTRLEN], name[TF_LOCAL_NAME_SIZE], local[TF_LOCAL_NAME_SIZE + 6];
    if (!local_address(request, &address) || !inet_ntop(AF_INET, &address.sin_addr, ip, sizeof(ip)) ||
        httpd_req_get_hdr_value_str(request, "Host", host, sizeof(host)) != ESP_OK) return false;
    char *port = strchr(host, ':');
    if (port && strcmp(port, ":80")) return false;
    if (port) *port = '\0';
    tf_member_local_name(name);
    snprintf(local, sizeof(local), "%s.local", name);
    return !strcmp(host, ip) || !strcasecmp(host, local);
}

static bool hash_pin(const char *value, const uint8_t salt[16], uint8_t hash[32])
{
    if (!value || strlen(value) < 4 || strlen(value) > 8 || strspn(value, "0123456789") != strlen(value)) return false;
    uint8_t input[24];
    memcpy(input, salt, 16);
    memcpy(input + 16, value, strlen(value));
    int result = mbedtls_sha256(input, 16 + strlen(value), hash, 0);
    explicit_bzero(input, sizeof(input));
    return !result;
}

static bool authorized(httpd_req_t *request, const char *value)
{
    if (on_hotspot(request)) return true;
    int64_t now = esp_timer_get_time();
    if (!pin_set || now < pin_wait) return false;
    uint8_t digest[32];
    if (hash_pin(value, pin.salt, digest) && !memcmp(pin.hash, digest, sizeof(digest))) {
        bad_pins = 0;
        return true;
    }
    if (++bad_pins >= 5) { bad_pins = 0; pin_wait = now + 30000000; }
    return false;
}

static bool save_pin(const char *value)
{
    struct pin_record next;
    esp_fill_random(next.salt, sizeof(next.salt));
    if (!hash_pin(value, next.salt, next.hash)) return false;
    nvs_handle_t store;
    if (nvs_open("tinyfax", NVS_READWRITE, &store) != ESP_OK) return false;
    bool ok = nvs_set_blob(store, "settings-pin", &next, sizeof(next)) == ESP_OK && nvs_commit(store) == ESP_OK;
    nvs_close(store);
    if (ok) { pin = next; pin_set = true; }
    return ok;
}

static bool save_wifi(const char *ssid, const char *password)
{
    if (!ssid || !*ssid || strlen(ssid) > 32 || !password || strlen(password) > 64) return false;
    struct { char ssid[33], password[65], old_token[512]; } settings = {0};
    strcpy(settings.ssid, ssid);
    strcpy(settings.password, password);
    nvs_handle_t store;
    if (nvs_open("tinyfax", NVS_READWRITE, &store) != ESP_OK) return false;
    bool ok = nvs_set_blob(store, "bench", &settings, sizeof(settings)) == ESP_OK && nvs_commit(store) == ESP_OK;
    nvs_close(store);
    explicit_bzero(&settings, sizeof(settings));
    if (!ok) return false;
    wifi_config_t config = {0};
    memcpy(config.sta.ssid, ssid, strlen(ssid));
    memcpy(config.sta.password, password, strlen(password));
    esp_wifi_disconnect();
    return esp_wifi_set_config(WIFI_IF_STA, &config) == ESP_OK && esp_wifi_connect() == ESP_OK;
}

static bool wifi_connected(void)
{
    esp_netif_ip_info_t station;
    wifi_ap_record_t network;
    esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    return sta && esp_wifi_sta_get_ap_info(&network) == ESP_OK &&
           esp_netif_get_ip_info(sta, &station) == ESP_OK && station.ip.addr;
}

static char *setup_state(bool locked)
{
    const struct tf_enrollment_state state = tf_enrollment_state();
    wifi_config_t config = {0};
    bool saved = esp_wifi_get_config(WIFI_IF_STA, &config) == ESP_OK && config.sta.ssid[0];
    explicit_bzero(&config, sizeof(config));
    cJSON *json = cJSON_CreateObject();
    char *result = NULL;
    if (json && cJSON_AddBoolToObject(json, "locked", locked) && cJSON_AddBoolToObject(json, "wifi", wifi_connected()) &&
        cJSON_AddBoolToObject(json, "named", name_set) && cJSON_AddBoolToObject(json, "saved", saved) && cJSON_AddBoolToObject(json, "pin", pin_set) &&
        cJSON_AddBoolToObject(json, "online", state.online) && cJSON_AddBoolToObject(json, "complete", state.complete) &&
        cJSON_AddBoolToObject(json, "started", state.started) && cJSON_AddBoolToObject(json, "open", state.open) &&
        cJSON_AddStringToObject(json, "url", tf_member.sender_url)) result = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    return result;
}

static esp_err_t get_page(httpd_req_t *request)
{
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    if (on_hotspot(request) && !direct_host(request)) {
        httpd_resp_set_status(request, "302 Found");
        httpd_resp_set_hdr(request, "Location", "http://192.168.4.1/");
        return httpd_resp_send(request, NULL, 0);
    }
    httpd_resp_set_hdr(request, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(request, "Content-Security-Policy", "default-src 'self'; frame-ancestors 'none'; form-action 'none'");
    if (!strcmp(request->uri, "/workspace.css")) {
        httpd_resp_set_type(request, "text/css; charset=utf-8");
        return httpd_resp_send(request, local_css_start, HTTPD_RESP_USE_STRLEN);
    }
    if (!strcmp(request->uri, "/local_settings.js")) {
        httpd_resp_set_type(request, "text/javascript; charset=utf-8");
        return httpd_resp_send(request, local_js_start, HTTPD_RESP_USE_STRLEN);
    }
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_send(request, local_page_start, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t post_settings(httpd_req_t *request)
{
    char marker[3];
    const char *status = "400 Bad Request", *fallback = "{\"error\":\"Invalid settings request.\"}";
    char *response = NULL;
    cJSON *request_json = NULL;
    if (!direct_host(request) || httpd_req_get_hdr_value_str(request, "X-Tinyfax-Settings", marker, sizeof(marker)) != ESP_OK ||
        strcmp(marker, "1") || request->content_len < 1 || request->content_len > 768) goto done;
    char body[769] = {0};
    size_t used = 0;
    while (used < request->content_len) {
        int got = httpd_req_recv(request, body + used, request->content_len - used);
        if (got <= 0) { explicit_bzero(body, sizeof(body)); goto done; }
        used += got;
    }
    request_json = cJSON_ParseWithOpts(body, NULL, true);
    explicit_bzero(body, sizeof(body));
    if (!request_json) goto done;
#define FIELD(n) cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(request_json, n))
    const char *action = FIELD("action");
    if (!action) goto done;
    const char *presented_pin = FIELD("pin");
    if (!strcmp(action, "state")) {
        response = setup_state(!on_hotspot(request) && (!presented_pin || !*presented_pin || !authorized(request, presented_pin)));
        if (response) status = "200 OK";
        goto done;
    }
    if (tf_reset_active()) {
        status = "503 Service Unavailable";
        fallback = "{\"error\":\"Printer settings are being reset.\"}";
        goto done;
    }
    if (!authorized(request, presented_pin)) {
        status = "403 Forbidden";
        fallback = "{\"error\":\"Settings PIN required. Wait before retrying after repeated failures.\"}";
        goto done;
    }
    if (!strcmp(action, "name") && on_hotspot(request) && !name_set && !pin_set && !tf_enrollment_state().complete) {
        if (!save_name(FIELD("name"))) {
            fallback = "{\"error\":\"Enter a display name of up to 48 characters.\"}";
            goto done;
        }
        status = "200 OK";
        fallback = "{\"message\":\"Name saved.\"}";
    } else if (!strcmp(action, "pin") && (pin_set || (name_set && wifi_connected())) && save_pin(FIELD("next"))) {
        status = "200 OK";
        fallback = "{\"message\":\"PIN saved.\"}";
    } else if (!strcmp(action, "wifi")) {
        if (!name_set && !pin_set && !tf_enrollment_state().complete) {
            fallback = "{\"error\":\"Enter your display name first.\"}";
            goto done;
        }
        if (!save_wifi(FIELD("ssid"), FIELD("password"))) {
            fallback = "{\"error\":\"Enter valid Wi-Fi settings.\"}";
            goto done;
        }
        status = "200 OK";
        fallback = "{\"message\":\"Connecting to Wi-Fi.\"}";
    } else if (!strcmp(action, "list")) {
        response = tf_enrollment_keys();
        if (response) status = "200 OK";
    } else if (!strcmp(action, "revoke") && FIELD("id") && tf_enrollment_revoke(FIELD("id"))) {
        status = "200 OK";
        fallback = "{\"message\":\"Revocation saved.\"}";
    } else if (!strcmp(action, "enroll") || !strcmp(action, "initial")) {
        if (!pin_set || !wifi_connected() || (!strcmp(action, "initial") ? !tf_enrollment_initial() : !tf_enrollment_open())) {
            fallback = "{\"error\":\"The printer must be online and not processing another approval.\"}";
            goto done;
        }
        cJSON *result = cJSON_CreateObject();
        if (result && cJSON_AddStringToObject(result, "url", tf_member.sender_url) &&
            cJSON_AddStringToObject(result, "member", tf_member.id) && cJSON_AddStringToObject(result, "root", tf_member.root) &&
            cJSON_AddStringToObject(result, "credential", tf_member.browser_token) &&
            cJSON_AddStringToObject(result, "message", "Enrollment is open for one browser for five minutes. If you are on the printer hotspot, copy the link and open it after switching to your usual network."))
            response = cJSON_PrintUnformatted(result);
        cJSON_Delete(result);
        if (response) status = "200 OK";
    }
#undef FIELD
 done:
    cJSON_Delete(request_json);
    httpd_resp_set_status(request, status);
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_type(request, "application/json");
    esp_err_t result = httpd_resp_send(request, response ? response : fallback, HTTPD_RESP_USE_STRLEN);
    if (response) explicit_bzero(response, strlen(response));
    free(response);
    return result;
}

bool tf_settings_start(void)
{
    nvs_handle_t store;
    if (nvs_open("tinyfax", NVS_READONLY, &store) != ESP_OK) return false;
    size_t length = sizeof(pin);
    esp_err_t result = nvs_get_blob(store, "settings-pin", &pin, &length);
    uint8_t joined = 0;
    if (nvs_get_u8(store, "wifi-joined", &joined) == ESP_OK && joined == 1) wifi_succeeded = true;
    nvs_close(store);
    if (result != ESP_ERR_NVS_NOT_FOUND && (result != ESP_OK || length != sizeof(pin))) return false;
    pin_set = result == ESP_OK;
    char name[TF_DISPLAY_NAME_SIZE];
    name_set = read_name(name);
    ap = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    if (!ap) return false;
    esp_netif_dns_info_t dns = {.ip.type = ESP_IPADDR_TYPE_V4};
    dns.ip.u_addr.ip4.addr = inet_addr("192.168.4.1");
    if (esp_netif_set_dns_info(ap, ESP_NETIF_DNS_MAIN, &dns) != ESP_OK || !tf_hotspot_dns_start()) return false;
    boot = esp_timer_get_time();
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.stack_size = 6144;
    config.recv_wait_timeout = 3;
    httpd_handle_t server;
    if (httpd_start(&server, &config) != ESP_OK) return false;
    const httpd_uri_t get = {.uri = "/*", .method = HTTP_GET, .handler = get_page};
    const httpd_uri_t post = {.uri = "/settings", .method = HTTP_POST, .handler = post_settings};
    return httpd_register_uri_handler(server, &get) == ESP_OK && httpd_register_uri_handler(server, &post) == ESP_OK;
}

void tf_settings_joined(void)
{
    int64_t now = esp_timer_get_time();
    portENTER_CRITICAL(&timing_lock);
    if (!joined_until && now < boot + 60000000) joined_until = now + 600000000;
    portEXIT_CRITICAL(&timing_lock);
}

bool tf_settings_setup_available(void)
{
    return ap && !stopped && !tf_enrollment_state().complete;
}

bool tf_settings_needs_setup_sheet(void)
{
    return ap && !wifi_succeeded && !pin_set && !tf_enrollment_state().complete;
}

void tf_settings_wifi_succeeded(void)
{
    if (wifi_succeeded) return;
    wifi_succeeded = true;
    nvs_handle_t store;
    if (nvs_open("tinyfax", NVS_READWRITE, &store) != ESP_OK) return;
    if (nvs_set_u8(store, "wifi-joined", 1) == ESP_OK) nvs_commit(store);
    nvs_close(store);
}

void tf_settings_tick(void)
{
    if (stopped || !pin_set || !wifi_connected() || !tf_enrollment_state().complete) return;
    int64_t now = esp_timer_get_time();
    portENTER_CRITICAL(&timing_lock);
    int64_t deadline = joined_until ? joined_until : boot + 60000000;
    portEXIT_CRITICAL(&timing_lock);
    if (now >= deadline) {
        stopped = true;
        tf_hotspot_dns_stop();
        esp_wifi_set_mode(WIFI_MODE_STA);
    }
}
