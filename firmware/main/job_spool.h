#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct job_spool {
    void *context;
    size_t storage_size;
    uint8_t *tail;
    size_t tail_size;
    bool (*write)(void *, size_t, const void *, size_t);
    bool (*read)(void *, size_t, void *, size_t);
    size_t length;
    size_t used;
};

bool job_spool_begin(struct job_spool *, size_t length);
bool job_spool_append(struct job_spool *, size_t offset, const void *, size_t length);
bool job_spool_complete(const struct job_spool *);
bool job_spool_read(const struct job_spool *, size_t offset, void *, size_t length);
