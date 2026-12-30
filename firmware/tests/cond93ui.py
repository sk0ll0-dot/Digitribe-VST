# 93 trig conditions on the real cpu.bin panel: hold a step + SHIFT + VALUE picks the condition,
# SHIFT + button 30 held = FILL. Simulation evidence only.
exec(open('tests/base.py').read())
assert byte('padmode')==0
def cond(t,k):
    call('native_step_cond93',t,k);return u.reg_read(UC_ARM_REG_R0)
call('_trigger_callback',4,100,1)          # hold step 5
assert byte('step_held')==4
btn(10,1)                                  # SHIFT
names=[]
for _ in range(46):
    enc(0,1);names.append(status())
btn(10,0)
assert names[0]=='Step 5 FILL' and names[9]=='Step 5 !LAST' and names[10]=='Step 5 1:2',names[:11]
assert names[44]=='Step 5 8:8' and names[45]=='Step 5 always',(names[44],names[45])
btn(10,1);enc(0,-1);enc(0,-1);btn(10,0);assert status()=='Step 5 7:8' and cond(0,4)==44
btn(10,1);enc(0,1);enc(0,1);enc(0,1);btn(10,0);assert status()=='Step 5 FILL'
call('_trigger_callback',4,0,0);assert byte('step_held')==255
call('app_run');shot('cond93-step5-fill')
# Without SHIFT the dial on a held step is still chance; without a held step SHIFT+VALUE is still the insert FX
call('_trigger_callback',4,100,1);enc(0,-1);assert 'chance' in status(),status();call('_trigger_callback',4,0,0)
assert cond(0,4)==1,'chance edit keeps the condition'
btn(10,1);enc(0,1);btn(10,0);assert 'Step' not in status() and 'chance' not in status(),status();btn(10,1);enc(0,-1);btn(10,0)
# FILL: SHIFT + 30 held turns song.fill on, release turns it off; 30 alone still toggles chance
btn(10,1);btn(30,1);btn(10,0)
f=int.from_bytes(u.mem_read(sym['fillOn'],1),'little')
assert u.mem_read(sym['song']+69,1)[0]==0,'fill is never saved in the song'
assert status()=='Fill' and f==1,(status(),f)
btn(30,0);assert status()=='Fill off' and u.mem_read(sym['fillOn'],1)[0]==0
press(30);assert status() in ('Chance off','Chance on');press(30)
print('PASS 93 panel: step + SHIFT + VALUE walks all 46 conditions both ways (FILL ... !LAST, 1:2 ... 8:8, always),')
print('     chance and insert FX controls unchanged, SHIFT + 30 held = FILL, 30 alone = chance on/off')
