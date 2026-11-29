#pragma once

#include <stdbool.h>
#include "mqtt_client.h"

bool tf_enrollment_init(void);
void tf_enrollment_event(esp_mqtt_event_handle_t event);
void tf_enrollment_tick(void);
bool tf_enrollment_open(void);
bool tf_enrollment_initial(void);
struct tf_enrollment_state { bool online, started, open, complete; };
struct tf_enrollment_state tf_enrollment_state(void);
bool tf_enrollment_revoke(const char *id);
char *tf_enrollment_keys(void);
