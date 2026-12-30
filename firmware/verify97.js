const fs=require('fs'),assert=require('assert')
eval(fs.readFileSync('session97.js','utf8'))
const [header,...rows]=JSON.parse(fs.readFileSync('../usb.json'))
const ask=async(cmd,[a,b,id])=>{
 const index=a+128*b
 const reply=index===16381?[...header]:index===16382?header:rows[index]
 if(index===16381){reply[7]=a;reply[8]=b}
 return [240,...reply,247]
}
extract97(ask,false,()=>{}).then(s=>{
 assert.equal(s.events.length,313)
 assert.equal(s.events[305][0],6000)
 fs.writeFileSync('../session.json',JSON.stringify(s))
 console.log('ARM replies to Studio JSON PASS')
})
