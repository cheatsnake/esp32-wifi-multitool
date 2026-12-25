#include "ui_wifi_scanner.h"

#include <stdbool.h>

#include "buttons.h"
#include "esp_log.h"
#include "menu.h"
#include "ui_detail.h"
#include "ui_rssi_graph.h"
#include "ui_widgets.h"
#include "wifi_scanner.h"

static const char *TAG = "ui_wifi_scanner";

// Results list: item 0 is "Rescan", items 1..n are the scanner's AP labels.
// The label pointers stay valid until the next scan completes.
static const char *results_items[WIFI_SCANNER_MAX_APS + 1];
static menu_t results_menu;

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

    ui_draw_rssi_bars((int)r->rssi, UI_SIGNAL_ICON_X, y);
}

void ui_wifi_scanner_show(void) {
    int count = wifi_scanner_count();
    const char *const *labels = wifi_scanner_labels();

    results_items[0] = " Rescan";
    for (int i = 0; i < count; i++) {
        results_items[i + 1] = labels[i];
    }

    menu_init(&results_menu, results_items, count + 1);
    menu_set_row_icon(&results_menu, draw_signal_icon);
    menu_draw(&results_menu);
}

void ui_wifi_scanner_redraw(void) {
    menu_draw(&results_menu);
}

static bool show_ap_detail(int ap_index) {
    char lines[WIFI_SCANNER_MAX_LINES][WIFI_SCANNER_LINE_LEN];
    int count = wifi_scanner_format_details(ap_index, lines, WIFI_SCANNER_MAX_LINES);
    if (count == 0) {
        ESP_LOGW(TAG, "no details for AP %d", ap_index);
        return false;
    }
    ui_detail_show(lines, NULL, count, APP_STATE_RESULTS);
    return true;
}

app_state_t ui_wifi_scanner_handle_button(int button_id) {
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
            if (ui_begin_scan(SCAN_TARGET_RESULTS)) {
                return APP_STATE_SCANNING;
            }
        } else if (ui_rssi_graph_show(selected - 1)) {
            // Selecting an AP opens the live signal graph; BTN3 on the
            // graph spins to this detail page.
            return APP_STATE_RSSI_GRAPH;
        } else if (show_ap_detail(selected - 1)) {
            return APP_STATE_DETAIL;
        }
        break;
    }
    case BUTTON_ID_4:
        return APP_STATE_MAIN_MENU;
    default:
        break;
    }
    return APP_STATE_RESULTS;
}
