async function extract97(ask,start,report){
 async function request(index,token){
  const r=await ask(21,[index&127,index>>7,token])
  const word=i=>r.slice(i,i+5).reduceRight((v,x)=>v*128+x,0)
  if(r[7]!==92||r[8]+128*r[9]!==index||!r[10]||(index<16382&&token&&token!==r[10]))
   throw Error('Stop and disarm. Use the ARM sequencer and wait for transfers to finish.')
  return [r[10],word(11),word(16)]
 }
 if(start){await request(16383,97);return}
 const [id]=await request(16381,0)
 const [frozen,flags,end]=await request(16382,id)
 const count=flags&65535,full=!!(flags&65536)
 if(id!==frozen||count<304||count>12288||end>3599000)throw Error('Missing or unsupported session (maximum 59m 59s).')
 const events=[]
 let last=0
 for(let k=0;k<count;k++){
  const [,ms,data]=await request(k,id)
  if(ms<last||ms>end||data>4294967295)throw Error('Invalid event. Retry export.')
  const op=data>>>30,v=data&0x3fffffff
  if(op===0)events.push([ms*48,'trigger',v])
  else if(op===1||op===2)events.push([ms*48,op===1?'config':'param',v])
  else events.push([ms*48,'tempo',v])
  last=ms
  if(k%64===0)report(k,count)
 }
 return {format:'Digitribe97',frames:((full?last:end)+1000)*48,events,truncated:full}
}
