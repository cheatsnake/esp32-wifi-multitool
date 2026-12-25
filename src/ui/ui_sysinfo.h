#pragma once

#include "ui_internal.h"

// System info screen: device identity, firmware/SDK versions, uptime, memory
// and reset cause on the shared scrollable detail page.

// Enter the screen fresh, filling the page with the current system info.
void ui_sysinfo_show(void);

// Redraw the current page (no-op: the detail page draws itself on entry).
void ui_sysinfo_redraw(void);

// Handle a button press. Returns the state to switch to.
app_state_t ui_sysinfo_handle_button(int button_id);
