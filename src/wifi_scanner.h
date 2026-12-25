#pragma once

#include <stdbool.h>

#include "esp_wifi_types.h"

// Number of APs kept from the last scan (menu list is capped at this).
#define WIFI_SCANNER_MAX_APS 20

// Detail lines are rendered at x=2 with the 6 px font: 21 chars fit.
#define WIFI_SCANNER_LINE_LEN 21

// Maximum number of detail lines produced for one AP.
#define WIFI_SCANNER_MAX_LINES 16

// Initialize netif, WiFi in station mode (not connected) and start the
// scan task. Requires event_bus_init() and settings_init() first.
void wifi_scanner_init(void);

// Push the region setting to the WiFi driver (called after wifi start and
// whenever the region setting changes).
void wifi_scanner_apply_region(void);

// Ask the scan task to scan for APs. Non-blocking; returns false if a scan is
// already in progress. Completion is posted as EVENT_WIFI_SCAN_DONE.
bool wifi_scanner_start_scan(void);

// Repeatedly scan only `ap`'s channel, filtered by its BSSID (a fast
// ~150 ms pass), posting one EVENT_WIFI_RSSI_SAMPLE per pass (~1 s apart).
// Non-blocking; returns false if a scan or monitor is already running.
// Stopped via wifi_scanner_stop_monitor(); both modes share `scan_busy`.
bool wifi_scanner_start_monitor(const wifi_ap_record_t *ap);

// Stop the monitor loop. The in-flight scan pass still finishes (~150 ms).
// No-op if no monitor is running.
void wifi_scanner_stop_monitor(void);

// Number of APs stored by the last completed scan (0 before the first scan or
// if the scan failed).
int wifi_scanner_count(void);

// Menu labels for the stored APs. Module-owned; valid until the next scan.
const char *const *wifi_scanner_labels(void);

// Record of AP `index` from the last scan, or NULL if out of range.
const wifi_ap_record_t *wifi_scanner_record(int index);

// Format every known detail of AP `index` into display lines.
// Returns the number of lines written (<= max_lines), 0 on bad index.
int wifi_scanner_format_details(int index,
                                char (*lines)[WIFI_SCANNER_LINE_LEN],
                                int max_lines);
