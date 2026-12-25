#pragma once

#include "event_bus.h"

// Application UI: owns the screens, the menu/scan-results state machine and
// the detail text pages. Events arrive from main via ui_handle_event().

// Draw the initial screen. Call once after display_init().
void ui_init(void);

// Handle one event from the event bus (button presses, scan results, ...).
void ui_handle_event(const event_t *ev);

// Called by the main loop when no event arrived within the poll interval.
// Blanks the display once the configured inactivity timeout has elapsed.
void ui_tick(void);
