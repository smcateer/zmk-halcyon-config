#pragma once
#include <stdbool.h>

// A single diagnostic at a time. Caller fills a private copy before starting.
bool kyria_text_begin(void);
void kyria_text_write(const char *s);
void kyria_text_char(char ch);
void kyria_text_start(void);
