#pragma once
#include <zephyr/bluetooth/conn.h>

bool em06_battery_link_ready(struct bt_conn *conn);
void em06_battery_start(struct bt_conn *conn);
void em06_battery_reset(void);
struct em06_bas_status {
    const char *stage;
    int error;
    unsigned handle;
    int notify_status;
};
struct em06_bas_status em06_battery_status(void);

void em06_input_reset(void);
int em06_input_submit(const void *data, uint8_t len, int64_t timestamp, uint32_t epoch);
