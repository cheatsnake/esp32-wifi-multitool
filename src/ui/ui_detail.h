#pragma once

#include "ui_internal.h"
#include "wifi_scanner.h" // WIFI_SCANNER_MAX_LINES / WIFI_SCANNER_LINE_LEN

// Shared detail/text page: a scrollable list of display lines with optional
// signal bars per line. Used for AP details, channel details and one-off
// message pages.

// Show `count` lines. `rssi` may be NULL; otherwise a negative rssi[i] draws
// signal bars in the right corner of row i. BTN4 goes back to `return_state`.
void ui_detail_show(char lines[][WIFI_SCANNER_LINE_LEN], const int *rssi,
                    int count, app_state_t return_state);

// Show a one- or two-line message page (`line2` may be NULL).
void ui_detail_show_message(const char *line1, const char *line2,
                            app_state_t return_state);

// Redraw the current page with its existing content and scroll position.
void ui_detail_redraw(void);

// Handle a button press on the detail page. Returns the state to switch to:
// APP_STATE_DETAIL while still on the page, `return_state` after BTN4 (and
// BTN3, which spins back to the signal graph when reached from it).
app_state_t ui_detail_handle_button(int button_id);
