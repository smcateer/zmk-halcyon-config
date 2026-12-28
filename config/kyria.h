#pragma once
// Shared by the devicetree, drivers and diagram converter.
#define ENC_MODE_LEFT_TAB 1
#define ENC_MODE_LEFT_CTRL_TAB 2
#define ENC_MODE_RIGHT_NAV_VERTICAL 3
#define ENC_MODE_RIGHT_NAV_PAGE 4
#define ENC_MODE_RIGHT_FAST_SCROLL 5
#define ENC_MODE_RIGHT_HORIZONTAL_SCROLL 6
#define ENC_LEFT_CW 0
#define ENC_LEFT_CCW 1
#define ENC_RIGHT_CW 2
#define ENC_RIGHT_CCW 3
#define EM06_UNPAIR 0
#define EM06_PAIR 1
#define ZOOM_OUT 0
#define ZOOM_IN 1
#define KY_LU0 30
#define KY_LU1 31
#define KY_RU1 32
#define KY_RU0 33
// EM06 physical addresses M0..M7: fixed Halcyon module positions 51..58.
// M0 (DPI) and M3 (drag-scroll) are onboard actions.
#define KY_M0 51
#define KY_M1 52
#define KY_M2 53
#define KY_M3 54
#define KY_M4 55
#define KY_M5 56
#define KY_M6 57
#define KY_M7 58
#define STATUS_FIRMWARE 0
#define STATUS_EM06 1
