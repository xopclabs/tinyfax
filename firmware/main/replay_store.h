#pragma once

#include <stdbool.h>
#include <stdint.h>

#define TF_REPLAY_CAP 64
#define TF_LEGACY_REPLAY_CAP 32

struct replay_entry {
    uint8_t sender[16];
    uint8_t id[16];
    uint32_t expiry;
};

enum replay_result { TF_REPLAY_ACCEPTED, TF_REPLAY_DUPLICATE, TF_REPLAY_FULL, TF_REPLAY_STORAGE };
typedef bool (*replay_load_slot)(void *, unsigned, struct replay_entry *);
void replay_restore(struct replay_entry entries[TF_REPLAY_CAP],
                    const struct replay_entry legacy[TF_LEGACY_REPLAY_CAP],
                    replay_load_slot load_slot, void *context);
typedef bool (*replay_persist)(void *, unsigned, const struct replay_entry *);

enum replay_result replay_record(struct replay_entry entries[TF_REPLAY_CAP], const uint8_t sender[16],
                                 const uint8_t id[16], uint32_t expiry, uint32_t now,
                                 replay_persist persist, void *context);
