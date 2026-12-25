#pragma once

#include <stdbool.h>
#include <stddef.h>

// Number of menu rows that fit on the 128x64 display.
#define MENU_VISIBLE_ROWS 5

typedef struct menu menu_t;

// Optional per-row decoration callback, called after the row text is drawn.
// `index` is the item index, `y` the top of the 12 px row.
typedef void (*menu_row_icon_t)(const menu_t *m, int index, int y);

struct menu {
    const char **items;       // item labels
    int count;                // total number of items
    int selected;             // index of the active item
    int top;                  // index of the first visible item (scroll window)
    menu_row_icon_t row_icon; // optional row decoration (may be NULL)
};

// Initialize the menu with the given items; first item is selected.
void menu_init(menu_t *m, const char **items, int count);

// Set an optional per-row decoration callback (NULL to disable).
void menu_set_row_icon(menu_t *m, menu_row_icon_t icon);

// Move selection up/down, scrolling the window when needed.
// Return false if already at the first/last item.
bool menu_up(menu_t *m);
bool menu_down(menu_t *m);

// Index of the currently selected item.
int menu_selected(const menu_t *m);

// Redraw the whole menu on the display.
void menu_draw(const menu_t *m);
