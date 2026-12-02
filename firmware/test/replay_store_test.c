#include <assert.h>
#include <string.h>
#include "replay_store.h"

struct fake_disk {
    struct replay_entry entries[TF_REPLAY_CAP];
    bool fail;
};

static bool persist(void *context, unsigned slot, const struct replay_entry *entry)
{
    struct fake_disk *disk = context;
    if (disk->fail) return false;
    disk->entries[slot] = *entry;
    return true;
}

static bool read_slot(void *context, unsigned slot, struct replay_entry *entry)
{
    const struct fake_disk *disk = context;
    if (!disk->entries[slot].expiry) return false;
    *entry = disk->entries[slot];
    return true;
}

int main(void)
{
    struct fake_disk disk = {0};
    struct replay_entry live[TF_REPLAY_CAP] = {0};
    uint8_t sender[16] = {1}, id[16] = {0};
    for (unsigned i = 0; i < TF_REPLAY_CAP; ++i) {
        id[0] = i;
        assert(replay_record(live, sender, id, 100, 1, persist, &disk) == TF_REPLAY_ACCEPTED);
    }
    assert(TF_REPLAY_CAP > 32);
    struct replay_entry legacy[TF_LEGACY_REPLAY_CAP] = {0};
    legacy[0].expiry = 99;
    replay_restore(live, legacy, read_slot, &disk);
    assert(live[0].expiry == 100);
    struct fake_disk empty = {0};
    struct replay_entry migrated[TF_REPLAY_CAP];
    replay_restore(migrated, legacy, read_slot, &empty);
    assert(migrated[0].expiry == 99);
    assert(migrated[TF_LEGACY_REPLAY_CAP].expiry == 0);
    assert(replay_record(live, sender, id, 100, 2, persist, &disk) == TF_REPLAY_DUPLICATE);
    id[1] = 1;
    assert(replay_record(live, sender, id, 101, 2, persist, &disk) == TF_REPLAY_FULL);
    disk.fail = true;
    assert(replay_record(live, sender, id, 102, 100, persist, &disk) == TF_REPLAY_STORAGE);
    assert(!memcmp(live, disk.entries, sizeof(live)));
    disk.fail = false;
    assert(replay_record(live, sender, id, 102, 100, persist, &disk) == TF_REPLAY_ACCEPTED);
}
