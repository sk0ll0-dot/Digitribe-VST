# Keep real parameter sender and replace only its downstream SPI service.
exec(open('tests/base.py').read().replace("('ft_set_module_param ft_get","('svc_dsp_set_module_param ft_get"))
import json,struct
def put(name,v):u.mem_write(sym[name],struct.pack('<I',v))
def byteput(name,v):u.mem_write(sym[name],bytes([v]))
def query(k,token=0):
 q=0xc1150000
 u.mem_write(q,bytes([125,68,71,1,21,k&127,k>>7,token,3]))
 call('dt_reply',q,9,q+128)
 r=list(u.mem_read(q+128,21))
 assert sum(r)%128==0 and r[4:7]==[68,3,92] and r[7]+128*r[8]==k
 return r
def unpack(r,i):return sum(r[i+j]<<(7*j) for j in range(5))
byteput('g_dsp_ready',1)
assert not query(16383,96)[9]
t=query(16383,97)[9]
assert t and not query(16383,97)[9]
assert not query(0,t)[9]
byteput('running',1)
assert not query(16382,t)[9]
for i in range(8):
 ms+=125
 call('ft_set_module_param',0,0x3116,(i%3)|(48<<4)|(120<<11)|(6<<18))
byteput('running',0)
ms+=250
assert not query(16382,t+1)[9]
r=query(16382,t)
assert unpack(r,10)==313 and unpack(r,15)==1250
rows=[query(k,t) for k in range(313)]
assert unpack(rows[305],10)==125 and unpack(rows[-1],10)==1000
assert not query(313,t)[9] and query(16382,t)==r
Path('../usb.json').write_text(json.dumps([r]+rows))
t=query(16383,97)[9]
put('count97',12287)
call('ft_set_module_param',0,0x3117,0x100)
call('ft_set_module_param',0,0x3116,123)
assert unpack(query(16382,t),10)==12288+65536
assert unpack(query(12287,t),15)==0x80000100 and card['writes']==0
print('ARM capture, transport exclusion, timing, token, retry, overflow and zero card writes PASS')
