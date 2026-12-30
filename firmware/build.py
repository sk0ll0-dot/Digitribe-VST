from pathlib import Path
import subprocess as sp,os,shlex,concurrent.futures
root=Path(__file__).resolve().parent
os.chdir(root)
prefix=os.environ.get('ARM_ROOT','/usr')
os.environ.setdefault('BFIN_BIN','/opt/uClinux/bfin-elf/bin')
for f in ['native.sh','cpu/picolibc.specs']:
 Path(f).write_text(Path(f+'.in').read_text().replace('@ARM_ROOT@',prefix))
Path('cpu/src/resources').mkdir(parents=True,exist_ok=True)
Path('out').mkdir(exist_ok=True)
sp.run(['python3','sounds89.py'],check=True)
os.environ["PATH"]=prefix+'/bin'+':'+os.environ['PATH']
assert not Path('cpu/build').exists() and not Path('dsp/build').exists()
sp.run(['sh','dspbuild.sh'],check=True)
lines=Path('native.sh').read_text().splitlines()
os.chdir('cpu')
cmd=shlex.split(lines[3])[:-4]
link=next(l for l in lines if l.startswith('arm-none-eabi-gcc ./build'))
def compile(o):
 src=o[len('./build/'):-2]
 Path(o).parent.mkdir(exist_ok=True,parents=True)
 if src.endswith("monosynth/monosynth.c"):return
 sp.run(cmd+(['-mthumb'] if src.endswith(('link.c','freetribe.c','diag.c')) else [])+['-c',src,'-o',o],check=True)
with concurrent.futures.ThreadPoolExecutor(4) as pool:
 list(pool.map(compile,[o for o in shlex.split(link) if o.startswith('./build/') and o.endswith('.o')]))
os.chdir(root)
sp.run(['python3','pack91.py'],check=True)

print('Experimental Build 93 Alpha 1')
