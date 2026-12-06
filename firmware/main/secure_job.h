#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TF_JOB_RASTER_MAX UINT16_MAX
#define TF_JOB_HEADER_V1 171
#define TF_JOB_HEADER_V2 172
#define TF_JOB_MAX (TF_JOB_HEADER_V2 + TF_JOB_RASTER_MAX + 16 + 64)

static inline size_t tf_job_header_size(const uint8_t *header)
{
    if (header[0] != 'T' || header[1] != 'F' || header[2] != 'J') return 0;
    return header[3] == 1 ? TF_JOB_HEADER_V1 : header[3] == 2 ? TF_JOB_HEADER_V2 : 0;
}

struct tf_job {
    uint8_t sender[16];
    uint8_t id[16];
    uint32_t expiry;
    uint8_t raster_hash[32];
    uint8_t density;
#ifdef TINYFAX_P21
    uint8_t signer[16];
    uint8_t signing_point[65];
    uint8_t stream_key[32];
    uint8_t nonce[12];
    uint16_t height;
    uint16_t header_size;
    bool setup_sheet;
    const struct job_spool *spool;
#endif
#if defined(TINYFAX_USB_PREVIEW) || defined(TINYFAX_P21)
    uint8_t *preview_raster;
    size_t preview_length;
#endif
};

#ifdef TINYFAX_USB_PREVIEW
void tf_preview_raster(const uint8_t id[16], const char *kind, unsigned width, unsigned height,
                       const uint8_t *pixels, size_t length, const uint8_t hash[32]);
void tf_preview_no_setup(void);
bool tf_preview_hotspot(const uint8_t id[16], const char *ssid, const char *password);
void tf_preview_stage(const uint8_t id[16], const char *stage);
void tf_preview_key(const uint8_t id[16], const char *role, const uint8_t key_id[16]);
void tf_preview_reject(const uint8_t id[16], const char *reason);
#endif

#ifdef TINYFAX_P21
const char *tf_verify_spooled_job(const struct job_spool *spool, uint32_t now,
                                 const uint8_t recipient[16], const uint8_t recipient_key[16],
                                 const uint8_t sender[16], const uint8_t signer[16],
                                 const uint8_t signing_public[65], const uint8_t private_key[32],
                                 struct tf_job *out);
bool tf_spooled_job_read(void *context, size_t offset, void *out, size_t length);
#endif

int tf_generate_receiver_key(uint8_t private_key[32], uint8_t public_key[65]);
const char *tf_verify_job(const uint8_t *data, size_t len, uint32_t now,
                         const uint8_t recipient[16], const uint8_t recipient_key[16],
                         const uint8_t sender[16], const uint8_t signer[16],
                         const uint8_t signing_public[65], const uint8_t private_key[32],
                         struct tf_job *out);
