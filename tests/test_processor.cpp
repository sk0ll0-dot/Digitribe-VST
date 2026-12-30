// SPDX-License-Identifier: AGPL-3.0-or-later
// The plugin as a DAW sees it: transport, tempo, sample rates, blocks, MIDI,
// project data and more than one instance.
#define _Static_assert static_assert
#include <memory>
#include <thread>
#include "PluginProcessor.h"
#include "state_file.h"

// From the firmware's sequencer and engine.
extern "C" {
unsigned ticks(void);              // 96 per quarter since start
unsigned running(void);
extern unsigned char native_flash[16];  // non-zero for 80 ms after a part is hit
int module_get_param(unsigned short);
}
enum { DSP_BPM = 38 };
enum { STOP_BUTTON = 1, MENU = 9, SHIFT = 10 };

using Bytes = juce::MemoryBlock;
using Range = juce::Range<double>;

// A DAW: moves its playhead and cuts time into blocks.
struct Daw : juce::AudioPlayHead {
    DigitribeProcessor plugin;
    double rate, ppq = 0, bpm = 120;
    int block;
    bool playing = false, looping = false, splitsAtLoop = true, givesPpq = true;
    Range loop;
    juce::MidiBuffer midi;  // for the next block
    std::vector<float> out;

    Daw(double r, int b) : rate(r), block(b) {
        plugin.setPlayHead(this);
        plugin.prepareToPlay(rate, block);
    }
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo p;
        p.setIsPlaying(playing);
        p.setBpm(bpm);
        if (givesPpq) p.setPpqPosition(ppq);
        p.setIsLooping(looping);
        if (looping) p.setLoopPoints(LoopPoints{loop.getStart(), loop.getEnd()});
        return p;
    }
    // One block; returns its peak.
    float process(int n) {
        juce::AudioBuffer<float> buffer(2, n);
        for (int c = 0; c < 2; c++) for (int i = 0; i < n; i++) buffer.setSample(c, i, 9);
        {
            const juce::ScopedLock lock(plugin.getCallbackLock());  // as JUCE's VST3 wrapper
            plugin.processBlock(buffer, midi);
        }
        midi.clear();
        out.insert(out.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + n);
        if (playing) {
            ppq += n * bpm / 60 / rate;
            while (looping && ppq >= loop.getEnd() - 1e-9) ppq -= loop.getLength();
        }
        return buffer.getMagnitude(0, n);
    }
    float run(double seconds) {
        float peak = 0;
        for (long left = std::lround(seconds * rate); left > 0;) {
            int n = (int)std::min<long>(left, block);
            if (playing && looping && splitsAtLoop)
                n = std::max(1, std::min(n, (int)std::ceil((loop.getEnd() - ppq) * 60 / bpm * rate - 1e-6)));
            peak = std::max(peak, process(n));
            left -= n;
        }
        return peak;
    }
    void note(int key, int velocity, int at = 0) {
        midi.addEvent(velocity ? juce::MidiMessage::noteOn(1, key, (juce::uint8)velocity)
                               : juce::MidiMessage::noteOff(1, key), at);
    }
    // Seconds at which something starts to sound after at least 0.3 s of quiet.
    std::vector<double> onsets() const {
        std::vector<double> found;
        const long quiet = std::lround(0.3 * rate);
        long last = -quiet;
        for (long i = 0; i < (long)out.size(); i++)
            if (std::fabs(out[(size_t)i]) > 0.004f) {
                if (i - last >= quiet) found.push_back((double)i / rate);
                last = i;
            }
        return found;
    }
};

static Bytes save(DigitribeProcessor &p) { Bytes b; p.getStateInformation(b); return b; }
static void load(DigitribeProcessor &p, const Bytes &b) { p.setStateInformation(b.getData(), (int)b.getSize()); }
static bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

static Bytes boot;    // what a new instance holds
static Bytes sparse;  // part 1 alone, on step 1 of a 16-step pattern, short

static int makeProjects() {
    DigitribeProcessor p;
    boot = save(p);
    CHECK(boot.getSize() == DT_STATE_BYTES);
    sparse = boot;
    uint8_t *s = (uint8_t *)sparse.getData();
    for (int part = 0; part < 16; part++) {
        uint8_t *at = s + PART1 + part * PART_BYTES;
        at[0] = 16;
        for (int step = 0; step < 128; step++) at[8 + 16 * step] = part == 0 && step == 0;
    }
    seal(s);
    load(p, sparse);
    CHECK(save(p) == sparse);
    return 0;
}

// One bar at 120 BPM is 2 s, whatever the rate and the block size.
static int tempo() {
    static const double rates[] = {44100, 48000, 96000};
    static const int blocks[] = {1, 512};
    for (double rate : rates) for (int block : blocks) {
        Daw d(rate, block);
        load(d.plugin, sparse);
        d.playing = true;
        d.run(20.5);
        std::vector<double> hits = d.onsets();
        CHECK(hits.size() == 11);
        for (int bar = 0; bar < 11; bar++) CHECK(near(hits[(size_t)bar], 2.0 * bar, 0.001));
        CHECK(ticks() == 41 * 96 && module_get_param(DSP_BPM) == 120);
    }
    return 0;
}

// The same waveform at every rate: 1/300 s is a whole number of samples in all.
static int pitch() {
    // 44100 last: it ends inside an engine millisecond, and that shifts the next one a little.
    static const double rates[] = {48000, 96000, 44100};
    std::vector<float> points[3];
    for (int i = 0; i < 3; i++) {
        Daw d(rates[i], 100);
        d.note(60, 127);
        d.run(0.2);
        CHECK(d.plugin.getLatencySamples() == std::lround(2 * rates[i] / 48000));
        for (size_t s = 0; s < d.out.size(); s += (size_t)(rates[i] / 300)) points[i].push_back(d.out[s]);
    }
    float peak = 0, worst = 0;
    for (size_t k = 0; k < points[0].size(); k++) {
        peak = std::max(peak, std::fabs(points[0][k]));
        for (int i = 1; i < 3; i++) worst = std::max(worst, std::fabs(points[i][k] - points[0][k]));
    }
    printf("rates: peak %g, difference %g\n", peak, worst);
    CHECK(peak > 0.05f && worst < peak / 50);
    return 0;
}

static int transport() {
    Daw d(48000, 512);
    load(d.plugin, sparse);
    CHECK(d.run(1) == 0 && !running());

    // Plays with the DAW and stops with it.
    d.playing = true;
    d.run(1);
    CHECK(running() && near(ticks(), 192, 4));
    d.playing = false;
    d.run(0.02);
    CHECK(!running());

    // Starts at step 1 again, from anywhere.
    d.ppq = 33;
    d.playing = true;
    d.process(512);
    CHECK(running() && ticks() == 4 && native_flash[0]);

    // Jumps, forwards and back, restart.
    for (double to : {48.0, 3.0}) {
        d.run(0.7);
        CHECK(ticks() > 100);
        d.ppq = to;
        d.process(512);
        CHECK(ticks() == 4 && native_flash[0]);
    }

    // Off the grid: just after a step, that step plays at once and the next ones
    // are on the grid. Just before one, it waits.
    d.run(0.5);
    d.ppq = 8.1;
    d.process(1);
    CHECK(ticks() == 12);             // clocks 0, 1 and 2 of the sixteenth
    d.run(0.5);
    d.ppq = 8.2;
    d.process(1);
    CHECK(!running());
    d.run(0.05 * 0.5 + 0.0005);
    CHECK(running() && ticks() == 4);

    // A tempo change is no jump.
    d.ppq = 0; d.run(0.5);
    d.bpm = 97.6; d.run(1);
    CHECK(near(ticks(), 96 + 96 * 97.6 / 60, 5));
    CHECK(module_get_param(DSP_BPM) == 98);
    d.bpm = 140; d.run(0.1);
    CHECK(module_get_param(DSP_BPM) == 140);

    // A DAW that calls again after a pause (plugin was off): starts again.
    d.bpm = 120; d.ppq = 0; d.run(0.5);
    d.ppq += 4;
    d.process(512);
    CHECK(running() && ticks() == 4);
    // Position frozen for longer than the core waits for clocks, then moving on.
    d.run(0.5);
    double at = d.ppq;
    for (int i = 0; i < 100; i++) { d.ppq = at; d.process(480); }
    CHECK(!running());
    d.run(0.5);
    CHECK(running() && near(ticks(), 96, 28));

    // No position from the host: tempo alone is enough.
    d.playing = false; d.run(0.1);
    d.givesPpq = false; d.playing = true;
    d.run(1);
    CHECK(near(ticks(), 192, 4));
    return 0;
}

// A one-beat loop restarts the pattern every time, wherever the block ends are.
static int loops() {
    static const int blocks[] = {1, 512, 1000};
    for (int block : blocks) for (bool splits : {true, false}) {
        Daw d(48000, block);
        load(d.plugin, sparse);
        d.playing = d.looping = true;
        d.splitsAtLoop = splits;
        d.loop = {4, 8};       // 2 s
        d.ppq = 4;
        d.run(3);              // to the middle of the second round
        d.loop = {6, 7};       // 0.5 s; the playhead is at 6
        d.run(3.3);
        std::vector<double> hits = d.onsets();
        CHECK(hits.size() == 8);
        static const double want[] = {0, 2, 3.5, 4, 4.5, 5, 5.5, 6};
        // 3.0: no jump, so the pattern goes on until the loop first wraps.
        for (int i = 0; i < 8; i++) CHECK(near(hits[(size_t)i], want[i], 0.001));
    }
    return 0;
}

static int midiNotes() {
    Daw d(44100, 4096);
    d.run(0.1);
    d.out.clear();
    // Placed inside the block. The engine itself takes half a millisecond.
    d.note(60, 100, 3000);
    d.process(4096);
    int first = 0;
    while (d.out[(size_t)first] == 0) first++;
    CHECK(first >= 3000 && first <= 3044);

    // Notes in an empty block count too. Audio is not needed.
    d.run(5);
    CHECK(d.run(0.1) == 0);
    d.note(60, 100);
    d.process(0);
    CHECK(d.run(0.1) > 0.01f);

    // More than was prepared.
    d.run(5);
    d.note(60, 100, 50000);
    CHECK(d.process(100000) > 0.01f);
    return 0;
}

// An ADSR note sounds until its note-off. None may stay when the host stops.
static int noStuckNotes() {
    Bytes held = boot;
    uint8_t *s = (uint8_t *)held.getData();
    s[H_SYNTH] |= 32;  // part 1: ADSR
    seal(s);
    for (int how = 0; how < 4; how++) {
        Daw d(48000, 512);
        load(d.plugin, held);
        CHECK(save(d.plugin) == held);
        if (how < 1) {
            d.playing = true; d.run(0.01); d.playing = false; d.run(6);
            d.playing = true;
        }
        d.note(62, 100);
        if (how == 0) { d.process(16); d.playing = false; }
        else { d.run(8); CHECK(d.run(0.1) > 0.01f); }
        if (how == 1) d.plugin.reset();
        if (how == 2) { d.plugin.releaseResources(); d.plugin.prepareToPlay(48000, 512); }
        if (how == 3) {  // bypassed: silent, but the note-off gets through
            juce::AudioBuffer<float> buffer(2, 512);
            d.note(62, 0);
            d.plugin.processBlockBypassed(buffer, d.midi);
            CHECK(buffer.getMagnitude(0, 512) == 0);
            d.midi.clear();
        }
        d.run(8);
        CHECK(d.run(0.1) == 0);
    }
    return 0;
}

static int panel() {
    Daw d(48000, 512);
    Screen home, menu;
    d.run(0.1);
    CHECK(d.plugin.snapshot(home));
    CHECK(!std::equal(home.pixels.begin(), home.pixels.end(), home.pixels.begin() + 1,
                      home.pixels.end()));  // not blank
    CHECK(std::equal(home.pixels.begin(), home.pixels.end(), dt_screen()));
    d.plugin.post({Event::button, MENU, 0, true});
    d.plugin.post({Event::button, MENU, 0, false});
    d.run(0.1);
    CHECK(d.plugin.snapshot(menu) && menu.pixels != home.pixels);
    CHECK(d.plugin.snapshot(home) && menu.pixels == home.pixels);  // reading twice is fine

    // A pad in step mode sets a step; knobs change the sound.
    d.plugin.post({Event::button, MENU, 0, true});
    d.plugin.post({Event::button, MENU, 0, false});
    d.plugin.post({Event::pad, 1, 100, true});
    d.plugin.post({Event::pad, 1, 100, false});
    d.run(0.1);
    Bytes b = save(d.plugin);
    CHECK((*(uint8_t *)&b[PART1 + 8 + 16] & 1) != (*(uint8_t *)&boot[PART1 + 8 + 16] & 1));
    CHECK(d.plugin.snapshot(menu));
    for (int i = 0; i < DT_LEDS; i++) CHECK(menu.leds[(size_t)i] == dt_led((unsigned)i));

    // A project saved right after an edit has it, even if no audio runs, and
    // more edits than the queue holds are not lost.
    for (int i = 0; i < 3000; i++) d.plugin.post({Event::knob, 0, i % 200});
    d.plugin.post({Event::knob, 0, 77});
    Bytes c = save(d.plugin);
    CHECK(c != b);
    // Ids that do not exist do nothing: in the app some would change chance or swing.
    for (int id = 0x11; id < 256; id++) d.plugin.post({Event::knob, (uint8_t)id, 3});
    for (int id = 16; id < 256; id++) d.plugin.post({Event::pad, (uint8_t)id, 100, true});
    d.run(0.1);
    CHECK(save(d.plugin) == c);
    return 0;
}

static int state() {
    Daw d(48000, 512);
    CHECK(save(d.plugin) == boot);  // whatever the tests before this one did

    // Saving while it plays saves everything and does not disturb.
    load(d.plugin, sparse);
    d.run(0.1);                      // takes the DAW's tempo
    Bytes playing = save(d.plugin);
    CHECK(playing[H_TEMPO] == 120);
    d.playing = true;
    d.run(1);
    unsigned at = ticks();
    CHECK(save(d.plugin) == playing);
    CHECK(ticks() == at && running());

    // Damaged, short or foreign data changes nothing and the music goes on.
    Bytes damaged = sparse, before = save(d.plugin);
    damaged[5000] = (char)(damaged[5000] + 1);
    load(d.plugin, damaged);
    d.plugin.setStateInformation(sparse.getData(), DT_STATE_BYTES - 1);
    d.plugin.setStateInformation("hello", 5);
    d.plugin.setStateInformation(nullptr, 0);
    CHECK(save(d.plugin) == before);
    d.run(0.1);
    CHECK(running() && ticks() > at);

    // Loading while the DAW plays: it goes on from step 1 without a stop in the
    // DAW, at the DAW's tempo.
    load(d.plugin, boot);
    d.run(0.3);
    CHECK(running() && ticks() < 80);
    CHECK(module_get_param(DSP_BPM) == 120);
    return 0;
}

static int instances() {
    auto first = std::make_unique<Daw>(48000, 512);
    first->plugin.post({Event::knob, 0, 13});
    first->plugin.post({Event::button, MENU, 0, true});
    first->plugin.post({Event::button, MENU, 0, false});
    first->plugin.post({Event::button, SHIFT, 0, true});  // removed while held
    first->playing = true;
    first->run(1);
    Bytes edited = save(first->plugin);
    CHECK(edited != boot);

    Daw second(48000, 512);
    Screen screen;
    second.playing = true;
    second.note(60, 100);
    second.plugin.post({Event::knob, 0, 99});
    unsigned at = ticks();
    CHECK(second.run(1) == 0);
    CHECK(!second.plugin.snapshot(screen) && !second.plugin.claim());
    CHECK(ticks() == at && save(first->plugin) == edited);
    // It keeps its own project for the DAW's file, untouched.
    CHECK(save(second.plugin).getSize() == 0);
    load(second.plugin, sparse);
    CHECK(save(second.plugin) == sparse && save(first->plugin) == edited);
    CHECK(first->run(0.1) > 0);

    // The first one is removed: the second takes over with its own project.
    first.reset();
    CHECK(!second.plugin.snapshot(screen));
    CHECK(second.plugin.claim() && second.plugin.snapshot(screen));
    CHECK(save(second.plugin) == sparse);
    second.run(1);
    CHECK(running());
    return 0;
}

// An instance after another one starts like the first of the process.
static int recreated() {
    Screen fresh, again;
    { Daw d(48000, 512); d.run(0.1); d.plugin.snapshot(fresh); }
    {
        Daw d(48000, 512);
        d.plugin.post({Event::button, SHIFT, 0, true});
        d.plugin.post({Event::pad, 2, 100, true});
        d.playing = true;
        d.run(3);
        d.plugin.post({Event::button, SHIFT, 0, false});
        d.plugin.post({Event::button, MENU, 0, true});
        d.plugin.post({Event::button, MENU, 0, false});
        d.run(0.1);
        d.plugin.post({Event::button, SHIFT, 0, true});
    }
    Daw d(48000, 512);
    CHECK(save(d.plugin) == boot);
    CHECK(d.run(0.1) == 0 && !running());
    CHECK(d.plugin.snapshot(again) && again.pixels == fresh.pixels && again.leds == fresh.leds);
    // Shift is no longer held: this pad sets a step instead of selecting a part.
    d.plugin.post({Event::pad, 1, 100, true});
    d.plugin.post({Event::pad, 1, 100, false});
    CHECK(save(d.plugin) != boot);
    return 0;
}

// Editor and DAW threads against the audio thread, for the thread sanitizer.
static int threads() {
    Daw d(44100, 64);
    d.playing = true;
    std::atomic<bool> done{false};
    std::thread audio([&] { while (!done) d.process(64); });
    Screen screen;
    bool ok = true;
    for (int i = 0; i < 300; i++) {
        for (int k = 0; k < 20; k++) d.plugin.post({Event::knob, 0, k});
        ok = ok && d.plugin.snapshot(screen);
        if (i % 30 == 0) load(d.plugin, i % 60 ? boot : sparse);
        if (i % 30 == 15) ok = ok && save(d.plugin).getSize() == DT_STATE_BYTES;
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    done = true;
    audio.join();
    CHECK(ok);
    return 0;
}

int main() {
    struct { const char *name; int (*run)(); } tests[] = {
        {"projects", makeProjects}, {"tempo", tempo}, {"pitch", pitch}, {"transport", transport},
        {"loops", loops}, {"midi", midiNotes}, {"stuck notes", noStuckNotes}, {"panel", panel},
        {"state", state}, {"instances", instances}, {"recreated", recreated}, {"threads", threads}};
    int failed = 0;
    for (auto &t : tests) if (t.run()) {
        printf("  in %s\n", t.name);
        fflush(stdout);
        failed++;
        if (boot.getSize() != DT_STATE_BYTES) return 1;  // the rest needs it
    }
    if (!failed) puts("PASS: plugin processor");
    return failed != 0;
}
