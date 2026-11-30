#pragma once

#include "esp_partition.h"

enum tf_download_result { TF_DOWNLOAD_READY, TF_DOWNLOAD_RETRY, TF_DOWNLOAD_INVALID };

enum tf_download_result tf_firmware_download(const char *tag, const esp_partition_t *slot);
