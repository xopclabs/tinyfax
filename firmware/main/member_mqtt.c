#include "member_mqtt.h"
#include "job_authorization.h"
#include "member_config.h"
#include "secure_job.h"
#include "secure_receiver.h"
#ifdef TINYFAX_P21
#include <stdatomic.h>
#include "job_spool_flash.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/semphr.h"
#include "mbedtls/sha256.h"
#include "mqtt5_client.h"

#define MEMBER_LIMIT 64
#define KEYS_PER_MEMBER 8
#define DIRECTORY_LIMIT 8192

static const char *tag = "member_mqtt";
static char inbox[TF_MEMBER_TOPIC_MAX], members[TF_MEMBER_TOPIC_MAX], signing[TF_MEMBER_TOPIC_MAX], encryption[TF_MEMBER_TOPIC_MAX];
static uint8_t recipient_key[16];
static uint16_t generation;
static SemaphoreHandle_t lock;
static bool membership_ready;
static struct member_entry {
    bool used, listed, approved;
    uint8_t id[16];
    size_t count;
    struct directory_key *keys;
} *directory;
static struct {
    uint8_t *data;
    size_t length, used;
    int packet;
    int64_t deadline;
} pending;

#ifdef TINYFAX_P21
static struct job_spool spool;
static bool staging;
static int spool_packet;
static int64_t spool_deadline;
static atomic_bool spool_owned;
static atomic_bool job_needs_redelivery;

bool tf_member_mqtt_job_needs_redelivery(void)
{
    return atomic_load(&job_needs_redelivery);
}

void tf_member_mqtt_retry_job(void)
{
    atomic_store(&job_needs_redelivery, true);
}
static _Atomic(const char *) spool_status = "idle";

const char *tf_member_mqtt_spool_status(void)
{
    return atomic_load(&spool_status);
}

void tf_member_mqtt_release_spool(void)
{
    atomic_store(&spool_owned, false);
}
#endif

static void clear_pending(void)
{
    free(pending.data);
    memset(&pending, 0, sizeof(pending));
}

static struct member_entry *entry_for(const uint8_t id[16], bool create)
{
    struct member_entry *free_entry = NULL;
    for (size_t i = 0; i < MEMBER_LIMIT; ++i) {
        struct member_entry *entry = &directory[i];
        if (entry->used && !memcmp(entry->id, id, 16)) return entry;
        if (!entry->used && !free_entry) free_entry = entry;
    }
    if (!create || !free_entry) return NULL;
    free_entry->used = true;
    memcpy(free_entry->id, id, 16);
    return free_entry;
}

#ifdef TINYFAX_P21
bool tf_member_mqtt_accept_print(const struct tf_job *job)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    bool accepted = false;
    struct member_entry *sender = membership_ready ? entry_for(job->sender, false) : NULL;
    if (sender && job_signer_current(membership_ready, sender->listed, sender->approved,
                                    sender->keys, sender->count, job->signer, job->signing_point))
        accepted = tf_receiver_accept_print(job);
    xSemaphoreGive(lock);
    return accepted;
}
#endif

static void reject(const uint8_t *data, size_t length, const char *reason)
{
    ESP_LOGW(tag, "Job rejected: %s", reason);
#ifdef TINYFAX_USB_PREVIEW
    uint8_t missing[16] = {0};
    tf_preview_reject(length >= 84 ? data + 68 : missing, reason);
#endif
}

static bool process(const uint8_t *data, size_t length)
{
    if (length < 255 || memcmp(data, "TFJ\x01", 4)) {
        reject(data, length, "envelope");
        return true;
    }
    if (!membership_ready) return false;
    struct member_entry *sender = entry_for(data + 4, false);
    if (!sender || !sender->listed) {
        reject(data, length, "unknown-member");
        return true;
    }
    if (!sender->approved) return false;
    for (size_t i = 0; i < sender->count; i++) {
        if (!memcmp(data + 36, sender->keys[i].id, 16)) {
            tf_receiver_member_job(data, length, tf_member.bytes, recipient_key, sender->id,
                                   sender->keys[i].id, sender->keys[i].point);
            return true;
        }
    }
    reject(data, length, "unapproved-signing-key");
    return true;
}

static bool matches(esp_mqtt_event_handle_t event, const char *topic)
{
    return event->topic && event->topic_len == strlen(topic) && !memcmp(event->topic, topic, event->topic_len);
}

static void update_members(const cJSON *json)
{
    const cJSON *rows = cJSON_GetObjectItemCaseSensitive(json, "members");
    membership_ready = false;
    if (!cJSON_IsArray(rows) || cJSON_GetArraySize(rows) > MEMBER_LIMIT) return;
    uint8_t ids[MEMBER_LIMIT][16];
    size_t count = 0;
    const cJSON *row;
    cJSON_ArrayForEach(row, rows) {
        const cJSON *value = cJSON_IsObject(row) ? cJSON_GetObjectItemCaseSensitive(row, "id") : row;
        if (!tf_read_id(cJSON_GetStringValue(value), ids[count])) return;
        for (size_t j = 0; j < count; ++j) if (!memcmp(ids[j], ids[count], 16)) return;
        ++count;
    }
    for (size_t i = 0; i < MEMBER_LIMIT; ++i) {
        struct member_entry *entry = &directory[i];
        if (!entry->used) continue;
        size_t j = 0;
        while (j < count && memcmp(ids[j], entry->id, 16)) ++j;
        if (j == count && entry->listed) {
            free(entry->keys);
            memset(entry, 0, sizeof(*entry));
        }
    }
    for (size_t i = 0; i < count; ++i) {
        struct member_entry *entry = entry_for(ids[i], true);
        if (!entry) return;
        entry->listed = true;
    }
    membership_ready = true;
}

static bool read_point(const char *hex, uint8_t point[65])
{
    if (!hex || strlen(hex) != 130 || strspn(hex, "0123456789abcdef") != 130) return false;
    for (size_t i = 0; i < 65; ++i) {
        char pair[] = {hex[2 * i], hex[2 * i + 1], 0};
        point[i] = strtoul(pair, NULL, 16);
    }
    return point[0] == 4;
}

static void update_signing(const cJSON *json, struct member_entry *entry)
{
    const cJSON *rows = cJSON_GetObjectItemCaseSensitive(json, "keys");
    entry->approved = false;
    entry->count = 0;
    free(entry->keys);
    entry->keys = NULL;
    if (!cJSON_IsArray(rows) || cJSON_GetArraySize(rows) > KEYS_PER_MEMBER) return;
    size_t requested = cJSON_GetArraySize(rows);
    if (requested && !(entry->keys = calloc(requested, sizeof(*entry->keys)))) return;
    const cJSON *row;
    cJSON_ArrayForEach(row, rows) {
        size_t i = entry->count;
        if (!tf_read_id(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(row, "id")), entry->keys[i].id) ||
            !read_point(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(row, "key")), entry->keys[i].point)) return;
        for (size_t j = 0; j < i; ++j) if (!memcmp(entry->keys[j].id, entry->keys[i].id, 16)) return;
        entry->count++;
    }
    entry->approved = true;
}

#ifdef TINYFAX_P21
static void tick_spool(void)
{
    if (!staging) return;
    if (esp_timer_get_time() >= spool_deadline) {
        atomic_store(&spool_status, "spool-timeout");
        staging = false;
        return;
    }
    if (!job_spool_complete(&spool)) return;
    atomic_store(&spool_status, "awaiting-authorization");
    if (!membership_ready) return;
    uint8_t header[52];
    if (!job_spool_read(&spool, 0, header, sizeof(header)) || memcmp(header, "TFJ\x01", 4)) {
        staging = false;
        return;
    }
    struct member_entry *sender = entry_for(header + 4, false);
    if (!sender || !sender->listed) { staging = false; return; }
    if (!sender->approved) return;
    staging = false;
    for (size_t i = 0; i < sender->count; ++i) {
        if (memcmp(header + 36, sender->keys[i].id, 16)) continue;
        atomic_store(&spool_owned, true);
        const char *error = tf_receiver_enqueue_spool(&spool, tf_member.bytes, recipient_key, sender->id,
                                                     sender->keys[i].id, sender->keys[i].point);
        atomic_store(&spool_status, error ? error : "queued");
        if (error) {
            if (!strcmp(error, "print-queue-unavailable")) atomic_store(&job_needs_redelivery, true);
            tf_member_mqtt_release_spool();
            reject(NULL, 0, error);
        }
        break;
    }
}
#endif

static void tick_locked(void)
{
#ifdef TINYFAX_P21
    tick_spool();
#endif
    if (!pending.data) return;
    if (esp_timer_get_time() >= pending.deadline) {
        reject(pending.data, pending.used, "directory-timeout");
        clear_pending();
    } else if (pending.used == pending.length && process(pending.data, pending.length)) clear_pending();
}

void tf_member_mqtt_tick(void)
{
    if (!lock) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    tick_locked();
    xSemaphoreGive(lock);
}

static void receive(esp_mqtt_event_handle_t event, bool jobs, bool directory_updates)
{
    bool first = event->current_data_offset == 0;
#ifdef TINYFAX_P21
    if (jobs && first && matches(event, inbox)) atomic_store(&job_needs_redelivery, false);
    if (jobs && first && matches(event, inbox) && event->data_len != event->total_data_len) {
        if (event->retain || event->total_data_len < 255 || event->total_data_len > TF_JOB_MAX) return;
        if (staging || pending.data || atomic_load(&spool_owned)) {
            atomic_store(&job_needs_redelivery, true);
            return;
        }
        if (job_spool_flash_begin(&spool, event->total_data_len) != ESP_OK) {
            atomic_store(&job_needs_redelivery, true);
            atomic_store(&spool_status, "spool-erase-failed");
            return;
        }
        atomic_store(&spool_status, "receiving");
        staging = true;
        spool_packet = event->msg_id;
        spool_deadline = esp_timer_get_time() + 5000000;
    }
    if (jobs && staging && (!first || matches(event, inbox)) && !job_spool_complete(&spool) &&
        event->msg_id == spool_packet && event->total_data_len == spool.length &&
        event->current_data_offset == spool.used && event->data_len > 0) {
        if (!job_spool_append(&spool, event->current_data_offset, event->data, event->data_len)) {
            atomic_store(&job_needs_redelivery, true);
            atomic_store(&spool_status, "spool-write-failed");
            staging = false;
        }
        tick_spool();
        return;
    }
#endif
    if (jobs && first && matches(event, inbox)) {
#ifdef TINYFAX_P21
        if (staging || event->data_len != event->total_data_len) return;
#endif
        if (pending.data) {
            reject((const uint8_t *)event->data, event->data_len, "receiver-busy");
            return;
        }
        if (event->retain || event->total_data_len < 255 || event->total_data_len > TF_JOB_MAX) return;
        if (event->data_len == event->total_data_len && process((const uint8_t *)event->data, event->data_len)) return;
        pending.data = malloc(event->total_data_len);
        if (!pending.data) {
#ifdef TINYFAX_P21
            atomic_store(&job_needs_redelivery, true);
#endif
            reject((const uint8_t *)event->data, event->data_len, "memory");
            return;
        }
        pending.length = event->total_data_len;
        pending.packet = event->msg_id;
        pending.deadline = esp_timer_get_time() + 5000000;
    }
    if (jobs && pending.data && pending.used < pending.length && pending.packet == event->msg_id &&
        event->total_data_len == pending.length && event->current_data_offset == pending.used &&
        event->data_len > 0 && event->data_len <= pending.length - pending.used) {
        memcpy(pending.data + pending.used, event->data, event->data_len);
        pending.used += event->data_len;
        tick_locked();
        return;
    }
    if (!directory_updates || !first || !generation || !event->property || event->property->subscribe_id != generation) return;
    bool is_members = matches(event, members);
    size_t prefix = strlen(signing);
    struct member_entry *entry = NULL;
    if (!is_members && event->topic && event->topic_len == prefix + 32 && !memcmp(event->topic, signing, prefix)) {
        char hex[33] = {0};
        uint8_t id[16];
        memcpy(hex, event->topic + prefix, 32);
        if (tf_read_id(hex, id)) entry = entry_for(id, true);
    }
    if (!is_members && !entry) return;
    cJSON *json = NULL;
    if (event->data_len > 0 && event->data_len == event->total_data_len && event->data_len <= DIRECTORY_LIMIT &&
        !memchr(event->data, 0, event->data_len)) {
        char *copy = strndup(event->data, event->data_len);
        if (copy) { json = cJSON_ParseWithOpts(copy, NULL, true); free(copy); }
    }
    if (is_members) update_members(json);
    else update_signing(json, entry);
    cJSON_Delete(json);
    tick_locked();
}

static void connected(esp_mqtt_event_handle_t event)
{
    char filter[TF_MEMBER_TOPIC_MAX];
    snprintf(inbox, sizeof(inbox), "%s/to/%s", tf_member.root, tf_member.id);
    snprintf(members, sizeof(members), "%s/members", tf_member.root);
    snprintf(signing, sizeof(signing), "%s/signing/", tf_member.root);
    snprintf(filter, sizeof(filter), "%s/signing/+", tf_member.root);
    snprintf(encryption, sizeof(encryption), "%s/encryption/%s", tf_member.root, tf_member.id);
#ifndef TINYFAX_P21
    if (!event->session_present) esp_mqtt_client_subscribe_single(event->client, inbox, 1);
#endif
    generation = tf_receiver_next_lookup();
    if (generation) {
        esp_mqtt5_subscribe_property_config_t properties = {.subscribe_id = generation};
        const esp_mqtt_topic_t topics[] = {{members, 1}, {filter, 1}};
        if (esp_mqtt5_client_set_subscribe_property(event->client, &properties) == ESP_OK)
            esp_mqtt_client_subscribe_multiple(event->client, topics, 2);
    }
    uint8_t digest[32];
    const uint8_t *point = tf_receiver_public_key();
    if (mbedtls_sha256(point, 65, digest, 0)) return;
    memcpy(recipient_key, digest, 16);
    char id[33], encoded[131], body[200];
    for (size_t i = 0; i < 16; ++i) snprintf(id + 2 * i, 3, "%02x", digest[i]);
    for (size_t i = 0; i < 65; ++i) snprintf(encoded + 2 * i, 3, "%02x", point[i]);
    snprintf(body, sizeof(body), "{\"id\":\"%s\",\"key\":\"%s\"}", id, encoded);
    if (esp_mqtt_client_enqueue(event->client, encryption, body, 0, 1, 1, true) < 0)
        ESP_LOGW(tag, "Could not publish device public key");
}

bool tf_member_mqtt_init(void)
{
    directory = calloc(MEMBER_LIMIT, sizeof(*directory));
    lock = xSemaphoreCreateMutex();
#ifdef TINYFAX_P21
    if (job_spool_flash_init(&spool) != ESP_OK) return false;
#endif
    return directory && lock;
}

void tf_member_mqtt_event(esp_mqtt_event_handle_t event)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    if (event->event_id == MQTT_EVENT_CONNECTED || event->event_id == MQTT_EVENT_DISCONNECTED) {
#ifdef TINYFAX_P21
        if (staging || pending.data) tf_member_mqtt_retry_job();
        staging = false;
#endif
        clear_pending();
        membership_ready = false;
        generation = 0;
        for (size_t i = 0; i < MEMBER_LIMIT; ++i) free(directory[i].keys);
        memset(directory, 0, MEMBER_LIMIT * sizeof(*directory));
        if (event->event_id == MQTT_EVENT_CONNECTED) connected(event);
    } else if (event->event_id == MQTT_EVENT_DATA) {
#ifdef TINYFAX_P21
        receive(event, false, true);
#else
        receive(event, true, true);
#endif
    }
    xSemaphoreGive(lock);
}

#ifdef TINYFAX_P21
bool tf_member_mqtt_job_pending(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    bool active = staging || pending.data != NULL;
    xSemaphoreGive(lock);
    return active;
}

void tf_member_mqtt_job_stopped(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    clear_pending();
    staging = false;
    xSemaphoreGive(lock);
}

void tf_member_mqtt_job_event(esp_mqtt_event_handle_t event)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    if (event->event_id == MQTT_EVENT_CONNECTED) {
        atomic_store(&job_needs_redelivery, false);
        if (!event->session_present) esp_mqtt_client_subscribe_single(event->client, inbox, 1);
    } else if (event->event_id == MQTT_EVENT_DISCONNECTED) {
        clear_pending();
        staging = false;
    } else if (event->event_id == MQTT_EVENT_DATA) receive(event, true, false);
    xSemaphoreGive(lock);
}
#endif
