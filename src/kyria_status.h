#pragma once
#include <stddef.h>
#include <stdint.h>
#include "../config/kyria.h"

int kyria_format_status(unsigned type, uint8_t source, char *out, size_t capacity);
