# Power and sleep

Each half has its own coin cell and runs its own firmware. The USB dongle does the central work, including talking to the [trackball](trackball.md). The EM06 has its own battery.

## Idle and sleep

| Setting in the [Kyria configuration](../config/halcyon_kyria.conf) | Value |
| --- | --- |
| `CONFIG_ZMK_IDLE_TIMEOUT` | 30 seconds |
| `CONFIG_ZMK_IDLE_SLEEP_TIMEOUT` | 2 hours |

I [extended the sleep timeout](https://github.com/smcateer/zmk-halcyon-config/commit/0fd8102f7888334ad9ad33d92490eab31e84f828) because I was losing several seconds waiting for the keyboard to wake. Idle and deep sleep are different. The two hours is the configured timeout for builds with sleep enabled. A timeout in a config file doesn’t tell me what a particular half is actually running.

I spent some time wondering why changing it made so little difference. I’d been flashing the dongle. [Flash the halves](build.md) to change their sleep behaviour. If a half is asleep I press a physical key on it. Turning an encoder hasn’t reliably woken mine.

## Battery checks

Use [FUNC then LT1](status.md) to compare the two halves. I’d record the date and both percentages over time before trying to estimate remaining life. For the EM06, LT2 also tells me how old the last confirmed sample is.

## An experiment to repeat

Flash both halves with the same configuration. Keep using just the left for longer than the sleep timeout, then try a key on the right and record how long it takes to respond. Repeat the other way round. I’ve seen the halves appear to wake independently and would like to verify that under controlled conditions. In a separate run I’d try rotating the dial before pressing a key.
