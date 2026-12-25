#pragma once

// Shared text grid: 64 px / 5 rows = 12 px per row, 2 px margins.
#define DISPLAY_WIDTH 128
#define DISPLAY_ROW_HEIGHT 12
#define DISPLAY_TOP_MARGIN 2
#define DISPLAY_TEXT_INSET_Y 2

void display_init(void);

// Clear the framebuffer (does not flush to the panel).
void display_clear(void);

// Draw a single line of text using the 5x7 font (scale 1).
void display_draw_string(int x, int y, const char *text);

// Draw a rectangle outline.
void display_draw_rect(int x, int y, int w, int h);

// Draw a filled rectangle.
void display_fill_rect(int x, int y, int w, int h);

// Flush the framebuffer to the display.
void display_present(void);
