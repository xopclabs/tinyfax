#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define P21_ROW_BYTES 48

struct p21_transport {
    void *context;
    bool (*write)(void *context, const uint8_t *bytes, size_t length);
    void (*wait)(void *context, unsigned milliseconds);
};

typedef bool (*p21_read_rows)(void *context, size_t offset, void *out, size_t length);
bool p21_submit_stream(const struct p21_transport *usb, p21_read_rows read, void *context, uint16_t height, uint8_t density);
bool p21_submit(const struct p21_transport *usb, const uint8_t *rows, uint16_t height, uint8_t density);
bool p21_keepalive(const struct p21_transport *usb);
