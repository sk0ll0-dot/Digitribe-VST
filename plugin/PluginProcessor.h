// SPDX-License-Identifier: AGPL-3.0-or-later
// Digitribe as a plugin: host transport, MIDI, state and sample rate around the
// core in dt.h. The core lives in globals, so one instance per process owns it.
#pragma once

#include <array>
#include <atomic>
#include <bitset>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include "dt.h"

// One movement on the panel. Ids are those of dt.h.
struct Event {
    enum Type : uint8_t { knob, encoder, button, pad, part };
    Type type;
    uint8_t index;
    int value;          // knob 0..255, encoder +1/-1, pad velocity 1..127
    bool down = false;  // button and pad
};

// What the machine shows. Layout as in dt_screen and dt_led.
struct Screen {
    std::array<uint8_t, 1024> pixels;  // a CLEAR bit is lit
    std::array<uint8_t, DT_LEDS> leds;
    uint8_t backlight;                 // red | green << 1 | blue << 2
};

class DigitribeProcessor : public juce::AudioProcessor {
public:
    DigitribeProcessor();
    ~DigitribeProcessor() override;

    // For the editor. All three from the message thread only.
    void post(const Event &event);   // takes effect in the next audio block
    bool snapshot(Screen &screen);   // false: another instance owns the core
    // Takes the core if it is free: true = this instance plays. Slow the first time.
    bool claim();

    void prepareToPlay(double rate, int maxBlock) override;
    void releaseResources() override { silence = true; }
    void reset() override { silence = true; }
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    void processBlockBypassed(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *data, int size) override;

    bool isBusesLayoutSupported(const BusesLayout &) const override;
    const juce::String getName() const override { return "Digitribe"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    // The sequencer plays without any input: the host must not put it to sleep.
    double getTailLengthSeconds() const override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String &) override {}
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    // Past the boot menu? Kept here so that reopening the editor does not reboot.
    std::atomic<bool> booted{false};

private:
    bool owns() const { return owner.load(std::memory_order_acquire) == this; }

    // From here on: audio thread, or any thread that holds getCallbackLock().
    void applyEvents();
    void releaseControls();
    void settle();
    void publish();
    bool loadState(const std::vector<uint8_t> &);

    void readHost(int samples);
    int transport(int at, int samples);  // sends what is due, returns when to call again
    void restart(double ppq);
    void render(float *left, float *right, int samples);

    static std::atomic<DigitribeProcessor *> owner;

    // Editor to audio thread.
    juce::AbstractFifo fifo{1024};
    std::array<Event, 1024> events;
    std::bitset<256> buttonsDown;
    std::bitset<16> padsDown;

    // Audio thread to editor: written to `back`, swapped with `middle`, read from `front`.
    static constexpr int fresh = 4;  // flag in `middle`: not read yet
    std::array<Screen, 3> screens{};
    std::atomic<int> middle{1};
    int back = 0, front = 2;
    int framesSincePublish = 0;

    // Resampler. `position` repeats the interpolators' own count, so that
    // exactly the engine frames they are going to use are rendered.
    static constexpr int chunk = 512;
    juce::LagrangeInterpolator resampler[2];
    double ratio = 1, position = 1;
    float engine[2][chunk], host[2][chunk];

    // Host transport. Clocks are counted in 1/24 quarter notes from PPQ 0.
    double sampleRate = DT_SAMPLE_RATE;
    bool playing = false, started = false, mustRestart = false;
    double bpm = 120;
    int sentTempo = -1;
    double expectedPpq = 0;            // where the next block begins if nothing jumps
    double basePpq = 0, baseSample = 0;  // a point of the current block
    double loopStart = 0, loopEnd = 0;
    bool looping = false;
    juce::int64 nextClock = 0;
    int framesSinceClock = 0;

    std::atomic<bool> silence{false};
    // The project of an instance that does not own the core, so that saving the
    // DAW project does not lose it.
    std::vector<uint8_t> stored;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DigitribeProcessor)
};
