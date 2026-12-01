#include "job_spool_flash.h"

#include "esp_partition.h"

#define SPOOL_START 0x3f2000u
#define SPOOL_FLASH_BYTES 0xe000u
#define SPOOL_TAIL_BYTES (65775u - SPOOL_FLASH_BYTES)

static uint8_t tail[SPOOL_TAIL_BYTES];
static const esp_partition_t *partition;

static bool write_flash(void *ctx, size_t offset, const void *bytes, size_t length)
{
    return esp_partition_write(ctx, offset, bytes, length) == ESP_OK;
}

static bool read_flash(void *ctx, size_t offset, void *bytes, size_t length)
{
    return esp_partition_read(ctx, offset, bytes, length) == ESP_OK;
}

esp_err_t job_spool_flash_init(struct job_spool *spool)
{
    if (!partition) {
        esp_err_t error = esp_partition_register_external(NULL, SPOOL_START, SPOOL_FLASH_BYTES,
                                                           "tf-job-spool", ESP_PARTITION_TYPE_DATA,
                                                           ESP_PARTITION_SUBTYPE_ANY, &partition);
        if (error != ESP_OK) return error;
    }
    if (partition->encrypted) return ESP_ERR_NOT_SUPPORTED;
    *spool = (struct job_spool){
        .context = (void *)partition, .storage_size = SPOOL_FLASH_BYTES,
        .tail = tail, .tail_size = sizeof(tail), .write = write_flash, .read = read_flash,
    };
    return ESP_OK;
}

esp_err_t job_spool_flash_begin(struct job_spool *spool, size_t length)
{
    if (!partition || !job_spool_begin(spool, length)) return ESP_ERR_INVALID_SIZE;
    size_t erase = length < spool->storage_size ? length : spool->storage_size;
    size_t sector = partition->erase_size;
    esp_err_t error = esp_partition_erase_range(partition, 0, (erase + sector - 1) / sector * sector);
    if (error != ESP_OK) spool->length = 0;
    return error;
}
