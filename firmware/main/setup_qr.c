#include "setup_qr.h"

#ifdef TINYFAX_USB_PREVIEW
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_random.h"
#include "mbedtls/sha256.h"
#include "member_config.h"
#include "secure_job.h"
#include "third_party/qrcodegen/qrcodegen.h"

static char *append_field(char *out, const char *value)
{
    for (; *value; value++) {
        if (strchr("\\;,:\"", *value)) *out++ = '\\';
        *out++ = *value;
    }
    return out;
}

static void preview_qr(const uint8_t id[16], const char *kind, const char *text)
{
    enum { max_version = 10, quiet = 4, scale = 4 };
    uint8_t scratch[qrcodegen_BUFFER_LEN_FOR_VERSION(max_version)], qr[sizeof(scratch)];
    bool encoded = qrcodegen_encodeText(text, scratch, qr, qrcodegen_Ecc_MEDIUM, 1, max_version, qrcodegen_Mask_AUTO, true);
    explicit_bzero(scratch, sizeof(scratch));
    if (!encoded) return;
    int modules = qrcodegen_getSize(qr), size = (modules + 2 * quiet) * scale;
    size_t stride = (size + 7) / 8, length = stride * size;
    uint8_t *pixels = calloc(length, 1);
    if (pixels) {
        for (int y = 0; y < modules * scale; ++y) for (int x = 0; x < modules * scale; ++x) {
            if (!qrcodegen_getModule(qr, x / scale, y / scale)) continue;
            int px = x + quiet * scale, py = y + quiet * scale;
            pixels[py * stride + px / 8] |= 0x80 >> (px % 8);
        }
        uint8_t hash[32];
        if (!mbedtls_sha256(pixels, length, hash, 0)) tf_preview_raster(id, kind, size, size, pixels, length, hash);
        explicit_bzero(pixels, length);
        free(pixels);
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
    char *end = stpcpy(text, "WIFI:T:WPA;S:");
    end = append_field(end, ssid);
    end = stpcpy(end, ";P:");
    end = append_field(end, tf_member.hotspot_password);
    strcpy(end, ";;");
    preview_qr(id, "SETUP", text);
    explicit_bzero(text, sizeof(text));
    preview_qr(id, "SETUP_URL", "http://192.168.4.1/");
}
#endif
