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
static char request_topic[TF_MEMBER_TOPIC_MAX];
static char status_topic[TF_MEMBER_TOPIC_MAX];
static esp_mqtt_client_handle_t client;
static bool report;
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
    if (nvs_set_blob(store, "fw-result-v1", &result, sizeof(result)) != ESP_OK || nvs_commit(store) != ESP_OK)
        return false;
    last = result;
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
    if (!incoming || !connection || nvs_open("tinyfax", NVS_READWRITE, &store) != ESP_OK) return false;
    size_t size = sizeof(last);
    esp_err_t err = nvs_get_blob(store, "fw-result-v1", &last, &size);
    if (err != ESP_ERR_NVS_NOT_FOUND && (err != ESP_OK || size != sizeof(last) ||
        last.request.id[36] || last.request.tag[31] || last.name[sizeof(last.name) - 1] ||
        !valid_id(last.request.id) || !valid_tag(last.request.tag) ||
        (strcmp(last.name, "already_running") && strcmp(last.name, "installed") &&
         strcmp(last.name, "failed") && strcmp(last.name, "rolled_back")))) return false;
    size = sizeof(active);
    err = nvs_get_blob(store, "fw-active-v1", &active, &size);
    if (err != ESP_ERR_NVS_NOT_FOUND && (err != ESP_OK || size != sizeof(active) ||
        active.request.id[36] || active.request.tag[31] || !valid_id(active.request.id) || !valid_tag(active.request.tag)))
        return false;
    int n = snprintf(request_topic, sizeof(request_topic), "%s/firmware/request/%s", tf_member.root, tf_member.id);
    int m = snprintf(status_topic, sizeof(status_topic), "%s/firmware/status/%s", tf_member.root, tf_member.id);
    return n > 0 && n < sizeof(request_topic) && m > 0 && m < sizeof(status_topic);
}

void tf_update_event(esp_mqtt_event_handle_t event)
{
    if (!incoming || !connection) return;
    if (event->event_id == MQTT_EVENT_CONNECTED || event->event_id == MQTT_EVENT_DISCONNECTED) {
        esp_mqtt_client_handle_t next = event->event_id == MQTT_EVENT_CONNECTED ? event->client : NULL;
        xQueueReset(incoming);
        xQueueOverwrite(connection, &next);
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
    if (active.slot && strcmp(active.request.id, last.request.id)) {
        bool installed = active.slot == running->address &&
            !strcmp(active.request.tag, esp_app_get_description()->version);
        if (!finish(&active.request, installed ? "installed" : "rolled_back")) return false;
    }
    return xTaskCreate(worker, "firmware_update", 8192, NULL, 4, NULL) == pdPASS;
}

static void tick(void)
{
    static TickType_t poll;
    static TickType_t retry;
    static uint32_t backoff = 2;
    TickType_t now = xTaskGetTickCount();
    if (xQueueReceive(connection, &client, 0) == pdTRUE) {
        report = client != NULL;
        poll = now;
    }
    if (!client) return;
    const char *running = esp_app_get_description()->version;
    bool busy = active.request.id[0] && strcmp(active.request.id, last.request.id);
    if (!busy) {
        struct request next;
        if (xQueueReceive(incoming, &next, 0) == pdTRUE && strcmp(next.id, last.request.id)) {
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
