#pragma once

#include <stdbool.h>
#include "mqtt_client.h"

bool tf_reset_init(void);
bool tf_reset_active(void);
void tf_reset_event(esp_mqtt_event_handle_t event);
void tf_reset_tick(esp_mqtt_client_handle_t client);
