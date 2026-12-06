#pragma once

#include <stdbool.h>

#define TF_DISPLAY_NAME_SIZE 193

bool tf_settings_start(void);
bool tf_settings_display_name(char name[TF_DISPLAY_NAME_SIZE]);
bool tf_settings_setup_available(void);
bool tf_settings_needs_setup_sheet(void);
void tf_settings_wifi_succeeded(void);
void tf_settings_joined(void);
void tf_settings_tick(void);
