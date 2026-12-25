#include "ui.h"

#include <math.h>
#include <stdio.h>

#include "buttons.h"
#include "display.h"
#include "esp_log.h"
#include "menu.h"
#include "wifi_scanner.h"

static const char *TAG = "ui";

// Detail pages reuse the menu grid: 5 rows of 12 px, 2 px margin.
#define DETAIL_VISIBLE_ROWS MENU_VISIBLE_ROWS
#define DETAIL_ROW_HEIGHT DISPLAY_ROW_HEIGHT
#define DETAIL_TOP_MARGIN DISPLAY_TOP_MARGIN
// 128 px / 6 px per char = 21 chars; x=2 makes the widest line end at 128.
#define DETAIL_TEXT_INSET_X 2
#define DETAIL_TEXT_INSET_Y DISPLAY_TEXT_INSET_Y

// Signal-strength icon in the results list: 3 bars at the right edge.
#define SIGNAL_ICON_X 116
#define SIGNAL_ICON_BAR_W 3
#define SIGNAL_ICON_BAR_GAP 1
#define SIGNAL_ICON_BARS 3
#define SIGNAL_ICON_BOTTOM_OFFSET 10 // inclusive bottom row, inside the 12 px row
#define SIGNAL_ICON_BAR_H0 4
#define SIGNAL_ICON_BAR_STEP 3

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

typedef enum {
    APP_STATE_MAIN_MENU,
    APP_STATE_SCANNING,
    APP_STATE_RESULTS,
    APP_STATE_BANDS,  // channel load analyzer menu
    APP_STATE_DETAIL, // AP details, also reused for one-off message pages
} app_state_t;

// What to show once the running scan completes.
typedef enum {
    SCAN_TARGET_RESULTS,
    SCAN_TARGET_BANDS,
} scan_target_t;

static const char *main_items[] = {
    "WiFi scanner",
    "WiFi bands analyzer",
    "System info",
    "Settings",
    "Reboot",
};

static menu_t main_menu;

// Results list: item 0 is "Rescan", items 1..n are the scanner's AP labels.
// The label pointers stay valid until the next scan completes.
static const char *results_items[WIFI_SCANNER_MAX_APS + 1];
static menu_t results_menu;

// Channel analyzer: item 0 is "Rescan", items 1..13 are "Ch 1".."Ch 13".
static const char *bands_items[BAND_COUNT + 1];
static char band_labels[BAND_COUNT][8];
static menu_t bands_menu;
// RSSI-weighted load per channel (mW-linear sum over occupying APs).
static float band_load[BAND_COUNT];
static float band_load_max;

// Text page content (AP details or a short message), shown in a scroll window.
static char detail_lines[WIFI_SCANNER_MAX_LINES][WIFI_SCANNER_LINE_LEN];
// Optional RSSI per line; a negative value draws signal bars in the right
// corner of that row. 0 means plain text.
static int detail_rssi[WIFI_SCANNER_MAX_LINES];
static int detail_line_count;
static int detail_top;
static app_state_t detail_return_state;

static app_state_t state = APP_STATE_MAIN_MENU;
static scan_target_t scan_target = SCAN_TARGET_RESULTS;

static void draw_scanning(void) {
    display_clear();
    display_draw_string(4, 26, "Scanning WiFi...");
    display_present();
}

// 3 bars >= -55 dBm, 2 bars >= -70 dBm, 1 bar below.
static int rssi_to_bars(int rssi) {
    if (rssi >= -55) {
        return 3;
    }
    if (rssi >= -70) {
        return 2;
    }
    return 1;
}

static void draw_rssi_bars(int rssi, int x, int y) {
    int bars = rssi_to_bars(rssi);
    int bottom = y + SIGNAL_ICON_BOTTOM_OFFSET;
    for (int i = 0; i < SIGNAL_ICON_BARS; i++) {
        int h = SIGNAL_ICON_BAR_H0 + i * SIGNAL_ICON_BAR_STEP;
        int bar_x = x + i * (SIGNAL_ICON_BAR_W + SIGNAL_ICON_BAR_GAP);
        int top = bottom + 1 - h;
        display_draw_rect(bar_x, top, SIGNAL_ICON_BAR_W, h);
        if (i < bars) {
            display_fill_rect(bar_x, top, SIGNAL_ICON_BAR_W, h);
        }
    }
}

static void draw_detail(void) {
    display_clear();

    for (int row = 0; row < DETAIL_VISIBLE_ROWS; row++) {
        int index = detail_top + row;
        if (index >= detail_line_count) {
            break;
        }

        int y = DETAIL_TOP_MARGIN + row * DETAIL_ROW_HEIGHT;
        display_draw_string(DETAIL_TEXT_INSET_X, y + DETAIL_TEXT_INSET_Y, detail_lines[index]);

        if (detail_rssi[index] < 0) {
            draw_rssi_bars(detail_rssi[index], SIGNAL_ICON_X, y);
        }
    }

    display_present();
}

static void show_message(const char *line1, const char *line2, app_state_t return_state) {
    detail_line_count = 0;
    memset(detail_rssi, 0, sizeof(detail_rssi));
    snprintf(detail_lines[detail_line_count++], WIFI_SCANNER_LINE_LEN, "%s", line1);
    if (line2 != NULL) {
        snprintf(detail_lines[detail_line_count++], WIFI_SCANNER_LINE_LEN, "%s", line2);
    }
    detail_top = 0;
    detail_return_state = return_state;
    state = APP_STATE_DETAIL;
    draw_detail();
}

// Per-row icon for the results menu: signal bars, none for the "Rescan" row.
static void draw_signal_icon(const menu_t *m, int index, int y) {
    (void)m;
    if (index == 0) {
        return;
    }
    const wifi_ap_record_t *r = wifi_scanner_record(index - 1);
    if (r == NULL) {
        return;
    }

    draw_rssi_bars((int)r->rssi, SIGNAL_ICON_X, y);
}

static void show_results(void) {
    int count = wifi_scanner_count();
    const char *const *labels = wifi_scanner_labels();

    results_items[0] = " Rescan";
    for (int i = 0; i < count; i++) {
        results_items[i + 1] = labels[i];
    }

    menu_init(&results_menu, results_items, count + 1);
    menu_set_row_icon(&results_menu, draw_signal_icon);
    state = APP_STATE_RESULTS;
    menu_draw(&results_menu);
}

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

static void show_bands(void) {
    compute_band_load();
    menu_init(&bands_menu, bands_items, BAND_COUNT + 1);
    menu_set_row_icon(&bands_menu, draw_load_bar);
    state = APP_STATE_BANDS;
    menu_draw(&bands_menu);
}

static const char *ssid_label(const wifi_ap_record_t *r) {
    return r->ssid[0] != '\0' ? (const char *)r->ssid : "<hidden>";
}

// Detail page for one channel: every AP whose primary or 40 MHz secondary
// channel is `channel`. Secondary occupants are marked with '*'.
static void show_channel_detail(int channel) {
    detail_line_count = 0;
    memset(detail_rssi, 0, sizeof(detail_rssi));
    int count = wifi_scanner_count();
    for (int i = 0; i < count; i++) {
        const wifi_ap_record_t *r = wifi_scanner_record(i);
        if (r == NULL) {
            continue;
        }
        bool primary = (int)r->primary == channel;
        bool secondary = !primary && ap_secondary_channel(r) == channel;
        if (!primary && !secondary) {
            continue;
        }
        if (detail_line_count >= WIFI_SCANNER_MAX_LINES) {
            break;
        }
        // 18 chars keep the label clear of the signal icon at the right edge.
        snprintf(detail_lines[detail_line_count], WIFI_SCANNER_LINE_LEN, "%.17s%s",
                 ssid_label(r), secondary ? "*" : "");
        detail_rssi[detail_line_count] = (int)r->rssi;
        detail_line_count++;
    }
    if (detail_line_count == 0) {
        snprintf(detail_lines[detail_line_count++], WIFI_SCANNER_LINE_LEN,
                 "No APs on ch %d", channel);
    }
    detail_top = 0;
    detail_return_state = APP_STATE_BANDS;
    state = APP_STATE_DETAIL;
    draw_detail();
}

static bool detail_scroll(int delta) {
    int max_top = detail_line_count > DETAIL_VISIBLE_ROWS
                      ? detail_line_count - DETAIL_VISIBLE_ROWS
                      : 0;
    int next = detail_top + delta;
    if (next < 0 || next > max_top) {
        return false;
    }
    detail_top = next;
    return true;
}

static void show_ap_detail(int ap_index) {
    detail_line_count = wifi_scanner_format_details(ap_index, detail_lines,
                                                    WIFI_SCANNER_MAX_LINES);
    memset(detail_rssi, 0, sizeof(detail_rssi));
    if (detail_line_count == 0) {
        ESP_LOGW(TAG, "no details for AP %d", ap_index);
        return;
    }
    detail_top = 0;
    detail_return_state = APP_STATE_RESULTS;
    state = APP_STATE_DETAIL;
    draw_detail();
}

static void leave_detail(void) {
    state = detail_return_state;
    if (state == APP_STATE_RESULTS) {
        menu_draw(&results_menu);
    } else if (state == APP_STATE_BANDS) {
        menu_draw(&bands_menu);
    } else {
        state = APP_STATE_MAIN_MENU;
        menu_draw(&main_menu);
    }
}

static void begin_scan(scan_target_t target) {
    if (!wifi_scanner_start_scan()) {
        ESP_LOGW(TAG, "scan already running");
        return;
    }
    scan_target = target;
    state = APP_STATE_SCANNING;
    draw_scanning();
}

// Drop presses that were queued while the screen was busy (e.g. during a scan).
static void drain_events(void) {
    event_t ev;
    while (event_bus_wait(&ev, 0)) {
    }
}

static void handle_scan_done(int ap_count) {
    if (state != APP_STATE_SCANNING) {
        return;
    }
    drain_events();

    if (ap_count < 0) {
        show_message("WiFi scan failed", "BTN4: back", APP_STATE_MAIN_MENU);
        return;
    }
    if (wifi_scanner_count() == 0) {
        show_message("No networks found", "BTN4: back", APP_STATE_MAIN_MENU);
        return;
    }
    if (scan_target == SCAN_TARGET_BANDS) {
        show_bands();
    } else {
        show_results();
    }
}

static void handle_button(int button_id) {
    switch (state) {
    case APP_STATE_MAIN_MENU:
        switch (button_id) {
        case BUTTON_ID_1:
            if (menu_up(&main_menu)) {
                menu_draw(&main_menu);
            }
            break;
        case BUTTON_ID_2:
            if (menu_down(&main_menu)) {
                menu_draw(&main_menu);
            }
            break;
        case BUTTON_ID_3: {
            int selected = menu_selected(&main_menu);
            ESP_LOGI(TAG, "selected: %s", main_items[selected]);
            if (selected == 0) {
                begin_scan(SCAN_TARGET_RESULTS);
            } else if (selected == 1) {
                begin_scan(SCAN_TARGET_BANDS);
            }
            break;
        }
        case BUTTON_ID_4:
            ESP_LOGI(TAG, "back");
            break;
        default:
            break;
        }
        break;

    case APP_STATE_SCANNING:
        // Ignore input while the scan is running.
        break;

    case APP_STATE_RESULTS:
        switch (button_id) {
        case BUTTON_ID_1:
            if (menu_up(&results_menu)) {
                menu_draw(&results_menu);
            }
            break;
        case BUTTON_ID_2:
            if (menu_down(&results_menu)) {
                menu_draw(&results_menu);
            }
            break;
        case BUTTON_ID_3: {
            int selected = menu_selected(&results_menu);
            if (selected == 0) {
                begin_scan(SCAN_TARGET_RESULTS);
            } else {
                show_ap_detail(selected - 1);
            }
            break;
        }
        case BUTTON_ID_4:
            state = APP_STATE_MAIN_MENU;
            menu_draw(&main_menu);
            break;
        default:
            break;
        }
        break;

    case APP_STATE_BANDS:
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
                begin_scan(SCAN_TARGET_BANDS);
            } else {
                show_channel_detail(BAND_MIN_CHANNEL + selected - 1);
            }
            break;
        }
        case BUTTON_ID_4:
            state = APP_STATE_MAIN_MENU;
            menu_draw(&main_menu);
            break;
        default:
            break;
        }
        break;

    case APP_STATE_DETAIL:
        switch (button_id) {
        case BUTTON_ID_1:
            if (detail_scroll(-1)) {
                draw_detail();
            }
            break;
        case BUTTON_ID_2:
            if (detail_scroll(1)) {
                draw_detail();
            }
            break;
        case BUTTON_ID_4:
            leave_detail();
            break;
        default:
            break;
        }
        break;
    }
}

void ui_init(void) {
    menu_init(&main_menu, main_items, sizeof(main_items) / sizeof(main_items[0]));

    bands_items[0] = "Rescan";
    for (int i = 0; i < BAND_COUNT; i++) {
        snprintf(band_labels[i], sizeof(band_labels[i]), "Ch %d", BAND_MIN_CHANNEL + i);
        bands_items[i + 1] = band_labels[i];
    }

    state = APP_STATE_MAIN_MENU;
    menu_draw(&main_menu);
}

void ui_handle_event(const event_t *ev) {
    switch (ev->type) {
    case EVENT_WIFI_SCAN_DONE:
        handle_scan_done(ev->data.scan.ap_count);
        break;
    case EVENT_BUTTON_PRESSED:
        handle_button(ev->data.button.button_id);
        break;
    default:
        break;
    }
}
