/* Offline RV32 data preparation. No console access or native execution.
 * Stop at the first world request, preserving the real VM register/memory
 * state. The console performs that request and all subsequent game work. */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
typedef uint32_t uint;
static uint *memory;
#define MEM(a) memory[(a)>>2u]
#define U(x) ((uint)(x))
#define I(x) ((int32_t)(x))
#define LOG_LINE(a) ((void)0)
#include "rv32-core.h"
#define SIZE 0x02000000u
static int raster(void){
 uint count=MEM(0x100u);if(MEM(0x104u)!=1u||count==0u||count>1024u)return 31;
 for(uint command=0;command<count;command++){
  uint q=0x2000u+command*40u,op=MEM(q),dst=MEM(q+4u),src=MEM(q+8u),n=MEM(q+16u);
  if(op==7u){
   if(n<4096u||n>64000u||(n&3u)||(dst&3u)||dst<0x600000u||dst>0x1200000u-n)return 39;
   for(uint i=0;i<n/4u;i++)MEM(dst+i*4u)=src;
  }else if(op==4u){
   if(dst>SIZE-64000u||src>SIZE-64000u||n!=64000u)return 35;
   memcpy((uint8_t*)memory+dst,(uint8_t*)memory+src,64000u);
  }else if(op==5u){
   uint x=MEM(q+20u),y=MEM(q+24u),w=MEM(q+28u),h=MEM(q+32u);
   if(dst>SIZE-64000u||src>SIZE-1288u||x+w>320u||y+h>200u||MEM(q+36u))return 36;
   for(uint col=0;col<w;col++){
    uint post=src+MEM(src+8u+col*4u);
    for(uint j=0;j<256u;j++){
     if(post>=SIZE)return 37;
     uint top=read8(post);if(top==255u)break;uint len=read8(post+1u);
     if(top+len>h||post>SIZE-(len+4u))return 37;
     for(uint row=0;row<len;row++)((uint8_t*)memory)[dst+(y+top+row)*320u+x+col]=(uint8_t)read8(post+3u+row);
     post+=len+4u;
    }
   }
  }else return 38; /* No approximation for unsupported operations. */
 }
 MEM(0x110u)=0;MEM(0x10cu)=MEM(0x108u);MEM(0x100u)=0;MEM(0x104u)=0;MEM(160u)=0;return 0;
}
int main(int argc,char**argv){
 if(argc!=3)return 2;memory=calloc(1,SIZE);FILE*f=fopen(argv[1],"rb");
 if(!memory||!f||fread(memory,1,SIZE,f)!=SIZE)return 3;fclose(f);
 unsigned dispatches=0,queues=0;
 while(!MEM(8u)&&dispatches<10000u){
  /* Synthetic build clock is discarded before packaging. */
  uint64_t now=(uint64_t)dispatches*31250000ull/60u;
  pacingBegin((uint)now,(uint)(now>>32u),31250000u,0u);
  vmRun(262144u);dispatches++;
  if(MEM(160u)==3u)break;
  if(MEM(160u)==2u){int error=raster();if(error)return error;queues++;}
  pacingAfterFrame();
 }
 if(MEM(8u)||MEM(160u)!=3u||MEM(0x400u)!=1u||MEM(156u)!=0u||MEM(PCLOCK_CONSUMED)!=1u)return 4;
 uint64_t instructions=(uint64_t)MEM(12u)+((uint64_t)MEM(144u)<<32u);
 /* Keep target=consumed=1 while dropping the synthetic wall clock and inputs.
  * Tick 1 completes before the first real clock is anchored for tick 2. */
 for(uint a=PCLOCK_MAGIC;a<0x200u;a+=4u)MEM(a)=0;
 MEM(PCLOCK_MAGIC)=0x50434c31u;MEM(PCLOCK_READY)=1u;
 MEM(PCLOCK_CONSUMED)=1u;MEM(PCLOCK_TARGET)=1u;
 MEM(12u)=MEM(144u)=0u;
 f=fopen(argv[2],"wb");if(!f||fwrite(memory,1,SIZE,f)!=SIZE)return 5;fclose(f);
 printf("{\"passed\":true,\"guestInstructionsPrepared\":%llu,\"coldDispatchesToFirstScene\":%u,\"rasterBatches\":%u,\"pendingScene\":true,\"gameFramesPlayed\":0,\"consoleAccessed\":false}\n",(unsigned long long)instructions,dispatches,queues);
 free(memory);return 0;
}
