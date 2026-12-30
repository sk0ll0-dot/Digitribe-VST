// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Panel.h"

Knob::Knob(const juce::String &name, std::function<void(int)> changed)
    : juce::Slider(juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox) {
    setName(name);
    setRange(0, 255, 1);
    setValue(128, juce::dontSendNotification);
    onValueChange = [this, changed] { changed((int)getValue()); };
}

void Knob::paint(juce::Graphics &g) {
    const auto b = getLocalBounds().toFloat();
    const float size = juce::jmin(b.getWidth(), b.getHeight()) - 4;
    const auto r = b.withSizeKeepingCentre(size, size);
    g.setColour(juce::Colour(0xff0d0d0f));
    g.fillEllipse(r);
    g.setColour(juce::Colour(0xff77777c));
    g.drawEllipse(r, 1.5f);
    // 300 degrees of travel, centred at twelve o'clock.
    const float angle = ((float)getValue() / 255 - 0.5f) * juce::MathConstants<float>::pi * 5 / 3;
    g.setColour(juce::Colours::white);
    g.drawLine({r.getCentre(), r.getCentre().getPointOnCircumference(size * 0.45f, angle)}, 2.5f);
}

Dial::Dial(const juce::String &name, std::function<void(int)> c) : clicked(std::move(c)) { setName(name); }

void Dial::paint(juce::Graphics &g) {
    const auto r = getLocalBounds().toFloat().reduced(3);
    g.setColour(juce::Colour(0xff0d0d0f));
    g.fillEllipse(r);
    g.setColour(juce::Colour(0xff77777c));
    g.drawEllipse(r, 2);
    const float a = (float)angle * juce::MathConstants<float>::pi / 12;
    const auto tip = r.getCentre().getPointOnCircumference(r.getWidth() * 0.36f, a);
    g.fillEllipse(juce::Rectangle<float>(6, 6).withCentre(tip));
}

void Dial::step(int direction) {
    angle += direction;
    clicked(direction);
    repaint();
}

void Dial::mouseDrag(const juce::MouseEvent &e) {
    constexpr int pixelsPerClick = 8;
    const int now = -e.getDistanceFromDragStartY() / pixelsPerClick;
    for (; last < now; last++) step(1);
    for (; last > now; last--) step(-1);
}

void Dial::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &wheel) {
    if (wheel.deltaY != 0) step(wheel.deltaY > 0 ? 1 : -1);
}

Key::Key(const juce::String &name, std::function<void(bool)> c) : changed(std::move(c)) { setName(name); }

void Key::setLight(juce::Colour colour) {
    if (colour == light) return;
    light = colour;
    repaint();
}

void Key::set(bool d) {
    if (d == down) return;
    down = d;
    if (!down) latched = false;
    changed(down);
    repaint();
}

void Key::mouseDown(const juce::MouseEvent &e) {
    if (latched) { set(false); return; }
    set(true);
    latched = e.mods.isPopupMenu();
}

void Key::mouseUp(const juce::MouseEvent &) {
    if (!latched) set(false);
}

void Key::paint(juce::Graphics &g) {
    const auto r = getLocalBounds().toFloat().reduced(2);
    g.setColour(light);
    g.fillRoundedRectangle(r, 4);
    g.setColour(down ? juce::Colours::white : juce::Colour(0xff58585e));
    g.drawRoundedRectangle(r, 4, down ? 2.5f : 1);
    g.setColour(light.getBrightness() > 0.6f ? juce::Colours::black : juce::Colours::white);
    g.setFont(11.0f);
    g.drawFittedText(getName(), getLocalBounds().reduced(3), juce::Justification::centred, 2);
}
