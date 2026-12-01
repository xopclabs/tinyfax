#pragma once

#include "esp_err.h"
#include "secure_job.h"

esp_err_t p21_usb_start(void);
bool p21_usb_enqueue(const struct tf_job *job);
void p21_usb_status(char *out, size_t capacity);
