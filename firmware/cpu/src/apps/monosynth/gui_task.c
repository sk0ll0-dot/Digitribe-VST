// SPDX-License-Identifier: AGPL-3.0-or-later
// Digitribe 51 display layer. Direct frame buffer drawing, 6x8 font.
// Painting happens only in the main loop, between display page transfers.
#include <stdint.h>
#include <string.h>
#include "gui_task.h"

extern uint8_t *svc_display_frame(void);
extern const unsigned char FONT_6X8[];

char gui_status[22];
char gui_meter[22];
volatile unsigned gui_dirty = 1;

void gui_task(void) {}

void gui_post(const char *text) {
    unsigned i = 0;
    while (text[i] && text[i] != '\n' && i < 21) { gui_status[i] = text[i]; i++; }
    gui_status[i] = 0;
    gui_dirty = 1;
}

void gui_post_param(const char *label, unsigned value) {
    char line[24], digits[6];
    unsigned n = 0, k = 0;
    while (label[n] && n < 15) { line[n] = label[n]; n++; }
    do { digits[k++] = '0' + value % 10; value /= 10; } while (value && k < 5);
    while (k) line[n++] = digits[--k];
    line[n] = 0;
    gui_post(line);
}

// Only the DSP meter line uses positioned text in 51.
void gui_print(uint8_t x, uint8_t y, char *text) {
    (void)x;
    if (y < 55) return;
    unsigned i = 0;
    while (text[i] && i < 21) { gui_meter[i] = text[i]; i++; }
    while (i && gui_meter[i - 1] == ' ') i--;
    gui_meter[i] = 0;
    gui_dirty = 1;
}

void gfx_clear(void) { memset(svc_display_frame(), 0xff, 1024); }

void gfx_pixel(int x, int y, int on) {
    if ((unsigned)x > 127 || (unsigned)y > 63) return;
    uint8_t *b = svc_display_frame() + x + ((y >> 3) << 7);
    if (on) *b &= ~(1u << (y & 7)); else *b |= 1u << (y & 7);
}

void gfx_fill(int x, int y, int w, int h, int on) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) gfx_pixel(x + i, y + j, on);
}

void gfx_frame(int x, int y, int w, int h) {
    for (int i = 0; i < w; i++) { gfx_pixel(x + i, y, 1); gfx_pixel(x + i, y + h - 1, 1); }
    for (int j = 0; j < h; j++) { gfx_pixel(x, y + j, 1); gfx_pixel(x + w - 1, y + j, 1); }
}

// FONT_6X8: 14 header bytes, then 8 row bytes per character, bit n = column n.
static void glyph(int x, int y, unsigned char c, int on, int scale) {
    const unsigned char *g = FONT_6X8 + 14 + 8u * c;
    for (int r = 0; r < 8; r++)
        for (int col = 0; col < 6; col++) {
            int lit = (g[r] >> col) & 1;
            if (scale == 1) gfx_pixel(x + col, y + r, lit ? on : !on);
            else if (lit) gfx_fill(x + 2 * col, y + 2 * r, 2, 2, on);
        }
}

int gfx_text(int x, int y, const char *s, int on) {
    while (*s && x < 128) { glyph(x, y, (unsigned char)*s++, on, 1); x += 6; }
    return x;
}

int gfx_text2(int x, int y, const char *s) {
    while (*s && x < 128) { glyph(x, y, (unsigned char)*s++, 1, 2); x += 12; }
    return x;
}

void gfx_icon(int x, int y, const uint8_t *rows, int on) {
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++)
            if ((rows[r] >> (7 - c)) & 1) gfx_pixel(x + c, y + r, on);
}

// 3x5 digits for part numbers.
static const uint16_t small[10] = {0x7b6f, 0x2c97, 0x73e7, 0x73cf, 0x5bc9, 0x79cf, 0x79ef, 0x7249, 0x7bef, 0x7bcf};
void gfx_digits(int x, int y, unsigned n, int on) {
    char d[3]; int k = 0;
    do { d[k++] = n % 10; n /= 10; } while (n && k < 3);
    while (k--) {
        uint16_t g = small[(int)d[k]];
        for (int i = 0; i < 15; i++) if ((g >> (14 - i)) & 1) gfx_pixel(x + i % 3, y + i / 3, on);
        x += 4;
    }
}
