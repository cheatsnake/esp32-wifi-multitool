#include "ui_settings.h"

#include <stdbool.h>
#include <string.h>

#include "buttons.h"
#include "display.h"
#include "esp_log.h"
#include "menu.h"
#include "settings.h"
#include "wifi_scanner.h"

static const char *TAG = "ui_settings";

enum {
    ROW_HIDDEN = 0,
    ROW_SCAN_MODE,
    ROW_REGION,
    ROW_SORT,
    ROW_TIMEOUT,
    ROW_RESET,
    ROW_COUNT,
};

static const char *row_names[ROW_COUNT] = {
    "Hidden APs",
    "Scan mode",
    "Region",
    "Sort",
    "Screen timeout",
    "Reset defaults",
};

static const char *const scan_mode_values[SETTINGS_SCAN_MODE_COUNT] = {"fast", "thorough"};
static const char *const region_values[SETTINGS_REGION_COUNT] = {"Auto", "US", "EU", "JP"};
static const char *const sort_values[SETTINGS_SORT_COUNT] = {"RSSI", "Channel", "Name"};
static const char *const timeout_values[SETTINGS_TIMEOUT_COUNT] = {"15s", "30s", "1m", "2m", "5m"};

// Right margin for the value column and the font's 6 px character cell
// (5 px glyph + 1 px gap, same metric the detail page relies on).
#define VALUE_RIGHT_MARGIN 4
#define CHAR_WIDTH 6

static menu_t settings_menu;

// Value shown on the right of `row`, or NULL for rows without a value.
static const char *value_text(int row) {
    const settings_t *s = settings_get();
    switch (row) {
    case ROW_HIDDEN:
        return s->show_hidden ? "on" : "off";
    case ROW_SCAN_MODE:
        return scan_mode_values[s->scan_mode];
    case ROW_REGION:
        return region_values[s->region];
    case ROW_SORT:
        return sort_values[s->sort];
    case ROW_TIMEOUT:
        return timeout_values[s->timeout];
    case ROW_RESET:
    default:
        return NULL;
    }
}

// Row decoration: draw the current value right-aligned on the row.
static void draw_row_value(const menu_t *m, int index, int y) {
    (void)m;
    const char *value = value_text(index);
    if (value == NULL) {
        return;
    }
    int x = DISPLAY_WIDTH - VALUE_RIGHT_MARGIN - (int)strlen(value) * CHAR_WIDTH;
    display_draw_string(x, y + DISPLAY_TEXT_INSET_Y, value);
}

// Cycle the selected setting (or run the reset) and persist via settings_set_*.
static void activate_row(int row) {
    const settings_t *s = settings_get();
    switch (row) {
    case ROW_HIDDEN:
        settings_set_show_hidden(!s->show_hidden);
        break;
    case ROW_SCAN_MODE:
        settings_set_scan_mode(
            (settings_scan_mode_t)((s->scan_mode + 1) % SETTINGS_SCAN_MODE_COUNT));
        break;
    case ROW_REGION:
        settings_set_region(
            (settings_region_t)((s->region + 1) % SETTINGS_REGION_COUNT));
        wifi_scanner_apply_region();
        break;
    case ROW_SORT:
        settings_set_sort((settings_sort_t)((s->sort + 1) % SETTINGS_SORT_COUNT));
        break;
    case ROW_TIMEOUT:
        settings_set_timeout(
            (settings_timeout_t)((s->timeout + 1) % SETTINGS_TIMEOUT_COUNT));
        break;
    case ROW_RESET:
        settings_reset_defaults();
        wifi_scanner_apply_region();
        ESP_LOGI(TAG, "settings reset to defaults");
        break;
    default:
        break;
    }
    menu_draw(&settings_menu);
}

void ui_settings_show(void) {
    menu_init(&settings_menu, row_names, ROW_COUNT);
    menu_set_row_icon(&settings_menu, draw_row_value);
    menu_draw(&settings_menu);
}

void ui_settings_redraw(void) {
    menu_draw(&settings_menu);
}

app_state_t ui_settings_handle_button(int button_id) {
    switch (button_id) {
    case BUTTON_ID_1:
        if (menu_up(&settings_menu)) {
            menu_draw(&settings_menu);
        }
        break;
    case BUTTON_ID_2:
        if (menu_down(&settings_menu)) {
            menu_draw(&settings_menu);
        }
        break;
    case BUTTON_ID_3:
        activate_row(menu_selected(&settings_menu));
        break;
    case BUTTON_ID_4:
        return APP_STATE_MAIN_MENU;
    default:
        break;
    }
    return APP_STATE_SETTINGS;
}
