#pragma once

// Signal-strength icon (3 bars) drawn in the right corner of a 12 px row.
#define UI_SIGNAL_ICON_X 116

// Draw the 3-bar RSSI icon; `y` is the top of the 12 px row.
void ui_draw_rssi_bars(int rssi, int x, int y);
