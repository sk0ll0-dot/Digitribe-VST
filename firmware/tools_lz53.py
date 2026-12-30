# LZ53: tiny LZSS for the embedded Blackfin loader. Flag byte (LSB first), bit 1 = match.
# Match: 2 bytes, offset 1..4096 (12 bits), length 3..18 (4 bits). Decoder is ~25 lines of C.
def compress(b):
    out=bytearray();i=0;n=len(b);heads={}
    while i<n:
        fpos=len(out);out.append(0);flags=0
        for k in range(8):
            if i>=n:break
            best=(0,0)
            for j in reversed(heads.get(b[i:i+3],[])[-64:]):
                if i-j>4096:break
                l=0
                while l<18 and i+l<n and b[j+l]==b[i+l]:l+=1
                if l>best[0]:best=(l,i-j)
                if l==18:break
            if best[0]>=3:
                l,o=best;flags|=1<<k;o-=1
                out+=bytes([o&255,((o>>8)<<4)|(l-3)])
                for t in range(i,i+l):heads.setdefault(b[t:t+3],[]).append(t)
                i+=l
            else:
                out.append(b[i]);heads.setdefault(b[i:i+3],[]).append(i);i+=1
        out[fpos]=flags
    return bytes(out)
def decompress(c,n):
    o=bytearray();p=0
    while len(o)<n:
        f=c[p];p+=1
        for k in range(8):
            if len(o)>=n:break
            if f>>k&1:
                a,b2=c[p],c[p+1];p+=2;off=(a|(b2>>4)<<8)+1;l=(b2&15)+3
                for _ in range(l):o.append(o[-off])
            else:o.append(c[p]);p+=1
    return bytes(o)
if __name__=='__main__':
    import sys
    b=open(sys.argv[1],'rb').read();c=compress(b);assert decompress(c,len(b))==b;print(len(b),len(c))
