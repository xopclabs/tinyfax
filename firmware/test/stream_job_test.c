#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "job_spool.h"
#include "p21_protocol.h"
#include "secure_job.h"

static uint8_t flash[56 * 1024], tail[9 * 1024], wire[TF_JOB_MAX];
static size_t usb_bytes;

void esp_fill_random(void *out, size_t length)
{
    memset(out, 0x11, length);
}

static bool write_flash(void *ctx, size_t offset, const void *data, size_t length)
{
    memcpy((uint8_t *)ctx + offset, data, length);
    return true;
}

static bool read_flash(void *ctx, size_t offset, void *data, size_t length)
{
    memcpy(data, (uint8_t *)ctx + offset, length);
    return true;
}

static bool usb_write(void *ctx, const uint8_t *data, size_t length)
{
    (void)ctx;
    for (size_t i = 0; i < length; ++i) {
        size_t index = usb_bytes + i;
        if (index >= 41 && index < 41 + 65520) assert(data[i] == (index - 41 + 4) % 251);
    }
    usb_bytes += length;
    return true;
}

static void usb_wait(void *ctx, unsigned ms) { (void)ctx; (void)ms; }

int main(int argc, char **argv)
{
    assert(argc == 2 || argc == 3);
    const uint32_t duration = 48 * 60 * 60;
    FILE *fixture = fopen(argv[1], "rb");
    assert(fixture);
    uint8_t point[65], key[32], ids[4][16];
    assert(fread(point, 1, sizeof(point), fixture) == sizeof(point));
    assert(fread(key, 1, sizeof(key), fixture) == sizeof(key));
    size_t size = fread(wire, 1, sizeof(wire), fixture);
    fclose(fixture);
    assert(size == 65775);
    for (unsigned i = 0; i < 4; ++i) memset(ids[i], i + 1, 16);
    struct job_spool spool = {.context = flash, .storage_size = sizeof(flash), .tail = tail,
        .tail_size = sizeof(tail), .write = write_flash, .read = read_flash};
    const struct p21_transport usb = {.write = usb_write, .wait = usb_wait};
    if (argc == 3) {
        struct tf_job job = {0};
        assert(job_spool_begin(&spool, size));
        assert(job_spool_append(&spool, 0, wire, size));
        assert(!strcmp(tf_verify_spooled_job(&spool, 1700000001, ids[1], ids[3], ids[0], ids[2], point, key, &job), "expiry"));
        return 0;
    }
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        struct tf_job job = {0};
        assert(job_spool_begin(&spool, size));
        wire[size - 1] ^= 1;
        for (size_t offset = 0; offset < size;) {
            size_t length = size - offset > 1024 ? 1024 : size - offset;
            assert(job_spool_append(&spool, offset, wire + offset, length));
            offset += length;
        }
        assert(!strcmp(tf_verify_spooled_job(&spool, 1700000000 + duration, ids[1], ids[3], ids[0], ids[2], point, key, &job), "expiry"));
        const char *error = tf_verify_spooled_job(&spool, 1700000000 + duration - 1, ids[1], ids[3], ids[0], ids[2], point, key, &job);
        assert((error == NULL) == (attempt == 1));
        if (!error) assert(p21_submit_stream(&usb, tf_spooled_job_read, &job, job.height));
        assert(usb_bytes == (attempt ? 41 + 65520 + 7 : 0));
    }
}
