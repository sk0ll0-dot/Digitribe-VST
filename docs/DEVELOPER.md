# Digitribe VST: developer guide

## The idea
Your firmware is compiled for the PC almost untouched. It believes it is inside
an Electribe because `hal/hal.c` provides the functions it calls.

```
 panel (plugin/PluginEditor.cpp)
   | Event, through a lock-free queue
 processor (plugin/PluginProcessor.cpp)
   | core/dt.h, the only door
 ARM app + sequencer (core/arm_app.c, core/native_app.c)
   | ft_set_module_param            (hal/hal.c)
 DSP engine (core/dsp.c) --> 48 kHz audio --> resampler --> DAW
```

## Files
| Path | Content |
|---|---|
| `firmware/` | copy of the 93a1 source; edits listed in `firmware/CHANGES.md` |
| `hal/hal.c` | fake hardware: timer, screen buffer, LEDs, MIDI and panel callbacks |
| `core/dsp.c`, `native_app.c`, `arm_app.c` | wrappers that `#include` the firmware files |
| `core/dt.c`, `dt.h` | the C interface; read `dt.h` first |
| `plugin/` | JUCE: processor, editor, controls, boot menu |
| `tests/` | one program per area |

## The wrapper trick
```c
#include "../firmware/cpu/src/apps/monosynth/monosynth.c"
void dt_set_tempo(int bpm) { set_tempo(bpm); ... }
```
`static` means "visible in this file only". `#include` pastes the firmware into
the wrapper, so both are one file and the wrapper can reach private functions
without editing them.

## Time
`dt_render` is the clock: every 48 audio frames are one millisecond. In that
millisecond the app gets its timer tick and main-loop pass. No audio, no time.

## Threads
The firmware is full of global variables and is not thread safe.
- Only the audio thread calls `dt_*` (or a thread holding the callback lock).
- The editor never calls them. It `post`s events and reads `snapshot`s.
- Globals are also why only one instance can play.

## One click, start to finish
1. `Key::mouseDown` (Panel.cpp) calls its callback.
2. `DigitribeEditor::handle` sends it to the boot menu or to `plugin.post`.
3. `applyEvents` (audio thread) calls `dt_button`.
4. `dt_button` calls the function the firmware registered at boot.
5. The firmware redraws; `publish` copies the screen back to the editor.

## Common changes
**Add or move a button:** one line in `buttonSpecs` (PluginEditor.cpp):
`{"NAME", id, led, column, row}`. Ids are in `btn_default` (monosynth.c), LED
numbers in `t_led_index` (svc_panel.h), `-1` = no light.

**Add a knob or dial:** the same, in `knobSpecs` or `dialSpecs`. Knob ids must be
below `0x11`.

**Change the boot menu:** `BootMenu.cpp`. The screen is 128x64, text is 6x8.

**Save a new setting:** extend the plugin section in `core/arm_app.c`: fill it,
validate it (`extra_ok`), apply it (`extra_load`), and raise its version. State
from a DAW file is untrusted: check every value before using it as an index.

## Saved state
`DT_STATE_BYTES` = the firmware's save slot (header + project), then a plugin
section with its own magic, version, size and CRC. Changing either layout makes
old DAW projects fail to load unless you keep reading the old version.

## Build and test (Linux)
```bash
cmake -S . -B build
```
```bash
cmake --build build -j
```
```bash
ctest --test-dir build --output-on-failure
```
`-DDIGITRIBE_PLUGIN=OFF` builds only the C core, without downloading JUCE.
The plugin was also checked with `pluginval --strictness-level 8` (needs a
display, or `xvfb-run`).

## Windows
Supported route: [BUILD-WINDOWS.md](../BUILD-WINDOWS.md).

The prebuilt `.vst3` was cross-compiled with llvm-mingw, which JUCE rejects. To
repeat it, edit a **copy** of JUCE and pass it with
`-DFETCHCONTENT_SOURCE_DIR_JUCE=<copy>`:

| File in `modules/` | Edit |
|---|---|
| `juce_core/system/juce_TargetPlatform.h` | remove the MinGW `#error`; set `JUCE_64BIT` for `__MINGW32__` too |
| `juce_core/maths/juce_MathsFunctions.h` | `pointer_sized_int` / `uint` as 64-bit |
| `juce_graphics/native/juce_Direct2DImage_windows.cpp` | define `D2D1_SATURATION_PROP_SATURATION` as 0 |
| `juce_gui_basics/native/accessibility/juce_UIATextProvider_windows.h` | declare `enum CaretPosition` (Unknown 0, EndOfLine 1, BeginningOfLine 2) |
| `juce_graphics/native/juce_DirectX_windows.cpp`, `juce_gui_basics/native/juce_Direct2DHwndContext_windows.cpp` | `__uuidof(device)` to `__uuidof(IDXGIDevice)`, `__uuidof(surface)` to `__uuidof(IDXGISurface)` |

The CMake toolchain file sets the llvm-mingw compilers, static linking and
`-D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00`. Only the `Digitribe_VST3` target links
this way; the test programs do not.

## Licence
AGPL-3.0-or-later. Whoever gets the plugin must be able to get this source.
