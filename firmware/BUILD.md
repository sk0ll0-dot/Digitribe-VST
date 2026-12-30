# Digitribe 93a1: app and DSP source

AGPL-3.0-or-later (see LICENSE). README.txt is older and describes 92 Alpha 2;
this file is current.

This source rebuilds the released 93a1 `DGTAPP.BIN` and `DGTEXT.BIN` byte for byte.

## Toolchain (the exact versions matter)

| Part | Version |
|------|---------|
| arm-none-eabi-gcc | 12.2.rel1-1 (Debian package) |
| binutils-arm-none-eabi | 2.42-1ubuntu1 (Ubuntu 24.04) |
| picolibc-arm-none-eabi | 1.8-1 |
| newlib (libnewlib-arm-none-eabi, libnewlib-dev) | 3.3.0-1.3 |
| Blackfin bfin-elf | GCC 4.3.5, ADI-2014R1-RC2 |

Binutils 2.40 or older gives an app of the same size with a different string layout.

`ARM_ROOT` is a prefix holding the packages above. gcc looks for its linker and
assembler in `$ARM_ROOT/lib/arm-none-eabi/bin`, so put the 2.42 `as` and `ld` there.

    ARM_ROOT=/path/to/arm/usr BFIN_BIN=/path/to/bfin-elf/bin python3 build.py
    python3 make_sd.py
    sha256sum out/SD-ROOT/DGTAPP.BIN out/SD-ROOT/DGTEXT.BIN

Expected:

    bb11b3108467c89e07c6db4b5ff73d2135719e4540cf823d1850362dc1cfe8e5  DGTAPP.BIN
    ae24f0a3975da89dd49301656d1fd5af6ff21c8d0146725e32c8331ed34b4087  DGTEXT.BIN

`build.py` wants a fresh extraction: it stops if `cpu/build` or `dsp/build` exist.
