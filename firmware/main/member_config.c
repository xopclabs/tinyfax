#include "member_config.h"

#include <stdio.h>
#include <string.h>
#include "nvs.h"

struct tf_member_config tf_member;

void tf_member_local_name(char name[TF_LOCAL_NAME_SIZE])
{
    snprintf(name, TF_LOCAL_NAME_SIZE, "Tinyfax-%.8s", tf_member.id);
}

bool tf_read_id(const char *hex, uint8_t id[16])
{
    static const char digits[] = "0123456789abcdef";
    if (!hex || strlen(hex) != 32) return false;
    for (size_t i = 0; i < 16; i++) {
        const char *hi = strchr(digits, hex[2 * i]), *lo = strchr(digits, hex[2 * i + 1]);
        if (!hi || !lo) return false;
        id[i] = (hi - digits) * 16 + (lo - digits);
    }
    return true;
}

bool tf_member_load(void)
{
    nvs_handle_t store;
    size_t size = sizeof(tf_member);
    if (nvs_open("tinyfax", NVS_READONLY, &store) != ESP_OK) return false;
    esp_err_t result = nvs_get_blob(store, "member-v1", &tf_member, &size);
    nvs_close(store);
    if (result == ESP_OK && size == sizeof(tf_member)) return true;
    memset(&tf_member, 0, sizeof(tf_member));
    return false;
}

static bool field(const cJSON *json, const char *name, char *out, size_t size)
{
    const char *value = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, name));
    if (!value || !*value || strlen(value) >= size) return false;
    strcpy(out, value);
    return true;
}

bool tf_member_provision(const cJSON *json)
{
    struct tf_member_config next = {0};
    if (!field(json, "member", next.id, sizeof(next.id)) || !tf_read_id(next.id, next.bytes) ||
        !field(json, "root", next.root, sizeof(next.root)) ||
        strspn(next.root, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-") != strlen(next.root) ||
        !field(json, "device", next.device_token, sizeof(next.device_token)) ||
        !field(json, "browser", next.browser_token, sizeof(next.browser_token)) ||
        !field(json, "hotspot_password", next.hotspot_password, sizeof(next.hotspot_password)) || strlen(next.hotspot_password) < 8 ||
        !field(json, "sender_url", next.sender_url, sizeof(next.sender_url)) ||
        (strncmp(next.sender_url, "https://", 8) && strncmp(next.sender_url, "http://127.0.0.1:", 17)) ||
        strchr(next.sender_url, '#')) return false;
    if (tf_member.id[0] && (strcmp(tf_member.id, next.id) || strcmp(tf_member.root, next.root))) return false;
    nvs_handle_t store;
    if (nvs_open("tinyfax", NVS_READWRITE, &store) != ESP_OK) return false;
    esp_err_t result = nvs_set_blob(store, "member-v1", &next, sizeof(next));
    if (result == ESP_OK) result = nvs_commit(store);
    nvs_close(store);
    if (result == ESP_OK) tf_member = next;
    explicit_bzero(&next, sizeof(next));
    return result == ESP_OK;
}
