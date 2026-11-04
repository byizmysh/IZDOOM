// Console-owned 48 kHz stereo output. This shader only touches application
// memory. The existing AudioOut adapter queues it once before offline play.
const uint AUD=0x1f20000u,AUD_VOICES=AUD+0x100u;
const uint NATIVE_PCM=0x4000000u,NATIVE_FRAMES=1048576u;
const uint NATIVE_LEAD=4800u,NATIVE_WINDOW=8192u,NATIVE_PRIME=8192u;
#define DA(i) c.audio[(i)]
shared uint nativeFirst,nativeCount,nativeGapFirst,nativeGapCount,nativeMode;
shared uint av[8][7];
void nativeFault(uint flag){DA(12u)|=flag;DA(9u)=4u;}
bool nativeShape(){return DA(0u)==0x44413138u&&DA(1u)==1u&&DA(2u)==71303168u&&DA(3u)==4194304u&&DA(4u)==48000u&&DA(5u)==2u&&DA(6u)==NATIVE_FRAMES&&DA(7u)==256u&&DA(33u)==31250000u&&DA(34u)==32u&&DA(35u)==33554432u&&DA(37u)==8u&&DA(38u)==NATIVE_PCM&&DA(39u)==24000u&&DA(40u)<=32768u&&DA(41u)==0u&&DA(42u)<=1u&&DA(43u)==0x44313847u;}
void nativeAdvance(uint channel,uint count){
 uint v=AUD_VOICES+channel*44u;
 if(MEM(v)==0u)return;
 uint cursor=MEM(v+12u),step=MEM(v+16u),length=MEM(v+8u),whole=cursor>>16u;
 if(step==0u||step>131072u||length==0u||length>=65536u||whole>=length){MEM(v)=0u;return;}
 // Test the lifetime with division before multiplication: even a long clock
 // gap cannot wrap the source cursor back to the beginning of a sound.
 uint remaining=((length-whole)<<16u)-(cursor&65535u);
 if(count>=(remaining-1u)/step+1u){MEM(v)=0u;return;}
 MEM(v+12u)=cursor+count*step;
}
#include "music-bank.glsl"
// Keep scheduling coordinates bounded. The rebase period is an exact multiple
// of the physical PCM ring, so no queued samples or running sources are copied.
const uint NATIVE_REBASE=16777216u;
void nativeRebase(){
 if(DA(21u)<NATIVE_REBASE)return;
 DA(21u)-=NATIVE_REBASE;DA(23u)-=NATIVE_REBASE;
 DA(31u)++;if(DA(31u)==0u)DA(32u)++;
}
bool nativeLeaseEnded(){
 // A producer can run indefinitely; the currently qualified AudioOut owner
 // still submits a finite queue. Keep that device lifetime check separate.
#ifndef IZDOOM_GENERATOR_ONLY
 return DA(32u)!=0u||DA(31u)>1u||(DA(31u)==1u&&DA(21u)>=NATIVE_REBASE-NATIVE_LEAD);
#else
 return false;
#endif
}
void nativeSchedule(){
 nativeMode=0u;nativeFirst=0u;nativeCount=0u;nativeGapFirst=0u;nativeGapCount=0u;
 if(!nativeShape()){nativeFault(1u);return;}
 if(DA(12u)!=0u||DA(13u)!=0u)return;
 if(DA(9u)==0u){nativeMode=3u;return;}
 // READY is published only after original music/effects are present at the
 // physical head of the ring. Appending zero PCM first could miss that head
 // and defer the first audible window by a full 21.85-second ring turn.
 if(DA(9u)==6u){
  musicSync();if(DA(12u)!=0u)return;
  nativeFirst=0u;nativeCount=NATIVE_PRIME;nativeMode=4u;return;
 }
 const uint clockWord=(0x700d70u-1024u)/4u;
 uint lo=c.atlas[clockWord],hi=c.atlas[clockWord+1u],hz=c.atlas[clockWord+2u];
 if(hz!=31250000u){if(DA(9u)>=3u)nativeFault(2u);return;}
 DA(17u)=lo;DA(18u)=hi;
 if(DA(9u)==1u&&DA(14u)==1u){DA(9u)=2u;DA(11u)=0u;}
 if(DA(9u)==2u){
  if(DA(11u)==0u||lo!=DA(19u)||hi!=DA(20u))DA(11u)=min(2u,DA(11u)+1u);
  DA(19u)=lo;DA(20u)=hi;
  if(DA(8u)==0u)return;
  DA(19u)=DA(15u);DA(20u)=DA(16u);DA(21u)=0u;DA(22u)=0u;
  if(DA(23u)!=NATIVE_PRIME){nativeFault(64u);return;}
  DA(9u)=3u;
 }
 if(DA(9u)!=3u)return;
 musicSync();if(DA(12u)!=0u)return;
 uint before=DA(19u),delta=lo-before,upper=hi-DA(20u)-uint(lo<before);
 if(upper!=0u||delta>156250000u){nativeFault(4u);return;}
 uint fraction=(delta%15625u)*24u+DA(22u),advance=(delta/15625u)*24u+fraction/15625u;
 DA(22u)=fraction%15625u;DA(19u)=lo;DA(20u)=hi;DA(21u)+=advance;
 if(nativeLeaseEnded()){DA(9u)=5u;nativeMode=2u;return;}
 uint first=DA(23u),wanted=DA(21u)+NATIVE_LEAD+800u;
 if(first<=DA(21u)){
  uint resumed=DA(21u)+NATIVE_LEAD,skipped=resumed-first;
  nativeGapFirst=first;nativeGapCount=min(skipped,NATIVE_FRAMES);
  for(uint v=0u;v<8u;v++)nativeAdvance(v,skipped);
  musicAdvance(skipped);
  DA(28u)++;first=resumed;DA(23u)=first;
 }
 if(wanted<=first)return;
 nativeFirst=first;nativeCount=min(NATIVE_WINDOW,wanted-first);nativeMode=1u;
}
void audioMixPass(){
 if(any(notEqual(gl_WorkGroupID,uvec3(0u))))return;
 uint lane=gl_LocalInvocationIndex;
 if(lane==0u){
  // The manifest executes two VM/after pairs per display step. Mix after the
  // second pair so commands emitted by its VM slice sound in this same window.
  // Mixing after the first pair used to defer those commands by a display step.
  nativeMode=0u;nativeGapCount=0u;DA(26u)^=1u;
  if(DA(26u)==0u)nativeSchedule();
 }
 memoryBarrierBuffer();barrier();
 if(nativeMode==3u){
  for(uint i=lane;i<NATIVE_FRAMES;i+=256u)MEM(NATIVE_PCM+i*4u)=0u;
  memoryBarrierBuffer();barrier();
  if(lane==0u){DA(10u)=NATIVE_FRAMES;DA(9u)=6u;}
  return;
 }
 if(nativeMode==2u){
  for(uint i=lane;i<NATIVE_FRAMES;i+=256u)MEM(NATIVE_PCM+i*4u)=0u;
  return;
 }
 for(uint i=lane;i<nativeGapCount;i+=256u)MEM(NATIVE_PCM+((nativeGapFirst+i)&(NATIVE_FRAMES-1u))*4u)=0u;
 memoryBarrierBuffer();barrier();
 if(nativeMode!=1u&&nativeMode!=4u)return;
 musicPrefetch(nativeCount);memoryBarrierBuffer();barrier();
 if(lane<8u){
  uint v=AUD_VOICES+lane*44u;
  for(uint j=0u;j<7u;j++)av[lane][j]=MEM(v+j*4u);
  uint wadEnd=0x100000u+MEM(164u);
  bool valid=av[lane][1]>=0x100000u&&av[lane][2]>0u&&av[lane][2]<65536u&&av[lane][1]<=wadEnd&&av[lane][2]<=wadEnd-av[lane][1]&&av[lane][4]>0u&&av[lane][4]<=131072u&&av[lane][5]<=127u&&av[lane][6]<=127u;
  if(av[lane][0]!=0u&&!valid){av[lane][0]=0u;MEM(v)=0u;atomicOr(vm.words[(AUD+8u)/4u],1u);}
 }
 memoryBarrierBuffer();barrier();
 for(uint i=lane;i<nativeCount;i+=256u){
  int left=musicSample(i),right=left;
  if(DA(42u)==0u)for(uint v=0u;v<8u;v++)if(av[v][0]!=0u){
   uint offset=(av[v][3]>>16u)+(((av[v][3]&65535u)+i*av[v][4])>>16u);
   if(offset<av[v][2]){int value=int(byteAt(av[v][1]+offset))-128;left+=value*int(av[v][5]);right+=value*int(av[v][6]);}
  }
  // Clip once after summation. Scaling after the clip avoids signed overflow.
  left=clamp(left,-32768,32767)*int(DA(40u))/32768;right=clamp(right,-32768,32767)*int(DA(40u))/32768;
  MEM(NATIVE_PCM+((nativeFirst+i)&(NATIVE_FRAMES-1u))*4u)=(uint(left)&65535u)|(uint(right)<<16u);
 }
 if(lane<8u)nativeAdvance(lane,nativeCount);
 memoryBarrierBuffer();barrier();
 if(lane==0u){
  musicAdvance(nativeCount);DA(23u)=nativeFirst+nativeCount;
  DA(27u)=min(DA(27u),0xfffffffeu)+1u;MEM(AUD+12u)+=nativeCount;
  if(nativeMode==4u){memoryBarrierBuffer();DA(9u)=1u;}else nativeRebase();
 }
}
