#pragma once

#include <stdbool.h>
#include <stdint.h>

// Persistent user settings. Stored in NVS (namespace "settings"), loaded on
// boot by settings_init(); each setter updates RAM and writes its key.
// Out-of-range or missing values fall back to the defaults below.

typedef enum {
    SETTINGS_SCAN_FAST = 0, // driver default active scan
    SETTINGS_SCAN_THOROUGH, // longer per-channel dwell to find weak APs
    SETTINGS_SCAN_MODE_COUNT,
} settings_scan_mode_t;

typedef enum {
    SETTINGS_REGION_AUTO = 0, // leave the driver's world-safe default
    SETTINGS_REGION_US,
    SETTINGS_REGION_EU,
    SETTINGS_REGION_JP,
    SETTINGS_REGION_COUNT,
} settings_region_t;

typedef enum {
    SETTINGS_SORT_RSSI = 0, // strongest signal first
    SETTINGS_SORT_CHANNEL,  // primary channel ascending
    SETTINGS_SORT_NAME,     // SSID alphabetical
    SETTINGS_SORT_COUNT,
} settings_sort_t;

typedef enum {
    SETTINGS_TIMEOUT_15S = 0,
    SETTINGS_TIMEOUT_30S, // default
    SETTINGS_TIMEOUT_1M,
    SETTINGS_TIMEOUT_2M,
    SETTINGS_TIMEOUT_5M,
    SETTINGS_TIMEOUT_COUNT,
} settings_timeout_t;

typedef struct {
    bool show_hidden; // include APs that suppress their SSID (default on)
    settings_scan_mode_t scan_mode;
    settings_region_t region;
    settings_sort_t sort;
    settings_timeout_t timeout; // screen blank timeout
} settings_t;

// Initialize NVS and load the persisted settings (defaults if missing or
// invalid). Call once at boot before any other module reads settings.
void settings_init(void);

// Current settings (read-only view; valid for the lifetime of the program).
const settings_t *settings_get(void);

// Update and persist one setting.
void settings_set_show_hidden(bool on);
void settings_set_scan_mode(settings_scan_mode_t mode);
void settings_set_region(settings_region_t region);
void settings_set_sort(settings_sort_t sort);
void settings_set_timeout(settings_timeout_t timeout);

// Restore every setting to its default and persist.
void settings_reset_defaults(void);

// Country code string for a region; "01" (world-safe) for AUTO.
const char *settings_region_code(settings_region_t region);

// Screen blank timeout in milliseconds.
uint32_t settings_timeout_ms(settings_timeout_t timeout);
