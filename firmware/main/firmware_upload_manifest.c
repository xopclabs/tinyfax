#include "firmware_upload_manifest.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "mbedtls/ecdsa.h"
#include "mbedtls/pk.h"
#include "mbedtls/sha256.h"

extern const unsigned char key_start[] asm("_binary_development_firmware_key_pem_start");
extern const unsigned char key_end[] asm("_binary_development_firmware_key_pem_end");

static int nibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

bool tf_upload_verify_manifest(size_t size, const char *digest, const char *signature)
{
    if (!size || size > 0x1f0000 || !digest || !signature || strlen(digest) != 64 || strlen(signature) != 128)
        return false;
    uint8_t raw[64], hash[32];
    for (size_t i = 0; i < sizeof(raw); ++i) {
        int hi = nibble(signature[2 * i]), lo = nibble(signature[2 * i + 1]);
        if (hi < 0 || lo < 0 || nibble(digest[i]) < 0) return false;
        raw[i] = (hi << 4) | lo;
    }
    char manifest[128];
    int len = snprintf(manifest, sizeof(manifest), "tinyfax/development-firmware/v1\nesp32s3\n%zu\n%s\n", size, digest);
    if (len < 0 || len >= sizeof(manifest) || mbedtls_sha256((const uint8_t *)manifest, len, hash, 0)) return false;
    mbedtls_pk_context key;
    mbedtls_ecdsa_context ec;
    mbedtls_mpi r, s;
    mbedtls_pk_init(&key);
    mbedtls_ecdsa_init(&ec);
    mbedtls_mpi_init(&r);
    mbedtls_mpi_init(&s);
    bool valid = !mbedtls_pk_parse_public_key(&key, key_start, key_end - key_start) &&
        mbedtls_pk_can_do(&key, MBEDTLS_PK_ECDSA) &&
        !mbedtls_ecdsa_from_keypair(&ec, mbedtls_pk_ec(key)) &&
        !mbedtls_mpi_read_binary(&r, raw, 32) && !mbedtls_mpi_read_binary(&s, raw + 32, 32) &&
        !mbedtls_ecdsa_verify(&ec.MBEDTLS_PRIVATE(grp), hash, sizeof(hash), &ec.MBEDTLS_PRIVATE(Q), &r, &s);
    mbedtls_mpi_free(&s);
    mbedtls_mpi_free(&r);
    mbedtls_ecdsa_free(&ec);
    mbedtls_pk_free(&key);
    return valid;
}
