#include "buttons.h"
#include "display.h"
#include "event_bus.h"
#include "ui/ui.h"
#include "wifi_scanner.h"

void app_main(void) {
    event_bus_init();
    buttons_init();
    display_init();
    wifi_scanner_init();
    ui_init();

    for (;;) {
        event_t ev;
        if (!event_bus_wait(&ev, EVENT_WAIT_FOREVER)) {
            continue;
        }
        ui_handle_event(&ev);
    }
}
