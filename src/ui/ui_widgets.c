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

void ui_draw_pixel(int x, int y) {
    display_fill_rect(x, y, 1, 1);
}

// Bresenham line into the framebuffer. Only used for short chart segments,
// so the per-pixel fill_rect cost is irrelevant.
void ui_draw_line(int x0, int y0, int x1, int y1) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;

    for (;;) {
        ui_draw_pixel(x0, y0);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = err * 2;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}
