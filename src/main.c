#include "board.h"
#include "buttons.h"
#include "display.h"
#include "event_bus.h"
#include "settings.h"
#include "ui/ui.h"
#include "wifi_scanner.h"

// Poll period for the event loop so the UI can blank the screen after the
// configured inactivity timeout even when no events arrive.
#define UI_POLL_INTERVAL_MS 250

void app_main(void) {
    event_bus_init();
    board_init();
    buttons_init();
    display_init();
    settings_init();
    wifi_scanner_init();
    ui_init();

    for (;;) {
        event_t ev;
        if (event_bus_wait(&ev, UI_POLL_INTERVAL_MS)) {
            ui_handle_event(&ev);
        } else {
            ui_tick();
        }
    }
}
