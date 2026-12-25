#include "ui.h"

#include "buttons.h"
#include "display.h"
#include "esp_log.h"
#include "menu.h"
#include "ui_detail.h"
#include "ui_internal.h"
#include "ui_reboot.h"
#include "ui_sysinfo.h"
#include "ui_wifi_bands.h"
#include "ui_wifi_scanner.h"
#include "wifi_scanner.h"

static const char *TAG = "ui";

static const char *main_items[] = {
    "WiFi scanner",
    "WiFi bands analyzer",
    "System info",
    "Settings",
    "Reboot",
};

static menu_t main_menu;

static app_state_t state = APP_STATE_MAIN_MENU;
static scan_target_t scan_target = SCAN_TARGET_RESULTS;

static void draw_scanning(void) {
    display_clear();
    display_draw_string(4, 26, "Scanning WiFi...");
    display_present();
}

// Redraw the screen for `s` when a state change returns to it. Screens that
// draw themselves on entry (scanning, sysinfo, detail) are no-ops here.
static void redraw_state(app_state_t s) {
    switch (s) {
    case APP_STATE_MAIN_MENU:
        menu_draw(&main_menu);
        break;
    case APP_STATE_RESULTS:
        ui_wifi_scanner_redraw();
        break;
    case APP_STATE_BANDS:
        ui_wifi_bands_redraw();
        break;
    default:
        break;
    }
}

bool ui_begin_scan(scan_target_t target) {
    if (!wifi_scanner_start_scan()) {
        ESP_LOGW(TAG, "scan already running");
        return false;
    }
    scan_target = target;
    state = APP_STATE_SCANNING;
    draw_scanning();
    return true;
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
        state = APP_STATE_DETAIL;
        ui_detail_show_message("WiFi scan failed", "BTN4: back", APP_STATE_MAIN_MENU);
        return;
    }
    if (wifi_scanner_count() == 0) {
        state = APP_STATE_DETAIL;
        ui_detail_show_message("No networks found", "BTN4: back", APP_STATE_MAIN_MENU);
        return;
    }
    if (scan_target == SCAN_TARGET_BANDS) {
        state = APP_STATE_BANDS;
        ui_wifi_bands_show();
    } else {
        state = APP_STATE_RESULTS;
        ui_wifi_scanner_show();
    }
}

static app_state_t handle_main_menu_button(int button_id) {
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
            if (ui_begin_scan(SCAN_TARGET_RESULTS)) {
                return APP_STATE_SCANNING;
            }
        } else if (selected == 1) {
            if (ui_begin_scan(SCAN_TARGET_BANDS)) {
                return APP_STATE_SCANNING;
            }
        } else if (selected == 2) {
            ui_sysinfo_show();
            return APP_STATE_SYSINFO;
        } else if (selected == 4) {
            ui_reboot_show();
            return APP_STATE_REBOOT;
        }
        break;
    }
    case BUTTON_ID_4:
        ESP_LOGI(TAG, "back");
        break;
    default:
        break;
    }
    return APP_STATE_MAIN_MENU;
}

static app_state_t dispatch_button(app_state_t s, int button_id) {
    switch (s) {
    case APP_STATE_MAIN_MENU:
        return handle_main_menu_button(button_id);
    case APP_STATE_RESULTS:
        return ui_wifi_scanner_handle_button(button_id);
    case APP_STATE_BANDS:
        return ui_wifi_bands_handle_button(button_id);
    case APP_STATE_SYSINFO:
        return ui_sysinfo_handle_button(button_id);
    case APP_STATE_REBOOT:
        return ui_reboot_handle_button(button_id);
    case APP_STATE_DETAIL:
        return ui_detail_handle_button(button_id);
    case APP_STATE_SCANNING:
    default:
        // Ignore input while the scan is running.
        return s;
    }
}

static void handle_button(int button_id) {
    app_state_t prev = state;
    state = dispatch_button(state, button_id);
    if (state != prev) {
        redraw_state(state);
    }
}

void ui_init(void) {
    menu_init(&main_menu, main_items, sizeof(main_items) / sizeof(main_items[0]));
    ui_wifi_bands_init();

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
