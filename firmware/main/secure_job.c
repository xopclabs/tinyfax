#include "secure_job.h"

#include <stdlib.h>
#include <string.h>

#include "esp_random.h"
#include "mbedtls/ecdh.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/gcm.h"
#include "mbedtls/md.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/sha256.h"
#ifdef TINYFAX_P21
#include "job_spool.h"
#include "mbedtls/aes.h"
#include "mbedtls/constant_time.h"
#endif

static const uint8_t signature_domain[] = "tinyfax/bench-job/v1/sign";
static const uint8_t aes_info[] = "tinyfax/bench-job/v1/aes-gcm";

static int random_bytes(void *context, unsigned char *out, size_t len)
{
    (void)context;
    esp_fill_random(out, len);
    return 0;
}

int tf_generate_receiver_key(uint8_t private_key[32], uint8_t public_key[65])
{
    mbedtls_ecp_group group;
    mbedtls_ecp_point point;
    mbedtls_mpi scalar;
    size_t size = 0;
    mbedtls_ecp_group_init(&group);
    mbedtls_ecp_point_init(&point);
    mbedtls_mpi_init(&scalar);
    int rc = mbedtls_ecp_group_load(&group, MBEDTLS_ECP_DP_SECP256R1);
    if (!rc) rc = mbedtls_ecdh_gen_public(&group, &scalar, &point, random_bytes, NULL);
    if (!rc) rc = mbedtls_mpi_write_binary(&scalar, private_key, 32);
    if (!rc) rc = mbedtls_ecp_point_write_binary(&group, &point, MBEDTLS_ECP_PF_UNCOMPRESSED, &size, public_key, 65);
    mbedtls_mpi_free(&scalar);
    mbedtls_ecp_point_free(&point);
    mbedtls_ecp_group_free(&group);
    return rc ? rc : size == 65 ? 0 : -1;
}

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static bool valid_expiry(uint32_t issued, uint32_t expiry, uint32_t now)
{
    if (expiry <= now || expiry <= issued) return false;
    uint32_t duration = expiry - issued;
    return duration == 48u * 60u * 60u && expiry - now <= duration;
}

static unsigned be16(const uint8_t *p)
{
    return (unsigned)p[0] << 8 | p[1];
}

static int read_point(const mbedtls_ecp_group *group, mbedtls_ecp_point *point, const uint8_t *raw)
{
    if (raw[0] != 4) return -1;
    int rc = mbedtls_ecp_point_read_binary(group, point, raw, 65);
    return rc ? rc : mbedtls_ecp_check_pubkey(group, point);
}

const char *tf_verify_job(const uint8_t *data, size_t len, uint32_t now,
                         const uint8_t recipient[16], const uint8_t recipient_key[16],
                         const uint8_t sender[16], const uint8_t signer[16],
                         const uint8_t signing_public[65], const uint8_t private_key[32],
                         struct tf_job *out)
{
    if (len < 255 || len > TF_JOB_MAX) return "envelope";
    size_t header_size = tf_job_header_size(data);
    if (!header_size) return "envelope";
    unsigned raster_len = be16(data + 169);
    if (raster_len < 4 || len != header_size + raster_len + 16 + 64) return "length";
    uint8_t density = header_size == TF_JOB_HEADER_V2 ? data[TF_JOB_HEADER_V1] : 0;
    if (density != 0 && density != 4) return "density";
    if (memcmp(data + 20, recipient, 16) || memcmp(data + 52, recipient_key, 16)) return "recipient";
    if (memcmp(data + 4, sender, 16) || memcmp(data + 36, signer, 16)) return "authorization";
    uint32_t issued = be32(data + 84), expiry = be32(data + 88);
    if (!valid_expiry(issued, expiry, now)) return "expiry";

    const char *error = "signature";
    uint8_t digest[32], secret[32], prk[32], aes_key[32];
    uint8_t *raster = malloc(raster_len);
    if (!raster) return "memory";
    uint8_t expand[sizeof(aes_info)];
    memcpy(expand, aes_info, sizeof(aes_info) - 1);
    expand[sizeof(expand) - 1] = 1;
    mbedtls_sha256_context hash;
    mbedtls_ecp_group group;
    mbedtls_ecp_point point;
    mbedtls_mpi r, s;
    mbedtls_gcm_context gcm;
    mbedtls_sha256_init(&hash);
    mbedtls_ecp_group_init(&group);
    mbedtls_ecp_point_init(&point);
    mbedtls_mpi_init(&r);
    mbedtls_mpi_init(&s);
    mbedtls_gcm_init(&gcm);
    const uint8_t *sig = data + len - 64;
#ifdef TINYFAX_USB_PREVIEW
    tf_preview_key(data + 68, "signer", signer);
#endif
    if (mbedtls_ecp_group_load(&group, MBEDTLS_ECP_DP_SECP256R1) ||
        read_point(&group, &point, signing_public) ||
        mbedtls_sha256_starts(&hash, 0) ||
        mbedtls_sha256_update(&hash, signature_domain, sizeof(signature_domain) - 1) ||
        mbedtls_sha256_update(&hash, data, len - 64) || mbedtls_sha256_finish(&hash, digest) ||
        mbedtls_mpi_read_binary(&r, sig, 32) || mbedtls_mpi_read_binary(&s, sig + 32, 32) ||
        mbedtls_ecdsa_verify(&group, digest, sizeof(digest), &point, &r, &s)) goto cleanup;

#ifdef TINYFAX_USB_PREVIEW
    tf_preview_stage(data + 68, "signature");
#endif
    error = "encryption";
#ifdef TINYFAX_USB_PREVIEW
    tf_preview_key(data + 68, "recipient", recipient_key);
#endif
    const uint8_t *nonce = data + 157;
    const mbedtls_md_info_t *sha256 = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if (read_point(&group, &point, data + 92) ||
        mbedtls_mpi_read_binary(&r, private_key, 32) || mbedtls_ecp_check_privkey(&group, &r) ||
        mbedtls_ecdh_compute_shared(&group, &s, &point, &r, random_bytes, NULL) ||
        mbedtls_mpi_write_binary(&s, secret, sizeof(secret)) || !sha256 ||
        mbedtls_md_hmac(sha256, nonce, 12, secret, sizeof(secret), prk) ||
        mbedtls_md_hmac(sha256, prk, sizeof(prk), expand, sizeof(expand), aes_key) ||
        mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, aes_key, 256) ||
        mbedtls_gcm_auth_decrypt(&gcm, raster_len, nonce, 12, data, header_size,
                                data + header_size + raster_len, 16, data + header_size, raster)) goto cleanup;

#ifdef TINYFAX_USB_PREVIEW
    tf_preview_stage(data + 68, "decrypted");
#endif
    error = "raster";
    unsigned width = be16(raster), height = be16(raster + 2);
    unsigned stride = (width + 7) / 8;
    if (!width || !height || stride * height != raster_len - 4) goto cleanup;
    if (width % 8) {
        unsigned mask = (1u << (8 - width % 8)) - 1;
        for (unsigned row = 0; row < height; row++) {
            if (raster[4 + (row + 1) * stride - 1] & mask) goto cleanup;
        }
    }
    if (mbedtls_sha256(raster + 4, raster_len - 4, out->raster_hash, 0)) goto cleanup;
    memcpy(out->sender, data + 4, 16);
    memcpy(out->id, data + 68, 16);
    out->expiry = expiry;
    out->density = density;
    error = NULL;
#ifdef TINYFAX_USB_PREVIEW
    tf_preview_stage(data + 68, "raster");
#endif
#ifdef TINYFAX_P21
    if (width != 384) { error = "raster-width"; goto cleanup; }
    memcpy(out->signer, signer, sizeof(out->signer));
    memcpy(out->signing_point, signing_public, sizeof(out->signing_point));
#endif
#if defined(TINYFAX_USB_PREVIEW) || defined(TINYFAX_P21)
    out->preview_raster = raster;
    out->preview_length = raster_len;
    raster = NULL;
#endif

cleanup:
    mbedtls_platform_zeroize(secret, sizeof(secret));
    mbedtls_platform_zeroize(prk, sizeof(prk));
    mbedtls_platform_zeroize(aes_key, sizeof(aes_key));
    if (raster) {
        mbedtls_platform_zeroize(raster, raster_len);
        free(raster);
    }
    mbedtls_gcm_free(&gcm);
    mbedtls_mpi_free(&s);
    mbedtls_mpi_free(&r);
    mbedtls_ecp_point_free(&point);
    mbedtls_ecp_group_free(&group);
    mbedtls_sha256_free(&hash);
    return error;
}

#ifdef TINYFAX_P21
const char *tf_verify_spooled_job(const struct job_spool *spool, uint32_t now,
                                 const uint8_t recipient[16], const uint8_t recipient_key[16],
                                 const uint8_t sender[16], const uint8_t signer[16],
                                 const uint8_t signing_public[65], const uint8_t private_key[32],
                                 struct tf_job *out)
{
    uint8_t header[TF_JOB_HEADER_V2], signature[64], digest[32], secret[32], prk[32], key[32], tag[16], expected[16];
    uint8_t input[512], plain[512], extra[16], expand[sizeof(aes_info)];
    if (!job_spool_read(spool, 0, header, TF_JOB_HEADER_V1)) return "envelope";
    size_t header_size = tf_job_header_size(header);
    if (!header_size) return "envelope";
    size_t bytes = be16(header + 169);
    if (bytes < 4 || spool->length != header_size + bytes + 16 + 64) return "length";
    uint8_t density = 0;
    if (header_size == TF_JOB_HEADER_V2 && !job_spool_read(spool, TF_JOB_HEADER_V1, &density, 1)) return "length";
    if (density != 0 && density != 4) return "density";
    header[TF_JOB_HEADER_V1] = density;
    if (memcmp(header + 20, recipient, 16) || memcmp(header + 52, recipient_key, 16)) return "recipient";
    if (memcmp(header + 4, sender, 16) || memcmp(header + 36, signer, 16)) return "authorization";
    uint32_t issued = be32(header + 84), expiry = be32(header + 88);
    if (!valid_expiry(issued, expiry, now)) return "expiry";
    memcpy(expand, aes_info, sizeof(expand) - 1);
    expand[sizeof(expand) - 1] = 1;
    const uint8_t *nonce = header + 157;
    const char *error = "signature";
    mbedtls_sha256_context hash;
    mbedtls_ecp_group group;
    mbedtls_ecp_point point;
    mbedtls_mpi r, s;
    mbedtls_gcm_context gcm;
    mbedtls_sha256_init(&hash);
    mbedtls_ecp_group_init(&group);
    mbedtls_ecp_point_init(&point);
    mbedtls_mpi_init(&r);
    mbedtls_mpi_init(&s);
    mbedtls_gcm_init(&gcm);
    if (mbedtls_sha256_starts(&hash, 0) ||
        mbedtls_sha256_update(&hash, signature_domain, sizeof(signature_domain) - 1)) goto done;
    size_t signed_size = spool->length - sizeof(signature);
    for (size_t offset = 0; offset < signed_size;) {
        size_t count = signed_size - offset;
        if (count > sizeof(input)) count = sizeof(input);
        if (!job_spool_read(spool, offset, input, count) || mbedtls_sha256_update(&hash, input, count)) goto done;
        offset += count;
    }
    if (!job_spool_read(spool, signed_size, signature, sizeof(signature)) || mbedtls_sha256_finish(&hash, digest) ||
        mbedtls_ecp_group_load(&group, MBEDTLS_ECP_DP_SECP256R1) || read_point(&group, &point, signing_public) ||
        mbedtls_mpi_read_binary(&r, signature, 32) || mbedtls_mpi_read_binary(&s, signature + 32, 32) ||
        mbedtls_ecdsa_verify(&group, digest, sizeof(digest), &point, &r, &s)) goto done;
    error = "encryption";
    const mbedtls_md_info_t *sha256 = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if (!sha256 || read_point(&group, &point, header + 92) || mbedtls_mpi_read_binary(&r, private_key, 32) ||
        mbedtls_ecp_check_privkey(&group, &r) || mbedtls_ecdh_compute_shared(&group, &s, &point, &r, random_bytes, NULL) ||
        mbedtls_mpi_write_binary(&s, secret, sizeof(secret)) || mbedtls_md_hmac(sha256, nonce, 12, secret, 32, prk) ||
        mbedtls_md_hmac(sha256, prk, 32, expand, sizeof(expand), key) ||
        mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256) ||
        mbedtls_gcm_starts(&gcm, MBEDTLS_GCM_DECRYPT, nonce, 12) || mbedtls_gcm_update_ad(&gcm, header, header_size)) goto done;
    unsigned width = 0, height = 0;
    for (size_t offset = 0; offset < bytes;) {
        size_t count = bytes - offset, produced;
        if (count > sizeof(input)) count = sizeof(input);
        if (!job_spool_read(spool, header_size + offset, input, count) ||
            mbedtls_gcm_update(&gcm, input, count, plain, sizeof(plain), &produced) || produced != count) goto done;
        if (!offset) { width = be16(plain); height = be16(plain + 2); }
        offset += count;
    }
    // The ESP-IDF AES backend does not set the final output length when it emits no bytes.
    size_t produced = 0;
    if (mbedtls_gcm_finish(&gcm, extra, sizeof(extra), &produced, tag, sizeof(tag)) || produced ||
        !job_spool_read(spool, header_size + bytes, expected, sizeof(expected)) ||
        mbedtls_ct_memcmp(tag, expected, sizeof(tag))) goto done;
    error = "raster";
    if (width != 384 || !height || 4 + 48u * height != bytes) goto done;
    memcpy(out->sender, sender, 16);
    memcpy(out->signer, signer, 16);
    memcpy(out->signing_point, signing_public, 65);
    memcpy(out->id, header + 68, 16);
    memcpy(out->stream_key, key, 32);
    memcpy(out->nonce, nonce, 12);
    out->height = height;
    out->header_size = header_size;
    out->density = density;
    out->expiry = expiry;
    out->spool = spool;
    error = NULL;
done:
    mbedtls_platform_zeroize(plain, sizeof(plain));
    mbedtls_platform_zeroize(extra, sizeof(extra));
    mbedtls_platform_zeroize(secret, sizeof(secret));
    mbedtls_platform_zeroize(prk, sizeof(prk));
    mbedtls_platform_zeroize(key, sizeof(key));
    mbedtls_gcm_free(&gcm);
    mbedtls_mpi_free(&s);
    mbedtls_mpi_free(&r);
    mbedtls_ecp_point_free(&point);
    mbedtls_ecp_group_free(&group);
    mbedtls_sha256_free(&hash);
    return error;
}

bool tf_spooled_job_read(void *context, size_t offset, void *out, size_t length)
{
    const struct tf_job *job = context;
    size_t raster_size = 48u * job->height;
    if (offset > raster_size || length > raster_size - offset) return false;
    offset += 4;
    uint32_t block = 2 + offset / 16;
    size_t skip = offset % 16, n = 0;
    uint8_t counter[16], stream[16] = {0}, prefix[16] = {0};
    memcpy(counter, job->nonce, 12);
    counter[12] = block >> 24;
    counter[13] = block >> 16;
    counter[14] = block >> 8;
    counter[15] = block;
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    // The spool remains immutable after GCM authentication until submission finishes.
    bool ok = job_spool_read(job->spool, job->header_size + offset, out, length) &&
              !mbedtls_aes_setkey_enc(&aes, job->stream_key, 256) &&
              !mbedtls_aes_crypt_ctr(&aes, skip, &n, counter, stream, prefix, prefix) &&
              !mbedtls_aes_crypt_ctr(&aes, length, &n, counter, stream, out, out);
    mbedtls_platform_zeroize(stream, sizeof(stream));
    mbedtls_platform_zeroize(prefix, sizeof(prefix));
    mbedtls_aes_free(&aes);
    return ok;
}
#endif
