#include <assert.h>
#include <string.h>
#include "p21_protocol.h"

struct capture {
    uint8_t bytes[128];
    size_t length;
    bool disconnected;
};

static bool write_usb(void *context, const uint8_t *bytes, size_t length)
{
    struct capture *capture = context;
    if (capture->disconnected) return false;
    assert(length <= sizeof(capture->bytes) - capture->length);
    memcpy(capture->bytes + capture->length, bytes, length);
    capture->length += length;
    return true;
}

static void wait_usb(void *context, unsigned milliseconds)
{
    (void)context;
    (void)milliseconds;
}

static void disconnect_during_wait(void *context, unsigned milliseconds)
{
    struct capture *capture = context;
    assert(milliseconds == 400);
    capture->disconnected = true;
}

static bool read_rows(void *context, size_t offset, void *out, size_t length)
{
    memcpy(out, (const uint8_t *)context + offset, length);
    return true;
}

int main(void)
{
    struct capture capture = {0};
    const struct p21_transport usb = { &capture, write_usb, wait_usb };
    uint8_t raster[48] = {0x81, 0x40, [47] = 0x03};
    const uint8_t expected[96] = {
        [12] = 0x10, 0xff, 0x10,
        [17] = 0x10, 0xff, 0xfe, 1,
        [33] = 0x1d, 0x76, 0x30, 0, 48, 0, 1, 0,
        [41] = 0x81, 0x40, [88] = 0x03,
        [89] = 0x1b, 0x4a, 0x40, 0x10, 0xff, 0xfe, 0x45,
    };
    assert(p21_submit_stream(&usb, read_rows, raster, 1, 0));
    assert(capture.length == sizeof(expected));
    assert(memcmp(capture.bytes, expected, sizeof(expected)) == 0);

    capture.length = 0;
    assert(!p21_submit_stream(&usb, read_rows, raster, 1, 2));
    assert(capture.length == 0);
    assert(p21_submit_stream(&usb, read_rows, raster, 1, 4));
    assert(capture.length == sizeof(expected));
    assert(capture.bytes[16] == 4);
    capture.bytes[16] = 0;
    assert(memcmp(capture.bytes, expected, sizeof(expected)) == 0);

    capture.length = 0;
    const uint8_t query[] = {0x10, 0xff, 0x50, 0xf1};
    assert(p21_keepalive(&usb));
    assert(capture.length == sizeof(query));
    assert(memcmp(capture.bytes, query, sizeof(query)) == 0);

    capture.length = 0;
    const struct p21_transport disconnecting_usb = { &capture, write_usb, disconnect_during_wait };
    assert(!p21_submit(&disconnecting_usb, raster, 1, 0));
    assert(capture.length == 17);
    assert(memcmp(capture.bytes, expected, 17) == 0);
}
