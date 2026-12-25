#pragma once

#include "ui_internal.h"

// Reboot confirmation screen: asks before restarting the device.
// BTN3 confirms (reboots), BTN4 cancels back to the main menu.

// Enter the screen fresh, drawing the confirmation prompt.
void ui_reboot_show(void);

// Redraw the confirmation prompt (e.g. to wake a blanked screen).
void ui_reboot_redraw(void);

// Handle a button press. Returns the state to switch to. Confirm does not
// return (esp_restart()).
app_state_t ui_reboot_handle_button(int button_id);
