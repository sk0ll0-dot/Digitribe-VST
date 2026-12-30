// SPDX-License-Identifier: AGPL-3.0-or-later
// The boot menu, drawn like the loader's (screens/BootMenu-knob.png).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

// Same format as dt_screen: 128x64, 8 pages, a CLEAR bit is lit.
using Frame = std::array<uint8_t, 1024>;

// Writes with the firmware's 6x8 font. `inverse` swaps lit and dark.
void drawText(Frame &frame, int x, int y, const char *text, bool inverse = false);

struct BootMenu {
    static constexpr int count = 8;
    int selected = 0;     // 0 = DIGITRIBE
    bool notYet = false;  // PLAY was pressed on an app that is not ported

    void turn(int direction);
    bool press();  // true: start Digitribe
    void draw(Frame &frame) const;
};
