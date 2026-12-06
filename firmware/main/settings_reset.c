#include "settings_reset.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "cJSON.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "member_config.h"
#include "nvs.h"

#define REQUEST_TTL 30
#define JOURNAL_KEY "settings-reset"

static const char *tag = "settings_reset";
enum phase { IDLE, PREPARED, COMMITTED, COMPLETED };
enum step { REVOKE, REMOVE_NAME, ACKNOWLEDGE };
struct journal { uint32_t phase, issued; char id[33]; };
struct mqtt_ack { int packet; bool accepted; };
static struct journal journal;
static QueueHandle_t requests, acknowledgments;
static atomic_bool active, online;
static atomic_uint connection;
static char request_topic[TF_MEMBER_TOPIC_MAX], status_topic[TF_MEMBER_TOPIC_MAX];
static char signing_topic[TF_MEMBER_TOPIC_MAX], name_topic[TF_MEMBER_TOPIC_MAX];
static enum step step;
static int packet = -1;
static int64_t attempted, committed_at;
static unsigned previous_connection;

static bool persist(const struct journal *next)
{
    nvs_handle_t nvs;
    if (nvs_open("tinyfax", NVS_READWRITE, &nvs) != ESP_OK) return false;
    bool ok = nvs_set_blob(nvs, JOURNAL_KEY, next, sizeof(*next)) == ESP_OK && nvs_commit(nvs) == ESP_OK;
    nvs_close(nvs);
    if (ok) journal = *next;
    return ok;
}

static bool clear_setup(void)
{
    static const char *const keys[] = {"bench", "settings-pin", "display-name", "wifi-joined",
                                      "approvals-v1", "first-enroll", "ever-approved"};
    nvs_handle_t nvs;
    if (nvs_open("tinyfax", NVS_READWRITE, &nvs) != ESP_OK) return false;
    bool ok = true;
    for (size_t i = 0; i < sizeof(keys) / sizeof(*keys); ++i) {
        esp_err_t result = nvs_erase_key(nvs, keys[i]);
        if (result != ESP_OK && result != ESP_ERR_NVS_NOT_FOUND) ok = false;
    }
    if (nvs_commit(nvs) != ESP_OK) ok = false;
    nvs_close(nvs);
    if (!ok) return false;
    struct journal done = journal;
    done.phase = COMPLETED;
    return persist(&done);
}

bool tf_reset_init(void)
{
    nvs_handle_t nvs;
    if (nvs_open("tinyfax", NVS_READWRITE, &nvs) != ESP_OK) return false;
    size_t size = sizeof(journal);
    esp_err_t read = nvs_get_blob(nvs, JOURNAL_KEY, &journal, &size);
    nvs_close(nvs);
    if (read != ESP_ERR_NVS_NOT_FOUND && (read != ESP_OK || size != sizeof(journal) ||
        journal.phase > COMPLETED || journal.id[32] || !tf_read_id(journal.id, (uint8_t[16]){0}))) return false;
    if (journal.phase == COMMITTED && !clear_setup()) return false;
    active = journal.phase == PREPARED;
    requests = xQueueCreate(1, sizeof(struct journal));
    acknowledgments = xQueueCreate(16, sizeof(struct mqtt_ack));
    snprintf(request_topic, sizeof(request_topic), "%s/settings/reset/request/%s", tf_member.root, tf_member.id);
    snprintf(status_topic, sizeof(status_topic), "%s/settings/reset/status/%s", tf_member.root, tf_member.id);
    snprintf(signing_topic, sizeof(signing_topic), "%s/signing/%s", tf_member.root, tf_member.id);
    snprintf(name_topic, sizeof(name_topic), "%s/name/%s", tf_member.root, tf_member.id);
    return requests && acknowledgments;
}

bool tf_reset_active(void)
{
    return atomic_load(&active);
}

static void receive_request(esp_mqtt_event_handle_t event)
{
    if (tf_reset_active() || event->retain || event->current_data_offset || event->data_len != event->total_data_len ||
        !event->data || event->data_len < 1 || event->data_len > 112 || !event->topic ||
        event->topic_len != strlen(request_topic) || memcmp(event->topic, request_topic, event->topic_len)) return;
    char text[113];
    memcpy(text, event->data, event->data_len);
    text[event->data_len] = '\0';
    if (memchr(text, '\0', event->data_len)) return;
    cJSON *json = cJSON_ParseWithOpts(text, NULL, true);
    if (!json) return;
    const char *id = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "id"));
    const cJSON *issued = cJSON_GetObjectItemCaseSensitive(json, "issued");
    if (id && tf_read_id(id, (uint8_t[16]){0}) && cJSON_IsNumber(issued) && issued->valuedouble >= 1 &&
        issued->valuedouble <= UINT32_MAX && issued->valuedouble == (uint32_t)issued->valuedouble) {
        struct journal next = {.phase = PREPARED, .issued = (uint32_t)issued->valuedouble};
        memcpy(next.id, id, sizeof(next.id));
        xQueueSend(requests, &next, 0);
    }
    cJSON_Delete(json);
}

void tf_reset_event(esp_mqtt_event_handle_t event)
{
    switch (event->event_id) {
    case MQTT_EVENT_CONNECTED:
        atomic_fetch_add(&connection, 1);
        online = true;
        esp_mqtt_client_subscribe_single(event->client, request_topic, 0);
        break;
    case MQTT_EVENT_DISCONNECTED:
        online = false;
        break;
    case MQTT_EVENT_DATA:
        receive_request(event);
        break;
    case MQTT_EVENT_PUBLISHED:
        if (tf_reset_active()) {
            struct mqtt_ack ack = {event->msg_id, !event->data_len || (event->data && (uint8_t)event->data[0] < 0x80)};
            xQueueSend(acknowledgments, &ack, 0);
        }
        break;
    default:
        break;
    }
}

void tf_reset_tick(esp_mqtt_client_handle_t client)
{
    int64_t now = esp_timer_get_time();
    if (!tf_reset_active()) {
        struct journal next;
        if (xQueueReceive(requests, &next, 0) != pdTRUE) return;
        time_t utc = time(NULL);
        if (next.issued <= journal.issued || !strcmp(next.id, journal.id) || next.issued > utc + 5 ||
            utc >= (time_t)next.issued + REQUEST_TTL || !persist(&next)) return;
        active = true;
    }
    if (journal.phase == COMMITTED && now - committed_at >= 15000000) esp_restart();
    if (!online) return;
    unsigned current = atomic_load(&connection);
    if (current != previous_connection) {
        previous_connection = current;
        packet = -1;
    }
    struct mqtt_ack ack;
    while (xQueueReceive(acknowledgments, &ack, 0) == pdTRUE) {
        if (ack.packet != packet) continue;
        packet = -1;
        if (!ack.accepted) {
            ESP_LOGW(tag, "Broker rejected reset publication at step %d", step);
        } else if (step == REVOKE) {
            step = REMOVE_NAME;
            attempted = 0;
        } else if (step == REMOVE_NAME) {
            struct journal next = journal;
            next.phase = COMMITTED;
            if (persist(&next)) {
                step = ACKNOWLEDGE;
                committed_at = now;
                attempted = 0;
            }
        } else {
            esp_restart();
        }
    }
    if (attempted && now - attempted < (packet >= 0 ? 5000000 : 1000000)) return;
    attempted = now;
    if (step == REVOKE) {
        packet = esp_mqtt_client_enqueue(client, signing_topic, "{\"keys\":[]}", 0, 1, true, true);
    } else if (step == REMOVE_NAME) {
        packet = esp_mqtt_client_enqueue(client, name_topic, "", 0, 1, true, true);
    } else {
        char reply[80];
        snprintf(reply, sizeof(reply), "{\"id\":\"%s\",\"state\":\"resetting\"}", journal.id);
        packet = esp_mqtt_client_enqueue(client, status_topic, reply, 0, 1, false, true);
    }
}
