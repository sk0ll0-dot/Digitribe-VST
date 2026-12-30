"""Offline DSP replay. Input events use absolute 48 kHz frame offsets."""
import argparse,ctypes as ct,json,wave,subprocess,sys
from pathlib import Path
from contextlib import ExitStack
def encode(src,dest):
    subprocess.run(['ffmpeg','-loglevel','error','-n','-i',str(src),'-codec:a','libmp3lame','-q:a','2',str(dest)],check=True)

def replay(path,out,track=None):
    if sys.byteorder!='little': raise ValueError('Little endian required')
    spec=json.loads(Path(path).read_text())
    frames=spec['frames']
    if type(frames)!=int or not 1<=frames<=48000*3600: raise ValueError('Invalid duration')
    last=0
    for row in spec['events']:
        if len(row) not in (3,6): raise ValueError(row)
        t,op,*args=row
        bounds={'part':[15,12,255,255],'hit':[15,127,127,31],'trigger':[268435455],'param':[65535],'config':[65535],'tempo':[300]}[op]
        if len(args)!=len(bounds) or type(t)!=int or not last<=t<frames or any(type(x)!=int or not 0<=x<=m for x,m in zip(args,bounds)): raise ValueError(row)
        last=t
    lib=ct.CDLL(str(Path(__file__).resolve().with_name('render96.so')))
    lib.start96()
    with ExitStack() as stack:
        src=stack.enter_context(wave.open(str(track),'rb')) if track else None
        if src and src.getparams()[:3]!=(1,2,12000):raise ValueError('Use 12 kHz mono PCM16')
        file=stack.enter_context(open(out,'xb'))
        w=stack.enter_context(wave.open(file,'wb'))
        w.setparams((2,2,48000,0,'NONE',''))
        pcm=(ct.c_int16*512)()
        pos=0
        for t,op,*args in spec['events']+[[frames,'end']]:
            while pos<t:
                if src and lib.free96()>=64:
                    n=lib.free96()
                    data=src.readframes(n)
                    done=src.tell()==src.getnframes()
                    if not data and not done: raise ValueError('Truncated WAV')
                    if not lib.feed96(data,len(data)//2,done):raise RuntimeError('FIFO full')
                    if done:src=None
                count=min(256,t-pos)
                lib.render96(pcm,count)
                w.writeframesraw(bytes(pcm)[:4*count])
                pos+=count
            if op!='end':getattr(lib,op+'96')(*args)
        if lib.misses96():raise RuntimeError('Stream underrun')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('input',type=Path)
    p.add_argument('--track',type=Path)
    p.add_argument('--mp3',action='store_true')
    a=p.parse_args()
    wav=a.input.with_suffix('.wav')
    if a.input.suffix!='.wav': replay(a.input,wav,a.track)
    if a.mp3:encode(wav,wav.with_suffix('.mp3'))
