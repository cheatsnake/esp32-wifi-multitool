#pragma once

#include "ui_internal.h"

// Settings menu: one row per setting, name on the left and current value
// right-aligned. BTN1/BTN2 move, BTN3 cycles the selected value (or applies
// the reset), BTN4 returns to the main menu.

// Enter the screen fresh, drawing the settings list.
void ui_settings_show(void);

// Redraw the list, keeping the selection.
void ui_settings_redraw(void);

// Handle a button press. Returns the state to switch to.
app_state_t ui_settings_handle_button(int button_id);
