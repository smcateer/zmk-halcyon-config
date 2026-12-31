#pragma once
#include <stdint.h>
#include <stddef.h>

enum metric { KY_WAIT, KY_SPLIT_WAIT, KY_ROUTE, KY_POSITION, KY_OUTPUT, KY_USB, KY_METRICS };
void kyria_sample(enum metric metric, uint32_t start);
void kyria_backlog(unsigned depth, int error);
int kyria_metrics(char *out, size_t size);
