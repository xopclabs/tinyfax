#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct directory_key { uint8_t id[16], point[65]; };

static inline bool job_signer_current(bool directory_ready, bool member_listed, bool approvals_ready,
                                      const struct directory_key *keys, size_t count,
                                      const uint8_t id[16], const uint8_t point[65])
{
    if (!directory_ready || !member_listed || !approvals_ready) return false;
    for (size_t i = 0; i < count; ++i) {
        if (!memcmp(id, keys[i].id, 16) && !memcmp(point, keys[i].point, 65)) return true;
    }
    return false;
}
