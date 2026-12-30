set -eu
export BFIN_TOOLCHAIN="$BFIN_BIN/"
export PATH=$BFIN_TOOLCHAIN:$PATH
make -C dsp -j4 MODULE=monosynth
python3 - <<'PY'
# 53: the loader is stored LZ53-compressed and unpacked into DDR just before the DSP boot.
import zlib, tools_lz53 as lz
b=open('dsp/build/bfin.ldr','rb').read()
c=lz.compress(b)
assert lz.decompress(c,len(b))==b and len(b)<=57344
# 60: the packed loader lives on the card (DGTEXT.BIN, A/B like DGTAPP.BIN), not in on-chip RAM.
open('dsp/build/bfin.lz','wb').write(bytes(c))
open('cpu/src/resources/bfin_ldr.h','w').write('const unsigned int bfin_ldr_len = '+str(len(b))+';\nconst unsigned int bfin_ldr_crc = '+str(zlib.crc32(b))+'u;\n'
  'const unsigned int dt_ext_len = '+str(len(c))+';\nconst unsigned int dt_ext_crc = '+str(zlib.crc32(bytes(c)))+'u;   // packed loader = DGTEXT.BIN payload\n')
print('ldr',len(b),'packed',len(c))
PY
