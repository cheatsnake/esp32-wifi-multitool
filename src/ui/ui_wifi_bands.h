#pragma once

#include "ui_internal.h"

// WiFi bands analyzer screen: per-channel menu with a segmented load bar.

// One-time setup of the static channel labels. Call from ui_init().
void ui_wifi_bands_init(void);

// Enter the screen after a scan: recompute loads and draw the menu.
void ui_wifi_bands_show(void);

// Redraw the current list (e.g. returning from channel details).
void ui_wifi_bands_redraw(void);

// Handle a button press. Returns the state to switch to.
app_state_t ui_wifi_bands_handle_button(int button_id);
