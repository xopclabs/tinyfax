#include "secure_receiver.h"
#ifdef TINYFAX_P21
#include "p21_usb.h"
#include "member_mqtt.h"
#endif
#include "bench_identity.h"
#include "secure_job.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef TINYFAX_USB_PREVIEW
#include "esp_timer.h"
#include "mbedtls/base64.h"
#endif
#if defined(TINYFAX_USB_PREVIEW) || defined(TINYFAX_P21)
#include "mbedtls/platform_util.h"
#endif
#include <string.h>
#include <time.h>

#include "driver/usb_serial_jtag.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"

#include "replay_store.h"


static const char *tag = "secure_job";
static const uint8_t recipient[16] = {TF_BENCH_RECIPIENT};
static const uint8_t sender[16] = {TF_BENCH_SENDER};
static const uint8_t recipient_key[16] = {TF_BENCH_RECIPIENT_KEY};
static const uint8_t signer[16] = {3};
static nvs_handle_t storage;
static SemaphoreHandle_t lock;
static uint8_t private_key[32], public_key[65], approved[65];
static bool signer_ready;
static uint8_t directory_mode;

static struct replay_entry replay[TF_REPLAY_CAP];

static void replay_slot_key(unsigned slot, char key[12])
{
    snprintf(key, 12, "replay-%02x", slot);
}

static void hex_encode(const uint8_t *bytes, size_t len, char *out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        *out++ = digits[bytes[i] >> 4];
        *out++ = digits[bytes[i] & 15];
    }
    *out = 0;
}

static int nibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static bool blob_exists(const char *name, void *value, size_t size)
{
    size_t len = size;
    esp_err_t err = nvs_get_blob(storage, name, value, &len);
    if (err == ESP_ERR_NVS_NOT_FOUND) return false;
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(len == size ? ESP_OK : ESP_ERR_INVALID_SIZE);
    return true;
}

static bool load_replay_slot(void *context, unsigned slot, struct replay_entry *entry)
{
    (void)context;
    char key[12];
    replay_slot_key(slot, key);
    return blob_exists(key, entry, sizeof(*entry));
}

void tf_receiver_start(void)
{
    lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(lock ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(nvs_open("tinyfax-secure", NVS_READWRITE, &storage));
    uint8_t identity[97];
    if (!blob_exists("identity", identity, sizeof(identity))) {
        ESP_ERROR_CHECK(tf_generate_receiver_key(identity, identity + 32) == 0 ? ESP_OK : ESP_FAIL);
        ESP_ERROR_CHECK(nvs_set_blob(storage, "identity", identity, sizeof(identity)));
        ESP_ERROR_CHECK(nvs_commit(storage));
    }
    memcpy(private_key, identity, sizeof(private_key));
    memcpy(public_key, identity + 32, sizeof(public_key));
    explicit_bzero(identity, sizeof(identity));
    signer_ready = blob_exists("signer", approved, sizeof(approved));
    blob_exists("replay", replay, TF_LEGACY_REPLAY_CAP * sizeof(*replay));
    replay_restore(replay, replay, load_replay_slot, NULL);
    blob_exists("directory", &directory_mode, sizeof(directory_mode));
}

static bool persist_replay(void *context, unsigned slot, const struct replay_entry *entry)
{
    (void)context;
    char key[12];
    replay_slot_key(slot, key);
    return nvs_set_blob(storage, key, entry, sizeof(*entry)) == ESP_OK && nvs_commit(storage) == ESP_OK;
}

static const char *record_job(const struct tf_job *job, uint32_t now)
{
    switch (replay_record(replay, job->sender, job->id, job->expiry, now, persist_replay, NULL)) {
    case TF_REPLAY_ACCEPTED: return NULL;
    case TF_REPLAY_DUPLICATE: return "duplicate";
    case TF_REPLAY_FULL: return "replay store full";
    case TF_REPLAY_STORAGE: return "replay storage";
    }
    return "replay storage";
}

bool tf_receiver_directory_mode(void)
{
    return directory_mode != 0;
}

uint16_t tf_receiver_next_lookup(void)
{
    uint16_t generation = 0;
    xSemaphoreTake(lock, portMAX_DELAY);
    blob_exists("lookup", &generation, sizeof(generation));
    if (generation == UINT16_MAX || nvs_set_blob(storage, "lookup", &(uint16_t){generation + 1}, sizeof(generation)) != ESP_OK ||
        nvs_commit(storage) != ESP_OK) {
        generation = 0;
    } else {
        generation++;
    }
    xSemaphoreGive(lock);
    return generation;
}

#ifdef TINYFAX_USB_PREVIEW
static bool preview_write(const char *line)
{
    size_t length = strlen(line);
    return usb_serial_jtag_write_bytes(line, length, pdMS_TO_TICKS(20)) == (int)length;
}

void tf_preview_stage(const uint8_t id[16], const char *stage)
{
    char hex[33], line[128];
    hex_encode(id, 16, hex);
    snprintf(line, sizeof(line), "\nTFUSB1 %s STAGE %s\n", hex, stage);
    preview_write(line);
}

void tf_preview_key(const uint8_t id[16], const char *role, const uint8_t key_id[16])
{
    char job[33], key[33], line[128];
    hex_encode(id, 16, job);
    hex_encode(key_id, 16, key);
    snprintf(line, sizeof(line), "\nTFUSB1 %s KEY %s %s\n", job, role, key);
    preview_write(line);
}

void tf_preview_reject(const uint8_t id[16], const char *reason)
{
    char hex[33], line[128], field[64];
    hex_encode(id, 16, hex);
    snprintf(field, sizeof(field), "%s", reason);
    for (char *p = field; *p; p++) if (*p == ' ') *p = '-';
    snprintf(line, sizeof(line), "\nTFUSB1 %s REJECT %s\n", hex, field);
    preview_write(line);
}

static void preview_ciphertext(const uint8_t *data, size_t length)
{
    if (length < 255) return;
    size_t header_size = tf_job_header_size(data);
    if (!header_size) return;
    size_t count = (size_t)data[169] * 256 + data[170];
    if (count < 4 || length != header_size + count + 16 + 64) return;
    char id[33], line[256];
    hex_encode(data + 68, 16, id);
    snprintf(line, sizeof(line), "\nTFUSB1 %s CIPHER %zu\n", id, count);
    if (!preview_write(line)) return;
    int64_t deadline = esp_timer_get_time() + 2000000;
    for (size_t offset = 0; offset < count; offset += 144) {
        unsigned char encoded[193];
        size_t size = count - offset, written;
        if (size > 144) size = 144;
        if (esp_timer_get_time() >= deadline ||
            mbedtls_base64_encode(encoded, sizeof(encoded), &written, data + header_size + offset, size)) return;
        snprintf(line, sizeof(line), "\nTFUSB1 %s CIPHERTEXT %s\n", id, (char *)encoded);
        if (!preview_write(line)) return;
    }
}

void tf_preview_no_setup(void)
{
    preview_write("\nTFUSB1 00000000000000000000000000000000 NO_SETUP\n");
}

bool tf_preview_hotspot(const uint8_t id[16], const char *ssid, const char *password)
{
    char job[33], line[240];
    unsigned char a[45], b[89];
    size_t written;
    bool ok = !mbedtls_base64_encode(a, sizeof(a), &written, (const uint8_t *)ssid, strlen(ssid)) &&
              !mbedtls_base64_encode(b, sizeof(b), &written, (const uint8_t *)password, strlen(password));
    if (ok) {
        hex_encode(id, 16, job);
        snprintf(line, sizeof(line), "\nTFUSB1 %s HOTSPOT %s %s\n", job, (char *)a, (char *)b);
        ok = preview_write(line);
    }
    explicit_bzero(b, sizeof(b));
    explicit_bzero(line, sizeof(line));
    return ok;
}

void tf_preview_raster(const uint8_t id[16], const char *kind, unsigned width, unsigned height,
                       const uint8_t *pixels, size_t count, const uint8_t hash[32])
{
    // Each write must fit the 256-byte USB driver transmit buffer.
    enum { chunk_size = 144 };
    char line[256], job_hex[33], hash_hex[65];
    hex_encode(id, 16, job_hex);
    hex_encode(hash, 32, hash_hex);
    int64_t deadline = esp_timer_get_time() + 2000000;
    snprintf(line, sizeof(line), "\nTFUSB1 %s %s %u %u %zu %s\n", job_hex,
             kind, width, height, count, hash_hex);
    if (!preview_write(line)) return;
    for (size_t offset = 0; offset < count; offset += chunk_size) {
        unsigned char encoded[chunk_size / 3 * 4 + 1];
        size_t size = count - offset, written;
        if (size > chunk_size) size = chunk_size;
        if (esp_timer_get_time() >= deadline ||
            mbedtls_base64_encode(encoded, sizeof(encoded), &written, pixels + offset, size)) return;
        snprintf(line, sizeof(line), "\nTFUSB1 %s DATA %zu %s\n", job_hex, offset / chunk_size, (char *)encoded);
        if (!preview_write(line)) return;
    }
    snprintf(line, sizeof(line), "\nTFUSB1 %s END\n", job_hex);
    preview_write(line);
}
#endif

#ifdef TINYFAX_P21
const char *tf_receiver_enqueue_spool(const struct job_spool *spool, const uint8_t recipient_id[16],
                                      const uint8_t recipient_key_id[16], const uint8_t sender_id[16],
                                      const uint8_t signer_id[16], const uint8_t signing_point[65])
{
    struct tf_job job = {0};
    xSemaphoreTake(lock, portMAX_DELAY);
    const char *error = tf_verify_spooled_job(spool, time(NULL), recipient_id, recipient_key_id,
                                              sender_id, signer_id, signing_point, private_key, &job);
    if (!error && !p21_usb_enqueue(&job)) error = "print-queue-unavailable";
    mbedtls_platform_zeroize(job.stream_key, sizeof(job.stream_key));
    xSemaphoreGive(lock);
    return error;
}

bool tf_receiver_accept_print(const struct tf_job *job)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    uint32_t now = time(NULL);
    const char *error = job->expiry > now ? record_job(job, now) : "expiry";
    if (error && !strcmp(error, "replay storage"))
        tf_member_mqtt_retry_job();
    xSemaphoreGive(lock);
    return !error;
}
#endif

static void receive_job(const uint8_t *data, size_t len, const uint8_t *expected_recipient,
                        const uint8_t *expected_recipient_key, const uint8_t *expected_sender,
                        const uint8_t *key_id, const uint8_t *key)
{
    struct tf_job job = {0};
    uint32_t now = time(NULL);
    xSemaphoreTake(lock, portMAX_DELAY);
    if (!key && !directory_mode && signer_ready) {
        key = approved;
        key_id = signer;
    }
#ifdef TINYFAX_USB_PREVIEW
    uint8_t unseen_id[16] = {0};
    const uint8_t *wire_id = len >= 84 ? data + 68 : unseen_id;
    tf_preview_stage(wire_id, "received");
    preview_ciphertext(data, len);
#endif
    const char *error = key ? tf_verify_job(data, len, now, expected_recipient, expected_recipient_key,
                                           expected_sender, key_id, key, private_key, &job) : "authorization";
#ifdef TINYFAX_P21
    if (!error) {
        if (p21_usb_enqueue(&job)) job.preview_raster = NULL;
        else {
            error = "print-queue-unavailable";
            tf_member_mqtt_retry_job();
        }
    } else if (!strcmp(error, "memory")) tf_member_mqtt_retry_job();
#else
    if (!error) error = record_job(&job, now);
#endif
    if (error) {
        ESP_LOGW(tag, "Job rejected: %s", error);
#ifdef TINYFAX_USB_PREVIEW
        tf_preview_reject(wire_id, error);
#endif
    }
#ifndef TINYFAX_P21
    else {
        char id[33], hash[65];
        hex_encode(job.id, sizeof(job.id), id);
        hex_encode(job.raster_hash, sizeof(job.raster_hash), hash);
        ESP_LOGI(tag, "Job accepted: id=%s raster_sha256=%s", id, hash);
#ifdef TINYFAX_USB_PREVIEW
        tf_preview_stage(job.id, "accepted");
        const uint8_t *raster = job.preview_raster;
        if (raster) tf_preview_raster(job.id, "START", raster[0] * 256 + raster[1], raster[2] * 256 + raster[3],
                                      raster + 4, job.preview_length - 4, job.raster_hash);
#endif
    }
#endif
#if defined(TINYFAX_USB_PREVIEW) || defined(TINYFAX_P21)
    if (job.preview_raster) {
        mbedtls_platform_zeroize(job.preview_raster, job.preview_length);
        free(job.preview_raster);
    }
#endif
    xSemaphoreGive(lock);
}

void tf_receiver_job(const uint8_t *data, size_t len)
{
    receive_job(data, len, recipient, recipient_key, sender, NULL, NULL);
}

void tf_receiver_authorized_job(const uint8_t *data, size_t len, const uint8_t key_id[16], const uint8_t key[65])
{
    if (!directory_mode) return;
    receive_job(data, len, recipient, recipient_key, sender, key_id, key);
}

const uint8_t *tf_receiver_public_key(void)
{
    return public_key;
}

void tf_receiver_member_job(const uint8_t *data, size_t len, const uint8_t recipient_id[16],
                            const uint8_t recipient_key_id[16], const uint8_t sender_id[16],
                            const uint8_t key_id[16], const uint8_t key[65])
{
    receive_job(data, len, recipient_id, recipient_key_id, sender_id, key_id, key);
}

void tf_receiver_console(char command)
{
    if (command == '@') {
        const uint8_t next = !directory_mode;
        xSemaphoreTake(lock, portMAX_DELAY);
        esp_err_t result = nvs_set_blob(storage, "directory", &next, sizeof(next));
        if (result == ESP_OK) result = nvs_commit(storage);
        xSemaphoreGive(lock);
        if (result == ESP_OK) esp_restart();
        ESP_LOGE(tag, "Could not change directory mode");
        return;
    }
    if (command == '?') {
        char hex[131];
        hex_encode(public_key, sizeof(public_key), hex);
        ESP_LOGI(tag, "Receiver public key: %s", hex);
        return;
    }
    if (command != '+') return;
    uint8_t candidate[65];
    for (size_t i = 0; i < sizeof(candidate); i++) {
        char hi, lo;
        if (usb_serial_jtag_read_bytes(&hi, 1, pdMS_TO_TICKS(1000)) != 1 ||
            usb_serial_jtag_read_bytes(&lo, 1, pdMS_TO_TICKS(1000)) != 1 ||
            nibble(hi) < 0 || nibble(lo) < 0) {
            ESP_LOGW(tag, "Invalid signing key input");
            return;
        }
        candidate[i] = (nibble(hi) << 4) | nibble(lo);
    }
    if (candidate[0] != 4) {
        ESP_LOGW(tag, "Invalid signing key format");
        return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    esp_err_t err = nvs_set_blob(storage, "signer", candidate, sizeof(candidate));
    if (err == ESP_OK) err = nvs_commit(storage);
    if (err == ESP_OK) {
        memcpy(approved, candidate, sizeof(approved));
        signer_ready = true;
    }
    xSemaphoreGive(lock);
    ESP_LOGI(tag, "%s", err == ESP_OK ? "Signing key approved" : "Signing key not saved");
}
