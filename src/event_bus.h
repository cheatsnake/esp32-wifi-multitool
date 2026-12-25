#pragma once

#include <stdbool.h>
#include <stdint.h>

// Special timeout value: wait until an event arrives, no matter how long.
#define EVENT_WAIT_FOREVER 0xFFFFFFFFu

// Every event that can travel through the bus has a type.
typedef enum {
    EVENT_BUTTON_PRESSED,
    EVENT_BUTTON_RELEASED,
    EVENT_WIFI_SCAN_DONE,
    EVENT_WIFI_RSSI_SAMPLE, // one sample from the single-AP monitor
} event_type_t;

// An event: a type plus a small payload. The union keeps it compact and
// makes adding new event kinds (wifi, bt, timers...) a matter of one field.
typedef struct {
    event_type_t type;
    union {
        struct {
            int button_id;    // 0-based index of the button
            const char *name; // human-readable name, e.g. "BTN1"
        } button;
        struct {
            int ap_count; // APs found by the scan; 0 = none, <0 = scan failed
        } scan;
        struct {
            int rssi;     // RSSI in dBm; only valid when `found` is true
            bool found;   // false: the monitored AP did not show up this pass
        } rssi_sample;
    } data;
} event_t;

// Create the bus queue. Call once, before any module that posts events.
void event_bus_init(void);

// Post an event from a task (not from an ISR). Non-blocking.
// Returns false if the queue is full (event dropped).
bool event_bus_post(const event_t *ev);

// Post an event from an ISR (ISR-safe, non-blocking). Callers must be
// IRAM-safe too, so this function is IRAM_ATTR.
bool event_bus_post_from_isr(const event_t *ev);

// Wait for an event (consumer side). timeout_ms: 0 = do not wait,
// EVENT_WAIT_FOREVER = block until an event arrives.
bool event_bus_wait(event_t *ev, uint32_t timeout_ms);
