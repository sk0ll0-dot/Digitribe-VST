exec(open('tests/base.py').read())
import zlib,struct
def w(n,x):u.mem_write(sym[n],struct.pack('<I',x))
def word(b,i):return struct.unpack_from('<I',b,i)[0]
def slotok(a):
 n=word(a,8);c=word(a,12)
 return a[:4]==b'DGT1' and word(a,4)==0x80000000 and 256<=n<=130560 and not n%4 and word(a,16)==c^0xffffffff and word(a,512)==0xe59f009c and not any(a[24:512]) and not any(a[512+n:]) and zlib.crc32(a[512:512+n])==c
def dspok(x,ref):
 n=word(ref,4)
 return x[:16]==ref[:16] and zlib.crc32(x[512:512+n])==word(ref,8)
def img(name):return Path('out/SD-ROOT/DGT'+name+'.BIN').read_bytes()[:131072]
old=img('APP');ox=img('EXT')
b=Path('out/Digitribe92-Legacy.dgt').read_bytes()
n,x,c,y=struct.unpack_from('<4I',b,44)
new=struct.pack('<4s5I',b'DGT1',0x80000000,n,c,~c&0xffffffff,2).ljust(512,b'\0')+b[64:64+n]
nx=struct.pack('<4s3I',b'DGX1',x,y,~y&0xffffffff).ljust(512,b'\0')+b[64+n:]
new=new.ljust(131072,b'\0');nx=nx.ljust(131072,b'\0')
assert slotok(old) and slotok(new) and dspok(ox,ox) and dspok(nx,nx)
def capture(u,a,size,d):
 l=u.reg_read(UC_ARM_REG_R0);ptr=u.reg_read(UC_ARM_REG_R1)
 trace.append((l,bytes(u.mem_read(ptr,512))))
 u.reg_write(UC_ARM_REG_R0,int(len(trace)!=fail));u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE,capture,None,sym['sec_put'],sym['sec_put'])
def run(at,xt,failat=0):
 global trace,fail
 trace=[];fail=failat
 for name,v in dict(up_phase=7,up_pos=0,up_target=at,up_xtarget=xt,up_xsize=x,up_size=n,up_lba=100,up_len=512,up_runs=1,ext_lba=1000,ext_len=512,ext_runs=1).items():w(name,v)
 u.mem_write(0xc1100000,new);u.mem_write(0xc1120000,nx)
 for _ in range(150):
  call('app_run')
  if byte('up_phase') in (5,6):break
 assert byte('up_phase')==(6 if fail else 5)
 if fail:assert len(trace)==fail and byte('up_err')==6
 return trace
count=0
for at in [0,1]:
 for xt in [0,1]:
  writes=run(at,xt)
  a=bytearray(131072);e=bytearray(131072)
  for i,(l,data) in enumerate(writes):
   isapp=l<1000;idx=l-(100+256*at if isapp else 1000+256*xt)
   assert 0<=idx<256
   target=a if isapp else e
   target[idx*512:idx*512+512]=data
   if slotok(a):assert a==new and dspok(e,nx) and i==len(writes)-1
   else:assert slotok(old) and dspok(ox,ox)
   count+=1
  assert a==new and e==nx
  for k in [1,2,len(writes)-257,len(writes)-256,len(writes)-255,len(writes)]:
   assert run(at,xt,k)==writes[:k]
print(count,'sector boundaries across 4 A/B layouts and 24 injected I/O failures PASS')
# Reuse known-good bodies with old headers and model every prefix tear of each header.
# A generation-zero copy of the running image is the inactive slot before this update.
prior=old[:20]+bytes(4)+old[24:]
assert slotok(prior)
a=bytearray(prior);e=bytearray(ox)
tears=0
for l,data in writes:
 isapp=l<1000;idx=l-(100+256*at if isapp else 1000+256*xt)
 target=a if isapp else e
 start=idx*512
 if idx==0:
  for k in range(513):
   trial=data[:k]+target[k:]
   if isapp and slotok(trial) and 1<word(trial,20)<0x80000001:
    assert trial[512:]==new[512:] and dspok(e,nx)
   if not isapp:assert a==prior and word(a,20)==0
   tears+=1
 else:
  assert not any(target[:512])
 target[start:start+512]=data
assert a==new and dspok(e,nx) and e[512*((x+511)//512+1):]==ox[512*((x+511)//512+1):]
print(tears,'header prefix tears PASS')
