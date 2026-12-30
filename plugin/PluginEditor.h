// SPDX-License-Identifier: AGPL-3.0-or-later
// The Electribe-style panel around the screen. Before Digitribe is started the
// screen shows the boot menu.
#pragma once
#include <memory>
#include <vector>
#include "BootMenu.h"
#include "Panel.h"
#include "PluginProcessor.h"

class DigitribeEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit DigitribeEditor(DigitribeProcessor &);
    ~DigitribeEditor() override;

    void paint(juce::Graphics &) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent &) override;
    void clickScreen(juce::Point<int> at);  // editor pixels

    // Everything the panel does goes through here.
    void handle(const Event &event);
    void refresh();  // what the timer does: fetch screen and lights
    const Frame &frame() const { return shown; }
    const BootMenu &bootMenu() const { return menu; }

private:
    void timerCallback() override { refresh(); }
    juce::Rectangle<int> screenArea() const { return {300, 40, 384, 192}; }  // 3x of 128x64

    DigitribeProcessor &plugin;
    BootMenu menu;
    Frame shown{};
    unsigned backlight = 6;
    juce::Image image{juce::Image::RGB, 128, 64, true};

    struct LedKey { Key *key; int led; };
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<juce::Rectangle<int>> places;  // of `controls`, same order
    std::vector<LedKey> buttonLights;
    std::array<Key *, 16> padKeys{};

    template <class T> T *add(std::unique_ptr<T> control, juce::Rectangle<int> place);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DigitribeEditor)
};
