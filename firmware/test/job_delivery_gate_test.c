#include <assert.h>
#include "job_delivery_gate.h"
#include "job_authorization.h"
#include "replay_store.h"

static bool persist(void *context, unsigned slot, const struct replay_entry *entry)
{
    ((struct replay_entry *)context)[slot] = *entry;
    return true;
}

int main(void)
{
    assert(!job_connection_ready(true, false));
    assert(!job_connection_ready(false, true));
    assert(job_connection_ready(true, true));
    assert(job_ack_decision(true, true, true, false) == JOB_ACK_WAIT);
    assert(job_ack_decision(true, true, false, false) == JOB_ACK_SEND);
    assert(job_ack_decision(true, false, true, false) == JOB_ACK_DISCONNECT);
    assert(job_ack_decision(false, true, true, false) == JOB_ACK_DISCONNECT);
    assert(job_ack_decision(true, true, true, true) == JOB_ACK_DISCONNECT);

    struct directory_key key = {.id = {7}, .point = {4, 9}};
    assert(!job_signer_current(false, true, true, &key, 1, key.id, key.point));
    assert(!job_signer_current(true, true, false, &key, 1, key.id, key.point));
    assert(job_signer_current(true, true, true, &key, 1, key.id, key.point));
    assert(!job_signer_current(true, true, true, NULL, 0, key.id, key.point));
    uint8_t replacement[65] = {4, 10};
    assert(!job_signer_current(true, true, true, &key, 1, key.id, replacement));

    struct replay_entry live[TF_REPLAY_CAP] = {0}, disk[TF_REPLAY_CAP] = {0};
    unsigned submissions = 0;
    const uint8_t sender[16] = {1};
    const unsigned deliveries[] = {3, 1, 2, 1, 4};
    for (size_t i = 0; i < sizeof(deliveries) / sizeof(*deliveries); ++i) {
        uint8_t id[16] = {deliveries[i]};
        assert(job_ack_decision(true, true, true, false) == JOB_ACK_WAIT);
        if (deliveries[i] != 3 && replay_record(live, sender, id, 100, 1, persist, disk) == TF_REPLAY_ACCEPTED)
            ++submissions;
        assert(job_ack_decision(true, true, false, false) == JOB_ACK_SEND);
        memcpy(live, disk, sizeof(live));
    }
    assert(submissions == 3);
}
