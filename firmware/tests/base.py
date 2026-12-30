# Digitribe 55 ARM panel test. Runs the real cpu.bin in Unicorn with simulated
# peripherals, drives buttons, pads, encoders, knobs and the XY pad, and saves
# LCD screenshots from the real frame buffer. Simulation evidence only.
from unicorn import *
from unicorn.arm_const import *
import subprocess, sys
from pathlib import Path
import tempfile
_scratch62=tempfile.TemporaryDirectory(prefix='panel62-')
tempfile.tempdir=_scratch62.name

import os
NM = os.environ.get('ARM_ROOT','/usr')+'/bin/arm-none-eabi-nm'
sym = {}
for s in subprocess.check_output([NM, 'cpu/build/cpu.elf'], text=True).splitlines():
    p = s.split()
    if len(p) == 3: sym[p[2]] = int(p[0], 16)
u = Uc(UC_ARCH_ARM, UC_MODE_ARM); u.ctl_set_cpu_model(UC_CPU_ARM_926)
for a, n in [(0x80000000, 131072), (0xc1000000, 1048576), (0xc1100000, 0x60000), (0xffff0000, 8192), (0x01c40000, 4096)]: u.mem_map(a, n)
u.mem_write(0x80000000, Path('cpu/build/cpu.bin').read_bytes())
# 56: do what init.S does on hardware: fill RAM garbage outside the image, then zero bss and heap
u.mem_write(0x80000000 + len(Path('cpu/build/cpu.bin').read_bytes()), b'\xa5' * (131072 - len(Path('cpu/build/cpu.bin').read_bytes())))
for z0, z1 in [(sym['_bss_start'], sym['_bss_end']), (sym['_heap_start'], sym['_heap_end'])]: u.mem_write(z0, bytes(z1 - z0))
calls = []; pin = 1; ms = 0
def hook(u, a, size, d):
    if d == 'ft_set_led': calls.append((d, u.reg_read(UC_ARM_REG_R0), u.reg_read(UC_ARM_REG_R1)))
    elif d == 'dev_lcd_set_backlight': calls.append((d, u.reg_read(UC_ARM_REG_R0), (u.reg_read(UC_ARM_REG_R1), u.reg_read(UC_ARM_REG_R2))))
    elif d != 'systick_get': calls.append((d, u.reg_read(UC_ARM_REG_R1), u.reg_read(UC_ARM_REG_R2)))
    u.reg_write(UC_ARM_REG_R0, ms if d == 'systick_get' else pin)
    u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))
for f in ('ft_set_module_param ft_get_module_param ft_set_led systick_get per_gpio_get_indexed '
          'dev_board_power_off svc_midi_send_byte svc_dsp_get_profile dev_lcd_set_backlight').split():
    if f in sym: u.hook_add(UC_HOOK_CODE, hook, f, sym[f], sym[f])

# SD card emulation at the command level (monosynth copy of sd_cmd), backed by a
# real FAT32 image made with mkfs.fat + mcopy from the kit card files.
allsym = [l.split() for l in subprocess.check_output([NM, 'cpu/build/cpu.elf'], text=True).splitlines()]
sd_at = max(int(a, 16) for a, t, n in (x for x in allsym if len(x) == 3) if n == 'sd_cmd' and int(a, 16) < sym['card_init'])
card = {'img': None, 'fail_write_at': None, 'writes': 0}
def sd_hook(u, a, size, d):
    cmd, arg, rp, buf = (u.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))
    ok, resp = 1, 0
    img = card['img']
    if img is None: ok = 0
    elif cmd == 0x2211: u.mem_write(buf, bytes(img[arg * 512:arg * 512 + 512]))
    elif cmd == 0x2a18 and card.get('wr0_fails') and u.mem_read(sym['wr_mode'], 1)[0] == 0: ok = 0   # 60 rev2: method 0 refused
    elif cmd == 0x2a18:
        card['writes'] += 1
        if card['fail_write_at'] is not None and card['writes'] >= card['fail_write_at']: ok = 0
        else: img[arg * 512:arg * 512 + 512] = u.mem_read(buf, 512)
    elif cmd == 0x20d: resp = 0x900
    if ok: u.mem_write(rp, resp.to_bytes(4, 'little'))
    u.reg_write(UC_ARM_REG_R0, ok); u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))
def init_hook(u, a, size, d):
    u.reg_write(UC_ARM_REG_R0, int(card['img'] is not None)); u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE, sd_hook, None, sd_at, sd_at)
u.hook_add(UC_HOOK_CODE, init_hook, None, sym['card_init'], sym['card_init'])
def call(f, a=0, b=0, c=0, arm=False):
    u.reg_write(UC_ARM_REG_SP, 0xffff1ff0); u.reg_write(UC_ARM_REG_LR, 0x80000000)
    for r, v in zip([UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2], [a, b, c]): u.reg_write(r, v)
    u.emu_start(sym[f] | (0 if arm else 1), 0x80000000, count=90000000)
    assert u.reg_read(UC_ARM_REG_PC) == 0x80000000, f
def byte(n, off=0): return u.mem_read(sym[n] + off, 1)[0]
def status(): return bytes(u.mem_read(sym['gui_status'], 22)).split(b'\0')[0].decode()
def mp(k=None): return [(i, v) for n, i, v in calls if n == 'ft_set_module_param' and (k is None or i == k)]
def ticks(n, run_app=True):
    global ms
    for _ in range(n):
        ms += 1; call('_tick_callback')
        if run_app and ms % 10 == 0: call('app_run')
def btn(i, s): call('_button_callback', i, s)
def press(i): btn(i, 1); btn(i, 0)
def pad(n, v=100): call('_trigger_callback', n, v, 1); call('_trigger_callback', n, 0, 0)
def enc(i, d): call('_encoder_callback', i, d & 255)

shots = Path(sys.argv[1] if len(sys.argv) > 1 else 'cpu/build/lcd76'); shots.mkdir(parents=True, exist_ok=True)
def frame():
    fb = u.mem_read(sym['g_frame_buffer_a'], 1024)
    return [[not (fb[x + 128 * (y >> 3)] >> (y & 7)) & 1 for x in range(128)] for y in range(64)]
def lit(): return sum(map(sum, frame()))
def shot(name):
    from PIL import Image
    f = frame(); s = 4
    im = Image.new('RGB', (128 * s + 16, 64 * s + 16), (0, 8, 12))
    px = im.load()
    for y in range(64):
        for x in range(128):
            c = (0, 255, 255) if f[y][x] else (0, 20, 26)
            for dy in range(s - 1):
                for dx in range(s - 1): px[8 + x * s + dx, 8 + y * s + dy] = c
    im.save(shots / (name + '.png'))

# Boot: splash, then the home screen.
call('app_init')
assert lit() > 300, 'splash drawn'
shot('0-splash')
ticks(1900)
shot("quote85")
ticks(4000)
assert byte('splash_ticks') == 0 and byte('view') == 0
call('app_run'); assert lit() > 500
