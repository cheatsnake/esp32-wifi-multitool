#include "ui_detail.h"

#include <stdbool.h>
#include <stdio.h>

#include "buttons.h"
#include "display.h"
#include "menu.h"
#include "ui_widgets.h"

// Detail pages reuse the menu grid: 5 rows of 12 px, 2 px margin.
#define DETAIL_VISIBLE_ROWS MENU_VISIBLE_ROWS
#define DETAIL_ROW_HEIGHT DISPLAY_ROW_HEIGHT
#define DETAIL_TOP_MARGIN DISPLAY_TOP_MARGIN
// 128 px / 6 px per char = 21 chars; x=2 makes the widest line end at 128.
#define DETAIL_TEXT_INSET_X 2
#define DETAIL_TEXT_INSET_Y DISPLAY_TEXT_INSET_Y

// Text page content (AP details, channel details or a short message), shown
// in a scroll window.
static char detail_lines[WIFI_SCANNER_MAX_LINES][WIFI_SCANNER_LINE_LEN];
// Optional RSSI per line; a negative value draws signal bars in the right
// corner of that row. 0 means plain text.
static int detail_rssi[WIFI_SCANNER_MAX_LINES];
static int detail_line_count;
static int detail_top;
static app_state_t detail_return_state;

static void draw_detail(void) {
    display_clear();

    for (int row = 0; row < DETAIL_VISIBLE_ROWS; row++) {
        int index = detail_top + row;
        if (index >= detail_line_count) {
            break;
        }

        int y = DETAIL_TOP_MARGIN + row * DETAIL_ROW_HEIGHT;
        display_draw_string(DETAIL_TEXT_INSET_X, y + DETAIL_TEXT_INSET_Y, detail_lines[index]);

        if (detail_rssi[index] < 0) {
            ui_draw_rssi_bars(detail_rssi[index], UI_SIGNAL_ICON_X, y);
        }
    }

    display_present();
}

void ui_detail_show(char lines[][WIFI_SCANNER_LINE_LEN], const int *rssi,
                    int count, app_state_t return_state) {
    if (count > WIFI_SCANNER_MAX_LINES) {
        count = WIFI_SCANNER_MAX_LINES;
    }
    detail_line_count = count;
    for (int i = 0; i < count; i++) {
        snprintf(detail_lines[i], WIFI_SCANNER_LINE_LEN, "%s", lines[i]);
        detail_rssi[i] = rssi != NULL ? rssi[i] : 0;
    }
    detail_top = 0;
    detail_return_state = return_state;
    draw_detail();
}

void ui_detail_show_message(const char *line1, const char *line2,
                            app_state_t return_state) {
    char lines[2][WIFI_SCANNER_LINE_LEN];
    int count = 0;
    snprintf(lines[count++], WIFI_SCANNER_LINE_LEN, "%s", line1);
    if (line2 != NULL) {
        snprintf(lines[count++], WIFI_SCANNER_LINE_LEN, "%s", line2);
    }
    ui_detail_show(lines, NULL, count, return_state);
}

void ui_detail_redraw(void) {
    draw_detail();
}

static bool detail_scroll(int delta) {
    int max_top = detail_line_count > DETAIL_VISIBLE_ROWS
                      ? detail_line_count - DETAIL_VISIBLE_ROWS
                      : 0;
    int next = detail_top + delta;
    if (next < 0 || next > max_top) {
        return false;
    }
    detail_top = next;
    return true;
}

app_state_t ui_detail_handle_button(int button_id) {
    switch (button_id) {
    case BUTTON_ID_1:
        if (detail_scroll(-1)) {
            draw_detail();
        }
        break;
    case BUTTON_ID_2:
        if (detail_scroll(1)) {
            draw_detail();
        }
        break;
    case BUTTON_ID_3:
        // On the AP info page reached from the signal graph this spins back
        // to the graph; on other detail pages it is a second way out.
        return detail_return_state;
    case BUTTON_ID_4:
        return detail_return_state;
    default:
        break;
    }
    return APP_STATE_DETAIL;
}
