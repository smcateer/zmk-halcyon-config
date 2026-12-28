/* Fail the build on any target that did not receive the shared layout override. */
#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>
#include <zmk/matrix.h>
#include "../config/layout.generated.h"

BUILD_ASSERT(ZMK_KEYMAP_LEN == KYRIA_POSITION_COUNT, "Kyria/EM06 keymap length mismatch");
BUILD_ASSERT(DT_PROP_LEN(DT_NODELABEL(halcyon_transform), map) == KYRIA_POSITION_COUNT,
             "Halcyon matrix transform is not the generated combined map");
BUILD_ASSERT(DT_PROP_LEN(DT_NODELABEL(splitkb_halcyon_kyria_hlc), keys) == KYRIA_POSITION_COUNT,
             "Kyria/EM06 Studio geometry length mismatch");
BUILD_ASSERT(KYRIA_POSITION_COUNT <= 128, "Split Bluetooth position state is 128 bits");
