#pragma once
#include <stdbool.h>
#include <stdint.h>

struct p21_recovery {
    uint32_t last_attempt;
    bool attempted;
    bool ready;
};

static inline void p21_recovery_failed(struct p21_recovery *state, uint32_t now)
{
    state->last_attempt = now;
    state->attempted = true;
    state->ready = false;
}

static inline bool p21_recovery_poll(struct p21_recovery *state, uint32_t now, uint32_t interval,
                                    bool connected, bool transfer_pending, bool (*probe)(void *), void *context)
{
    if (!connected) {
        *state = (struct p21_recovery){0};
    } else if (transfer_pending) {
        state->ready = false;
    } else if (!state->attempted || now - state->last_attempt >= interval) {
        state->last_attempt = now;
        state->attempted = true;
        state->ready = probe(context);
    }
    return state->ready;
}
