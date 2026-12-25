#pragma once

void display_init(void);

// Clear the framebuffer (does not flush to the panel).
void display_clear(void);

// Draw a single line of text using the 5x7 font (scale 1).
void display_draw_string(int x, int y, const char *text);

// Draw a rectangle outline.
void display_draw_rect(int x, int y, int w, int h);

// Flush the framebuffer to the display.
void display_present(void);
