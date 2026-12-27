<img width="984" height="600" alt="bootmenu" src="https://github.com/user-attachments/assets/6cb85902-a6e0-4247-9c03-dbc91c23e04f" />
<img width="984" height="600" alt="panel" src="https://github.com/user-attachments/assets/b239dd2d-1c57-49c4-92fa-341b42a221ca" />
# Digitribe VST: user manual

Digitribe 93a1 as a VST3 instrument for Windows 10 or later and Linux.
Linux: copy it to `~/.vst3/`.

![The panel](img/panel.png)

## Install
1. Get `Digitribe.vst3` for your system (Windows paths below).
2. Copy the whole `Digitribe.vst3` folder to `C:\Program Files\Common Files\VST3\`.
3. Rescan plugins in your DAW. Add **Digitribe** (Sk0ll0 Tek) on an instrument track.

**Ableton Live:** Settings > Plug-Ins, turn on **Use VST3 Plug-In System Folders**,
then **Alt+click Rescan**. It is under Plug-Ins > VST3 > Sk0ll0 Tek; drag it to a
MIDI track.


## Start
![Boot menu](img/bootmenu.png)

A new instance shows the boot menu. Turn any of the four large dials to pick,
press **PLAY**. Only `1 DIGITRIBE` opens; the others say `NOT YET`. A saved DAW
project skips the menu.

A quote then stays on screen for a few seconds. Buttons seem dead until it goes; **EXIT**
skips it once the text is showing.

## The mouse
| Action | Result |
|---|---|
| Drag a knob up or down, or use the wheel | Set its value |
| Drag or wheel a large dial | One click at a time |
| Click a button or pad | Press and release |
| Click a part's icon on the screen | Select that part |
| Right-click a button or pad | Keep it held until the next click (SHIFT, MENU, a step) |

## First beat
1. Press **TRIGGER**, click pad 1: part 1 is selected and sounds.
2. Turn the **OSC** dial to choose the engine, for example Kick.
3. Press **SEQUENCER**, click pads 1, 5, 9 and 13.
4. Press play in your DAW, or **PLAY** on the panel.
5. Click part 2's icon on the screen. Choose Hat, set steps 3, 7, 11, 15.

Engines: Kick, Snare, Hat, Clap, Bass, Lead, Pluck, Sample, Acid, Stab, Drone, Tek, Hoover.

## Knobs
| Knob | Normal | With SHIFT | With MENU held |
|---|---|---|---|
| LEVEL | part level | | pattern length |
| PITCH | part pitch | | page 1-8 |
| ATTACK | attack | insert FX type | audio input mode (no input in the plugin) |
| DECAY | decay | send to echo/room | repeat |
| RESO | resonance | | |
| EG INT | shape | cutoff | |
| MOD SPD | LFO speed | BPM | input gain (no input in the plugin) |
| MOD DEPTH | LFO depth | echo feedback | |
| IFX EDIT | A/B fader | insert FX mix | |
| PAN / SWING / CHANCE | pan, swing, chance | | |

Hold a step (right-click its pad) and turn LEVEL, ATTACK, DECAY or RESO to lock
that value on the step. PITCH sets the step's note.

## Dials
| Dial | Normal | With SHIFT | Holding a step |
|---|---|---|---|
| VALUE | tempo | insert FX type | chance of the step (with SHIFT: trig condition) |
| OSC | engine | knobs edit part or master | note of the step |
| CUTOFF | part tone | XY pad mode (no XY pad here) | |
| MOD | LFO target | LFO wave | |

In MENU, the FX page and help, VALUE moves and the other dials change.

## Buttons
| Button | Does | With SHIFT |
|---|---|---|
| MENU (tap) | menu | developer page |
| EXIT | home | lock the part |
| BACK / FORWARD | previous / next part | previous / next page (Keys: octave) |
| PLAY / STOP / REC | transport and motion recording | |
| TAP | tap twice to set tempo | |
| TRIGGER / SEQUENCER / KEYBOARD / PART MUTE / PATTERN SET | what the pads do | SHIFT+pad in mute mode: solo; SHIFT+PART MUTE: unmute all |
| STEP JUMP, PAGE -, PAGE + | move through the 128 steps | |
| NOTE - / NOTE + | note of a held step or the part | octave |
| ERASE | erase the part (WRITE confirms) | |
| IFX ON / MFX | insert / master effect on or off | FX page |
| AMP EG | next engine | undo engine |
| LPF / HPF / BPF | filter: 12 dB, 24 dB, off | SHIFT+BPF: drum fill |
| FX INSERT / FX ECHO | the part's effect slots | all parts |
| CHANCE ON | chance on or off | hold: fill |
| FX TYPE | next insert effect | previous |

MENU > Shortcuts shows a short list on the screen.

## Working with the DAW
- **Transport and tempo** follow the DAW. A loop or jump restarts the pattern
  at the nearest sixteenth.
- Echo, LFO and repeat timing use the DAW's tempo, limited to 80-240 BPM.
- After the DAW has played once, the panel's PLAY answers "External clock". Set
  MENU > Sync > Internal to use it again.
- **MIDI** notes play the selected part. CC 7 level, 10 pan, 71 resonance,
  72 decay, 73 attack, 74 tone, 91 send; 120 and 123 release all notes.
- **Saving:** the DAW project stores patterns, sounds, effects, locks, colours,
  button assignments and captured samples.
- **Not stored:** playback position, queued patterns, clipboard, undo, MIDI,
  sync and input settings.

## Limits
- One instance per DAW. A second one shows `ALREADY RUNNING` and is silent.
- No factory samples (they live on the SD card), so sample parts start empty.
- WRITE and LOAD need a card and do not work. "SD unavailable" is expected.
- No XY pad, audio input, Games, VJ or Touch FX.
