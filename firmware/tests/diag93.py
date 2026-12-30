# Boot journal (diag.c, Thumb since 93): the real dt_checkpoint writes slots 1-3 of
# DGTLOG/BOOT.TXT on a FAT32 image through every sd_cmd/card_init copy. Simulation evidence only.
import sys,subprocess
src=open('tests/base.py').read();exec(src[:src.index('# Boot:')] if '# Boot:' in src else src)
def make_card():
    import tempfile,os
    d=tempfile.mkdtemp(prefix='diag93-',dir='/dev/shm' if os.path.isdir('/dev/shm') else None);f=d+'/card.img'
    subprocess.run(['truncate','-s','140M',f],check=True);subprocess.run(['mkfs.fat','-F','32','-s','4',f],check=True,capture_output=True)
    open(d+'/DIGIBOOT.DGT','wb').write(b'DIGITRIBE-S35-01'+bytes(496))
    open(d+'/BOOT.TXT','wb').write(b''.join((b'DGT23 EMPTY %d\r\n'%i).ljust(512,b' ') for i in range(4)))
    subprocess.run(['mcopy','-i',f,d+'/DIGIBOOT.DGT','::/'],check=True);subprocess.run(['mmd','-i',f,'::/DGTLOG'],check=True)
    subprocess.run(['mcopy','-i',f,d+'/BOOT.TXT','::/DGTLOG/'],check=True)
    b=open(f,'rb').read();subprocess.run(['rm','-rf',d]);return b
CARD=make_card()
img=bytearray(CARD);card['img']=img
for a,n in [(0x01c10000,4096),(0x01c14000,4096)]:
    try:u.mem_map(a,n)
    except UcError:pass
u.mem_write(0x01c14148,(0x222).to_bytes(4,'little'))
u.mem_write(0x01c10814,(0x1003).to_bytes(4,'little'))
R={0x208:0x1aa,0x237:32,0x629:0xc0000000,0x203:0x12340000,0x20d:0x900}
def diag_sd(u,a,size,d):
    cmd,arg,rp,buf=(u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3))
    if cmd==0x2211:u.mem_write(buf,bytes(img[arg*512:arg*512+512]))
    if cmd==0x2a18:img[arg*512:arg*512+512]=u.mem_read(buf,512);card['writes']+=1
    if rp:u.mem_write(rp,R.get(cmd,0).to_bytes(4,'little'))
    u.reg_write(UC_ARM_REG_R0,1);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
for l in allsym:
    if len(l)==3 and l[2]=='sd_cmd' and int(l[0],16)!=sd_at:
        a=int(l[0],16);u.hook_add(UC_HOOK_CODE,diag_sd,None,a,a)
thumb=sys.argv[1]=='thumb'
lba=bytes(img).index(b'DGT23 EMPTY 0')//512
P=0x8001ffc0
def w(a,v):u.mem_write(a,(v&0xffffffff).to_bytes(4,'little'))
w(P,0x44543132);w(P+4,lba);w(P+8,~lba)
for s in (1,2,3):call('dt_checkpoint',s,arm=not thumb)
lines=[bytes(img[(lba+s)*512:(lba+s)*512+60]).split(b'\r')[0].decode() for s in range(4)]
print('\n'.join(lines))
saved=int.from_bytes(u.mem_read(sym['dt_saved'],4),'little');p0=int.from_bytes(u.mem_read(P,4),'little')
assert lines[0].startswith('DGT23 EMPTY 0')
assert lines[1].startswith('DGT35 STEP 1 BOARD RETURNED PINMUX10 00000222'),lines[1]
assert lines[2].startswith('DGT35 STEP 2 PANEL RETURNED MDSTAT'),lines[2]
assert lines[3].startswith('DGT35 STEP 3 READY NONE'),lines[3]
assert saved==4 and p0==0,(saved,p0)
print('PASS diag: boot journal slots 1-3 written, journal closed (%s)'%('Thumb' if thumb else 'ARM'))
if '__dt_checkpoint_from_arm' in sym:
    img[:]=CARD
    w(P,0x44543132);w(P+4,lba);w(P+8,~lba)
    for l in allsym:
        if len(l)==3 and l[2]=='next' and int(l[0],16)>0x80000000:u.mem_write(int(l[0],16),(1).to_bytes(4,'little'))
    for s in (1,2,3):call('__dt_checkpoint_from_arm',s,arm=True)
    l2=[bytes(img[(lba+s)*512:(lba+s)*512+60]).split(b'\r')[0].decode() for s in range(4)]
    assert l2==lines,l2
    call('__dt_due_from_arm',8000,0,arm=True);assert u.reg_read(UC_ARM_REG_R0)==1
    call('__dt_due_from_arm',10,5,arm=True);assert u.reg_read(UC_ARM_REG_R0)==0
    print('PASS diag: same journal when called from ARM code through the linker veneers, dt_due via veneer')
