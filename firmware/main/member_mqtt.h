#pragma once

#include <stdbool.h>
#include "mqtt_client.h"

bool tf_member_mqtt_init(void);
void tf_member_mqtt_event(esp_mqtt_event_handle_t event);
void tf_member_mqtt_tick(void);
