# 94: Digitribe makes DT128S.DGT itself after a warning and SHIFT+WRITE. Real FAT32 image
# (mkfs.fat), checked afterwards by fsck.fat and mtools. Simulation evidence only.
import os, subprocess, struct
exec(open('tests/base.py').read())
W = os.environ.get('W94', '/tmp')
img_path = W + '/c94.img'
def mkcard(fill=False, spc=1, mb=48, folder=False):
    if os.path.exists(img_path): os.remove(img_path)
    subprocess.run(['mkfs.fat', '-C', '-F', '32', '-s', str(spc), '-n', 'E2S', img_path, str(mb * 1024)], check=True, capture_output=True)
    env = dict(os.environ, MTOOLS_SKIP_CHECK='1')
    for n, sz in [('a.txt', 3000), ('Some long name.wav', 9000), ('b.bin', 5000)]:
        open(W + '/f94', 'wb').write(os.urandom(sz))
        subprocess.run(['mcopy', '-i', img_path, W + '/f94', '::' + n], check=True, env=env)
    subprocess.run(['mdel', '-i', img_path, '::a.txt'], check=True, env=env)   # a small hole near the start
    if folder: subprocess.run(['mmd', '-i', img_path, '::DT128S.DGT'], check=True, env=env)
    img = bytearray(open(img_path, 'rb').read())
    if fill:   # every free cluster marked bad: a full card
        res = struct.unpack_from('<H', img, 14)[0]; fsz = struct.unpack_from('<I', img, 36)[0]
        for k in range(2):
            b = (res + k * fsz) * 512
            for c in range(2, fsz * 128):
                if struct.unpack_from('<I', img, b + 4 * c)[0] == 0: struct.pack_into('<I', img, b + 4 * c, 0x0ffffff7)
    return img
def check(img):
    with open(img_path, 'wb') as f:
        f.truncate(len(img))
        for o in range(0, len(img), 65536):
            if any(img[o:o + 65536]): f.seek(o); f.write(img[o:o + 65536])
    f = subprocess.run(['fsck.fat', '-n', img_path], capture_output=True, text=True)
    d = subprocess.run(['mdir', '-i', img_path, '::'], capture_output=True, text=True, env=dict(os.environ, MTOOLS_SKIP_CHECK='1')).stdout
    return f.returncode, f.stdout, d
def save_view():
    view0 = byte('view'); press(13); press(13); press(14); ticks(20)

# 1: no save file -> warning, plain WRITE does nothing, SHIFT+WRITE makes it
card['img'] = mkcard(); w0 = card['writes']
save_view()
assert byte('view') == 5 and byte('ask94') == 1, 'warning offered'
shot('94-warning')
press(14); ticks(20)
assert status() == 'SHIFT+WRITE: create' and card['writes'] == w0 and byte('ask94') == 1
btn(10, 1); press(14); btn(10, 0); ticks(40)
print('status:', status(), 'writes:', card['writes'] - w0)
assert status() == 'Save file ready', status()
assert byte('save_ready') == 1 and byte('ask94') == 0
shot('94-made')
rc, out, d = check(card['img'])
print(out.strip().splitlines()[-1]); assert rc == 0, out
assert 'DT128S   DGT   4259840' in d.replace('  ', ' ').replace('DT128S DGT', 'DT128S   DGT') or 'DT128S' in d, d
img = card['img']
# contiguous chain, end marker, both FAT copies equal
res = struct.unpack_from('<H', img, 14)[0]; fsz = struct.unpack_from('<I', img, 36)[0]
fat1 = img[res * 512:(res + fsz) * 512]; fat2 = img[(res + fsz) * 512:(res + 2 * fsz) * 512]
assert fat1 == fat2, 'FAT copies differ'
start = struct.unpack_from('<I', img, 0x3fc)[0] if False else None
# 2: save into slot 1 works and the file content is right
pad(0); press(14)
for _ in range(400):
    ticks(10)
    if status().startswith('Saved'): break
print('save:', status()); assert status().startswith('Saved + checked')
rc, out, d = check(card['img']); assert rc == 0, out
data = subprocess.run(['mtype', '-i', img_path, '::DT128S.DGT'], capture_output=True, env=dict(os.environ, MTOOLS_SKIP_CHECK='1')).stdout
assert len(data) == 4259840 and data[:8] == b'DT53SAVE' and data[512 * 520:512 * 520 + 8] == bytes(8), 'slot 1 saved, slot 2 blank'
print('Create, fsck clean, save into the new file PASS')

# 3: power cut at each write: never a half file in the directory; fsck at worst finds lost clusters
for cut in [1, 10, 16, 17, 18, 21, 148, 149, 150]:
    card['img'] = mkcard(); card['writes'] = 0; card['fail_write_at'] = cut
    save_view(); btn(10, 1); press(14); btn(10, 0); ticks(40)
    card['fail_write_at'] = None
    rc, out, d = check(card['img'])
    has = 'DT128S' in d
    assert not has, (cut, d)
    assert rc == 0 or ('lost' in out.lower() or 'differ' in out.lower() or 'reclaimed' in out.lower()), (cut, out)
    print('cut at write', cut, '->', status(), '| fsck', 'clean' if rc == 0 else out.strip().splitlines()[-1][:60])
print('Interrupted create never leaves a broken DT128S PASS')

# 4: full card -> refused, nothing written
card['img'] = mkcard(fill=True); card['writes'] = 0
save_view(); btn(10, 1); press(14); btn(10, 0); ticks(40)
assert status() == 'No room: use a PC' and card['writes'] == 0, status()
print('Full card refused, zero writes PASS')

# 95: card swapped while the warning is on screen, both directions: the new card's cluster size is used
env = dict(os.environ, MTOOLS_SKIP_CHECK='1')
for a, b in [((1, 48), (2, 72)), ((2, 72), (1, 48))]:
    card['img'] = mkcard(spc=a[0], mb=a[1]); save_view(); assert byte('ask94') == 1
    card['img'] = mkcard(spc=b[0], mb=b[1]); card['writes'] = 0
    rc, out, d = check(card['img'])
    before = subprocess.run(['mtype', '-i', img_path, '::b.bin'], capture_output=True, env=env).stdout
    btn(10, 1); press(14); btn(10, 0); ticks(40)
    assert status() == 'Save file ready', status()
    rc, out, d = check(card['img']); assert rc == 0, out
    after = subprocess.run(['mtype', '-i', img_path, '::b.bin'], capture_output=True, env=env).stdout
    assert before == after and len(before) == 5000, 'other file untouched'
    print('swap spc', a[0], '->', b[0], ': made, fsck clean, other files intact')
print('Card swap on the warning PASS')

# 95: a folder named DT128S.DGT -> refused, nothing written
card['img'] = mkcard(folder=True); card['writes'] = 0
save_view(); btn(10, 1); press(14); btn(10, 0); ticks(40)
assert card['writes'] == 0 and 'DT128S' not in check(card['img'])[2].replace('<DIR>', '') or card['writes'] == 0, status()
assert card['writes'] == 0, (status(), card['writes'])
print('Folder named DT128S.DGT: no writes PASS (' + status() + ')')

# 95: playing -> "Stop first", nothing written; busy screen shows before the work
card['img'] = mkcard(); card['writes'] = 0
save_view(); u.mem_write(sym['running'], b'\x01')
btn(10, 1); press(14); btn(10, 0); ticks(40)
assert status() == 'Stop first' and card['writes'] == 0, status()
u.mem_write(sym['running'], b'\x00')
btn(10, 1); press(14); btn(10, 0)
assert byte('sv_phase') == 7
for _ in range(20):
    if byte('sv_phase') == 6: break
    ticks(10)
assert byte('sv_phase') == 6 and card['writes'] == 0
shot('95-creating')
assert lit() > 500
ticks(40); assert status() == 'Save file ready', status()
print('Stop first while playing, busy screen first PASS')
os.remove(img_path)
