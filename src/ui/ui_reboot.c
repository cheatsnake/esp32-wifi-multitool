#include "ui_reboot.h"

#include "buttons.h"
#include "display.h"
#include "esp_log.h"
#include "esp_system.h"

static const char *TAG = "ui_reboot";

static void draw_confirm(void) {
    display_clear();
    display_draw_string(4, 16, "Reboot device?");
    display_draw_string(4, 34, "BTN3: yes  BTN4: no");
    display_present();
}

void ui_reboot_show(void) {
    draw_confirm();
}

void ui_reboot_redraw(void) {
    // Draws itself on entry; nothing returns to this state.
}

app_state_t ui_reboot_handle_button(int button_id) {
    switch (button_id) {
    case BUTTON_ID_3:
        ESP_LOGI(TAG, "rebooting");
        display_clear();
        display_draw_string(4, 24, "Rebooting...");
        display_present();
        esp_restart();
        break;
    case BUTTON_ID_4:
        return APP_STATE_MAIN_MENU;
    default:
        break;
    }
    return APP_STATE_REBOOT;
}
