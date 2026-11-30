#include "firmware_download.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_image_format.h"
#include "esp_ota_ops.h"

#define SOURCE "https://github.com/xopclabs/tinyfax/releases/download/"
#define HEADER_SIZE (sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t))

static bool valid_header(const char *data, const char *tag)
{
    esp_image_header_t image;
    esp_app_desc_t app;
    memcpy(&image, data, sizeof(image));
    memcpy(&app, data + sizeof(image) + sizeof(esp_image_segment_header_t), sizeof(app));
    return image.magic == ESP_IMAGE_HEADER_MAGIC && image.chip_id == ESP_CHIP_ID_ESP32S3 &&
        app.magic_word == ESP_APP_DESC_MAGIC_WORD && !strncmp(app.project_name, "tinyfax", sizeof(app.project_name)) &&
        !strncmp(app.version, tag, sizeof(app.version));
}

static esp_err_t header_event(esp_http_client_event_t *event)
{
    if (event->event_id == HTTP_EVENT_ON_HEADER && !strcasecmp(event->header_key, "Location")) {
        char **redirect = event->user_data;
        free(*redirect);
        *redirect = strlen(event->header_value) < 4096 ? strdup(event->header_value) : NULL;
    }
    return ESP_OK;
}

static enum tf_download_result read_image(esp_http_client_handle_t http, int64_t length,
                                           const char *tag, const esp_partition_t *slot)
{
    if (length > slot->size || (length > 0 && length < HEADER_SIZE)) return TF_DOWNLOAD_INVALID;
    char *data = malloc(4096);
    if (!data) return TF_DOWNLOAD_RETRY;
    enum tf_download_result result = TF_DOWNLOAD_RETRY;
    esp_ota_handle_t ota;
    size_t total = 0;
    bool started = false;
    for (;;) {
        int n = esp_http_client_read(http, data + (started ? 0 : total), started ? 4096 : HEADER_SIZE - total);
        if (n < 0) break;
        if (n == 0) {
            if (!esp_http_client_is_complete_data_received(http) || (length > 0 && total != length)) break;
            if (!started) { result = TF_DOWNLOAD_INVALID; break; }
            esp_err_t err = esp_ota_end(ota);
            started = false;
            result = err == ESP_OK ? TF_DOWNLOAD_READY : TF_DOWNLOAD_INVALID;
            break;
        }
        total += n;
        if (total > slot->size) { result = TF_DOWNLOAD_INVALID; break; }
        if (!started) {
            if (total < HEADER_SIZE) continue;
            if (!valid_header(data, tag)) { result = TF_DOWNLOAD_INVALID; break; }
            if (esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) break;
            started = true;
            n = HEADER_SIZE;
        }
        if (esp_ota_write(ota, data, n) != ESP_OK) break;
    }
    if (started) esp_ota_abort(ota);
    free(data);
    return result;
}

enum tf_download_result tf_firmware_download(const char *tag, const esp_partition_t *slot)
{
    if (!slot) return TF_DOWNLOAD_INVALID;
    char initial[160];
    int size = snprintf(initial, sizeof(initial), SOURCE "%s/tinyfax-esp32s3.bin", tag);
    if (size < 0 || size >= sizeof(initial)) return TF_DOWNLOAD_INVALID;
    char *url = strdup(initial);
    enum tf_download_result result = TF_DOWNLOAD_RETRY;
    for (unsigned hop = 0; url && hop <= 5; ++hop) {
        char *redirect = NULL;
        esp_http_client_config_t config = {
            .url = url, .crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = 10000,
            .buffer_size = 4096, .buffer_size_tx = 4096,
            .disable_auto_redirect = true, .event_handler = header_event, .user_data = &redirect,
        };
        esp_http_client_handle_t http = esp_http_client_init(&config);
        bool follow = false;
        if (http && esp_http_client_open(http, 0) == ESP_OK) {
            int64_t length = esp_http_client_fetch_headers(http);
            int status = esp_http_client_get_status_code(http);
            if (status == 200 && length >= 0) result = read_image(http, length, tag, slot);
            else if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
                follow = hop < 5 && redirect && !strncmp(redirect, "https://", 8);
                if (!follow) result = TF_DOWNLOAD_INVALID;
            } else if (status >= 400 && status < 500 && status != 408 && status != 429) result = TF_DOWNLOAD_INVALID;
        }
        if (http) esp_http_client_cleanup(http);
        free(url);
        url = follow ? redirect : NULL;
        if (!follow) free(redirect);
    }
    return result;
}
