exec(open('tests/base.py').read())
def put(n,v):u.mem_write(sym[n],bytes([v]))
for phase in (2,3,4,7,8,9):
 pin=1;ms+=400;call('app_run')
 pin=0;ms+=10;call('app_run')
 assert byte('power_fade')==1
 # Keep the updater in the requested write phase during this simulated stall.
 put('running',1);put('up_phase',phase)
 ms+=2010;call('app_run')
 assert not byte('power_fade') and not byte('shutdown86')
 put('up_phase',0);put('running',0)
 ms+=3000;call('app_run')
 assert not byte('power_fade') and not byte('shutdown86')
assert not any(n=='dev_board_power_off' for n,k,v in calls)
print('All six update write phases cancel power hold and require release PASS')
def enter():
 press(9);assert byte('view')==1
 put('menu_at',110);ticks(350);shot('menu92');press(12);assert byte('view')==10
def confirm():
 btn(10,1);press(12);btn(10,0)
enter();ticks(300);shot('return')
press(13);assert byte('view')==1
press(12);assert byte('view')==10
press(12);assert byte('view')==1 and not byte('shutdown86')
for field,vals in [('up_phase',[1,2,3,4,7,8,9]),('running',[1]),('recording',[1]),('phase_io',[1]),('sv_phase',[1]),('test88',[1,2])]:
 for v in vals:
  put(field,v);press(12);assert byte('view')==1
  put(field,0);press(12);assert byte('view')==10
  put(field,v);confirm();assert not byte('shutdown86')
  put(field,0);put('view',1)
press(12);confirm()
assert byte('shutdown86') and sum(n=='dev_board_power_off' for n,k,v in calls)==1 and card['writes']==0
print('Return entry, cancel, busy precheck and confirmation, one shutdown, zero card writes PASS')
