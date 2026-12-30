from pathlib import Path as P
import zlib,struct,hashlib,subprocess,sys
crc=zlib.crc32
kit=P('Pulse10/DTKIT.DGT').read_bytes()
assert len(kit)==16896 and kit[:8]==b'DTKIT083'
assert crc(kit[:136])==struct.unpack_from('<I',kit,136)[0]
for j in range(32):assert crc(kit[512+j*512:1024+j*512])==struct.unpack_from('<I',kit,8+4*j)[0]
d=P('dsp/build/bfin.lz').read_bytes()
ldr=P('dsp/build/bfin.ldr').read_bytes()
import tools_lz53
assert tools_lz53.decompress(d,len(ldr))==ldr
offset=(len(d)+511)&~511
for pulse in [0,1]:
 x=d.ljust(offset,b'\0')+kit if pulse else d
 assert len(x)<=130560
 P('cpu/src/apps/monosynth/source90.h').write_text(f'#define PULSE90 {pulse}\n#define KIT_OFFSET90 {offset}u\n#define KIT_HEADER90 {crc(kit[:136])}u\n')
 P('cpu/src/resources/bfin_ldr.h').write_text(f'const unsigned int bfin_ldr_len={len(ldr)},bfin_ldr_crc={crc(ldr)}u,dt_ext_len={len(x)},dt_ext_crc={crc(x)}u;\n')
 subprocess.run(['bash','native.sh'],check=True)
 a=P('cpu/build/cpu.bin').read_bytes()
 off=int(next(l.split()[0] for l in P("cpu/build/cpu.symbols").read_text().splitlines() if l.endswith(" self91")),16)-0x80000000
 assert a[off:off+4]==bytes(4) and off%4==0
 a=a[:off]+struct.pack("<I",crc(a))+a[off+4:]
 P("cpu/build/cpu.bin").write_bytes(a)
 assert len(a)<=130560 and len(a)%4==0
 payload=struct.pack('<8s6I',b'DGT2S001',92,len(a),len(x),crc(a),crc(x),1)+a+x
 name='Pulse10' if pulse else 'Legacy'
 P('out/Digitribe92-'+name+'.dgt').write_bytes(hashlib.sha256(payload).digest()+payload)
 print(name,len(a),len(x))
