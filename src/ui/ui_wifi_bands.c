#include "ui_wifi_bands.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "display.h"
#include "menu.h"
#include "ui_detail.h"
#include "wifi_scanner.h"

// Channel load analyzer: channels 1..13, one menu row each, with a segmented
// progress bar on the right side of the row.
#define BAND_MIN_CHANNEL 1
#define BAND_MAX_CHANNEL 13
#define BAND_COUNT (BAND_MAX_CHANNEL - BAND_MIN_CHANNEL + 1)
#define LOAD_BAR_X 44
#define LOAD_BAR_SEGMENTS 10
#define LOAD_BAR_SEG_W 6
#define LOAD_BAR_SEG_GAP 2
#define LOAD_BAR_H 6
#define LOAD_BAR_Y_OFFSET 3 // vertically centres the 6 px bar in the 12 px row
// In 2.4 GHz a 40 MHz AP bonds the primary 20 MHz channel with the channel
// 4 numbers above or below it.
#define BAND_SECONDARY_OFFSET 4

// Channel analyzer: item 0 is "Rescan", items 1..13 are "Ch 1".."Ch 13".
static const char *bands_items[BAND_COUNT + 1];
static char band_labels[BAND_COUNT][8];
static menu_t bands_menu;
// RSSI-weighted load per channel (mW-linear sum over occupying APs).
static float band_load[BAND_COUNT];
static float band_load_max;

// Secondary 20 MHz channel occupied by a 40 MHz AP, or 0 if none.
static int ap_secondary_channel(const wifi_ap_record_t *r) {
    if (r->bandwidth != WIFI_BW40) {
        return 0;
    }
    if (r->second == WIFI_SECOND_CHAN_ABOVE) {
        return (int)r->primary + BAND_SECONDARY_OFFSET;
    }
    if (r->second == WIFI_SECOND_CHAN_BELOW) {
        return (int)r->primary - BAND_SECONDARY_OFFSET;
    }
    return 0;
}

static void add_channel_load(int channel, float weight) {
    if (channel < BAND_MIN_CHANNEL || channel > BAND_MAX_CHANNEL) {
        return;
    }
    band_load[channel - BAND_MIN_CHANNEL] += weight;
}

// Accumulate RSSI-weighted load per channel from the stored scan records.
// Linear mW power (10^(rssi/10)) makes a strong AP outweigh a weak one.
static void compute_band_load(void) {
    for (int ch = 0; ch < BAND_COUNT; ch++) {
        band_load[ch] = 0.0f;
    }

    int count = wifi_scanner_count();
    for (int i = 0; i < count; i++) {
        const wifi_ap_record_t *r = wifi_scanner_record(i);
        if (r == NULL) {
            continue;
        }
        float weight = powf(10.0f, (float)r->rssi / 10.0f);
        add_channel_load((int)r->primary, weight);
        add_channel_load(ap_secondary_channel(r), weight);
    }

    band_load_max = 0.0f;
    for (int ch = 0; ch < BAND_COUNT; ch++) {
        if (band_load[ch] > band_load_max) {
            band_load_max = band_load[ch];
        }
    }
}

// Per-row icon for the channel menu: segmented load bar, none for "Rescan".
static void draw_load_bar(const menu_t *m, int index, int y) {
    (void)m;
    if (index == 0) {
        return;
    }

    int ch_index = index - 1;
    float load = band_load[ch_index];
    int filled = 0;
    if (band_load_max > 0.0f && load > 0.0f) {
        filled = (int)(load / band_load_max * LOAD_BAR_SEGMENTS + 0.5f);
        if (filled < 1) {
            filled = 1;
        }
        if (filled > LOAD_BAR_SEGMENTS) {
            filled = LOAD_BAR_SEGMENTS;
        }
    }

    int bar_y = y + LOAD_BAR_Y_OFFSET;
    for (int seg = 0; seg < LOAD_BAR_SEGMENTS; seg++) {
        int x = LOAD_BAR_X + seg * (LOAD_BAR_SEG_W + LOAD_BAR_SEG_GAP);
        if (seg < filled) {
            display_fill_rect(x, bar_y, LOAD_BAR_SEG_W, LOAD_BAR_H);
        } else {
            display_draw_rect(x, bar_y, LOAD_BAR_SEG_W, LOAD_BAR_H);
        }
    }
}

void ui_wifi_bands_init(void) {
    bands_items[0] = " Rescan";
    for (int i = 0; i < BAND_COUNT; i++) {
        snprintf(band_labels[i], sizeof(band_labels[i]), "Ch %d", BAND_MIN_CHANNEL + i);
        bands_items[i + 1] = band_labels[i];
    }
}

void ui_wifi_bands_show(void) {
    compute_band_load();
    menu_init(&bands_menu, bands_items, BAND_COUNT + 1);
    menu_set_row_icon(&bands_menu, draw_load_bar);
    menu_draw(&bands_menu);
}

void ui_wifi_bands_redraw(void) {
    menu_draw(&bands_menu);
}

static const char *ssid_label(const wifi_ap_record_t *r) {
    return r->ssid[0] != '\0' ? (const char *)r->ssid : "<hidden>";
}

// Detail page for one channel: every AP whose primary or 40 MHz secondary
// channel is `channel`. Secondary occupants are marked with '*'.
static void show_channel_detail(int channel) {
    char lines[WIFI_SCANNER_MAX_LINES][WIFI_SCANNER_LINE_LEN];
    int rssi[WIFI_SCANNER_MAX_LINES];
    memset(rssi, 0, sizeof(rssi));
    int count = 0;
    int ap_count = wifi_scanner_count();
    for (int i = 0; i < ap_count; i++) {
        const wifi_ap_record_t *r = wifi_scanner_record(i);
        if (r == NULL) {
            continue;
        }
        bool primary = (int)r->primary == channel;
        bool secondary = !primary && ap_secondary_channel(r) == channel;
        if (!primary && !secondary) {
            continue;
        }
        if (count >= WIFI_SCANNER_MAX_LINES) {
            break;
        }
        // 18 chars keep the label clear of the signal icon at the right edge.
        snprintf(lines[count], WIFI_SCANNER_LINE_LEN, "%.17s%s",
                 ssid_label(r), secondary ? "*" : "");
        rssi[count] = (int)r->rssi;
        count++;
    }
    if (count == 0) {
        snprintf(lines[count++], WIFI_SCANNER_LINE_LEN, "No APs on ch %d", channel);
    }
    ui_detail_show(lines, rssi, count, APP_STATE_BANDS);
}

app_state_t ui_wifi_bands_handle_button(int button_id) {
    switch (button_id) {
    case BUTTON_ID_1:
        if (menu_up(&bands_menu)) {
            menu_draw(&bands_menu);
        }
        break;
    case BUTTON_ID_2:
        if (menu_down(&bands_menu)) {
            menu_draw(&bands_menu);
        }
        break;
    case BUTTON_ID_3: {
        int selected = menu_selected(&bands_menu);
        if (selected == 0) {
            if (ui_begin_scan(SCAN_TARGET_BANDS)) {
                return APP_STATE_SCANNING;
            }
        } else {
            show_channel_detail(BAND_MIN_CHANNEL + selected - 1);
            return APP_STATE_DETAIL;
        }
        break;
    }
    case BUTTON_ID_4:
        return APP_STATE_MAIN_MENU;
    default:
        break;
    }
    return APP_STATE_BANDS;
}
