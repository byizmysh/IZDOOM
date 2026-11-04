'use strict';
// Finite startup/close controller over the EXISTING named AudioOut provider.
// No function discovery, address definitions, injected code or native loader.
const fs=require('node:fs/promises'),path=require('node:path'),crypto=require('node:crypto');
const FIRST=784,FRAMES=1048576,PCM_BYTES=FRAMES*4,PCM_OFFSET=64*1024*1024,PRIVATE_BYTES=68*1024*1024;
const APP_ID='izdoom-prime18';
const NAMES=Object.freeze(['InitializeAudioOutParameter','OpenDefaultAudioOut','GetAudioOutSampleRate',
 'GetAudioOutChannelCount','GetAudioOutSampleFormat','SetAudioOutBufferInfo','AppendAudioOutBuffer',
 'StartAudioOut','StopAudioOut','FlushAudioOutBuffers','GetReleasedAudioOutBuffer','GetAudioOutBufferCount','CloseAudioOut']);
const check=(v,m)=>{if(!v)throw Error(m);};
const positive=v=>Number.isSafeInteger(v)&&v>0;
function snapshot(state){
 check(Buffer.isBuffer(state)&&state.length===1024,'IZDOOM audio state extent differs');
 const w=Array.from({length:44},(_,i)=>state.readUInt32LE(FIRST+i*4));
 check(w[0]===0x44413138&&w[1]===1&&w[2]===PRIVATE_BYTES&&w[3]===PCM_BYTES&&w[4]===48000&&
  w[5]===2&&w[6]===FRAMES&&w[7]===256&&w[33]===31250000&&w[34]===32&&w[35]===FRAMES*32&&
  w[37]===8&&w[38]===PCM_OFFSET&&w[39]===24000&&w[40]<=32768&&w[41]===0&&w[42]<=1&&w[43]===0x44313847,
  'IZDOOM audio identity or geometry differs');
 check(w[8]<=1&&w[9]<=6&&w[11]<=2&&w[14]<=1,'IZDOOM audio phase differs');
 return {ack:w[8],phase:w[9],initialized:w[10],warm:w[11],error:w[12],exit:!!w[13],armed:w[14],
  latestLo:w[17],latestHi:w[18],elapsedFrames:w[21],writtenFrames:w[23],recoveries:w[28],bankWords:w[36]};
}
async function qualify(context,spec){
 const {rpc,app,directory,mapped}=context;
 check(rpc?.a?.session&&app?.id===APP_ID&&/^[a-f0-9]{64}$/.test(app.fingerprint)&&
  path.isAbsolute(directory)&&positive(mapped),'Invalid IZDOOM audio context');
 const file=path.join(directory,'app-'+app.id+'-'+app.fingerprint.slice(0,16)+'.json');
 const stat=await fs.stat(file);check(stat.isFile()&&stat.size<=2*1024*1024,'Prepared report extent differs');
 const p=JSON.parse(await fs.readFile(file,'utf8')),s=p.privateStorage;
 check(p.session===rpc.a.session&&p.id===app.id&&p.fingerprint===app.fingerprint&&p.ready===true&&
  p.scratchRestored===true&&p.resourcesRetained===true&&s?.bytes===PRIVATE_BYTES&&positive(s.mapped)&&
  s.mapped%4096===0&&s.mapped<=Number.MAX_SAFE_INTEGER-PRIVATE_BYTES&&Number.isInteger(s.memoryFlags)&&
  (s.memoryFlags&6)===6&&mapped<=Number.MAX_SAFE_INTEGER-8388608&&
  (s.mapped>=mapped+8388608||s.mapped+PRIVATE_BYTES<=mapped),'PCM is not this app coherent owned storage');
 check(app.manifest?.memory?.bytes===PRIVATE_BYTES&&app.manifest.memory.initial==='memory.bin.deflate'&&
  app.manifest.memory.encoding==='deflate'&&app.files?.memory?.allocationBytes===PRIVATE_BYTES&&
  Buffer.isBuffer(app.files.memory.bytes)&&app.files.memory.bytes.length===spec.initialImageBytes&&
  spec.initialImageBytes>0&&spec.initialImageBytes<=64*1024*1024&&
  crypto.createHash('sha256').update(app.files.memory.bytes).digest('hex')===spec.initialImageSHA256,
  'Initial game/bank image differs from the packaged build');
 return Object.freeze({base:s.mapped,bytes:PRIVATE_BYTES,file});
}
exports.create=async function(context,dep){
 const {rpc,app,mapped,directory}=context,{common,createClient,spec}=dep;
 check(app?.manifest?.version==='0.18.2-experimental'&&typeof createClient==='function'&&common&&
  Object.isFrozen(common.fixed)&&Object.keys(common.fixed).length===13&&NAMES.every(n=>Object.hasOwn(common.fixed,n)),
  'Existing finite AudioOut provider is required');
 const storage=await (dep.qualify||qualify)(context,spec);
 let client=null,opened=false,openAttempted=false,started=false,closed=false,leased=false,busy=false,uncertain=null;
 let stopped=false,flushed=false,last=null,lastError=null;
 const pending=new Set(),counters={opens:0,appends:0,starts:0,stops:0,flushes:0,releases:0,closes:0,
  pcmCopies:0,pcmReads:0,audioCallsDuringPlay:0};
 const output=path.join(directory,'runtime',APP_ID+'.json');
 await fs.mkdir(path.dirname(output),{recursive:true});
 const status=()=>({opened,started,closed,resourcesRetained:leased,resourcesRetainedUntilTitleExit:true,
  pendingDescriptors:pending.size,uncertain,lastError,counters:{...counters}});
 const save=async()=>fs.writeFile(output,JSON.stringify({format:'izdoom-0182-primed-finite-audio-v1',
  appFingerprint:app.fingerprint,session:rpc.a.session,nominalQueuedSeconds:FRAMES*32/48000,
  experimentalMutablePCM:true,estimatedClockNotDSPCursor:true,hardwareQualified:false,
  initialSetupUsesHost:true,postStartRuntimeHostAudioServices:false,preStartPrimedFrames:8192,preStartPrimedMilliseconds:8192/48,controls:last,...status()},null,2)+'\n');
 const descriptor=i=>BigInt(client.base+0x400+i*64);
 let closing=false;
 async function call(name,args=[]){
  check(NAMES.includes(name),'Operation outside the existing AudioOut interface');
  if(started&&!closing){counters.audioCallsDuringPlay++;throw Error('Audio operation during autonomous play');}
  let value;try{value=await client.call(name,args);}catch(e){uncertain='ambiguous-'+name;throw e;}
  if(typeof value!=='bigint'||value<0n||value>0xffffffffffffffffn){uncertain='invalid-'+name;throw Error(uncertain);}
  return value;
 }
 async function zero(name,args){check(await call(name,args)===0n,name+' rejected');}
 async function writeWord(index,value){const b=Buffer.alloc(4);b.writeUInt32LE(value);await rpc.write(mapped+FIRST+index*4,b);}
 async function prepare(){
  check(last.phase===1&&!last.ack&&!last.error&&last.initialized===FRAMES&&last.writtenFrames===8192&&last.bankWords===spec.bankBytes/4,'GPU primed READY required');
  common.acquireStorage(rpc,storage);leased=true;
  client=await createClient(rpc,common.fixed,4096);
  check(positive(client?.base)&&client.bytes===4096&&client.base%4096===0&&client.base<=Number.MAX_SAFE_INTEGER-4096&&
   (client.base>=storage.base+storage.bytes||client.base+4096<=storage.base)&&
   (client.base>=mapped+8388608||client.base+4096<=mapped),'Audio metadata overlaps app storage');
  const parameter=BigInt(client.base+0x300);await call('InitializeAudioOutParameter',[parameter]);
  const bytes=Buffer.alloc(8);bytes.writeUInt32LE(48000);bytes.writeUInt16LE(2,4);await client.write(0x300,bytes);
  openAttempted=true;await zero('OpenDefaultAudioOut',[BigInt(client.base),parameter]);opened=true;counters.opens++;
  check(await call('GetAudioOutSampleRate',[BigInt(client.base)])===48000n&&
   await call('GetAudioOutChannelCount',[BigInt(client.base)])===2n&&
   await call('GetAudioOutSampleFormat',[BigInt(client.base)])===2n,'AudioOut format differs');
  for(let i=0;i<32;i++){
   await call('SetAudioOutBufferInfo',[descriptor(i),BigInt(storage.base+PCM_OFFSET),BigInt(PCM_BYTES),BigInt(PCM_BYTES)]);
   pending.add(i);counters.appends++;const accepted=await call('AppendAudioOutBuffer',[BigInt(client.base),descriptor(i)]);
   if(accepted===0n){pending.delete(i);throw Error('Finite PCM descriptor rejected');}
   if(accepted!==1n){uncertain='ambiguous-append';throw Error(uncertain);}
  }
  await writeWord(14,1); // One startup handshake; no PCM copied/read.
 }
 async function start(){
  const stable=snapshot(await rpc.read(mapped,1024));
  check(stable.phase===2&&stable.warm===2&&stable.armed===1&&!stable.ack&&!stable.error&&stable.writtenFrames===8192,'Primed PCM and stable console clock required');
  await writeWord(15,stable.latestLo);await writeWord(16,stable.latestHi);
  await zero('StartAudioOut',[BigInt(client.base)]);started=true;counters.starts++;
  await writeWord(8,1);
 }
 async function cleanup(){
  if(closed)return;
  check(!uncertain,'Ambiguous device ownership retains the complete app allocation');closing=true;
  try{
   if(openAttempted){
    check(opened,'Open result is uncertain');
    if(!stopped){await zero('StopAudioOut',[BigInt(client.base)]);stopped=true;counters.stops++;}
    if(!flushed){const r=await call('FlushAudioOutBuffers',[BigInt(client.base)]);check(r===0n||r===1n,'Invalid flush');flushed=true;counters.flushes++;}
    // Bounded queries. The caller may retry close; metadata/payload stay leased.
    for(let i=0;i<32&&pending.size;i++){
     const value=await call('GetReleasedAudioOutBuffer',[BigInt(client.base)]);if(value===0n)break;
     const index=Array.from(pending).find(j=>descriptor(j)===value);
     if(index===undefined){uncertain='unknown-or-duplicate-release';throw Error(uncertain);}
     pending.delete(index);counters.releases++;
    }
    check(!pending.size,'Descriptors still pending; retain PCM and retry close');
    check(await call('GetAudioOutBufferCount',[BigInt(client.base)])===0n,'Audio queue remains nonempty');
    await call('CloseAudioOut',[BigInt(client.base)]);opened=false;counters.closes++;
   }
   if(leased){common.releaseStorage(rpc,storage);leased=false;}closed=true;
  }finally{closing=false;}
 }
 async function guarded(fn){
  check(!busy,'Concurrent finite audio operation');busy=true;
  try{return await fn();}catch(e){lastError=e.message;try{await cleanup();}catch(recovery){e.resourcesRetained=leased;e.restartRequired=!!uncertain;e.cause=recovery;}throw e;}
  finally{await save();busy=false;}
 }
 await save();
 return {pending(state){
   const s=snapshot(state);if(closed)return false;
   if(s.error||s.exit||(s.phase===4||s.phase===5))return true;
   return !started&&(s.phase===1&&!opened||s.phase===2&&s.warm===2);
  },async afterBatch(state){return guarded(async()=>{
   last=snapshot(state);if(last.error||last.exit||(last.phase===4||last.phase===5)){await cleanup();return {returnToMenu:!!last.exit};}
   if(!opened)await prepare();else if(!started&&last.phase===2)await start();
  });},async close(){return guarded(cleanup);},state:status};
};
exports.snapshot=snapshot;exports.constants={FIRST,FRAMES,PCM_BYTES,PCM_OFFSET,PRIVATE_BYTES,NAMES};
