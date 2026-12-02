#include "replay_store.h"

#include <string.h>

void replay_restore(struct replay_entry entries[TF_REPLAY_CAP],
                    const struct replay_entry legacy[TF_LEGACY_REPLAY_CAP],
                    replay_load_slot load_slot, void *context)
{
    memmove(entries, legacy, TF_LEGACY_REPLAY_CAP * sizeof(*entries));
    memset(entries + TF_LEGACY_REPLAY_CAP, 0, (TF_REPLAY_CAP - TF_LEGACY_REPLAY_CAP) * sizeof(*entries));
    for (unsigned slot = 0; slot < TF_REPLAY_CAP; ++slot) {
        struct replay_entry entry;
        if (load_slot(context, slot, &entry)) entries[slot] = entry;
    }
}

enum replay_result replay_record(struct replay_entry entries[TF_REPLAY_CAP], const uint8_t sender[16],
                                 const uint8_t id[16], uint32_t expiry, uint32_t now,
                                 replay_persist persist, void *context)
{
    unsigned slot = TF_REPLAY_CAP;
    for (unsigned i = 0; i < TF_REPLAY_CAP; ++i) {
        if (entries[i].expiry <= now) {
            if (slot == TF_REPLAY_CAP) slot = i;
        } else if (!memcmp(sender, entries[i].sender, 16) && !memcmp(id, entries[i].id, 16)) {
            return TF_REPLAY_DUPLICATE;
        }
    }
    if (slot == TF_REPLAY_CAP) return TF_REPLAY_FULL;
    struct replay_entry next = {.expiry = expiry};
    memcpy(next.sender, sender, 16);
    memcpy(next.id, id, 16);
    if (!persist(context, slot, &next)) return TF_REPLAY_STORAGE;
    entries[slot] = next;
    return TF_REPLAY_ACCEPTED;
}
