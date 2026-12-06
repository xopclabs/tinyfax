#include "setup_qr.h"

#include <stdlib.h>
#include <string.h>
#include "esp_random.h"
#include "member_config.h"
#include "secure_job.h"
#include "third_party/qrcodegen/qrcodegen.h"
#ifdef TINYFAX_USB_PREVIEW
#include "mbedtls/sha256.h"
#endif
#ifdef TINYFAX_P21
#include "p21_usb.h"
#include "third_party/setup_font/bitmap.h"
#endif

static const char settings_url[] = "http://192.168.4.1/";
enum { max_version = 10, quiet = 4, scale = 4 };
#define QR_BUFFER qrcodegen_BUFFER_LEN_FOR_VERSION(max_version)

static char *append_field(char *out, const char *value)
{
    for (; *value; value++) {
        if (strchr("\\;,:\"", *value)) *out++ = '\\';
        *out++ = *value;
    }
    return out;
}

static void wifi_payload(char *text, const char *ssid)
{
    char *end = stpcpy(text, "WIFI:T:WPA;S:");
    end = append_field(end, ssid);
    end = stpcpy(end, ";P:");
    end = append_field(end, tf_member.hotspot_password);
    strcpy(end, ";;");
}

static int qr_encode(const char *text, uint8_t qr[QR_BUFFER])
{
    uint8_t scratch[QR_BUFFER];
    bool encoded = qrcodegen_encodeText(text, scratch, qr, qrcodegen_Ecc_MEDIUM, 1, max_version, qrcodegen_Mask_AUTO, true);
    explicit_bzero(scratch, sizeof(scratch));
    return encoded ? (qrcodegen_getSize(qr) + 2 * quiet) * scale : 0;
}

static void pixel(uint8_t *pixels, size_t stride, int x, int y)
{
    pixels[y * stride + x / 8] |= 0x80 >> (x % 8);
}

static void draw_qr(uint8_t *pixels, size_t stride, int x, int y, const uint8_t qr[QR_BUFFER])
{
    const int modules = qrcodegen_getSize(qr);
    x += quiet * scale;
    y += quiet * scale;
    for (int j = 0; j < modules * scale; ++j) for (int i = 0; i < modules * scale; ++i) {
        if (qrcodegen_getModule(qr, i / scale, j / scale)) pixel(pixels, stride, x + i, y + j);
    }
}

#ifdef TINYFAX_USB_PREVIEW
static void preview_qr(const uint8_t id[16], const char *kind, const char *text)
{
    uint8_t qr[QR_BUFFER];
    int size = qr_encode(text, qr);
    if (size) {
        size_t stride = (size + 7) / 8, length = stride * size;
        uint8_t *pixels = calloc(length, 1);
        if (pixels) {
            draw_qr(pixels, stride, 0, 0, qr);
            uint8_t hash[32];
            if (!mbedtls_sha256(pixels, length, hash, 0)) tf_preview_raster(id, kind, size, size, pixels, length, hash);
            explicit_bzero(pixels, length);
            free(pixels);
        }
    }
    explicit_bzero(qr, sizeof(qr));
}

void tf_setup_qr_preview(void)
{
    char ssid[TF_LOCAL_NAME_SIZE], text[232];
    uint8_t id[16];
    tf_member_local_name(ssid);
    esp_fill_random(id, sizeof(id));
    if (!tf_preview_hotspot(id, ssid, tf_member.hotspot_password)) return;
    wifi_payload(text, ssid);
    preview_qr(id, "SETUP", text);
    explicit_bzero(text, sizeof(text));
    preview_qr(id, "SETUP_URL", settings_url);
}
#endif

#ifdef TINYFAX_P21
enum { paper_width = 384, stride = paper_width / 8, line_height = 30, line_chars = 22 };

static void draw_line(uint8_t *rows, int y, const char *text, size_t count)
{
    int left = (paper_width - 16 * (int)count) / 2;
    for (size_t i = 0; i < count; ++i) {
        unsigned ch = (unsigned char)text[i];
        if (ch < 32 || ch > 126) ch = '?';
        for (int j = 0; j < 28; ++j) for (int x = 0; x < 16; ++x) {
            if (setup_font[ch - 32][j / 2] & (0x80 >> (x / 2))) pixel(rows, stride, left + 16 * (int)i + x, y + j);
        }
    }
}

static int draw_text(uint8_t *rows, int y, const char *text)
{
    size_t left = strlen(text);
    while (left) {
        size_t count = left > line_chars ? line_chars : left;
        draw_line(rows, y, text, count);
        y += line_height;
        text += count;
        left -= count;
    }
    return y;
}

bool tf_setup_qr_enqueue(void)
{
    char ssid[TF_LOCAL_NAME_SIZE], text[232];
    uint8_t wifi[QR_BUFFER], url[QR_BUFFER];
    tf_member_local_name(ssid);
    wifi_payload(text, ssid);
    int wifi_size = qr_encode(text, wifi), url_size = qr_encode(settings_url, url);
    explicit_bzero(text, sizeof(text));
    size_t lines = (strlen(tf_member.hotspot_password) + line_chars - 1) / line_chars;
    unsigned height = 32 + wifi_size + url_size + line_height * (6 + lines);
    bool queued = false;
    if (wifi_size && url_size) {
        size_t length = 4 + stride * height;
        uint8_t *raster = calloc(length, 1);
        if (raster) {
            raster[0] = paper_width >> 8;
            raster[1] = paper_width & 0xff;
            raster[2] = height >> 8;
            raster[3] = height & 0xff;
            uint8_t *rows = raster + 4;
            int y = draw_text(rows, 12, "Tinyfax setup");
            y = draw_text(rows, y, "1. Join printer Wi-Fi");
            draw_qr(rows, stride, (paper_width - wifi_size) / 2, y, wifi);
            y = draw_text(rows, y + wifi_size, ssid);
            y = draw_text(rows, y, "Wi-Fi password:");
            y = draw_text(rows, y, tf_member.hotspot_password);
            y = draw_text(rows, y + 8, "2. Open setup");
            draw_qr(rows, stride, (paper_width - url_size) / 2, y, url);
            draw_text(rows, y + url_size, settings_url);
            queued = p21_usb_enqueue_setup(raster, length);
            if (!queued) {
                explicit_bzero(raster, length);
                free(raster);
            }
        }
    }
    explicit_bzero(wifi, sizeof(wifi));
    explicit_bzero(url, sizeof(url));
    return queued;
}
#endif
