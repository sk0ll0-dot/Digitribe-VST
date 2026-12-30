# Digitribe 91r2 firmware source · Sk0ll0 Tek

Publisher: Sk0ll0 Tek · AGPL-3.0-or-later · Experimental

Digitribe for the KORG Electribe 2 Sampler, Build 91 with USB-boot support (91r2). When Studio starts Digitribe over USB, the app takes its DSP sound engine from RAM. Otherwise it reads DGTEXT.BIN from the SD card, as before. The change is in `cpu/src/apps/monosynth/update55.h` (`dt_ext_boot`).

## Build

You need Linux x86-64, GNU Make, Bash, sha256sum, Python 3 and NumPy, plus two toolchains:

* **ARM:** Debian Arm GNU 12.2.1 with newlib headers, picolibc-arm-none-eabi 1.8-1 and binutils. `ARM_ROOT` is the prefix containing `bin`, `include/newlib` and `lib/picolibc`.
* **Blackfin:** Analog Devices bfin-elf GCC 4.3.5 ADI-2014R1-RC2 with its libraries and loader tools. `BFIN_BIN` is its `bin` directory.

Use a fresh extraction and paths without spaces.

```sh
export ARM_ROOT=/usr
export BFIN_BIN=/opt/uClinux/bfin-elf/bin
python3 build.py      # out/Digitribe91-Pulse10.dgt and out/Digitribe91-Legacy.dgt, checked against SHA256SUMS
python3 make_sd.py    # out/SD-ROOT/DGTAPP.BIN and DGTEXT.BIN from the Pulse10 package
```

SHA256SUMS lists the packages from the release build. A different compiler version gives different bytes. If yours differ, compare your toolchain with the one above before using the output. The ten Pulse sounds are synthesized locally by `sounds89.py`. No manufacturer download is needed.

| Package | DSP bundle bytes | Startup sound |
| --- | ---: | --- |
| Digitribe91-Pulse10.dgt | 55296 | Embedded ten-hit kit. This is what the SD kit and Studio's USB boot use. |
| Digitribe91-Legacy.dgt | 38335 | Existing SD kit or individual samples |

The app payload ceiling is 130560 bytes. The linker reserves the complete 8 KiB ARM RAM region.

## Test evidence

* The Build 91 release tests ran the compiled ARM code against simulated SD and MIDI devices.
* The 91r2 USB-boot path was tested in an ARM emulator.
* Physical USB boot, audio output, cold boots and stack headroom are unverified on hardware.

## Report a bug

In Digitribe Studio, open Live logs → Run USB checks + export. Email the JSON to sk0ll0tek@gmail.com with the subject *Digitribe bug report*.

## Credits and licensing

Digitribe by Sk0ll0 Tek. Based on Freetribe by bangcorrupt and contributors. See LICENSE for AGPL-3.0 and the individual source notices. Keep the accompanying licences for LEAF, µGUI, am1802-csl, aleph-dsp and libfixmath. The build does not use a KORG firmware image.
