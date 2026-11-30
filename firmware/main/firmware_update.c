#include "firmware_update.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "esp_app_desc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_image_format.h"
#include "firmware_upload_manifest.h"
#include "mbedtls/sha256.h"
#include "firmware_download.h"
#include "member_config.h"
#include "mqtt5_client.h"
#include "nvs.h"

struct request {
    char id[37];
    char tag[32];
};

struct outcome {
    struct request request;
    char name[20];
};

static QueueHandle_t incoming;
static QueueHandle_t connection;
static nvs_handle_t store;
static struct outcome last;
static char last_release[37];
static char development_id[37];
static char request_topic[TF_MEMBER_TOPIC_MAX];
static char status_topic[TF_MEMBER_TOPIC_MAX];
static esp_mqtt_client_handle_t client;
static bool report;
#define UPLOAD_CHUNK 4096
static char upload_topic[TF_MEMBER_TOPIC_MAX], ack_topic[TF_MEMBER_TOPIC_MAX];
static QueueHandle_t upload_queue;
static struct upload_frame {
    size_t len;
    uint8_t data[41 + UPLOAD_CHUNK];
} rx_frame;
static struct upload_transfer {
    struct request request;
    const esp_partition_t *slot;
    esp_ota_handle_t handle;
    size_t expected, offset;
    char digest[65];
    mbedtls_sha256_context hash;
    int64_t deadline;
} upload;
static struct attempt {
    struct request request;
    uint32_t slot;
} active;

static bool save_active(void)
{
    return nvs_set_blob(store, "fw-active-v1", &active, sizeof(active)) == ESP_OK && nvs_commit(store) == ESP_OK;
}

static bool finish(const struct request *request, const char *name)
{
    struct outcome result = {.request = *request};
    snprintf(result.name, sizeof(result.name), "%s", name);
    bool release = strcmp(request->id, development_id) != 0;
    bool clear_attempt = active.request.id[0] && (!strcmp(active.request.id, request->id) ||
        !strcmp(active.request.id, last.request.id) || !strcmp(active.request.id, last_release));
    if ((release && nvs_set_str(store, "fw-release-id", request->id) != ESP_OK) ||
        nvs_set_blob(store, "fw-result-v1", &result, sizeof(result)) != ESP_OK || nvs_commit(store) != ESP_OK)
        return false;
    if (clear_attempt && nvs_erase_key(store, "fw-active-v1") == ESP_OK) nvs_commit(store);
    if (clear_attempt) memset(&active, 0, sizeof(active));
    last = result;
    if (release) strcpy(last_release, result.request.id);
    report = true;
    return true;
}

static void worker(void *arg);
static esp_timer_handle_t boot_deadline;

static void unconfirmed(void *arg)
{
    esp_restart();
}

void tf_update_start_boot_deadline(void)
{
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK ||
        state != ESP_OTA_IMG_PENDING_VERIFY) return;
    const esp_timer_create_args_t timer = {.callback = unconfirmed, .name = "ota_confirm"};
    ESP_ERROR_CHECK(esp_timer_create(&timer, &boot_deadline));
    ESP_ERROR_CHECK(esp_timer_start_once(boot_deadline, 20000000));
}

static bool alnum(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

static bool valid_id(const char *id)
{
    if (strlen(id) != 36) return false;
    for (size_t i = 0; i < 36; ++i) {
        char c = id[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (c != '-') return false;
        } else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

static bool valid_tag(const char *tag)
{
    if (!alnum(*tag) || strlen(tag) >= sizeof(((struct request *)0)->tag)) return false;
    for (const char *p = tag + 1; *p; ++p) {
        if (!alnum(*p) && *p != '.' && *p != '_' && *p != '-') return false;
    }
    return true;
}

bool tf_update_init(void)
{
    incoming = xQueueCreate(1, sizeof(struct request));
    connection = xQueueCreate(1, sizeof(client));
    upload_queue = xQueueCreate(1, sizeof(rx_frame));
    if (!incoming || !connection || !upload_queue || nvs_open("tinyfax", NVS_READWRITE, &store) != ESP_OK) return false;
    size_t size = sizeof(last);
    esp_err_t err = nvs_get_blob(store, "fw-result-v1", &last, &size);
    if (err != ESP_ERR_NVS_NOT_FOUND && (err != ESP_OK || size != sizeof(last) ||
        last.request.id[36] || last.request.tag[31] || last.name[sizeof(last.name) - 1] ||
        !valid_id(last.request.id) || !valid_tag(last.request.tag) ||
        (strcmp(last.name, "already_running") && strcmp(last.name, "installed") &&
         strcmp(last.name, "failed") && strcmp(last.name, "rolled_back")))) return false;
    size = sizeof(last_release);
    err = nvs_get_str(store, "fw-release-id", last_release, &size);
    if (err != ESP_ERR_NVS_NOT_FOUND && (err != ESP_OK || !valid_id(last_release))) return false;
    size = sizeof(development_id);
    err = nvs_get_str(store, "fw-dev-id", development_id, &size);
    if (err != ESP_ERR_NVS_NOT_FOUND && (err != ESP_OK || !valid_id(development_id))) return false;
    if (!last_release[0] && !development_id[0] && last.request.id[0]) strcpy(last_release, last.request.id);
    size = sizeof(active);
    err = nvs_get_blob(store, "fw-active-v1", &active, &size);
    if (err != ESP_ERR_NVS_NOT_FOUND && (err != ESP_OK || size != sizeof(active) ||
        active.request.id[36] || active.request.tag[31] || !valid_id(active.request.id) || !valid_tag(active.request.tag)))
        return false;
    int n = snprintf(request_topic, sizeof(request_topic), "%s/firmware/request/%s", tf_member.root, tf_member.id);
    int m = snprintf(status_topic, sizeof(status_topic), "%s/firmware/status/%s", tf_member.root, tf_member.id);
    int u = snprintf(upload_topic, sizeof(upload_topic), "%s/firmware/upload/%s", tf_member.root, tf_member.id);
    int a = snprintf(ack_topic, sizeof(ack_topic), "%s/firmware/upload-ack/%s", tf_member.root, tf_member.id);
    return n > 0 && n < sizeof(request_topic) && m > 0 && m < sizeof(status_topic) &&
           u > 0 && u < sizeof(upload_topic) && a > 0 && a < sizeof(ack_topic);
}

void tf_update_event(esp_mqtt_event_handle_t event)
{
    if (!incoming || !connection) return;
    if (event->event_id == MQTT_EVENT_CONNECTED || event->event_id == MQTT_EVENT_DISCONNECTED) {
        esp_mqtt_client_handle_t next = event->event_id == MQTT_EVENT_CONNECTED ? event->client : NULL;
        xQueueReset(incoming);
        xQueueReset(upload_queue);
        xQueueOverwrite(connection, &next);
        return;
    }
    if (event->event_id == MQTT_EVENT_DATA && !event->retain && !event->current_data_offset &&
        event->topic && event->topic_len == strlen(upload_topic) && !memcmp(event->topic, upload_topic, event->topic_len) &&
        event->data_len > 0 && event->data_len == event->total_data_len && event->data_len <= sizeof(rx_frame.data)) {
        rx_frame.len = event->data_len;
        memcpy(rx_frame.data, event->data, rx_frame.len);
        xQueueSend(upload_queue, &rx_frame, 0);
        return;
    }
    if (event->event_id != MQTT_EVENT_DATA || !event->retain || event->current_data_offset ||
        !event->topic || event->topic_len != strlen(request_topic) || memcmp(event->topic, request_topic, event->topic_len)) return;
    xQueueReset(incoming);
    if (!event->total_data_len) return;
    char body[256];
    if (event->data_len <= 0 || event->data_len != event->total_data_len || event->data_len >= sizeof(body) ||
        memchr(event->data, 0, event->data_len)) return;
    memcpy(body, event->data, event->data_len);
    body[event->data_len] = 0;
    if (strstr(body, "\\u0000")) return;
    cJSON *json = cJSON_ParseWithOpts(body, NULL, true);
    const cJSON *id = cJSON_GetObjectItemCaseSensitive(json, "id");
    const cJSON *tag = cJSON_GetObjectItemCaseSensitive(json, "tag");
    if (cJSON_IsString(id) && cJSON_IsString(tag) && valid_id(id->valuestring) && valid_tag(tag->valuestring)) {
        struct request next = {0};
        strcpy(next.id, id->valuestring);
        strcpy(next.tag, tag->valuestring);
        xQueueOverwrite(incoming, &next);
    }
    cJSON_Delete(json);
}

bool tf_update_confirm_and_start(void)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    bool pending = esp_ota_get_state_partition(running, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY;
    if (pending && (active.slot != running->address || !active.request.id[0] ||
        strcmp(active.request.tag, esp_app_get_description()->version) ||
        esp_ota_mark_app_valid_cancel_rollback() != ESP_OK)) return false;
    if (boot_deadline) esp_timer_stop(boot_deadline);
    if (active.slot && strcmp(active.request.id, last.request.id) && strcmp(active.request.id, last_release)) {
        bool installed = active.slot == running->address &&
            !strcmp(active.request.tag, esp_app_get_description()->version);
        if (!finish(&active.request, installed ? "installed" : "rolled_back")) return false;
    }
    return xTaskCreate(worker, "firmware_update", 8192, NULL, 4, NULL) == pdPASS;
}

static void upload_ack(const char *id, const char *state, size_t offset)
{
    char body[128];
    snprintf(body, sizeof(body), "{\"id\":\"%s\",\"state\":\"%s\",\"offset\":%zu}", id, state, offset);
    if (client) esp_mqtt_client_enqueue(client, ack_topic, body, 0, 0, false, true);
}

static void upload_abort(void)
{
    if (!upload.slot) return;
    esp_ota_abort(upload.handle);
    mbedtls_sha256_free(&upload.hash);
    upload.slot = NULL;
}

static void upload_failed(void)
{
    upload_abort();
    finish(&upload.request, "failed");
    upload_ack(upload.request.id, "failed", upload.offset);
    xQueueReset(incoming);
}

static void upload_begin(const struct upload_frame *frame, const char *id, bool release_busy)
{
    char text[301];
    size_t count = frame->len - 37;
    if (!count || count >= sizeof(text) || memchr(frame->data + 37, 0, count)) return;
    memcpy(text, frame->data + 37, count);
    text[count] = 0;
    if (strstr(text, "\\u0000")) return;
    cJSON *json = cJSON_ParseWithOpts(text, NULL, true);
    const cJSON *size = cJSON_GetObjectItemCaseSensitive(json, "size");
    const char *target = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "target"));
    const char *digest = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "digest"));
    const char *signature = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "signature"));
    if (upload.slot && !strcmp(id, upload.request.id)) {
        upload_ack(id, "ready", upload.offset);
    } else if (release_busy || upload.slot) {
        upload_ack(id, "busy", 0);
    } else if (!strcmp(id, last.request.id) || !target || strcmp(target, "esp32s3") || !cJSON_IsNumber(size) ||
        size->valueint != size->valuedouble || !tf_upload_verify_manifest(size->valueint, digest, signature)) {
        upload_ack(id, "rejected", 0);
    } else {
        const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
        esp_ota_handle_t handle;
        if (!slot || (size_t)size->valueint > slot->size ||
            esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK) {
            upload_ack(id, "failed", 0);
        } else {
            if ((last_release[0] && nvs_set_str(store, "fw-release-id", last_release) != ESP_OK) ||
                nvs_set_str(store, "fw-dev-id", id) != ESP_OK || nvs_commit(store) != ESP_OK) {
                esp_ota_abort(handle);
                upload_ack(id, "failed", 0);
                cJSON_Delete(json);
                return;
            }
            strcpy(development_id, id);
            upload = (struct upload_transfer){.slot = slot, .handle = handle, .expected = size->valueint,
                .deadline = esp_timer_get_time() + 15000000};
            strcpy(upload.request.id, id);
            strcpy(upload.request.tag, "development");
            strcpy(upload.digest, digest);
            mbedtls_sha256_init(&upload.hash);
            if (mbedtls_sha256_starts(&upload.hash, 0)) upload_failed();
            else upload_ack(id, "ready", 0);
        }
    }
    cJSON_Delete(json);
}

static void upload_finalize(void)
{
    uint8_t hash[32];
    char digest[65];
    if (mbedtls_sha256_finish(&upload.hash, hash)) { upload_failed(); return; }
    for (size_t i = 0; i < sizeof(hash); ++i) snprintf(digest + 2 * i, 3, "%02x", hash[i]);
    const esp_partition_t *slot = upload.slot;
    esp_image_header_t header;
    esp_app_desc_t desc;
    if (strcmp(digest, upload.digest) || esp_partition_read(slot, 0, &header, sizeof(header)) != ESP_OK ||
        header.chip_id != ESP_CHIP_ID_ESP32S3) { upload_failed(); return; }
    esp_err_t err = esp_ota_end(upload.handle);
    mbedtls_sha256_free(&upload.hash);
    upload.slot = NULL;
    if (err != ESP_OK || esp_ota_get_partition_description(slot, &desc) != ESP_OK ||
        !memchr(desc.version, 0, sizeof(desc.version)) || !valid_tag(desc.version) ||
        strncmp(desc.project_name, "tinyfax", sizeof(desc.project_name))) { upload_failed(); return; }
    active = (struct attempt){.request = upload.request, .slot = slot->address};
    strcpy(active.request.tag, desc.version);
    if (!save_active() || esp_ota_set_boot_partition(slot) != ESP_OK) { upload_failed(); return; }
    esp_restart();
}

static void upload_receive(bool busy)
{
    static struct upload_frame frame;
    if (upload.slot && esp_timer_get_time() >= upload.deadline) upload_failed();
    if (xQueueReceive(upload_queue, &frame, 0) != pdTRUE || frame.len < 37) return;
    char id[37] = {0};
    memcpy(id, frame.data + 1, 36);
    if (!valid_id(id)) return;
    if (frame.data[0] == 1) { upload_begin(&frame, id, busy); return; }
    if (!upload.slot || strcmp(id, upload.request.id)) return;
    if (frame.data[0] == 3 && frame.len == 37 && upload.offset == upload.expected) {
        upload_finalize();
        return;
    }
    if (frame.data[0] != 2 || frame.len <= 41) return;
    size_t offset = ((uint32_t)frame.data[37] << 24) | ((uint32_t)frame.data[38] << 16) |
        ((uint32_t)frame.data[39] << 8) | frame.data[40];
    size_t count = frame.len - 41;
    if (offset == upload.offset && count <= upload.expected - upload.offset) {
        if (esp_ota_write(upload.handle, frame.data + 41, count) != ESP_OK ||
            mbedtls_sha256_update(&upload.hash, frame.data + 41, count)) { upload_failed(); return; }
        upload.offset += count;
        upload.deadline = esp_timer_get_time() + 15000000;
    }
    upload_ack(id, "written", upload.offset);
}

static void tick(void)
{
    static TickType_t poll;
    static TickType_t retry;
    static uint32_t backoff = 2;
    TickType_t now = xTaskGetTickCount();
    if (xQueueReceive(connection, &client, 0) == pdTRUE) {
        if (upload.slot) upload_failed();
        report = client != NULL;
        poll = now;
        if (client) {
            esp_mqtt5_subscribe_property_config_t props = {.retain_as_published_flag = true, .retain_handle = 2};
            if (esp_mqtt5_client_set_subscribe_property(client, &props) == ESP_OK)
                esp_mqtt_client_subscribe_single(client, upload_topic, 0);
        }
    }
    if (!client) return;
    const char *running = esp_app_get_description()->version;
    bool busy = active.request.id[0] && strcmp(active.request.id, last.request.id) &&
        strcmp(active.request.id, last_release);
    upload_receive(busy);
    if (!busy && !upload.slot) {
        struct request next;
        if (xQueueReceive(incoming, &next, 0) == pdTRUE && strcmp(next.id, last.request.id) && strcmp(next.id, last_release)) {
            if (!strcmp(next.tag, running)) finish(&next, "already_running");
            else {
                struct attempt before = active;
                active = (struct attempt){.request = next};
                if (save_active()) {
                    busy = true;
                    retry = now;
                    backoff = 2;
                } else active = before;
            }
        }
        if (!busy && (int32_t)(now - poll) >= 0) {
            esp_mqtt5_subscribe_property_config_t props = {0};
            if (esp_mqtt5_client_set_subscribe_property(client, &props) == ESP_OK)
                esp_mqtt_client_subscribe_single(client, request_topic, 1);
            poll = now + pdMS_TO_TICKS(5000);
        }
    }
    if (busy && (int32_t)(now - retry) >= 0) {
        const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
        enum tf_download_result result = tf_firmware_download(active.request.tag, slot);
        if (result == TF_DOWNLOAD_READY) {
            active.slot = slot->address;
            if (save_active() && esp_ota_set_boot_partition(slot) == ESP_OK) esp_restart();
            result = TF_DOWNLOAD_INVALID;
        }
        if (result == TF_DOWNLOAD_INVALID && finish(&active.request, "failed")) {
            xQueueReset(incoming);
            poll = xTaskGetTickCount();
        } else {
            retry = xTaskGetTickCount() + pdMS_TO_TICKS(backoff * 1000);
            if (backoff < 64) backoff *= 2;
        }
    }
    if (report && last.request.id[0]) {
        char body[256];
        int size = snprintf(body, sizeof(body), "{\"id\":\"%s\",\"tag\":\"%s\",\"running\":\"%s\",\"outcome\":\"%s\"}",
                            last.request.id, last.request.tag, running, last.name);
        if (size > 0 && size < sizeof(body) && esp_mqtt_client_enqueue(client, status_topic, body, size, 1, true, true) >= 0)
            report = false;
    }
}

static void worker(void *arg)
{
    for (;;) {
        tick();
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
