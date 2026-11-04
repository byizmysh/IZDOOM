'use strict';
// Fixed AudioOut backend over THIS application's coherent private PCM mapping.
// No CPU loader, function discovery or externally supplied address interface.
// Normal launcher joined/paused afterBatch is the required fence. GPU PCM and
// digest storage remain immutable after publication, through every DSP release.
const fs=require('node:fs/promises'),path=require('node:path'),crypto=require('node:crypto');
const FIXED=Object.freeze({
 InitializeAudioOutParameter:{offset:1867568,hex:'c85ff9d2080000f9c0035fd6'},
 OpenDefaultAudioOut:{offset:1969792,hex:'e20301aa81460090215c1d91e5a50f14'},
 GetAudioOutSampleRate:{offset:1971728,hex:'000040b9c0035fd6'},
 GetAudioOutChannelCount:{offset:1971744,hex:'000440b9c0035fd6'},
 GetAudioOutSampleFormat:{offset:1971760,hex:'000840b9c0035fd6'},
 SetAudioOutBufferInfo:{offset:1867584,hex:'018800a9030c00f9c0035fd6'},
 AppendAudioOutBuffer:{offset:1971776,hex:'ff0301d1fd7b02a9fd830091f44f03a9f40300aa805b00f000700091f30301aa'},
 StartAudioOut:{offset:1971232,hex:'fd7bbea9f30b00f9fd030091f30300aa805b00f000700091ae8e0f94a85900d0'},
 StopAudioOut:{offset:1971360,hex:'fd7bbea9f30b00f9fd030091f30300aa805b00f0007000918e8e0f94a85900d0'},
 FlushAudioOutBuffers:{offset:1972672,hex:'fd7bbea9f30b00f9fd030091f30300aa805b00f000700091468d0f94a85900d0'},
 GetReleasedAudioOutBuffer:{offset:1971984,hex:'ff0301d1fd7b02a9fd830091f31b00f9f30300aaa82300d109018052805b00f0'},
 GetAudioOutBufferCount:{offset:1972336,hex:'fd7bbea9f30b00f9fd030091f30300aa805b00f0007000919a8d0f94a85900d0'},
 CloseAudioOut:{offset:1970944,hex:'fd7bbda9f50b00f9fd030091f44f02a9f30300aa805b00f000700091f58e0f94'}
});
for(const f of Object.values(FIXED))Object.freeze(f);
const claims=new Map(),sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const check=(v,m)=>{if(!v)throw Error(m);};
const positive=x=>Number.isSafeInteger(x)&&x>0;
const delay=ms=>new Promise(r=>setTimeout(r,ms));
function snapshot(state,m){
 if(!Buffer.isBuffer(state)||state.length!==1024||state.readUInt32LE(784)!==0x49424c4b)return null;
 const w=Array.from({length:24},(_,i)=>state.readUInt32LE(784+4*i));
 const valid=w[1]===0&&w[4]===0&&w[5]===m.frames&&w[6]===m.frames&&w[7]===m.chunks.length&&
  w[3]<=m.frames&&(w[3]===0||w[3]===m.frames)&&w[2]===(w[3]===0?0:m.chunks.length-1)&&
  w[8]<=1&&w[9]<=1&&w[11]<=3&&w[12]<=1&&w[13]<=2&&w[14]===1&&
  w[15]===(w[3]===0?0:1)&&w[16]===m.inputWords&&w[17]===0&&w[18]===m.frames&&
  w[19]===216000&&w[20]<=1&&w[21]===4&&w[22]===1&&w[23]===0;
 return {valid,words:w,ready:valid&&w[3]===m.frames&&w[8]===1&&w[9]===0&&w[13]===1,
  replay:w[10],playing:valid&&w[3]===m.frames&&w[8]===1&&w[9]===1&&w[12]===1&&w[13]===2};
}
function manifestCheck(m,app){
 check(m?.format==='ims-borrowed-pcm-v1'&&m.id===app?.id&&positive(m.frames)&&m.frames<=16777216&&
  m.pcmBytes===m.frames*4&&m.pcmCapacity===Math.ceil(m.pcmBytes/4096)*4096&&
  m.checkBlocks===Math.ceil(m.frames/1024)&&m.checkBytes===m.checkBlocks*8&&
  m.privateBytes===Math.ceil((m.pcmCapacity+m.checkBytes)/4096)*4096&&
  m.privateBytes<=32*1024*1024&&positive(m.inputWords)&&m.inputWords*4<=7*1024*1024&&
  /^[a-f0-9]{64}$/.test(m.inputSha256)&&/^[a-f0-9]{64}$/.test(m.pcmSha256)&&
  /^[a-f0-9]{64}$/.test(m.checkSha256)&&Array.isArray(m.chunks)&&m.chunks.length>0&&m.chunks.length<=32,
  'Invalid bounded borrowed PCM manifest');
 let at=0;for(const c of m.chunks){check(c.offset===at&&c.offset%4096===0&&positive(c.capacity)&&
  c.capacity%4096===0&&c.capacity<=4194304&&positive(c.bytes)&&c.bytes%4===0&&c.bytes<=c.capacity&&
  c.bytes===Math.min(c.capacity,m.pcmBytes-at),'Invalid page-aligned PCM slices');at+=c.capacity;}
 check(at===m.pcmCapacity&&app.files?.data?.bytes?.length===m.inputWords*4&&
  sha(app.files.data.bytes)===m.inputSha256&&app.files?.state?.bytes?.length===1024,
  'PCM source or extent differs');
}
async function qualify(context,m){
 const {rpc,app,directory,mapped}=context;
 check(typeof directory==='string'&&path.isAbsolute(directory)&&typeof rpc?.a?.session==='string'&&
  /^[a-f0-9]{64}$/.test(app.fingerprint),'Invalid borrowed player identity');
 const file=path.join(directory,'app-'+app.id+'-'+app.fingerprint.slice(0,16)+'.json');
 const stat=await fs.stat(file);check(stat.isFile()&&stat.size<=2*1024*1024,'Invalid prepared report extent');
 const p=JSON.parse(await fs.readFile(file,'utf8')),s=p.privateStorage;
 check(p.session===rpc.a.session&&p.id===app.id&&p.fingerprint===app.fingerprint&&p.ready===true&&
  p.scratchRestored===true&&p.resourcesRetained===true&&s?.bytes===m.privateBytes&&
  positive(s.mapped)&&s.mapped%4096===0&&s.mapped<=Number.MAX_SAFE_INTEGER-m.privateBytes&&
  Number.isInteger(s.memoryFlags)&&(s.memoryFlags&6)===6&&
  app.manifest?.memory?.bytes===m.privateBytes&&app.manifest.memory.encoding==='deflate'&&
  app.manifest.memory.initial==='private-zero.deflate'&&app.files.memory.allocationBytes===m.privateBytes&&
  app.files.memory.bytes.length===1&&app.files.memory.bytes[0]===0&&
  positive(mapped)&&mapped<=Number.MAX_SAFE_INTEGER-8388608&&
  (s.mapped>=mapped+8388608||s.mapped+m.privateBytes<=mapped),'Private PCM is not this app coherent owned mapping');
 return Object.freeze({base:s.mapped,bytes:s.bytes,file});
}
exports.create=async function create(context,dep){
 const {rpc,app,directory,mapped}=context,m=JSON.parse(JSON.stringify(dep.manifest));manifestCheck(m,app);
 check(Buffer.isBuffer(dep.expectedChecks)&&dep.expectedChecks.length===m.checkBytes&&sha(dep.expectedChecks)===m.checkSha256,
  'Expected GPU checks differ');
 const storage=await qualify(context,m),started=performance.now(),profile={};
 let client=null,opened=false,openAttempted=false,closed=false,retained=false,prepared=false,busy=false;
 let replaySeen=0,plays=0,stopped=false,flushed=false,uncertain=null,lastError=null;
 const pending=new Set(),counters={allocations:0,pcmCopies:0,pcmHostReadBytes:0,checkReadBytes:0,appends:0,starts:0,releases:0,closes:0};
 const output=path.join(directory,'runtime',m.id+'.json');await fs.mkdir(path.dirname(output),{recursive:true});
 const status=()=>({phase:closed?'closed':uncertain?'failed-retained':prepared?'playing':'preparing',
  resourcesRetained:retained,resourcesRetainedUntilTitleExit:true,nativeClosed:closed&&openAttempted,
  pendingDescriptors:pending.size,plays,uncertain,lastError,counters:{...counters}});
 const report={format:'ims-borrowed-player-status-v1',session:rpc.a.session,appId:app.id,appFingerprint:app.fingerprint,
  codec:m.codec,frames:m.frames,seconds:m.frames/48000,pcmBytes:m.pcmBytes,chunkCount:m.chunks.length,
  pcmTransfer:'borrowed-private-coherent-buffer',validation:'all-byte GPU Adler32+FNV1a blocks; non-cryptographic',
  hardwareFullPcmReadbackVerified:false,hostRefillsDuringPlay:0,replayRequestsHandled:0};
 async function save(extra={}){Object.assign(report,extra,{observedAt:new Date().toISOString(),elapsedMs:performance.now()-started,audio:status(),profile});
  await fs.writeFile(output+'.tmp',JSON.stringify(report,null,2)+'\n');await fs.rename(output+'.tmp',output);}
 async function measured(name,fn){const t=performance.now();try{return await fn();}finally{profile[name]=(profile[name]||0)+performance.now()-t;}}
 function ownership(){
  const all=claims.get(rpc)||[];
  for(const a of all)check(a===storage||a.base>=storage.base+storage.bytes||storage.base>=a.base+a.bytes,'Private PCM lease overlaps another audio owner');
  if(!all.includes(storage)){all.push(storage);claims.set(rpc,all);}retained=true;
 }
 function release(){const all=(claims.get(rpc)||[]).filter(a=>a!==storage);if(all.length)claims.set(rpc,all);else claims.delete(rpc);retained=false;}
 function descriptor(i){return BigInt(client.base+0x400+i*0x40);}
 async function call(name,args=[]){let v;try{v=await client.call(name,args);}catch(e){uncertain='ambiguous-'+name;throw e;}
  if(typeof v!=='bigint'||v<0n||v>0xffffffffffffffffn){uncertain='invalid-result-'+name;throw Error('Invalid SDK result');}return v;}
 async function zero(name,args){check(await call(name,args)===0n,name+' rejected');}
 async function cpuWord(index,value){check([9,11].includes(index),'Unexpected CPU-owned mailbox');const b=Buffer.alloc(4);b.writeUInt32LE(value);await rpc.write(mapped+784+index*4,b);}
 async function attest(){const s=snapshot(await rpc.read(mapped,1024),m);check(s?.ready,'Publication changed during joined boundary');return s;}
 async function append(i){check(!pending.has(i),'Duplicate descriptor append');const c=m.chunks[i];
  await call('SetAudioOutBufferInfo',[descriptor(i),BigInt(storage.base+c.offset),BigInt(c.capacity),BigInt(c.bytes)]);
  pending.add(i);++counters.appends;
  const result=await call('AppendAudioOutBuffer',[BigInt(client.base),descriptor(i)]);
  if(result===0n){pending.delete(i);throw Error('Borrowed PCM append rejected');}
  if(result!==1n){uncertain='invalid-result-AppendAudioOutBuffer';throw Error('Invalid AudioOut append result');}}
 async function start(){stopped=false;flushed=false;++counters.starts;await zero('StartAudioOut',[BigInt(client.base)]);++plays;}
 async function drain(){
  if(!stopped){await zero('StopAudioOut',[BigInt(client.base)]);stopped=true;}
  if(!flushed){const v=await call('FlushAudioOutBuffers',[BigInt(client.base)]);check(v===0n||v===1n,'Invalid Flush result');flushed=true;}
  const deadline=Date.now()+2000;
  while(pending.size){const v=await call('GetReleasedAudioOutBuffer',[BigInt(client.base)]);
   if(v===0n){check(Date.now()<deadline,'Descriptors still pending');await delay(5);continue;}
   const d=v-BigInt(client.base+0x400),i=d>=0n&&d%0x40n===0n?Number(d/0x40n):-1;
   if(!Number.isInteger(i)||i<0||i>=m.chunks.length||!pending.has(i)){uncertain='unexpected-release';throw Error('Wrong/duplicate DSP descriptor');}
   pending.delete(i);++counters.releases;}
  check(await call('GetAudioOutBufferCount',[BigInt(client.base)])===0n,'DSP queue not empty');
 }
 async function cleanup(){
  if(closed)return;
  check(!uncertain,'Ambiguous SDK state retains private PCM until restart');
  if(openAttempted){check(opened,'AudioOut open not known');await drain();await call('CloseAudioOut',[BigInt(client.base)]);++counters.closes;opened=false;}
  release();closed=true;
 }
 async function serial(fn){if(busy){const e=Error('Concurrent audio owner');e.resourcesRetained=retained;throw e;}busy=true;try{return await fn();}
  catch(error){lastError='Audio operation failed';try{lastError=String(error?.message||error);}catch{}
   try{await cleanup();}catch(recovery){
   const e=Error(lastError);e.cause=recovery;e.resourcesRetained=retained;e.restartRequired=retained;
   await save({status:'failed-retained'});throw e;}
   await save({status:'failed-cleaned'});throw error;}finally{busy=false;}}
 await save({status:'waiting-gpu'});
 return {
  pending(state){if(closed)return false;const s=snapshot(state,m);if(!s){check(performance.now()-started<120000,'GPU initialization timed out');return false;}
   check(s.valid,'Invalid GPU state/fault');return s.ready&&!prepared||s.playing&&s.replay!==replaySeen;},
  afterBatch(state){return serial(async()=>{
   check(!closed,'Closed player');const s=snapshot(state,m);check(s?.valid,'Invalid GPU publication');
   if(s.ready&&!prepared){
    ownership();await attest();
    const checks=await measured('gpuCheckRead',()=>rpc.read(storage.base+m.pcmCapacity,m.checkBytes));counters.checkReadBytes+=m.checkBytes;
    check(Buffer.isBuffer(checks)&&checks.equals(dep.expectedChecks),'GPU decoded/synthesized PCM checks differ');
    await attest();
    client=await measured('metadataCreate',()=>dep.createClient(rpc,FIXED,4096));++counters.allocations;
    check(positive(client?.base)&&client.base<=Number.MAX_SAFE_INTEGER-4096&&client.base%4096===0&&client.bytes===4096&&
     (client.base>=storage.base+storage.bytes||client.base+4096<=storage.base)&&
     (client.base>=mapped+8388608||client.base+4096<=mapped),'Metadata overlaps reserved memory');
    await measured('audioOpen',async()=>{
     const param=BigInt(client.base+0x300);await call('InitializeAudioOutParameter',[param]);
     const bytes=Buffer.alloc(8);bytes.writeUInt32LE(48000);bytes.writeUInt16LE(2,4);await client.write(0x300,bytes);
     openAttempted=true;await zero('OpenDefaultAudioOut',[BigInt(client.base),param]);opened=true;
     check(await call('GetAudioOutSampleRate',[BigInt(client.base)])===48000n&&
      await call('GetAudioOutChannelCount',[BigInt(client.base)])===2n&&await call('GetAudioOutSampleFormat',[BigInt(client.base)])===2n,'Unexpected PCM output format');
    });
    await measured('appendAll',async()=>{for(let i=0;i<m.chunks.length;i++)await append(i);});
    await attest();await cpuWord(11,1);await measured('audioStart',start);prepared=true;
    report.audioStartedAt=new Date().toISOString();report.startAcceptedElapsedMs=performance.now()-started;
    const accepted=Buffer.alloc(8);accepted.writeUInt32LE(2);accepted.writeUInt32LE(1,4);
    await rpc.write(mapped+784+11*4,accepted);await cpuWord(9,1);
    await save({status:'full-track-start-accepted',allGpuPcmChecksMatched:true,preparationHandoffs:1});
    if(m.auditAfterStart===true){
     // Separate, explicitly packaged qualification mode. The worker is still
     // joined; AudioOut and this read are readers of the immutable PCM. The
     // audit is NOT counted as pre-Start validation or first-sound latency.
     await measured('fullPcmAuditAfterStart',async()=>{
      const h=crypto.createHash('sha256');
      for(const c of m.chunks){const bytes=await rpc.read(storage.base+c.offset,c.bytes);
       check(Buffer.isBuffer(bytes)&&bytes.length===c.bytes,'Incomplete qualification PCM read');
       counters.pcmHostReadBytes+=bytes.length;h.update(bytes);}
      const digest=h.digest('hex');check(digest===m.pcmSha256,'Qualification full PCM SHA differs');
      report.hardwareFullPcmReadbackVerified=true;report.consolePcmSha256=digest;
     });
     await save({status:'full-track-start-accepted',fullPcmAuditCompletedAt:new Date().toISOString()});
    }
   }else if(prepared&&s.playing&&s.replay!==replaySeen){
    await cpuWord(11,1);await drain();flushed=false;
    for(let i=0;i<m.chunks.length;i++)await append(i);await start();replaySeen=s.replay;await cpuWord(11,2);
    await save({status:'replay-start-accepted',replayRequestsHandled:++report.replayRequestsHandled});
   }
  });},
  close(){return serial(async()=>{await cleanup();await save({status:'closed'});});}
 };
};
exports.snapshot=snapshot;
// Shared by the experimental streaming host; the qualified fixed backend and
// ownership ledger remain the same as the whole-track implementation.
exports.fixed=FIXED;
exports.qualify=qualify;
exports.acquireStorage=function(rpc,storage){
 const all=claims.get(rpc)||[];
 for(const a of all)check(a===storage||a.base>=storage.base+storage.bytes||storage.base>=a.base+a.bytes,'Private PCM lease overlaps another audio owner');
 if(!all.includes(storage)){all.push(storage);claims.set(rpc,all);}
};
exports.releaseStorage=function(rpc,storage){
 const all=(claims.get(rpc)||[]).filter(a=>a!==storage);if(all.length)claims.set(rpc,all);else claims.delete(rpc);
};
