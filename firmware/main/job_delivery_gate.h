#pragma once

#include <stdbool.h>

enum job_ack_action { JOB_ACK_WAIT, JOB_ACK_SEND, JOB_ACK_DISCONNECT };

static inline bool job_connection_ready(bool management_online, bool printer_ready)
{
    return management_online && printer_ready;
}

static inline enum job_ack_action job_ack_decision(bool management_online, bool printer_ready,
                                                  bool work_pending, bool timed_out)
{
    if (!job_connection_ready(management_online, printer_ready)) return JOB_ACK_DISCONNECT;
    if (!work_pending) return JOB_ACK_SEND;
    return timed_out ? JOB_ACK_DISCONNECT : JOB_ACK_WAIT;
}
