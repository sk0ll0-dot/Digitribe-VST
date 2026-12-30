exec(open('tests/base.py').read())
labels=open('cpu/src/apps/monosynth/monosynth.c').read().split('enum { M_PART,')[1].split('M_RATE71')[0]
index=labels.count(',')+1
for d,expected in [(1,1),(1,2),(1,3),(1,0),(-1,3)]:
 call('menu_change',index,d&0xffffffff)
 assert byte('rate71')==expected
print('Capture menu forward and reverse wrap PASS')
