#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "../config/kyria.h"

// Stable Studio IDs. Encoder holds use the same override maps as physical holds.
enum release_action { SILENT, TAP, RELEASE_ALT };
bool kyria_arm(unsigned id, unsigned position, int64_t at);
enum release_action kyria_finish(unsigned position, int64_t at, int term);
