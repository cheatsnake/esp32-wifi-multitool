#include "ui.h"

#include "buttons.h"
#include "display.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "menu.h"
#include "settings.h"
#include "ui_detail.h"
#include "ui_internal.h"
#include "ui_reboot.h"
#include "ui_rssi_graph.h"
#include "ui_settings.h"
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

// Screen blanking: time of the last user event (press or release) and whether
// the panel is currently blanked by the inactivity timeout.
static int64_t last_activity_us;
static bool screen_blanked;

static void draw_scanning(void) {
    display_clear();
    display_draw_string(4, 26, "Scanning WiFi...");
    display_present();
}

// Redraw whichever screen is active, from its current state (preserves
// selection/scroll). Used on state changes and to wake from screen blanking.
static void redraw_state(app_state_t s) {
    switch (s) {
    case APP_STATE_MAIN_MENU:
        menu_draw(&main_menu);
        break;
    case APP_STATE_SCANNING:
        draw_scanning();
        break;
    case APP_STATE_RESULTS:
        ui_wifi_scanner_redraw();
        break;
    case APP_STATE_BANDS:
        ui_wifi_bands_redraw();
        break;
    case APP_STATE_SYSINFO:
        ui_sysinfo_redraw();
        break;
    case APP_STATE_REBOOT:
        ui_reboot_redraw();
        break;
    case APP_STATE_SETTINGS:
        ui_settings_redraw();
        break;
    case APP_STATE_RSSI_GRAPH:
        ui_rssi_graph_redraw();
        break;
    case APP_STATE_DETAIL:
    default:
        ui_detail_redraw();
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
        } else if (selected == 3) {
            ui_settings_show();
            return APP_STATE_SETTINGS;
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
    case APP_STATE_SETTINGS:
        return ui_settings_handle_button(button_id);
    case APP_STATE_RSSI_GRAPH:
        return ui_rssi_graph_handle_button(button_id);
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

    last_activity_us = esp_timer_get_time();
    screen_blanked = false;
    state = APP_STATE_MAIN_MENU;
    menu_draw(&main_menu);
}

void ui_handle_event(const event_t *ev) {
    // Any event keeps the screen awake; scan completion also wakes a blanked
    // screen because the result screen draws itself.
    last_activity_us = esp_timer_get_time();

    switch (ev->type) {
    case EVENT_WIFI_SCAN_DONE:
        screen_blanked = false;
        handle_scan_done(ev->data.scan.ap_count);
        break;
    case EVENT_WIFI_RSSI_SAMPLE:
        // Recorded whichever screen is active; the graph keeps filling even
        // while the AP detail page is shown.
        ui_rssi_graph_add_sample(ev->data.rssi_sample.rssi,
                                 ev->data.rssi_sample.found);
        if (state == APP_STATE_RSSI_GRAPH) {
            ui_rssi_graph_redraw();
        }
        break;
    case EVENT_BUTTON_PRESSED:
        if (screen_blanked) {
            // The press that wakes the screen is consumed.
            screen_blanked = false;
            redraw_state(state);
            break;
        }
        handle_button(ev->data.button.button_id);
        break;
    default:
        break;
    }
}

void ui_tick(void) {
    if (screen_blanked) {
        return;
    }
    uint32_t timeout_ms = settings_timeout_ms(settings_get()->timeout);
    int64_t idle_us = esp_timer_get_time() - last_activity_us;
    if (idle_us < (int64_t)timeout_ms * 1000) {
        return;
    }

    // Blank the panel pixels (the driver has no display-off command) so a
    // static menu does not burn into the OLED.
    screen_blanked = true;
    ESP_LOGI(TAG, "screen timeout, blanking");
    display_clear();
    display_present();
}
