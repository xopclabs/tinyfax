#include "p21_protocol.h"
#include <string.h>

bool p21_keepalive(const struct p21_transport *usb)
{
    const uint8_t query[] = {0x10, 0xff, 0x50, 0xf1};
    return usb->write(usb->context, query, sizeof(query));
}

bool p21_submit_stream(const struct p21_transport *usb, p21_read_rows read, void *context, uint16_t height, uint8_t density)
{
    if (density != 0 && density != 4) return false;
    const uint8_t init[17] = {[12] = 0x10, [13] = 0xff, [14] = 0x10, [16] = density};
    const uint8_t reset[16] = {0x10, 0xff, 0xfe, 1};
    const uint8_t header[] = {0x1d, 0x76, 0x30, 0, P21_ROW_BYTES, 0, height & 0xff, height >> 8};
    const uint8_t footer[] = {0x1b, 0x4a, 0x40, 0x10, 0xff, 0xfe, 0x45};
    if (!height || !usb->write(usb->context, init, sizeof(init))) return false;
    usb->wait(usb->context, 400);
    if (!usb->write(usb->context, reset, sizeof(reset))) return false;
    usb->wait(usb->context, 20);
    if (!usb->write(usb->context, header, sizeof(header))) return false;
    uint8_t buffer[8 * 126];
    const size_t total = (size_t)height * P21_ROW_BYTES;
    for (size_t offset = 0; offset < total;) {
        size_t length = total - offset;
        if (length > sizeof(buffer)) length = sizeof(buffer);
        bool ok = read(context, offset, buffer, length) && usb->write(usb->context, buffer, length);
        volatile uint8_t *clear = buffer;
        for (size_t i = 0; i < length; ++i) clear[i] = 0;
        if (!ok) return false;
        offset += length;
    }
    return usb->write(usb->context, footer, sizeof(footer));
}

static bool read_memory(void *context, size_t offset, void *out, size_t length)
{
    memcpy(out, (const uint8_t *)context + offset, length);
    return true;
}

bool p21_submit(const struct p21_transport *usb, const uint8_t *rows, uint16_t height, uint8_t density)
{
    return p21_submit_stream(usb, read_memory, (void *)rows, height, density);
}
