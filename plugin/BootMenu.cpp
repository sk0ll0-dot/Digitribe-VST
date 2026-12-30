// SPDX-License-Identifier: AGPL-3.0-or-later
#include "BootMenu.h"

// The font in cpu/lib/UGUI: 14 header bytes, then 8 rows per character,
// bit n of a row = column n.
extern "C" const unsigned char FONT_6X8[];

void drawText(Frame &frame, int x, int y, const char *text, bool inverse) {
    for (; *text; text++, x += 6) {
        const unsigned char *glyph = FONT_6X8 + 14 + 8 * (unsigned char)*text;
        for (int row = 0; row < 8; row++)
            for (int column = 0; column < 6; column++) {
                const int px = x + column, py = y + row;
                if (px < 0 || px > 127 || py < 0 || py > 63) continue;
                const bool lit = (((glyph[row] >> column) & 1) != 0) != inverse;
                auto &byte = frame[(std::size_t)(px + 128 * (py / 8))];
                const auto bit = (uint8_t)(1 << (py % 8));
                byte = lit ? (uint8_t)(byte & ~bit) : (uint8_t)(byte | bit);
            }
    }
}

void BootMenu::turn(int direction) {
    selected = (selected + (direction > 0 ? 1 : count - 1)) % count;
    notYet = false;
}

bool BootMenu::press() {
    notYet = selected != 0;
    return !notYet;
}

void BootMenu::draw(Frame &frame) const {
    static const char *const names[count] = {"DIGITRIBE", "GAMES", "VJ", "TOUCH FX",
                                             "APP 05", "APP 06", "APP 07", "APP 08"};
    frame.fill(0xff);  // all dark
    drawText(frame, 4, 8, "KNOB:PICK   PLAY:OK");
    for (int i = 0; i < count; i++) {
        const int x = i % 2 ? 68 : 1, y = 19 + 9 * (i / 2);
        const char number[] = {char('1' + i), 0};
        drawText(frame, x, y, number, i == selected);
        drawText(frame, x + 6, y, " ");
        drawText(frame, x + 8, y, names[i]);
    }
    if (notYet) drawText(frame, 46, 56, "NOT YET");
}
