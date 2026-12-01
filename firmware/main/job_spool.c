#include "job_spool.h"

#include <string.h>

bool job_spool_begin(struct job_spool *spool, size_t length)
{
    spool->used = spool->length = 0;
    if (!length || (length > spool->storage_size && length - spool->storage_size > spool->tail_size)) return false;
    spool->length = length;
    return true;
}

bool job_spool_append(struct job_spool *spool, size_t offset, const void *data, size_t length)
{
    if (!length || offset != spool->used || length > spool->length - spool->used) return false;
    size_t flash = offset < spool->storage_size ? spool->storage_size - offset : 0;
    if (flash > length) flash = length;
    if (flash && !spool->write(spool->context, offset, data, flash)) {
        spool->length = spool->used = 0;
        return false;
    }
    if (flash < length) memcpy(spool->tail + (offset + flash - spool->storage_size),
                               (const uint8_t *)data + flash, length - flash);
    spool->used += length;
    return true;
}

bool job_spool_complete(const struct job_spool *spool)
{
    return spool->length && spool->used == spool->length;
}

bool job_spool_read(const struct job_spool *spool, size_t offset, void *data, size_t length)
{
    if (!job_spool_complete(spool) || offset > spool->length || length > spool->length - offset) return false;
    size_t flash = offset < spool->storage_size ? spool->storage_size - offset : 0;
    if (flash > length) flash = length;
    if (flash && !spool->read(spool->context, offset, data, flash)) return false;
    if (flash < length) memcpy((uint8_t *)data + flash, spool->tail + (offset + flash - spool->storage_size), length - flash);
    return true;
}
