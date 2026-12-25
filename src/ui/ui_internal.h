#pragma once

#include <stdbool.h>

// Internal contract between the UI modules. ui.c owns `state`, the main menu
// and the scan flow; each screen module renders its own screen and maps
// button presses to the next state:
//   void        <screen>_show(void);              // enter fresh, draw
//   void        <screen>_redraw(void);            // redraw, keep selection
//   app_state_t <screen>_handle_button(int id);   // returns next state

typedef enum {
    APP_STATE_MAIN_MENU,
    APP_STATE_SCANNING,
    APP_STATE_RESULTS,
    APP_STATE_BANDS,   // channel load analyzer menu
    APP_STATE_SYSINFO, // device / firmware / uptime info page
    APP_STATE_REBOOT,  // reboot confirmation prompt
    APP_STATE_SETTINGS, // persistent settings menu
    APP_STATE_DETAIL,  // missing details, also reused for one-off messages
    APP_STATE_RSSI_GRAPH, // live signal history of one selected AP
} app_state_t;

// What to show once the running scan completes.
typedef enum {
    SCAN_TARGET_RESULTS,
    SCAN_TARGET_BANDS,
} scan_target_t;

// Start a scan and show the "Scanning WiFi..." page. Returns false (and
// leaves the current screen untouched) if a scan is already running.
bool ui_begin_scan(scan_target_t target);
