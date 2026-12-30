# 98: empty DTTAKES.DGT and DTSAMPLE.DGT on a real FAT32 image, run by the real fix5 cpu.bin.
exec(open('tests/base.py').read())
exec(compile(open('make_media98.py').read().split("if __name__")[0], "make_media98.py", "exec"))
import os, random, struct, zlib
def mkcard(extra_first=0, spc=8):
    d = tempfile.mkdtemp(dir='/dev/shm'); img = d + '/c.img'
    subprocess.run(['mkfs.fat', '-C', '-F', '32', '-s', str(spc), '-n', 'E2S', img, str((36 if spc == 1 else 70) * 1024)], check=True, capture_output=True)
    for n, data in [('DTTAKES.DGT', takes()), ('DTSAMPLE.DGT', samples())]:
        Path(d, n).write_bytes(data)
    if extra_first:  # fragment: a small file first so the media files start later
        Path(d, 'A.BIN').write_bytes(os.urandom(extra_first)); subprocess.run(['mcopy', '-i', img, d + '/A.BIN', '::'], check=True)
    for n in ('DTTAKES.DGT', 'DTSAMPLE.DGT'): subprocess.run(['mcopy', '-i', img, d + '/' + n, '::'], check=True)
    return d, img
def fsck(img):
    r = subprocess.run(['fsck.fat', '-n', img], capture_output=True, text=True); return r.returncode == 0
def w32(name, v): u.mem_write(sym[name], struct.pack('<I', v))
def r32(name): return struct.unpack('<I', u.mem_read(sym[name], 4))[0]
import re
src = open('cpu/src/apps/monosynth/monosynth.c').read()
i0 = src.index('enum { M_PART'); menu = src[i0 + 6:src.index('M_COUNT', i0)]
M = {n.strip(): i for i, n in enumerate(menu.replace('\n', ' ').split(','))}
TAKE72, MEDIA74 = 8, 9   # session.h enum
def dsp_ready(u, a, size, d): u.reg_write(UC_ARM_REG_R0, 1); u.reg_write(UC_ARM_REG_PC, u.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE, dsp_ready, None, sym['svc_dsp_ready'], sym['svc_dsp_ready'])
def run(n=300):
    for _ in range(n): call('app_run')
results = []
for spc, extra in [(1, 0), (2, 70000)]:
    d, img = mkcard(extra, spc)
    card['img'] = bytearray(Path(img).read_bytes()); card['writes'] = 0
    call('find_files')
    assert r32('takes72') and r32('bank70'), 'files found'
    u.mem_write(sym['g_shift_held'], b'\x01')
    # -- sample bank: empty bank refuses politely, append one sample over USB path, load it back
    u.mem_write(sym['id70'], b'\0')
    call('menu_change', M['M_LOAD70'], 1); assert status() == 'Empty sample', status()
    pcm = bytes(random.randrange(256) for _ in range(4096))
    u.mem_write(sym['bytes74'], pcm); w32('mode74', 4); w32('phase_io', MEDIA74)
    call('app_run'); assert status() == 'USB media done', status()
    assert r32('result74') == 0 and r32('entry74') == 1, (r32('result74'), r32('entry74'))
    call('menu_change', M['M_LOAD70'], 1); assert status() == 'Reading sample', status()
    for _ in range(50):
        if byte('sv_phase') != 5: break
        call('app_run')
    assert status() == 'Loading PCM', status()
    assert bytes(u.mem_read(sym['stage70'], 4096)) == pcm, 'sample bytes back'
    w32('phase_io', 0)
    # -- takes: empty slot reads as Empty take, write one, read it back
    take = bytes([random.randrange(1, 255) for _ in range(4096)])
    seen = []
    for writing in (0, 1, 0):
        u.mem_write(sym['take72'], b'\x05'); w32('writing72', writing); w32('wait_io', 0)
        if writing: u.mem_write(sym['stage70'], take); w32('meta72', 4096)
        else: u.mem_write(sym['stage70'], bytes(4096))
        w32('state72', 2); w32('phase_io', TAKE72)
        for _ in range(400):
            if r32('phase_io') != TAKE72: break
            call('app_run')
        seen.append(status())
    assert seen == ['Empty take', 'Take saved', 'Loading take'], seen
    assert bytes(u.mem_read(sym['stage70'], 4096)) == take, 'take bytes back'
    w32('phase_io', 0)
    Path(img).write_bytes(card['img'])
    assert fsck(img), 'fsck clean after writes'
    out = subprocess.run(['mdir', '-i', img, '::'], capture_output=True, text=True).stdout
    assert 'DTTAKES' in out and 'DTSAMPLE' in out and '590336' in out and '1180160' in out, out
    print('spc %d offset %d: empty sample refused, USB append + load OK; empty take, save, load OK; fsck clean; %d sector writes' % (spc, extra, card['writes']))
    subprocess.run(['rm', '-rf', d])
print('MEDIA98 PASS')
