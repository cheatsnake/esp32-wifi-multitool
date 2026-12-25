#include "ui_widgets.h"

#include "display.h"

#define SIGNAL_ICON_BAR_W 3
#define SIGNAL_ICON_BAR_GAP 1
#define SIGNAL_ICON_BARS 3
#define SIGNAL_ICON_BOTTOM_OFFSET 10 // inclusive bottom row, inside the 12 px row
#define SIGNAL_ICON_BAR_H0 4
#define SIGNAL_ICON_BAR_STEP 3

// 3 bars >= -55 dBm, 2 bars >= -70 dBm, 1 bar below.
static int rssi_to_bars(int rssi) {
    if (rssi >= -55) {
        return 3;
    }
    if (rssi >= -70) {
        return 2;
    }
    return 1;
}

void ui_draw_rssi_bars(int rssi, int x, int y) {
    int bars = rssi_to_bars(rssi);
    int bottom = y + SIGNAL_ICON_BOTTOM_OFFSET;
    for (int i = 0; i < SIGNAL_ICON_BARS; i++) {
        int h = SIGNAL_ICON_BAR_H0 + i * SIGNAL_ICON_BAR_STEP;
        int bar_x = x + i * (SIGNAL_ICON_BAR_W + SIGNAL_ICON_BAR_GAP);
        int top = bottom + 1 - h;
        display_draw_rect(bar_x, top, SIGNAL_ICON_BAR_W, h);
        if (i < bars) {
            display_fill_rect(bar_x, top, SIGNAL_ICON_BAR_W, h);
        }
    }
}
