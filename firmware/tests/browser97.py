from playwright.sync_api import sync_playwright
from pathlib import Path
with sync_playwright() as p:
 b=p.chromium.launch(executable_path='/usr/bin/chromium',args=['--no-sandbox'])
 page=b.new_page()
 page.set_default_timeout(3000)
 page.route('http**/*',lambda route:route.abort())
 page.on('pageerror',lambda e: print(str(e)[:100]))
 page.set_content(Path('../Studio-Session.html').read_text())
 page.locator('nav button').nth(1).click()
 import json
 page.evaluate("""rows=>{
 const i={id:'in',name:'Digitribe',state:'connected',open:async()=>{},close:async()=>{}};
 const o={...i,id:'out',send:q=>{
  const k=q[6]+128*q[7],r=[...rows[k<12288?k+1:0]]
  r[4]=q[5]===1?65:68;r[5]=q.at(-2);r[7]=q[6];r[8]=q[7]
  r[20]=(-r.slice(0,20).reduce((a,b)=>a+b,0))&127
  i.onmidimessage({data:new Uint8Array([240,...r,247])})
 }}
 navigator.requestMIDIAccess=async()=>({inputs:[i],outputs:[o]})
 }""",json.loads(Path('../usb.json').read_text()))
 page.locator('#start97').click()
 page.wait_for_function("document.querySelector('#info97').textContent.includes('Recording')")
 with page.expect_download() as e:page.locator('#finish97').click()
 assert json.loads(e.value.path().read_text())==json.loads(Path('../session.json').read_text())
 print('Studio MIDI mock and downloaded session match PASS')
 b.close()
