# Changes to the firmware copy

Everything here is `Digitribe93a1-firmware-source.zip` except the edits below.
Each one is marked `/* VST: reason */` in the source.

| File | Change | Why |
|---|---|---|
| `cpu/src/apps/monosynth/mmc.h` | SD driver replaced by stubs that always fail | It reads and writes chip registers at fixed addresses, which crashes on a PC |
| `cpu/native.c` | `_bank_begin`/`_bank_end` point at a small host array | They come from the ARM linker script; `native_init` tests that memory |

`update55.h` also contains fixed addresses (`0xC1100000` and up). It is left as it
is: that code only runs for firmware updates sent as SysEx, and the plugin never
passes SysEx to the app.
