#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (c) 2026 Sk0ll0 Tek
# SD card / USB-boot files (DGTAPP.BIN, DGTEXT.BIN) from out/Digitribe92-Pulse10.dgt. Run after build.py.
import hashlib, struct, sys, zlib
from pathlib import Path
src = (Path(__file__).resolve().parent / 'out' / 'Digitribe92-Pulse10.dgt').read_bytes()
assert hashlib.sha256(src[32:]).digest() == src[:32]
tag, build, n, xl, ac, xc, one = struct.unpack_from('<8s6I', src, 32)
assert tag == b'DGT2S001' and build == 92
a = src[64:64 + n]; x = src[64 + n:64 + n + xl]
assert zlib.crc32(a) == ac and zlib.crc32(x) == xc and len(a) <= 130560
hdr = struct.pack('<4s6I', b'DGT1', 0x80000000, n, ac, ac ^ 0xFFFFFFFF, 1, 0)[:24]
slot = (hdr.ljust(512, b'\0') + a).ljust(131072, b'\0')
ext = (struct.pack('<4sIII', b'DGX1', xl, xc, xc ^ 0xFFFFFFFF).ljust(512, b'\0') + x).ljust(131072, b'\0')
out = Path(__file__).resolve().parent / 'out' / 'SD-ROOT'; out.mkdir(exist_ok=True)
(out / 'DGTAPP.BIN').write_bytes(slot + bytes(131072))
(out / 'DGTEXT.BIN').write_bytes(ext * 2)
print('app %d bytes crc %08X, DSP %d bytes crc %08X -> out/SD-ROOT' % (n, ac, xl, xc))
