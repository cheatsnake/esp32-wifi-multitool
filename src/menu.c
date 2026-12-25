#include "menu.h"

#include "display.h"

// 64 px / 5 rows = 12 px per row; 5 * 12 = 60 px, 2 px margin top/bottom.
#define ROW_HEIGHT 12
#define TOP_MARGIN 2
#define TEXT_INSET_X 4
#define TEXT_INSET_Y 2
#define SCREEN_WIDTH 128

void menu_init(menu_t *m, const char **items, int count) {
    m->items = items;
    m->count = count;
    m->selected = 0;
    m->top = 0;
}

static void menu_clamp_window(menu_t *m) {
    if (m->selected < m->top) {
        m->top = m->selected;
    }
    if (m->selected >= m->top + MENU_VISIBLE_ROWS) {
        m->top = m->selected - MENU_VISIBLE_ROWS + 1;
    }
}

bool menu_up(menu_t *m) {
    if (m->selected <= 0) {
        return false;
    }
    m->selected--;
    menu_clamp_window(m);
    return true;
}

bool menu_down(menu_t *m) {
    if (m->selected >= m->count - 1) {
        return false;
    }
    m->selected++;
    menu_clamp_window(m);
    return true;
}

int menu_selected(const menu_t *m) {
    return m->selected;
}

void menu_draw(const menu_t *m) {
    display_clear();

    for (int row = 0; row < MENU_VISIBLE_ROWS; row++) {
        int index = m->top + row;
        if (index >= m->count) {
            break;
        }

        int y = TOP_MARGIN + row * ROW_HEIGHT;

        if (index == m->selected) {
            display_draw_rect(0, y, SCREEN_WIDTH, ROW_HEIGHT);
        }

        display_draw_string(TEXT_INSET_X, y + TEXT_INSET_Y, m->items[index]);
    }

    display_present();
}
