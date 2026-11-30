#pragma once

#include <stdbool.h>
#include "mqtt_client.h"

bool tf_update_init(void);
void tf_update_event(esp_mqtt_event_handle_t event);
void tf_update_start_boot_deadline(void);
bool tf_update_confirm_and_start(void);
