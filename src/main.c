#include <stdio.h>
#include "esp_log.h"
#include "buttons.h"
#include "display.h"
#include "event_bus.h"

static const char *TAG = "main";

void app_main(void) {
    event_bus_init();
    buttons_init();
    display_init();

    for (;;) {
        event_t ev;
        if (!event_bus_wait(&ev, EVENT_WAIT_FOREVER)) {
            continue;
        }

        switch (ev.type) {
        case EVENT_BUTTON_PRESSED:
        case EVENT_BUTTON_RELEASED: {
            bool pressed = (ev.type == EVENT_BUTTON_PRESSED);
            const char *name = ev.data.button.name;
            ESP_LOGI(TAG, "%s %s", name, pressed ? "pressed" : "released");

            display_draw_text(pressed ? name : "-");
            break;
        }
        default:
            break;
        }
    }
}
