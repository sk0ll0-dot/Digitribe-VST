// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <limits>

std::atomic<DigitribeProcessor *> DigitribeProcessor::owner{nullptr};

namespace {
constexpr int clocksPerQuarter = 24, clocksPerStep = 6;
// The core stops after 500 ms without a clock.
constexpr int clockTimeout = DT_SAMPLE_RATE * 45 / 100;
constexpr int publishInterval = DT_SAMPLE_RATE / 100;
constexpr unsigned knobs = 0x11, pads = 16, exitButton = 13;

void allNotesOff() { dt_midi(0xB0, 123, 0); }
} // namespace

DigitribeProcessor::DigitribeProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo())) {
    claim();
}

DigitribeProcessor::~DigitribeProcessor() {
    const juce::ScopedLock lock(getCallbackLock());
    if (!owns()) return;
    releaseControls();
    dt_sync_stop();
    owner.store(nullptr, std::memory_order_release);
}

/*----- Who owns the core ----------------------------------------------*/

bool DigitribeProcessor::claim() {
    // Saved right after the first boot. Guarded by owning the core.
    static std::vector<uint8_t> newProject;

    const juce::ScopedLock lock(getCallbackLock());
    if (owns()) return true;
    DigitribeProcessor *nobody = nullptr;
    if (!owner.compare_exchange_strong(nobody, this)) return false;

    if (newProject.empty()) {
        dt_init();
        newProject.resize(DT_STATE_BYTES);
        newProject.resize(dt_state_save(newProject.data(), newProject.size()));
    } else {
        // The core boots once per process. Bring it back to a new project, on
        // the home screen, without the echoes of the previous instance.
        loadState(newProject);
        for (int i = 0; i < 2; i++) {  // submenu, menu
            dt_button(exitButton, 1);
            dt_button(exitButton, 0);
        }
    }
    settle();
    if (!stored.empty()) loadState(stored);
    stored.clear();
    fifo.reset();
    sentTempo = -1;
    playing = started = false;
    publish();
    return true;
}

// Lets the buttons go that the user was holding when the instance was removed.
void DigitribeProcessor::releaseControls() {
    applyEvents();
    for (unsigned i = 0; i < buttonsDown.size(); i++) if (buttonsDown[i]) dt_button(i, 0);
    for (unsigned i = 0; i < padsDown.size(); i++) if (padsDown[i]) dt_pad(i, 0, 0);
    buttonsDown.reset();
    padsDown.reset();
}

// Runs the core until it has drawn its screen and all sound has ended.
void DigitribeProcessor::settle() {
    constexpr int tenth = DT_SAMPLE_RATE / 10;
    for (int quiet = 0, tenths = 0; quiet < 3 && tenths < 200; tenths++) {
        float peak = 0;
        for (int done = 0; done < tenth; done += chunk) {
            const int n = std::min(chunk, tenth - done);
            dt_render(engine[0], engine[1], n);
            for (int i = 0; i < n; i++)
                peak = std::max({peak, std::abs(engine[0][i]), std::abs(engine[1][i])});
        }
        quiet = peak == 0 ? quiet + 1 : 0;
    }
}

/*----- Editor ---------------------------------------------------------*/

void DigitribeProcessor::post(const Event &event) {
    if (!owns()) return;
    if (fifo.getFreeSpace() == 0) {
        // No audio is running to empty it. A lost button-up would leave it held.
        const juce::ScopedLock lock(getCallbackLock());
        applyEvents();
    }
    fifo.write(1).forEach([&](int i) { events[(size_t)i] = event; });
}

void DigitribeProcessor::applyEvents() {
    fifo.read(fifo.getNumReady()).forEach([&](int i) {
        const Event &e = events[(size_t)i];
        switch (e.type) {
        // The app takes higher knob ids for its spare controls and edits chance or swing.
        case Event::knob: if (e.index < knobs) dt_knob(e.index, (unsigned)juce::jlimit(0, 255, e.value)); break;
        case Event::encoder: dt_encoder(e.index, e.value); break;
        case Event::part: dt_select_part(e.index); break;
        case Event::button: buttonsDown[e.index] = e.down; dt_button(e.index, e.down); break;
        case Event::pad:
            if (e.index >= pads) break;
            padsDown[e.index] = e.down;
            dt_pad(e.index, (unsigned)juce::jlimit(1, 127, e.value), e.down);
            break;
        }
    });
}

void DigitribeProcessor::publish() {
    Screen &s = screens[(size_t)back];
    std::copy_n(dt_screen(), s.pixels.size(), s.pixels.begin());
    for (unsigned i = 0; i < DT_LEDS; i++) s.leds[i] = (uint8_t)dt_led(i);
    s.backlight = (uint8_t)dt_backlight();
    if (dt_take_reboot()) booted = false;
    back = middle.exchange(back | fresh, std::memory_order_acq_rel) & ~fresh;
    framesSincePublish = 0;
}

bool DigitribeProcessor::snapshot(Screen &screen) {
    if (!owns()) return false;
    if (middle.load(std::memory_order_relaxed) & fresh)
        front = middle.exchange(front, std::memory_order_acq_rel) & ~fresh;
    screen = screens[(size_t)front];
    return true;
}

/*----- Project --------------------------------------------------------*/

bool DigitribeProcessor::loadState(const std::vector<uint8_t> &state) {
    if (!dt_state_load(state.data(), state.size())) return false;
    // The load stopped the transport and brought its own tempo.
    mustRestart = true;
    sentTempo = -1;
    return true;
}

// Both hold up the audio thread for some milliseconds: see dt.h.
void DigitribeProcessor::getStateInformation(juce::MemoryBlock &out) {
    out.setSize(DT_STATE_BYTES);
    const juce::ScopedLock lock(getCallbackLock());
    if (!owns()) {
        out.replaceAll(stored.data(), stored.size());
        return;
    }
    applyEvents();  // edits that wait for the next block belong to the project
    out.setSize(dt_state_save(static_cast<uint8_t *>(out.getData()), out.getSize()));
}

void DigitribeProcessor::setStateInformation(const void *data, int size) {
    if (data == nullptr || size != DT_STATE_BYTES) return;
    const auto *bytes = static_cast<const uint8_t *>(data);
    std::vector<uint8_t> state(bytes, bytes + size);
    const juce::ScopedLock lock(getCallbackLock());
    booted = true;  // a saved project: no boot menu
    if (owns()) {
        applyEvents();  // older than the load
        loadState(state);
    } else {
        stored = std::move(state);
    }
}

/*----- Audio ----------------------------------------------------------*/

bool DigitribeProcessor::isBusesLayoutSupported(const BusesLayout &layout) const {
    return layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

double DigitribeProcessor::getTailLengthSeconds() const {
    return std::numeric_limits<double>::infinity();
}

void DigitribeProcessor::prepareToPlay(double rate, int) {
    const juce::ScopedLock lock(getCallbackLock());
    claim();  // the instance that had it may be gone by now
    sampleRate = rate >= 1000 ? rate : DT_SAMPLE_RATE;
    ratio = DT_SAMPLE_RATE / sampleRate;
    position = 1;
    for (auto &r : resampler) r.reset();
    setLatencySamples(juce::roundToInt(juce::LagrangeInterpolator::getBaseLatency() / ratio));
    mustRestart = true;
}

void DigitribeProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi) {
    const juce::ScopedNoDenormals noDenormals;
    const int samples = buffer.getNumSamples();
    buffer.clear();
    if (!owns()) return;

    if (silence.exchange(false)) allNotesOff();
    applyEvents();
    if (samples > 0) readHost(samples);

    float *left = buffer.getNumChannels() > 0 ? buffer.getWritePointer(0) : nullptr;
    float *right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    auto message = midi.cbegin();
    for (int at = 0;;) {
        // Transport first: notes at a loop's start belong to the new round.
        int next = at < samples ? transport(at, samples) : samples;
        for (; message != midi.cend(); ++message) {
            const auto m = *message;
            const int due = juce::jlimit(0, std::max(0, samples - 1), m.samplePosition);
            if (due > at) { next = std::min(next, due); break; }
            if (m.numBytes == 3) dt_midi(m.data[0], m.data[1], m.data[2]);
        }
        if (at >= samples) break;
        render(left ? left + at : nullptr, right ? right + at : nullptr, next - at);
        at = next;
    }
    if (framesSincePublish >= publishInterval) publish();
}

// Keeps running, so that note-offs arrive and the sequencer stays in time.
void DigitribeProcessor::processBlockBypassed(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi) {
    processBlock(buffer, midi);
    buffer.clear();
}

void DigitribeProcessor::render(float *left, float *right, int samples) {
    const int most = std::max(1, std::min(chunk, (int)((chunk - 2) / ratio)));
    while (samples > 0) {
        const int n = std::min(samples, most);
        int frames = 0;
        for (int i = 0; i < n; i++) {
            while (position >= 1) { position -= 1; frames++; }
            position += ratio;
        }
        dt_render(engine[0], engine[1], frames);
        framesSinceClock = std::min(framesSinceClock + frames, clockTimeout);
        framesSincePublish += frames;
        for (int c = 0; c < 2; c++) {
            const int used = resampler[c].process(ratio, engine[c], host[c], n);
            jassertquiet(used == frames);
        }
        if (left) { std::copy_n(host[0], n, left); left += n; }
        if (right) { std::copy_n(host[1], n, right); right += n; }
        samples -= n;
    }
}

/*----- Host transport -------------------------------------------------*/

void DigitribeProcessor::readHost(int samples) {
    juce::Optional<juce::AudioPlayHead::PositionInfo> info;
    if (auto *head = getPlayHead()) info = head->getPosition();

    if (info)
        if (auto b = info->getBpm(); b && std::isfinite(*b) && *b >= 1 && *b <= 2000) {
            bpm = *b;
            const int rounded = juce::roundToInt(bpm);
            if (rounded != sentTempo) dt_set_tempo(sentTempo = rounded);
        }

    const bool plays = info && info->getIsPlaying();
    if (!plays) {
        if (playing) {
            dt_sync_stop();
            allNotesOff();
        }
        playing = started = false;
        return;
    }

    double ppq = playing ? expectedPpq : 0;
    if (auto p = info->getPpqPosition(); p && std::isfinite(*p) && std::abs(*p) < 1e9) ppq = *p;
    // Within one clock it is rounding or a tempo ramp inside the last block.
    if (!playing || mustRestart || std::abs(ppq - expectedPpq) > 1.0 / clocksPerQuarter) restart(ppq);
    playing = true;
    mustRestart = false;

    basePpq = ppq;
    baseSample = 0;
    looping = false;
    if (auto loop = info->getLoopPoints(); loop && info->getIsLooping()) {
        loopStart = loop->ppqStart;
        loopEnd = loop->ppqEnd;
        looping = std::isfinite(loopStart) && std::isfinite(loopEnd) &&
                  loopEnd - loopStart > 1.0 / clocksPerQuarter && ppq < loopEnd;
    }

    expectedPpq = ppq + samples * bpm / (60 * sampleRate);
}

// The pattern starts over at the nearest sixteenth. If that has just gone by, its
// clocks are sent at once, so that what follows is on the DAW's grid.
void DigitribeProcessor::restart(double ppq) {
    dt_sync_stop();
    started = false;
    nextClock = clocksPerStep * (juce::int64)std::llround(ppq * clocksPerQuarter / clocksPerStep);
}

int DigitribeProcessor::transport(int at, int samples) {
    if (!playing) return samples;
    const double samplesPerQuarter = 60 * sampleRate / bpm;
    const auto sampleOf = [&](double ppq) {
        return (int)std::llround(juce::jlimit(-1.0, samples + 1.0,
                                              baseSample + (ppq - basePpq) * samplesPerQuarter));
    };
    for (;;) {
        int next = samples;
        if (looping) {
            // Not every DAW ends its block where the loop ends.
            const double end = baseSample + (loopEnd - basePpq) * samplesPerQuarter;
            const int wrap = sampleOf(loopEnd);
            if (wrap <= at) {
                baseSample = end;
                basePpq = loopStart;
                expectedPpq = loopStart + (samples - end) / samplesPerQuarter;
                restart(loopStart);
                continue;
            }
            next = std::min(next, wrap);
        }
        const int due = sampleOf((double)nextClock / clocksPerQuarter);
        if (due > at) return std::min(next, due);
        if (started && framesSinceClock >= clockTimeout) {  // the core has given up waiting
            restart(basePpq + (at - baseSample) / samplesPerQuarter);
            continue;
        }
        if (!started) dt_sync_start();
        started = true;
        dt_sync_clock();
        framesSinceClock = 0;
        nextClock++;
    }
}

juce::AudioProcessorEditor *DigitribeProcessor::createEditor() { return new DigitribeEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new DigitribeProcessor; }
