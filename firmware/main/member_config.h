#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "cJSON.h"

#define TF_MEMBER_TOPIC_MAX 144

struct tf_member_config {
    char id[33];
    char root[65];
    char device_token[512];
    char browser_token[512];
    char hotspot_password[64];
    char sender_url[256];
    uint8_t bytes[16];
};

#define TF_LOCAL_NAME_SIZE 17

extern struct tf_member_config tf_member;
void tf_member_local_name(char name[TF_LOCAL_NAME_SIZE]);
bool tf_member_load(void);
bool tf_member_provision(const cJSON *json);
bool tf_read_id(const char *hex, uint8_t id[16]);
