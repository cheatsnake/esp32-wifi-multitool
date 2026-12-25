#pragma once

// Signal-strength icon (3 bars) drawn in the right corner of a 12 px row.
#define UI_SIGNAL_ICON_X 116

// Draw the 3-bar RSSI icon; `y` is the top of the 12 px row.
void ui_draw_rssi_bars(int rssi, int x, int y);

// Single framebuffer pixel.
void ui_draw_pixel(int x, int y);

// 1 px line (Bresenham). Used for the signal-history chart.
void ui_draw_line(int x0, int y0, int x1, int y1);
