#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "mbedtls/platform_util.h"
#include "member_mqtt.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "usb/usb_host.h"
#include "p21_protocol.h"
#include "p21_recovery.h"
#include "p21_usb.h"

static const char *tag = "p21_usb";
static QueueHandle_t arrivals;
static SemaphoreHandle_t queue_lock;
static bool available, submitting;
static unsigned completed, interrupted, declined;
static const char *latest = "none";
static struct tf_job waiting[2];
static size_t depth, queued_bytes;

bool p21_usb_enqueue(const struct tf_job *job)
{
    xSemaphoreTake(queue_lock, portMAX_DELAY);
    bool ok = available && depth < sizeof(waiting) / sizeof(*waiting) &&
              job->preview_length <= TF_JOB_RASTER_MAX - queued_bytes;
    for (size_t i = 0; ok && i < depth; ++i) {
        if (!memcmp(waiting[i].id, job->id, 16) && !memcmp(waiting[i].sender, job->sender, 16)) ok = false;
    }
    if (ok) {
        waiting[depth++] = *job;
        queued_bytes += job->preview_length;
    } else ++declined;
    xSemaphoreGive(queue_lock);
    return ok;
}

bool p21_usb_enqueue_setup(uint8_t *raster, size_t length)
{
    const struct tf_job setup = {.setup_sheet = true, .preview_raster = raster, .preview_length = length};
    return p21_usb_enqueue(&setup);
}

static void release_job(struct tf_job *job)
{
    if (job->spool) {
        mbedtls_platform_zeroize(job->stream_key, sizeof(job->stream_key));
        tf_member_mqtt_release_spool();
    } else {
        mbedtls_platform_zeroize(job->preview_raster, job->preview_length);
        free(job->preview_raster);
    }
    memset(job, 0, sizeof(*job));
}

static void set_available(bool ready)
{
    xSemaphoreTake(queue_lock, portMAX_DELAY);
    available = ready;
    if (!ready) {
        for (size_t i = 0; i < depth; ++i) release_job(&waiting[i]);
        declined += depth;
        depth = queued_bytes = 0;
    }
    xSemaphoreGive(queue_lock);
}

bool p21_usb_ready(void)
{
    xSemaphoreTake(queue_lock, portMAX_DELAY);
    bool ready = available;
    xSemaphoreGive(queue_lock);
    return ready;
}

bool p21_usb_busy(void)
{
    xSemaphoreTake(queue_lock, portMAX_DELAY);
    bool busy = submitting || depth != 0;
    xSemaphoreGive(queue_lock);
    return busy;
}

static bool take_job(struct tf_job *job)
{
    xSemaphoreTake(queue_lock, portMAX_DELAY);
    bool found = available && depth;
    if (found) {
        submitting = true;
        *job = waiting[0];
        queued_bytes -= job->preview_length;
        memmove(waiting, waiting + 1, --depth * sizeof(*waiting));
        mbedtls_platform_zeroize(&waiting[depth], sizeof(*waiting));
    }
    xSemaphoreGive(queue_lock);
    return found;
}

void p21_usb_status(char *out, size_t capacity)
{
    const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    xSemaphoreTake(queue_lock, portMAX_DELAY);
    snprintf(out, capacity, "{\"available\":%s,\"completed\":%u,\"interrupted\":%u,\"declined\":%u,\"latest\":\"%s\",\"spool\":\"%s\",\"min_heap\":%zu,\"largest_block\":%zu}",
        available ? "true" : "false", completed, interrupted, declined, latest, tf_member_mqtt_spool_status(),
        heap_caps_get_minimum_free_size(caps), heap_caps_get_largest_free_block(caps));
    xSemaphoreGive(queue_lock);
}

static void report_submission(bool accepted, bool ok, bool setup_sheet)
{
    xSemaphoreTake(queue_lock, portMAX_DELAY);
    submitting = false;
    if (setup_sheet) latest = ok ? "setup_sheet_complete" : "setup_sheet_interrupted";
    else {
        if (!accepted) ++declined;
        else if (ok) ++completed;
        else ++interrupted;
        latest = !accepted ? "declined" : ok ? "usb_submission_complete" : "usb_submission_interrupted";
    }
    xSemaphoreGive(queue_lock);
}

struct connection {
    usb_host_client_handle_t client;
    usb_device_handle_t device;
    uint8_t interface;
    uint8_t endpoint;
    bool gone;
    bool transfer_done;
    bool recover_endpoint;
#ifdef TINYFAX_P21_RECOVERY_TRIAL
    bool inject_timeout;
#endif
    usb_transfer_t *pending_transfer;
};

static void client_event(const usb_host_client_event_msg_t *event, void *arg)
{
    struct connection *usb = arg;
    if (event->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
        uint8_t address = event->new_dev.address;
        if (xQueueSend(arrivals, &address, 0) != pdTRUE) ESP_LOGW(tag, "USB arrival queue full");
    } else if (event->event == USB_HOST_CLIENT_EVENT_DEV_GONE && event->dev_gone.dev_hdl == usb->device) {
        usb->gone = true;
        set_available(false);
    }
}

static bool claim(struct connection *usb, uint8_t address)
{
    usb_device_handle_t device;
    if (usb_host_device_open(usb->client, address, &device) != ESP_OK) return false;
    const usb_device_desc_t *identity;
    const usb_config_desc_t *config;
    if (usb_host_get_device_descriptor(device, &identity) == ESP_OK &&
        identity->idVendor == 0x28e9 && identity->idProduct == 0x0289 &&
        usb_host_get_active_config_descriptor(device, &config) == ESP_OK) {
        const uint8_t *bytes = (const uint8_t *)config;
        bool printer = false;
        for (size_t offset = 0; offset + 2 <= config->wTotalLength;) {
            const uint8_t *desc = bytes + offset;
            if (desc[0] < 2 || offset + desc[0] > config->wTotalLength) break;
            if (desc[1] == 4) {
                printer = desc[0] >= 9 && desc[3] == 0 && desc[5] == 7 && desc[6] == 1;
                if (printer) usb->interface = desc[2];
            } else if (printer && desc[1] == 5 && desc[0] >= 7 && !(desc[2] & 0x80) && (desc[3] & 3) == 2) {
                if (usb_host_interface_claim(usb->client, device, usb->interface, 0) != ESP_OK) break;
                usb->endpoint = desc[2];
                usb->device = device;
                return true;
            }
            offset += desc[0];
        }
    }
    usb_host_device_close(usb->client, device);
    return false;
}

static void transfer_done(usb_transfer_t *transfer)
{
    struct connection *usb = transfer->context;
    usb->transfer_done = true;
}

static bool write_usb(void *arg, const uint8_t *data, size_t length)
{
    struct connection *usb = arg;
    while (length && !usb->gone) {
        size_t count = length > 126 ? 126 : length;
        usb_transfer_t *transfer;
        if (usb_host_transfer_alloc(count, 0, &transfer) != ESP_OK) return false;
        usb->transfer_done = false;
        memcpy(transfer->data_buffer, data, count);
        transfer->num_bytes = count;
        transfer->device_handle = usb->device;
        transfer->bEndpointAddress = usb->endpoint;
        transfer->callback = transfer_done;
        transfer->context = usb;
        bool ok = usb_host_transfer_submit(transfer) == ESP_OK;
        if (ok) {
            TickType_t start = xTaskGetTickCount();
#ifdef TINYFAX_P21_RECOVERY_TRIAL
            if (usb->inject_timeout) {
                usb->inject_timeout = false;
                start -= pdMS_TO_TICKS(3000);
            }
#endif
            while (!usb->transfer_done && !usb->gone && xTaskGetTickCount() - start < pdMS_TO_TICKS(3000)) {
                usb_host_client_handle_events(usb->client, pdMS_TO_TICKS(20));
            }
            if (!usb->transfer_done) {
                usb->pending_transfer = transfer;
                usb->recover_endpoint = true;
                usb_host_endpoint_halt(usb->device, usb->endpoint);
                usb_host_endpoint_flush(usb->device, usb->endpoint);
                return false;
            }
            ok = !usb->gone && transfer->status == USB_TRANSFER_STATUS_COMPLETED &&
                 transfer->actual_num_bytes == count;
        }
        usb_host_transfer_free(transfer);
        if (!ok) {
            usb->recover_endpoint = true;
            return false;
        }
        data += count;
        length -= count;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return !length;
}

static bool probe_usb(void *arg)
{
    const struct p21_transport *transport = arg;
    struct connection *usb = transport->context;
    if (usb->pending_transfer || usb->gone) return false;
    if (usb->recover_endpoint) {
        if (usb_host_endpoint_halt(usb->device, usb->endpoint) != ESP_OK ||
            usb_host_endpoint_flush(usb->device, usb->endpoint) != ESP_OK ||
            usb_host_endpoint_clear(usb->device, usb->endpoint) != ESP_OK) return false;
        usb->recover_endpoint = false;
    }
    return p21_keepalive(transport);
}

static void wait_usb(void *arg, unsigned milliseconds)
{
    struct connection *usb = arg;
    TickType_t start = xTaskGetTickCount();
    while (!usb->gone && xTaskGetTickCount() - start < pdMS_TO_TICKS(milliseconds)) {
        usb_host_client_handle_events(usb->client, pdMS_TO_TICKS(10));
    }
}

static void host_task(void *arg)
{
    for (;;) {
        uint32_t flags;
        usb_host_lib_handle_events(portMAX_DELAY, &flags);
    }
}

static void printer_task(void *arg)
{
    struct connection usb = {0};
    const usb_host_client_config_t config = {
        .max_num_event_msg = 8,
        .async = {.client_event_callback = client_event, .callback_arg = &usb},
    };
    ESP_ERROR_CHECK(usb_host_client_register(&config, &usb.client));
    struct p21_transport transport = {.context = &usb, .write = write_usb, .wait = wait_usb};
    struct p21_recovery recovery = {0};
#ifdef TINYFAX_P21_RECOVERY_TRIAL
    TickType_t trial_start = xTaskGetTickCount(), fault_at = 0;
    bool injected = false;
#endif
    for (;;) {
        usb_host_client_handle_events(usb.client, pdMS_TO_TICKS(20));
        if (usb.pending_transfer && usb.transfer_done) {
            usb_host_transfer_free(usb.pending_transfer);
            usb.pending_transfer = NULL;
        }
        if (usb.gone && !usb.pending_transfer) {
            usb_host_interface_release(usb.client, usb.device, usb.interface);
            usb_host_device_close(usb.client, usb.device);
            usb.device = NULL;
            usb.gone = false;
            usb.recover_endpoint = false;
            recovery = (struct p21_recovery){0};
        }
        uint8_t address;
        while (!usb.device && xQueueReceive(arrivals, &address, 0)) claim(&usb, address);
        TickType_t now = xTaskGetTickCount();
#ifdef TINYFAX_P21_RECOVERY_TRIAL
        if (!injected && recovery.ready && usb.device && !usb.gone &&
            now - trial_start >= pdMS_TO_TICKS(60000)) {
            injected = true;
            fault_at = now;
            usb.inject_timeout = true;
            if (!probe_usb(&transport)) {
                p21_recovery_failed(&recovery, now);
                set_available(false);
            }
            usb.inject_timeout = false;
        }
        if (injected && now - fault_at < pdMS_TO_TICKS(30000)) continue;
#endif
        bool was_ready = recovery.ready;
        bool ready = p21_recovery_poll(&recovery, now, pdMS_TO_TICKS(1000),
                                       usb.device && !usb.gone, usb.pending_transfer != NULL, probe_usb, &transport);
        if (ready != was_ready) set_available(ready);
        struct tf_job job;
        if (ready && !usb.gone && take_job(&job)) {
            bool setup_sheet = job.setup_sheet;
            bool accepted = setup_sheet || tf_member_mqtt_accept_print(&job);
            bool ok = false;
            if (accepted) {
                if (job.spool) ok = p21_submit_stream(&transport, tf_spooled_job_read, &job, job.height, job.density);
                else {
                    uint16_t height = (job.preview_raster[2] << 8) | job.preview_raster[3];
                    ok = p21_submit(&transport, job.preview_raster + 4, height, job.density);
                }
                if (!ok) {
                    p21_recovery_failed(&recovery, xTaskGetTickCount());
                    set_available(false);
                } else recovery.last_attempt = xTaskGetTickCount();
            }
            release_job(&job);
            report_submission(accepted, ok, setup_sheet);
        }
    }
}

esp_err_t p21_usb_start(void)
{
    arrivals = xQueueCreate(8, sizeof(uint8_t));
    queue_lock = xSemaphoreCreateMutex();
    if (!arrivals || !queue_lock) return ESP_ERR_NO_MEM;
    const usb_host_config_t config = {0};
    esp_err_t error = usb_host_install(&config);
    if (error != ESP_OK) return error;
    if (xTaskCreate(host_task, "usb_host", 4096, NULL, 5, NULL) != pdPASS ||
        xTaskCreate(printer_task, "p21_usb", 6144, NULL, 4, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    return ESP_OK;
}
