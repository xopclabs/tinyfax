#pragma once

#include <stdbool.h>
#include <stddef.h>

bool tf_upload_verify_manifest(size_t size, const char *digest, const char *signature);
