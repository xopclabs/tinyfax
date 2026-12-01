#pragma once

#include "esp_err.h"
#include "job_spool.h"

esp_err_t job_spool_flash_init(struct job_spool *spool);
esp_err_t job_spool_flash_begin(struct job_spool *spool, size_t length);
