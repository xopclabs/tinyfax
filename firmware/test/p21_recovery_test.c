#include <assert.h>
#include "../main/p21_recovery.h"

struct fixture {
    unsigned probes, queued, attempted;
    bool usable, transfer_pending;
};

static bool probe(void *context)
{
    struct fixture *f = context;
    f->probes++;
    return f->usable;
}

static void poll(struct p21_recovery *state, struct fixture *f, uint32_t now, bool connected)
{
    if (!p21_recovery_poll(state, now, 100, connected, f->transfer_pending, probe, f) || !f->queued) return;
    f->queued--;
    f->attempted++;
    if (f->attempted == 1) p21_recovery_failed(state, now);
}

int main(void)
{
    struct p21_recovery state = {0};
    struct fixture f = {.usable = true, .queued = 2};
    poll(&state, &f, 0, true);
    assert(!state.ready && f.attempted == 1 && f.queued == 1);
    poll(&state, &f, 99, true);
    assert(f.probes == 1 && f.queued == 1);
    f.usable = false;
    poll(&state, &f, 100, true);
    assert(f.probes == 2 && f.queued == 1);
    f.transfer_pending = true;
    poll(&state, &f, 200, true);
    assert(!state.ready && f.probes == 2 && f.queued == 1);
    f.usable = true;
    f.transfer_pending = false;
    poll(&state, &f, 201, true);
    assert(state.ready && f.probes == 3 && f.attempted == 2 && f.queued == 0);
    poll(&state, &f, 202, false);
    assert(!state.ready && f.probes == 3);
    poll(&state, &f, 203, true);
    assert(state.ready && f.probes == 4 && f.attempted == 2);
}
