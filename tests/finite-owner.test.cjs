'use strict';
// Fault injection over an opaque named provider; no native bridge or console.
const assert=require('node:assert/strict'),fs=require('node:fs/promises'),os=require('node:os'),path=require('node:path'),crypto=require('node:crypto');
const subject=require('../build/module/server/finite-owner.cjs'),K=subject.constants;
async function fixture(options={}){
 const directory=await fs.mkdtemp(path.join(os.tmpdir(),'izdoom0182-owner-'));
 const state=Buffer.from(await fs.readFile(path.join(__dirname,'../build/module/switch/state.bin')));
 const put=(i,v)=>state.writeUInt32LE(v,K.FIRST+i*4),calls=[],queue=[],releases=[];
 let leased=false,closed=false,append=0,reads=0;
 put(9,1);put(10,K.FRAMES);put(23,8192);
 const spec=JSON.parse(await fs.readFile(path.join(__dirname,'../build/module/server/audio-spec.json')));
 const fixed=Object.freeze(Object.fromEntries(K.NAMES.map(n=>[n,Object.freeze({opaque:true})])));
 const client={base:0x10000000,bytes:4096,async write(offset,bytes){assert.equal(offset,0x300);assert.equal(bytes.length,8);},
  async call(name,args){
   calls.push({name,args});
   if(options.fail===name)throw Error('injected-native-failure');
   switch(name){
    case 'GetAudioOutSampleRate':return 48000n;
    case 'GetAudioOutChannelCount':return 2n;
    case 'GetAudioOutSampleFormat':return 2n;
    case 'SetAudioOutBufferInfo':
     assert.deepEqual(args.slice(1),[BigInt(0x20000000+K.PCM_OFFSET),BigInt(K.PCM_BYTES),BigInt(K.PCM_BYTES)]);return 0n;
    case 'AppendAudioOutBuffer':
     if(++append===options.rejectAppend)return 0n;
     if(append===options.ambiguousAppend)throw Error('lost-append-result');
     queue.push(args[1]);return 1n;
    case 'FlushAudioOutBuffers':releases.push(...queue.splice(0));return 1n;
    case 'GetReleasedAudioOutBuffer':
     if(options.unknownRelease)return 0xdeadn;
     return releases.shift()||0n;
    case 'GetAudioOutBufferCount':return options.nonempty?1n:BigInt(queue.length+releases.length);
    case 'CloseAudioOut':closed=true;return 0n;
    default:return 0n;
   }
  }};
 const rpc={a:{session:'mock-owned-session'},async read(address,bytes){reads++;assert.equal(address,0x40000000);assert.equal(bytes,1024);return Buffer.from(state);},
  async write(address,bytes){assert.equal(bytes.length,4);const at=address-0x40000000;assert([K.FIRST+14*4,K.FIRST+15*4,K.FIRST+16*4,K.FIRST+8*4].includes(at));bytes.copy(state,at);}};
 const common={fixed,acquireStorage(){assert(!leased);leased=true;},releaseStorage(){assert(leased);leased=false;}};
 const owner=await subject.create({directory,mapped:0x40000000,rpc,app:{id:'izdoom-prime18',manifest:{version:'0.18.2-experimental'},fingerprint:'a'.repeat(64)}},
  {common,spec,createClient:async()=>client,qualify:async()=>({base:0x20000000,bytes:K.PRIVATE_BYTES})});
 return {owner,state,put,calls,async ready(){assert(owner.pending(state));await owner.afterBatch(state);},async start(){
  put(9,2);put(11,1);assert(!owner.pending(state));put(11,2);put(17,0xfffffff0);put(18,7);
  assert(owner.pending(state));await owner.afterBatch(state);},get leased(){return leased;},get closed(){return closed;},get reads(){return reads;},
  async remove(){await fs.rm(directory,{recursive:true,force:true});}};
}
(async()=>{
 let cases=0;
 const f=await fixture();try{
  f.put(9,6);assert(!f.owner.pending(f.state));assert.equal(f.calls.length,0);f.put(9,1);
  await f.ready();assert(f.leased);assert.equal(f.calls.filter(c=>c.name==='AppendAudioOutBuffer').length,32);
  assert.equal(new Set(f.calls.filter(c=>c.name==='AppendAudioOutBuffer').map(c=>String(c.args[1]))).size,32);
  assert.equal(f.calls.filter(c=>c.name==='StartAudioOut').length,0);
  await f.start();assert.equal(f.state.readUInt32LE(K.FIRST+8*4),1);
  assert.equal(f.state.readUInt32LE(K.FIRST+15*4),0xfffffff0);
  const count=f.calls.length,reads=f.reads;f.put(9,3);
  for(let i=0;i<1000;i++){f.put(21,i*800);assert(!f.owner.pending(f.state));}
  f.put(28,3);f.put(23,123456);assert.equal(subject.snapshot(f.state).recoveries,3);
  await f.owner.afterBatch(f.state);assert(!f.closed&&f.owner.state().started);
  assert.equal(f.owner.state().counters.stops,0);cases++;
  assert.equal(f.calls.length,count);assert.equal(f.reads,reads);
  await f.owner.close();assert(f.closed&&!f.leased);assert.equal(f.owner.state().counters.releases,32);
  assert.equal(f.owner.state().counters.audioCallsDuringPlay,0);await f.owner.close();cases++;
 }finally{await f.remove();}
 {const f=await fixture();try{f.put(23,0);await assert.rejects(()=>f.ready(),/primed READY/);assert(!f.calls.some(c=>c.name==='AppendAudioOutBuffer'||c.name==='StartAudioOut'));cases++;}finally{await f.remove();}}
 for(const rejected of [1,13,32]){
  const f=await fixture({rejectAppend:rejected});try{await assert.rejects(()=>f.ready());assert(f.closed&&!f.leased);assert.equal(f.owner.state().counters.releases,rejected-1);cases++;}finally{await f.remove();}
 }
 for(const ambiguous of [1,13,32]){
  const f=await fixture({ambiguousAppend:ambiguous});try{await assert.rejects(()=>f.ready());assert(f.leased&&!f.closed);assert(f.owner.state().uncertain);cases++;}finally{await f.remove();}
 }
 for(const fail of ['OpenDefaultAudioOut','StartAudioOut','StopAudioOut','FlushAudioOutBuffers','GetReleasedAudioOutBuffer','GetAudioOutBufferCount','CloseAudioOut']){
  const f=await fixture({fail});try{
   if(fail==='OpenDefaultAudioOut')await assert.rejects(()=>f.ready());
   else{await f.ready();if(fail==='StartAudioOut')await assert.rejects(()=>f.start());else{await f.start();await assert.rejects(()=>f.owner.close());}}
   assert(f.leased&&!f.closed);assert(f.owner.state().uncertain);cases++;
  }finally{await f.remove();}
 }
 for(const option of [{unknownRelease:true},{nonempty:true}]){
  const f=await fixture(option);try{await f.ready();await f.start();await assert.rejects(()=>f.owner.close());assert(f.leased&&!f.closed);cases++;}finally{await f.remove();}
 }
 const result={passed:true,cases,distinctDescriptors:32,hostAudioCallsAfterStartBeforeClose:0,PCMReads:0,PCMCopies:0,
  mockedProvider:true,appendAndStartRequirePrimedPcm:true,consoleAccessed:false,ambiguousOwnershipRetained:true,recoveriesKeepDeviceOpen:true};
 result.sourceSHA256={};
 result.sourceSHA256.owner=crypto.createHash('sha256').update(await fs.readFile(path.join(__dirname,'../build/module/server/finite-owner.cjs'))).digest('hex');
 await fs.writeFile(path.join(__dirname,'../build/owner-qualification.json'),JSON.stringify(result,null,2)+'\n');
 process.stdout.write(JSON.stringify(result)+'\n');
})().catch(e=>{console.error(e);process.exitCode=1;});
