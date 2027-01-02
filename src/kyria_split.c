#include "kyria_replay.h"
#include <zephyr/kernel.h>
#include <zmk/split/transport/central.h>
#include <zmk/events/sensor_event.h>
#include "kyria_fifo.h"
#include "kyria_work.h"
#include "kyria_input.h"
#include "kyria_metrics.h"

#include "kyria_time.h"
#ifdef CONFIG_KYRIA_DIAGNOSTIC
void diagnostic_sensor(unsigned source, const struct zmk_sensor_event *sensor);
#endif
static int64_t pressed_ticks[KYRIA_POSITION_COUNT];

#define SOURCES CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS
BUILD_ASSERT(SOURCES > 0 && SOURCES < 32);

struct sample {
    struct zmk_split_transport_peripheral_event event;
    uint8_t source;
    uint32_t epoch, arrived;
    int64_t at;
};

static struct sample samples[KY_CAPACITY];
static struct fifo_index queue;
static struct k_spinlock guard;
static uint32_t epoch[SOURCES];
// Only the worker touches the delivered state.
static bool delivered[SOURCES][KYRIA_POSITION_COUNT];

static void run(struct k_work *work);
static K_WORK_DEFINE(split_work, run);

bool zmk_split_ble_input(uint8_t source, const struct zmk_split_transport_peripheral_event *ev) {
    if (source >= SOURCES) return false;
#ifdef CONFIG_KYRIA_REPLAY
    kyria_wake_split(source, ev == NULL);
#endif
    uint32_t start = k_cycle_get_32();
    int64_t at = k_uptime_ticks();
    k_spinlock_key_t key = k_spin_lock(&guard);
    int slot = 0;
    if (!ev) {
        epoch[source]++;
        queue.reset |= BIT(source);
    } else {
        slot = reserve_slot(&queue, BIT(SOURCES)-1);
        if (slot >= 0)
            samples[slot] = (struct sample){*ev, source, epoch[source], start, at};
    }
    unsigned depth = queue.count;
    k_spin_unlock(&guard, key);
    kyria_submit(&split_work, depth, slot < 0, slot < 0);
    return true;
}

static void edge(unsigned source, unsigned p, bool down, bool cancel, int64_t at) {
    if (p >= KYRIA_POSITION_COUNT || delivered[source][p] == down) return;
    delivered[source][p] = down;
#ifdef CONFIG_KYRIA_REPLAY
    if (replay_physical(p, down)) return;
#endif
    kyria_dispatch((struct kyria_input){.kind = KY_EDGE, .source = source, .at = edge_time(pressed_ticks, p, down, at),
        .edge = {p, down, cancel}});
}

static void run(struct k_work *work) {
    struct sample s = {0};
    k_spinlock_key_t key = k_spin_lock(&guard);
    uint32_t reset = queue.reset;
    queue.reset = 0;
    int i = next_slot(&queue);
    if (i >= 0) s = samples[i];
    bool valid = i >= 0 && s.epoch == epoch[s.source];
    bool more = queue.count != 0;
    k_spin_unlock(&guard, key);

    for (unsigned src = 0; src < SOURCES; src++) {
        if (!(reset & BIT(src))) continue;
#ifdef CONFIG_KYRIA_DIAGNOSTIC
        diagnostic_sensor(src, NULL);
#endif
        for (unsigned p = 0; p < KYRIA_POSITION_COUNT; p++)
            if (delivered[src][p]) edge(src, p, false, true, k_uptime_ticks());
    }
    if (valid) {
        kyria_begin_input(s.arrived, NULL);
        kyria_sample(KY_SPLIT_WAIT, s.arrived);
        if (s.event.type == ZMK_SPLIT_TRANSPORT_PERIPHERAL_EVENT_TYPE_SENSOR_EVENT) {
#ifdef CONFIG_KYRIA_REPLAY
            replay_physical(KYRIA_POSITION_COUNT, true);
#endif
            struct zmk_sensor_event sensor = {.timestamp = k_ticks_to_ms_floor64(s.at), .channel_data_size = 1,
                .sensor_index = s.event.data.sensor_event.sensor_index};
            sensor.channel_data[0] = s.event.data.sensor_event.channel_data;
#ifdef CONFIG_KYRIA_DIAGNOSTIC
            if (sensor.sensor_index >= ZMK_KEYMAP_SENSORS_LEN) return kyria_yield(work, more);
            diagnostic_sensor(s.source, &sensor);
#endif
            raise_zmk_sensor_event(sensor);
        } else {
            edge(s.source, s.event.data.key_position_event.position,
                 s.event.data.key_position_event.pressed, false, s.at);
        }
        kyria_end_input();
    }
    kyria_yield(work, more);
}
