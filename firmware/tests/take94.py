exec(open('tests/base.py').read())
exec(compile(open('takebank.py').read().split("if __name__")[0],"takebank.py","exec"))
import tempfile
with tempfile.TemporaryDirectory() as root:
 paths=[]
 for rate in (12000,6000,3000,1500):
  paths.append(root+'/'+str(rate)+'.wav')
  with wave.open(paths[-1],'wb') as w:
   w.setparams((1,2,rate,0,'NONE',''))
   w.writeframes(b'\x00\x80\xff\x7f'*32768)
 blob=bank(paths)
 assert len(blob)==1153*512
 try: bank(paths+[paths[0]])
 except ValueError: pass
 else: raise AssertionError
 addr=sym['stage70']
 for i in range(64):
  start=512+9216*i
  u.mem_write(sym['take72'],bytes([i]))
  u.mem_write(addr,bytes(blob[start:start+4608]))
  call('valid72',addr)
  assert u.reg_read(UC_ARM_REG_R0)
  assert blob[start+512:start+514]==b'\x80\x7f'
 u.mem_write(addr+512,b'\0')
 call('valid72',addr)
 assert not u.reg_read(UC_ARM_REG_R0)
 print('64 ARM take validations, overflow and corruption rejection PASS')
 packed=bank(paths*2,True)
 for i in range(64):
  start=512+9216*i
  u.mem_write(sym['take72'],bytes([i]))
  u.mem_write(addr,bytes(packed[start:start+4608]))
  call('valid72',addr)
  assert u.reg_read(UC_ARM_REG_R0)
  assert packed[start+512:start+4608]==bytes([240])*4096
  assert struct.unpack_from('<I',packed,start+16)[0]==4096+8192*(4+i//8%4)
 print('Packed take bank x64 PASS')
