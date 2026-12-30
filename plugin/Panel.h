// SPDX-License-Identifier: AGPL-3.0-or-later
// The controls of the panel. Each reports what was done to it through a callback.
#pragma once
#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

// A pot with a position, 0..255. Drag up or down, or use the wheel.
class Knob : public juce::Slider {
public:
    Knob(const juce::String &name, std::function<void(int)> changed);
    void paint(juce::Graphics &) override;
};

// An endless dial: reports single clicks, +1 or -1.
class Dial : public juce::Component {
public:
    Dial(const juce::String &name, std::function<void(int)> clicked);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override { last = 0; }
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;

private:
    void step(int direction);
    std::function<void(int)> clicked;
    int last = 0, angle = 0;
};

// A button or a pad. The mouse holds only one thing at a time, so a
// right-click leaves it held down until the next click.
class Key : public juce::Component {
public:
    Key(const juce::String &name, std::function<void(bool)> changed);
    ~Key() override { set(false); }
    void setLight(juce::Colour colour);
    void set(bool down);
    bool isDown() const { return down; }
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;

private:
    std::function<void(bool)> changed;
    juce::Colour light{0xff2b2b2e};
    bool down = false, latched = false;
};
