#pragma once

#include <stdbool.h>

// Number of menu rows that fit on the 128x64 display.
#define MENU_VISIBLE_ROWS 5

typedef struct {
    const char **items; // item labels
    int count;          // total number of items
    int selected;       // index of the active item
    int top;            // index of the first visible item (scroll window)
} menu_t;

// Initialize the menu with the given items; first item is selected.
void menu_init(menu_t *m, const char **items, int count);

// Move selection up/down, scrolling the window when needed.
// Return false if already at the first/last item.
bool menu_up(menu_t *m);
bool menu_down(menu_t *m);

// Index of the currently selected item.
int menu_selected(const menu_t *m);

// Redraw the whole menu on the display.
void menu_draw(const menu_t *m);
