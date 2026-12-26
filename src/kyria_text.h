#pragma once
#include <stdbool.h>

#define KYRIA_TEXT_CAPACITY 640
int kyria_type(const char *text);
void kyria_type_cancel(void);
bool kyria_type_busy(void);
