#pragma once

#include "esp_err.h"
#include "secure_job.h"

esp_err_t p21_usb_start(void);
bool p21_usb_ready(void);
bool p21_usb_busy(void);
bool p21_usb_enqueue(const struct tf_job *job);
bool p21_usb_enqueue_setup(uint8_t *raster, size_t length);
void p21_usb_status(char *out, size_t capacity);
