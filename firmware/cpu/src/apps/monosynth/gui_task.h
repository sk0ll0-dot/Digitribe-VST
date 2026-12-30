// SPDX-License-Identifier: AGPL-3.0-or-later
// Digitribe 51 display layer. Replaces the uGUI console of Freetribe.
#ifndef GUI_TASK_H
#define GUI_TASK_H
#include <stdbool.h>
#include <stdint.h>
void gui_task(void);
void gui_print(uint8_t pos_x, uint8_t pos_y, char *text);
void gui_post(const char *text);
void gui_post_param(const char *label, unsigned value);
// Drawing primitives, origin top left, 128 x 64.
void gfx_clear(void);
void gfx_pixel(int x, int y, int on);
void gfx_fill(int x, int y, int w, int h, int on);
void gfx_frame(int x, int y, int w, int h);
int gfx_text(int x, int y, const char *s, int on);
int gfx_text2(int x, int y, const char *s);
void gfx_icon(int x, int y, const uint8_t *rows, int on);
void gfx_digits(int x, int y, unsigned n, int on);
extern char gui_status[22];
extern char gui_meter[22];
extern volatile unsigned gui_dirty;
#endif
