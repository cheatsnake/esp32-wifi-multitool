#include <stdio.h>
#include "esp_log.h"
#include "buttons.h"
#include "display.h"
#include "event_bus.h"
#include "menu.h"

static const char *TAG = "main";

static const char *menu_items[] = {
    "WiFi scanner",
    "Bluetooth scanner",
    "System info",
    "Settings",
    "Reboot",
};

static menu_t menu;

void app_main(void) {
    event_bus_init();
    buttons_init();
    display_init();

    menu_init(&menu, menu_items, sizeof(menu_items) / sizeof(menu_items[0]));
    menu_draw(&menu);

    for (;;) {
        event_t ev;
        if (!event_bus_wait(&ev, EVENT_WAIT_FOREVER)) {
            continue;
        }

        if (ev.type != EVENT_BUTTON_PRESSED) {
            continue;
        }

        switch (ev.data.button.button_id) {
        case BUTTON_ID_1:
            if (menu_up(&menu)) {
                menu_draw(&menu);
            }
            break;
        case BUTTON_ID_2:
            if (menu_down(&menu)) {
                menu_draw(&menu);
            }
            break;
        case BUTTON_ID_3:
            ESP_LOGI(TAG, "selected: %s", menu.items[menu_selected(&menu)]);
            break;
        case BUTTON_ID_4:
            ESP_LOGI(TAG, "back");
            break;
        default:
            break;
        }
    }
}
