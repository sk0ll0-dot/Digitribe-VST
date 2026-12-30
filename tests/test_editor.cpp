// SPDX-License-Identifier: AGPL-3.0-or-later
// The panel: boot menu, what reaches the machine, opening and closing.
#include <cstdio>
#include <memory>
#include "PluginEditor.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static void run(DigitribeProcessor &p, int blocks = 100) {
    juce::AudioBuffer<float> buffer(2, 480);
    juce::MidiBuffer midi;
    for (int i = 0; i < blocks; i++) p.processBlock(buffer, midi);
}

static std::unique_ptr<DigitribeEditor> open(DigitribeProcessor &p) {
    return std::unique_ptr<DigitribeEditor>(static_cast<DigitribeEditor *>(p.createEditor()));
}

static void press(DigitribeEditor &e, uint8_t button) {
    e.handle({Event::button, button, 0, true});
    e.handle({Event::button, button, 0, false});
}

int main(int argc, char **argv) {
    const juce::ScopedJuceInitialiser_GUI gui;
    DigitribeProcessor plugin;
    plugin.prepareToPlay(48000, 480);
    run(plugin);

    auto editor = open(plugin);
    CHECK(!plugin.booted);
    const Frame menu = editor->frame();

    // GAMES is not ported: PLAY says so and stays.
    editor->handle({Event::encoder, 0, 1});
    CHECK(editor->bootMenu().selected == 1);
    press(*editor, 2);
    CHECK(!plugin.booted && editor->bootMenu().notYet);
    // Back to DIGITRIBE, wrapping around works too.
    editor->handle({Event::encoder, 0, -1});
    editor->handle({Event::encoder, 0, -1});
    CHECK(editor->bootMenu().selected == BootMenu::count - 1);
    editor->handle({Event::encoder, 0, 1});
    CHECK(editor->bootMenu().selected == 0 && editor->frame() == menu);
    if (argc > 2) {
        juce::File(argv[2]).deleteFile();
        juce::FileOutputStream file{juce::File(argv[2])};
        juce::PNGImageFormat().writeImageToStream(editor->createComponentSnapshot(editor->getLocalBounds()), file);
    }
    press(*editor, 2);
    CHECK(plugin.booted);
    run(plugin);
    editor->refresh();
    CHECK(editor->frame() != menu);

    // Now the panel drives the machine: MENU changes the screen.
    run(plugin, 800);  // the splash and its quote stay up for some seconds
    editor->refresh();
    const Frame home = editor->frame();
    // A click on a part's icon selects it; a click beside the icons does nothing.
    const auto icon = [](int part) {  // middle of the icon, in editor pixels
        return juce::Point<int>(300 + 3 * (16 * (part % 8) + 8), 40 + 3 * (19 + 17 * (part / 8)));
    };
    editor->clickScreen(icon(10));
    run(plugin);
    editor->refresh();
    CHECK(editor->frame() != home);
    const Frame other10 = editor->frame();
    editor->clickScreen({300 + 3 * 8, 40 + 3 * 50});  // the step row
    editor->clickScreen({10, 10});                    // not the screen
    run(plugin);
    editor->refresh();
    CHECK(editor->frame() == other10);
    if (argc > 3) {
        juce::File(argv[3]).deleteFile();
        juce::FileOutputStream file{juce::File(argv[3])};
        juce::PNGImageFormat().writeImageToStream(editor->createComponentSnapshot(editor->getLocalBounds()), file);
    }
    editor->clickScreen(icon(0));
    run(plugin, 800);  // the message "P1 KICK" goes away again
    editor->refresh();
    press(*editor, 9);  // MENU
    run(plugin);
    editor->refresh();
    CHECK(editor->frame() != home);
    press(*editor, 13);  // EXIT
    run(plugin);
    if (argc > 1) {
        editor->refresh();
        juce::File(argv[1]).deleteFile();
        juce::FileOutputStream file{juce::File(argv[1])};
        juce::PNGImageFormat().writeImageToStream(editor->createComponentSnapshot(editor->getLocalBounds()), file);
    }

    for (int i = 0; i < 10; i++) {
        editor.reset();
        editor = open(plugin);
        run(plugin, 2);
        editor->refresh();
        CHECK(plugin.booted);
    }

    // A second instance has no machine to show.
    DigitribeProcessor second;
    auto other = open(second);
    CHECK(other->frame() != editor->frame());
    other->handle({Event::button, 2, 0, true});
    other.reset();
    editor.reset();
    puts("PASS: editor");
    return 0;
}
