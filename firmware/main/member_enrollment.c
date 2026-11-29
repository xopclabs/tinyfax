#include "member_enrollment.h"
#include "member_config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_timer.h"
#include "freertos/semphr.h"
#include "mbedtls/ecp.h"
#include "mbedtls/sha256.h"
#include "nvs.h"

#define LIMIT 8
#define WINDOW_US 300000000LL

static struct approvals {
    unsigned count;
    struct { char id[33], point[131], label[33]; } keys[LIMIT];
} approved;
static SemaphoreHandle_t lock;
static nvs_handle_t store;
static esp_mqtt_client_handle_t online;
static int64_t until;
static bool first_opened, ever_approved, dirty, closes_window, publishing_approval;
static int publish_id = -1;
static int early_ack = -1;
static unsigned connection_generation;
static bool enqueueing;
static char request_topic[TF_MEMBER_TOPIC_MAX], approval_topic[TF_MEMBER_TOPIC_MAX];

bool tf_enrollment_init(void)
{
    lock = xSemaphoreCreateMutex();
    if (!lock || nvs_open("tinyfax", NVS_READWRITE, &store) != ESP_OK) return false;
    size_t size = sizeof(approved);
    esp_err_t result = nvs_get_blob(store, "approvals-v1", &approved, &size);
    if (result != ESP_ERR_NVS_NOT_FOUND && (result != ESP_OK || size != sizeof(approved) || approved.count > LIMIT)) return false;
    uint8_t opened = 0;
    result = nvs_get_u8(store, "first-enroll", &opened);
    if (result != ESP_OK && result != ESP_ERR_NVS_NOT_FOUND) return false;
    first_opened = opened != 0;
    uint8_t complete = 0;
    result = nvs_get_u8(store, "ever-approved", &complete);
    if (result != ESP_OK && result != ESP_ERR_NVS_NOT_FOUND) return false;
    ever_approved = complete || approved.count;
    snprintf(request_topic, sizeof(request_topic), "%s/enroll/%s", tf_member.root, tf_member.id);
    snprintf(approval_topic, sizeof(approval_topic), "%s/signing/%s", tf_member.root, tf_member.id);
    return true;
}

static char *encode(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *keys = root ? cJSON_AddArrayToObject(root, "keys") : NULL;
    if (!keys) { cJSON_Delete(root); return NULL; }
    for (unsigned i = 0; i < approved.count; ++i) {
        cJSON *key = cJSON_CreateObject();
        if (!key || !cJSON_AddItemToArray(keys, key) || !cJSON_AddStringToObject(key, "id", approved.keys[i].id) ||
            !cJSON_AddStringToObject(key, "key", approved.keys[i].point) ||
            !cJSON_AddStringToObject(key, "label", approved.keys[i].label)) {
            cJSON_Delete(root);
            return NULL;
        }
    }
    char *body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    return body;
}

char *tf_enrollment_keys(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    char *body = encode();
    xSemaphoreGive(lock);
    return body;
}

static bool save(const struct approvals *next)
{
    if (nvs_set_blob(store, "approvals-v1", next, sizeof(*next)) != ESP_OK ||
        ((ever_approved || next->count) && nvs_set_u8(store, "ever-approved", 1) != ESP_OK) || nvs_commit(store) != ESP_OK) return false;
    ever_approved = ever_approved || next->count;
    approved = *next;
    dirty = true;
    return true;
}

static void acknowledge(void)
{
    publish_id = -1;
    if (publishing_approval) { until = 0; closes_window = false; }
    publishing_approval = false;
}

bool tf_enrollment_open(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    bool ok = online && !closes_window;
    if (ok) until = esp_timer_get_time() + WINDOW_US;
    xSemaphoreGive(lock);
    return ok;
}

struct tf_enrollment_state tf_enrollment_state(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    struct tf_enrollment_state state = {online != NULL, first_opened, online && !closes_window && esp_timer_get_time() < until, ever_approved};
    xSemaphoreGive(lock);
    return state;
}

bool tf_enrollment_initial(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    bool ok = online && !closes_window && !ever_approved;
    if (ok && !first_opened) {
        ok = nvs_set_u8(store, "first-enroll", 1) == ESP_OK && nvs_commit(store) == ESP_OK;
        if (ok) {
            first_opened = true;
            until = esp_timer_get_time() + WINDOW_US;
        }
    }
    ok = ok && esp_timer_get_time() < until;
    xSemaphoreGive(lock);
    return ok;
}

bool tf_enrollment_revoke(const char *id)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    bool ok = false;
    for (unsigned i = 0; online && i < approved.count; ++i) {
        if (strcmp(id, approved.keys[i].id)) continue;
        struct approvals next = approved;
        next.keys[i] = next.keys[--next.count];
        memset(&next.keys[next.count], 0, sizeof(next.keys[0]));
        ok = save(&next);
        break;
    }
    xSemaphoreGive(lock);
    return ok;
}

static bool valid_point(const char *hex, const uint8_t id[16])
{
    if (!hex || strlen(hex) != 130 || strspn(hex, "0123456789abcdef") != 130) return false;
    uint8_t bytes[65];
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        char pair[3] = {hex[i * 2], hex[i * 2 + 1], 0};
        bytes[i] = strtoul(pair, NULL, 16);
    }
    uint8_t digest[32];
    if (bytes[0] != 4 || mbedtls_sha256(bytes, sizeof(bytes), digest, 0) || memcmp(digest, id, 16)) return false;
    mbedtls_ecp_group group;
    mbedtls_ecp_point point;
    mbedtls_ecp_group_init(&group);
    mbedtls_ecp_point_init(&point);
    bool valid = !mbedtls_ecp_group_load(&group, MBEDTLS_ECP_DP_SECP256R1) &&
                 !mbedtls_ecp_point_read_binary(&group, &point, bytes, sizeof(bytes)) &&
                 !mbedtls_ecp_check_pubkey(&group, &point);
    mbedtls_ecp_point_free(&point);
    mbedtls_ecp_group_free(&group);
    return valid;
}

static void enroll(esp_mqtt_event_handle_t event)
{
    if (!event->topic || event->topic_len != strlen(request_topic) ||
        memcmp(event->topic, request_topic, event->topic_len) || event->retain || event->dup ||
        event->current_data_offset || event->data_len != event->total_data_len ||
        event->data_len <= 0 || event->data_len > 512 || memchr(event->data, 0, event->data_len)) return;
    char message[513];
    memcpy(message, event->data, event->data_len);
    message[event->data_len] = 0;
    cJSON *json = cJSON_ParseWithOpts(message, NULL, true);
    const char *id = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "id"));
    const char *key = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "key"));
    const char *label = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "label"));
    uint8_t bytes[16];
    if (!tf_read_id(id, bytes) || !valid_point(key, bytes)) goto done;
    for (unsigned i = 0; i < approved.count; ++i) {
        if (!strcmp(id, approved.keys[i].id)) {
            if (!strcmp(key, approved.keys[i].point)) dirty = true;
            goto done;
        }
    }
    if (closes_window || esp_timer_get_time() >= until || approved.count >= LIMIT) goto done;
    struct approvals next = approved;
    unsigned i = next.count++;
    strcpy(next.keys[i].id, id);
    strcpy(next.keys[i].point, key);
    snprintf(next.keys[i].label, sizeof(next.keys[i].label), "%s", label && *label ? label : "Browser");
    if (save(&next)) closes_window = true;
done:
    cJSON_Delete(json);
}

void tf_enrollment_tick(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    if (!online || !dirty || publish_id >= 0) {
        xSemaphoreGive(lock);
        return;
    }
    char *body = encode();
    if (!body) { xSemaphoreGive(lock); return; }
    esp_mqtt_client_handle_t client = online;
    unsigned generation = connection_generation;
    bool approval = closes_window;
    dirty = false;
    enqueueing = true;
    early_ack = -1;
    xSemaphoreGive(lock);

    // MQTT callbacks take the enrollment lock, so enqueue must run without it.
    int id = esp_mqtt_client_enqueue(client, approval_topic, body, 0, 1, 1, true);
    free(body);

    xSemaphoreTake(lock, portMAX_DELAY);
    enqueueing = false;
    if (id < 0 || connection_generation != generation) dirty = true;
    else {
        publish_id = id;
        publishing_approval = approval;
        if (early_ack == id) acknowledge();
    }
    xSemaphoreGive(lock);
}

void tf_enrollment_event(esp_mqtt_event_handle_t event)
{
    if (event->event_id == MQTT_EVENT_CONNECTED) esp_mqtt_client_subscribe_single(event->client, request_topic, 0);
    xSemaphoreTake(lock, portMAX_DELAY);
    if (event->event_id == MQTT_EVENT_CONNECTED) {
        ++connection_generation;
        online = event->client;
        dirty = true;
    } else if (event->event_id == MQTT_EVENT_DISCONNECTED) {
        ++connection_generation;
        online = NULL;
        publish_id = -1;
        publishing_approval = false;
    } else if (event->event_id == MQTT_EVENT_PUBLISHED) {
        if (event->msg_id == publish_id) acknowledge();
        else if (enqueueing) early_ack = event->msg_id;
    } else if (event->event_id == MQTT_EVENT_DATA) {
        enroll(event);
    }
    xSemaphoreGive(lock);
}
