"""Sk0ll0 Tek | Build a new Digitribe take bank from mono PCM16 WAVs."""
import argparse, struct, wave, zlib

def header(data):
    data=data.ljust(508,b'\0')
    return data+struct.pack('<I',zlib.crc32(data))

def bank(paths, packed=False):
    capacity=8192 if packed else 4096
    levels=(-128,-96,-70,-49,-32,-18,-8,-2,0,2,8,18,32,49,76,127)
    codes=[min(range(16),key=lambda j:abs(levels[j]-x)) for x in range(-128,128)]
    result=bytearray(header(b'DTTAKE72'))
    slot=0
    for path in paths:
        with wave.open(str(path),'rb') as w:
            rate=w.getframerate()
            if w.getnchannels()!=1 or w.getsampwidth()!=2 or rate not in (12000,6000,3000,1500):
                raise ValueError('Expected mono 16-bit PCM at 12000, 6000, 3000 or 1500 Hz')
            shift=(12000,6000,3000,1500).index(rate)
            left=w.getnframes()
            if not left or left>capacity*(64-slot): raise ValueError('Empty WAV or exceeds 64 takes')
            first=slot+1
            while left:
                n=min(left,capacity)
                values=struct.unpack('<%dh'%n,w.readframes(n))
                samples=[min(127,(x+128)//256) for x in values]
                if packed:
                    q=[codes[x+128] for x in samples]+[8]*(8192-n)
                    pcm=bytes(a|(b<<4) for a,b in zip(q[::2],q[1::2]))
                    n=(n+1)//2
                    shift|=4
                else:
                    pcm=bytes(x&255 for x in samples).ljust(4096,bytes(1))
                slot+=1
                result+=header(struct.pack('<8sIIII',b'DTREC072',slot,1,max(n,64)|(shift<<13),zlib.crc32(pcm)))
                result+=pcm+bytes(4608)
                left-=len(values)
            print(path,first,'through',slot)
    return result.ljust(1153*512,b'\0')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('wav',nargs='+')
    parser.add_argument('--packed',action='store_true',help='Alpha 5 only, 4-bit companded playback')
    args=parser.parse_args()
    data=bank(args.wav,args.packed)
    with open('DTTAKES.DGT','xb') as f: f.write(data)
