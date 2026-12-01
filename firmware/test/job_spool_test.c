#include <assert.h>
#include <string.h>
#include "job_spool.h"

static unsigned char storage[56 * 1024];
static unsigned char overflow[9 * 1024];

static bool write_flash(void *ctx, size_t offset, const void *data, size_t length)
{
    memcpy((unsigned char *)ctx + offset, data, length);
    return true;
}

static bool read_flash(void *ctx, size_t offset, void *data, size_t length)
{
    memcpy(data, (unsigned char *)ctx + offset, length);
    return true;
}

int main(void)
{
    struct job_spool spool = {
        .context = storage, .storage_size = sizeof(storage),
        .tail = overflow, .tail_size = sizeof(overflow),
        .write = write_flash, .read = read_flash,
    };
    enum { max_publication = 65775 };
    assert(job_spool_begin(&spool, max_publication));
    unsigned char chunk[1024];
    assert(!job_spool_read(&spool, 0, chunk, 1));
    assert(!job_spool_append(&spool, 1, chunk, 1));
    for (size_t offset = 0; offset < max_publication;) {
        size_t length = max_publication - offset;
        if (length > sizeof(chunk)) length = sizeof(chunk);
        for (size_t i = 0; i < length; ++i) chunk[i] = (offset + i) % 251;
        assert(job_spool_append(&spool, offset, chunk, length));
        offset += length;
    }
    assert(job_spool_complete(&spool));
    size_t start = sizeof(storage) - 13;
    assert(job_spool_read(&spool, start, chunk, sizeof(chunk)));
    for (size_t i = 0; i < sizeof(chunk); ++i) assert(chunk[i] == (start + i) % 251);
    assert(!job_spool_read(&spool, max_publication - 1, chunk, 2));
    assert(!job_spool_begin(&spool, sizeof(storage) + sizeof(overflow) + 1));
    assert(!job_spool_complete(&spool));
}
