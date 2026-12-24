#include <stdio.h>
#include "esp_log.h"
#include "buttons.h"
#include "display.h"
#include "event_bus.h"

static const char *TAG = "main";

void app_main(void) {
    // Order matters: the bus must exist before any module posts into it.
    event_bus_init();
    buttons_init();
    display_init();

    // Main event loop: the only consumer of the bus.
    for (;;) {
        event_t ev;
        if (!event_bus_wait(&ev, EVENT_WAIT_FOREVER)) {
            continue;
        }

        switch (ev.type) {
        case EVENT_BUTTON_PRESSED:
        case EVENT_BUTTON_RELEASED: {
            bool pressed = (ev.type == EVENT_BUTTON_PRESSED);
            int id = ev.data.button.button_id + 1;
            ESP_LOGI(TAG, "BTN%d %s", id, pressed ? "pressed" : "released");

            char text[24];
            snprintf(text, sizeof(text), "%d", id);
            display_draw_text(pressed ? text : "-");
            break;
        }
        default:
            break;
        }
    }
}
