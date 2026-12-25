#pragma once

#include "ui_internal.h"

// Live RSSI graph for one AP from the last scan. Starts the scanner's
// single-AP monitor (one sample per second) and plots a rolling window.
// BTN3 spins to the AP detail page and back; BTN4 stops the monitor and
// returns to the results list. Samples keep being recorded while the
// detail page is shown.

// Begin monitoring AP `index` (into the last scan results) and draw the
// graph. Returns false if the index is bad or the monitor could not be
// started (e.g. a scan is running); the caller then keeps its state.
bool ui_rssi_graph_show(int ap_index);

// Redraw the graph from the recorded samples.
void ui_rssi_graph_redraw(void);

// Handle a button press on the graph. Returns the state to switch to.
app_state_t ui_rssi_graph_handle_button(int button_id);

// Store one monitor sample (called from the event path, whichever screen is
// active). Does not redraw; the caller redraws if the graph is on screen.
void ui_rssi_graph_add_sample(int rssi, bool found);
