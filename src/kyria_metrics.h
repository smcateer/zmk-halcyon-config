#pragma once
#include <stdint.h>
#include <stddef.h>

enum metric { KY_WAIT, KY_SPLIT_WAIT, KY_ROUTE, KY_POSITION, KY_OUTPUT, KY_USB, KY_WAIT_USB, KY_TX, KY_LATENCY, KY_METRICS };
void kyria_sample(enum metric metric, uint32_t start);
void kyria_backlog(unsigned depth, int error);
int kyria_metrics(char *out, size_t size);

// Tag only reports submitted synchronously within an input's dispatch.
void kyria_begin_input(uint32_t arrival, uint32_t *completion);
void kyria_end_input(void);
void zmk_hid_tx_start(uint32_t waiting);
void zmk_hid_tx_complete(void);
void zmk_hid_tx_cancel(void);

#ifdef CONFIG_KYRIA_REPLAY
#include <stdbool.h>
void kyria_wake_split(unsigned source, bool disconnected);
int kyria_wake_snapshot(char *out, size_t size);
#endif
