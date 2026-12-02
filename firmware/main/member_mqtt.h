#pragma once

#ifdef TINYFAX_P21
#include <stdbool.h>
struct tf_job;
bool tf_member_mqtt_accept_print(const struct tf_job *job);
void tf_member_mqtt_release_spool(void);
const char *tf_member_mqtt_spool_status(void);
#endif

#include <stdbool.h>
#include "mqtt_client.h"

bool tf_member_mqtt_init(void);
void tf_member_mqtt_event(esp_mqtt_event_handle_t event);
#ifdef TINYFAX_P21
void tf_member_mqtt_job_event(esp_mqtt_event_handle_t event);
bool tf_member_mqtt_job_pending(void);
bool tf_member_mqtt_job_needs_redelivery(void);
void tf_member_mqtt_retry_job(void);
void tf_member_mqtt_job_stopped(void);
#endif
void tf_member_mqtt_tick(void);
