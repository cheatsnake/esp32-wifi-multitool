#pragma once

#include "ui_internal.h"

// WiFi scanner results screen: "Rescan" plus one row per AP with signal bars.

// Enter the screen after a scan, filling the rows from the scanner.
void ui_wifi_scanner_show(void);

// Redraw the current list (e.g. returning from AP details).
void ui_wifi_scanner_redraw(void);

// Handle a button press. Returns the state to switch to.
app_state_t ui_wifi_scanner_handle_button(int button_id);
