import numpy as np, wave, json,base64,struct,zlib
from pathlib import Path
out=Path('Pulse10')
(out/'WAV').mkdir(parents=True,exist_ok=True)
rng=np.random.default_rng(89)
def wav(path,x):
 with wave.open(str(path),'wb') as w:
  w.setparams((1,2,12000,0,'NONE','NONE'))
  w.writeframes((x*32000).astype('<i2').tobytes())
names='Sub-Kick Wire-Snare Acid-Stab Open-Hat Closed-Hat Clap Rim Low-Tom Cowbell Zap'.split()
raw=bytearray(); hits=[]
for k,name in enumerate(names):
 n=[2048]*4+[1344,1344,1408]*2
 t=np.arange(n[k])/12000
 E=lambda d:np.exp(-t/d)
 S=lambda f:np.sin(2*np.pi*f*t)
 def drop(f,g,d):return np.sin(2*np.pi*(f*t+g*d*(1-E(d))))
 noise=rng.normal(size=len(t))
 hp=np.diff(noise,prepend=0)
 metal=sum(np.sign(S(f)) for f in [823,1197,1741,2391,3217,3983])
 hat=.5*hp+.22*np.diff(metal,prepend=0)
 clap=sum(np.where(t>=s,np.exp(-(t-s)/.006),0) for s in [0,.009,.018,.028])
 x=[drop(49,205,.009)*E(.092)+.14*hp*E(.0015),
 .82*drop(181,90,.012)*E(.041)+.42*noise*E(.064),
 sum((S(110*i)+S(165*i)+S(261.63*i))/i for i in range(1,10))*E(.065),
 hat*E(.089),hat*E(.016),
 (noise-.5*np.roll(noise,2))*(clap+.33*E(.065)),
 (S(489)+.8*S(1670)+.32*S(2821))*E(.016)+noise*E(.002),
 drop(105,92,.022)*E(.061)+.16*noise*E(.004),
 (np.tanh(3*S(540))+.85*np.tanh(3*S(799)))*E(.043),
 drop(97,2710,.021)*E(.048)][k]
 x=np.tanh(2*x/max(abs(x)))*np.minimum(1,t*4000)*np.minimum(1,(t[-1]-t)*200)
 wav(out/'WAV'/('%02d-%s.wav'%(k+1,name)),x)
 a=np.rint(x*120).astype('int8')
 raw+=a.tobytes();hits.append(a.astype(float)/128)
assert len(raw)==16384
banks=[raw[i:i+4096] for i in range(0,len(raw),4096)]
(out/'Pulse10.json').write_text(json.dumps(dict(format='DGT-KIT-1',checks=list(map(zlib.crc32,banks)),data=[base64.b64encode(b).decode() for b in banks])))
h=bytearray(512);h[:8]=b'DTKIT083'
for i in range(32):struct.pack_into('<I',h,8+4*i,zlib.crc32(raw[i*512:(i+1)*512]))
struct.pack_into('<I',h,136,zlib.crc32(h[:136]))
(out/'DTKIT.DGT').write_bytes(h+raw)
mix=np.zeros(12000*12)
def play(i,p,v):mix[p:p+len(hits[i])]+=v*hits[i]
for i in range(10):play(i,3600*i,.8)
for j in range(64):
 p=42000+j*1406+(100 if j%2 else 0)
 for i,steps in enumerate([[0,4,8,12],[4,12],[3,10],[6,14],[2,5,9,11,15],[12],[7],[13],[1],[15]]):
  if j%16 in steps and (i<7 or j//16==i-7 or j>=48):play(i,p,[1,.65,.45,.36,.33,.51,.43,.65,.35,.32][i])
wav(out/'Preview.wav',np.tanh(mix))
