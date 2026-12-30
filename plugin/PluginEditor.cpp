// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"

namespace {
constexpr int width = 984, height = 600;
constexpr unsigned playButton = 2;

// Knob ids from monosynth.c. 1, 9, 7 and 11 are the machine's "spare" pots:
// IFX EDIT (A/B fader), pan, swing and chance.
struct KnobSpec { const char *name; uint8_t id; int column, row; };
constexpr KnobSpec knobSpecs[] = {
    {"LEVEL", 0, 0, 0},    {"PITCH", 2, 1, 0},     {"PAN", 9, 2, 0},
    {"ATTACK", 6, 0, 1},   {"DECAY", 8, 1, 1},     {"IFX EDIT", 1, 2, 1},
    {"RESO", 3, 0, 2},     {"EG INT", 4, 1, 2},    {"SWING", 7, 2, 2},
    {"MOD SPD", 10, 0, 3}, {"MOD DEPTH", 5, 1, 3}, {"CHANCE", 11, 2, 3}};

struct DialSpec { const char *name; uint8_t id; int column, row; };
constexpr DialSpec dialSpecs[] = {{"VALUE", 0, 0, 0}, {"OSC", 1, 1, 0}, {"CUTOFF", 2, 0, 1}, {"MOD", 3, 1, 1}};

// Button ids and functions from btn_default in monosynth.c; led = t_led_index,
// -1 = no light. Laid out in rows of buttons under the screen.
struct ButtonSpec { const char *name; uint8_t id; int led, column, row; };
constexpr ButtonSpec buttonSpecs[] = {
    {"MENU", 9, 0x07, 0, 0},    {"SHIFT", 10, 0x0a, 1, 0},   {"EXIT", 13, 0x08, 2, 0},
    {"BACK", 8, 0x05, 3, 0},    {"FORWARD", 12, 0x06, 4, 0}, {"WRITE", 14, 0x0b, 5, 0},
    {"PAGE -", 11, -1, 6, 0},   {"PAGE +", 15, -1, 7, 0},    {"STEP JUMP", 25, 0x26, 8, 0},
    {"NOTE -", 4, -1, 9, 0},    {"NOTE +", 5, -1, 10, 0},    {"ERASE", 17, 0x21, 11, 0},
    {"IFX ON", 33, 0x11, 0, 1}, {"MFX", 6, 0x1c, 1, 1},      {"HOLD", 7, 0x1d, 2, 1},
    {"AMP EG", 32, 0x10, 3, 1}, {"LPF", 18, 0x0c, 4, 1},     {"HPF", 20, 0x0d, 5, 1},
    {"BPF", 22, 0x0e, 6, 1},    {"FX INSERT", 28, -1, 7, 1}, {"FX ECHO", 29, -1, 8, 1},
    {"CHANCE ON", 30, -1, 9, 1}, {"FX TYPE", 31, -1, 10, 1},
    {"REC", 0, 0x12, 0, 2},     {"STOP", 1, 0x13, 1, 2},     {"PLAY", 2, 0x09, 2, 2},
    {"TAP", 3, 0x14, 3, 2},     {"TRIGGER", 19, 0x22, 5, 2}, {"SEQUENCER", 21, 0x23, 6, 2},
    {"KEYBOARD", 23, 0x24, 7, 2}, {"PART MUTE", 16, 0x20, 8, 2}, {"PATTERN SET", 27, 0x27, 9, 2}};

const juce::Colour body{0xff1b1b1e}, ink{0xffb9b9bf};
}  // namespace

template <class T> T *DigitribeEditor::add(std::unique_ptr<T> control, juce::Rectangle<int> place) {
    T *raw = control.get();
    addAndMakeVisible(*raw);
    places.push_back(place);
    controls.push_back(std::move(control));
    return raw;
}

DigitribeEditor::DigitribeEditor(DigitribeProcessor &p) : AudioProcessorEditor(p), plugin(p) {
    shown.fill(0xff);
    for (const auto &k : knobSpecs) {
        // Level, pitch and pan on the left, the rest on the right of the screen.
        const juce::Rectangle<int> at{704 + 90 * k.column, 34 + 66 * k.row, 60, 46};
        add(std::make_unique<Knob>(k.name, [this, id = k.id](int v) { handle({Event::knob, id, v}); }), at);
    }
    for (const auto &d : dialSpecs)
        add(std::make_unique<Dial>(d.name, [this, id = d.id](int v) { handle({Event::encoder, id, v}); }),
            {40 + 120 * d.column, 56 + 100 * d.row, 72, 72});
    for (const auto &b : buttonSpecs) {
        auto *key = add(std::make_unique<Key>(b.name, [this, id = b.id](bool down) {
            handle({Event::button, id, 0, down});
        }), {18 + 79 * b.column, 312 + 46 * b.row, 75, 40});
        if (b.led >= 0) buttonLights.push_back({key, b.led});
    }
    for (int i = 0; i < 16; i++)
        padKeys[(size_t)i] = add(std::make_unique<Key>(juce::String(i + 1), [this, i](bool down) {
            handle({Event::pad, (uint8_t)i, 100, down});
        }), {18 + 59 * i + (i / 4) * 4, 480, 55, 90});
    setSize(width, height);
    refresh();
    startTimerHz(30);
}

DigitribeEditor::~DigitribeEditor() {
    stopTimer();
    controls.clear();  // lets go of anything held, while we can still report it
}

void DigitribeEditor::handle(const Event &event) {
    if (plugin.booted) { plugin.post(event); return; }
    // Boot menu: any dial or knob picks, PLAY confirms. Releases still go through,
    // so that nothing stays held after "Boot Electribe".
    if (event.type == Event::encoder) menu.turn(event.value);
    else if (event.type == Event::button && event.index == playButton && event.down) {
        if (menu.press()) plugin.booted = true;
    } else if ((event.type == Event::button || event.type == Event::pad) && !event.down) {
        plugin.post(event);
    }
    refresh();
}

void DigitribeEditor::mouseDown(const juce::MouseEvent &event) { clickScreen(event.getPosition()); }

// The firmware draws part p as a 16x16 square at x = (p % 8) * 16 and
// y = 11 + (p / 8) * 17 on its 128x64 screen (paint() in monosynth.c).
void DigitribeEditor::clickScreen(juce::Point<int> at) {
    if (!screenArea().contains(at)) return;
    const int x = (at.x - screenArea().getX()) * 128 / screenArea().getWidth();
    const int y = (at.y - screenArea().getY()) * 64 / screenArea().getHeight();
    if (y < 11 || y >= 11 + 2 * 17) return;
    handle({Event::part, (uint8_t)(x / 16 + 8 * ((y - 11) / 17))});
}

void DigitribeEditor::refresh() {
    Screen screen;
    const bool owns = plugin.snapshot(screen);
    Frame next;
    unsigned light = 6;  // cyan, the machine's default
    if (!owns) {
        next.fill(0xff);
        drawText(next, 13, 20, "ALREADY RUNNING");
        drawText(next, 7, 36, "Only one Digitribe");
        drawText(next, 22, 46, "can play.");
    } else if (!plugin.booted) {
        menu.draw(next);
        light = 3;  // the loader's yellow
    } else {
        next = screen.pixels;
        light = screen.backlight;
    }

    const bool lights = owns && plugin.booted;
    for (const auto &l : buttonLights)
        l.key->setLight(juce::Colour(lights && screen.leds[(size_t)l.led] ? 0xff2f7de0 : 0xff2b2b2e));
    for (int i = 0; i < 16; i++) {
        const bool red = lights && screen.leds[(size_t)(0x2c + 2 * i)], blue = lights && screen.leds[(size_t)(0x2d + 2 * i)];
        padKeys[(size_t)i]->setLight(juce::Colour(red && blue ? 0xffb04ad0 : red ? 0xffd8333f
                                                  : blue ? 0xff2f6ce0 : 0xff3a3a3f));
    }

    if (next == shown && light == backlight) return;
    shown = next;
    backlight = light;
    repaint(screenArea());
}

void DigitribeEditor::paint(juce::Graphics &g) {
    g.fillAll(body);

    const juce::Colour on(backlight & 1 ? 255 : 30, backlight & 2 ? 230 : 30, backlight & 4 ? 230 : 0);
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 128; x++)
            image.setPixelAt(x, y, (shown[(size_t)(x + 128 * (y / 8))] >> (y % 8)) & 1
                                       ? on.withMultipliedBrightness(0.12f) : on);
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(screenArea().expanded(10).toFloat(), 8);
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);  // keeps the pixels square
    g.drawImage(image, screenArea().toFloat());

    g.setColour(ink);
    g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
    g.drawText("DIGITRIBE", screenArea().getX(), 250, screenArea().getWidth(), 28, juce::Justification::centred);
    g.setFont(11.0f);
    g.drawText("right-click a button or pad to keep it held", screenArea().getX(), 278,
               screenArea().getWidth(), 14, juce::Justification::centred);
    for (size_t i = 0; i < controls.size(); i++)
        if (dynamic_cast<Key *>(controls[i].get()) == nullptr)
            g.drawText(controls[i]->getName(), places[i].getX() - 14, places[i].getBottom(),
                       places[i].getWidth() + 28, 14, juce::Justification::centred);
}

void DigitribeEditor::resized() {
    for (size_t i = 0; i < controls.size(); i++) controls[i]->setBounds(places[i]);
}
