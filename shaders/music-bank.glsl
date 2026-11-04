// Original OPL music, prepared once at build time and decoded only by the GPU.
// Every 16-frame IMA block has its own predictor/index: no serial whole-song
// decoder, file reads or host refill are needed during play.
const uint MUSIC=0x1f20080u,MUSIC_BANK=0x2000000u;
const int imaStep[89]=int[89](7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767);
const int imaChange[16]=int[16](-1,-1,-1,-1,2,4,6,8,-1,-1,-1,-1,2,4,6,8);
void musicSync(){
 uint serial=MEM(MUSIC+4u);
 if(serial==MEM(MUSIC+20u))return;
 MEM(MUSIC+20u)=serial;MEM(MUSIC+24u)=0u;MEM(MUSIC+28u)=0u;MEM(MUSIC+32u)=0u;
 uint id=MEM(MUSIC),bankBytes=DA(36u)*4u;
 if(id==0u)return;
 if(bankBytes<4096u||bankBytes>33554432u||MEM(MUSIC_BANK)!=0x444d4231u||MEM(MUSIC_BANK+4u)!=1u||MEM(MUSIC_BANK+8u)!=24000u||MEM(MUSIC_BANK+16u)!=bankBytes||id>=MEM(MUSIC_BANK+12u)||id>=68u){nativeFault(16u);return;}
 uint table=MUSIC_BANK+64u+id*16u,offset=MEM(table),frames=MEM(table+4u);
 if(offset==0u||frames==0u)return; // This IWAD need not contain every music ID.
 uint blocks=(frames+15u)/16u;
 if(frames>14400000u||offset<4096u||(offset&3u)!=0u||offset>bankBytes||blocks>(bankBytes-offset)/12u){nativeFault(32u);return;}
 MEM(MUSIC+24u)=offset;MEM(MUSIC+28u)=frames;DA(30u)=id;
}
bool musicRunning(){return DA(42u)==0u&&MEM(MUSIC+12u)==0u&&MEM(MUSIC+24u)!=0u&&MEM(MUSIC+28u)>0u&&MEM(MUSIC+16u)<=15u;}
void musicAdvance(uint count){
 if(!musicRunning())return;
 uint frames=MEM(MUSIC+28u)*2u,position=MEM(MUSIC+32u);
 if(MEM(MUSIC+8u)!=0u)MEM(MUSIC+32u)=(position+count)%frames;
 else{position=min(frames,position+count);MEM(MUSIC+32u)=position;if(position==frames)MEM(MUSIC+24u)=0u;}
}
int musicDecode(uint frame){
 uint frames=MEM(MUSIC+28u);
 if(frame>=frames){if(MEM(MUSIC+8u)==0u)return 0;frame%=frames;}
 uint p=MUSIC_BANK+MEM(MUSIC+24u)+(frame/16u)*12u,header=MEM(p);
 int predictor=int(header<<16u)>>16,index=int((header>>16u)&255u);
 if(index>88)return 0;
 for(uint i=0u;i<frame%16u;i++){
  uint word=MEM(p+4u+(i/8u)*4u),nibble=(word>>((i%8u)*4u))&15u;
  int step=imaStep[index],diff=step>>3;
  if((nibble&1u)!=0u)diff+=step>>2;if((nibble&2u)!=0u)diff+=step>>1;if((nibble&4u)!=0u)diff+=step;
  predictor=clamp(predictor+((nibble&8u)!=0u?-diff:diff),-32768,32767);index=clamp(index+imaChange[nibble],0,88);
 }
 return predictor;
}
// Decode each independent compressed block once per output window. The shared
// cache is bounded to 16.25 KiB even if a frame stalls; the next window catches
// up without an allocation. Baseline scalar decoding is retained above as an
// easily reviewed format definition, not used by the live sample loop.
shared int musicCache[4160];
shared uint musicCacheFirst,musicCursor,musicVolume;
shared bool musicEnabled;
void musicBlock(uint block,out int values[16]){
 uint p=MUSIC_BANK+MEM(MUSIC+24u)+block*12u,header=MEM(p);
 int predictor=int(header<<16u)>>16,index=int((header>>16u)&255u);
 if(index>88){for(uint j=0u;j<16u;j++)values[j]=0;return;}
 values[0]=predictor;
 for(uint j=1u;j<16u;j++){
  uint i=j-1u,nibble=(MEM(p+4u+(i/8u)*4u)>>((i%8u)*4u))&15u;
  int step=imaStep[index],diff=step>>3;
  if((nibble&1u)!=0u)diff+=step>>2;if((nibble&2u)!=0u)diff+=step>>1;if((nibble&4u)!=0u)diff+=step;
  predictor=clamp(predictor+((nibble&8u)!=0u?-diff:diff),-32768,32767);index=clamp(index+imaChange[nibble],0,88);values[j]=predictor;
 }
}
void musicPrefetch(uint count){
 uint lane=gl_LocalInvocationIndex;
 if(lane==0u){musicEnabled=musicRunning();musicCursor=MEM(MUSIC+32u);musicVolume=min(15u,MEM(MUSIC+16u));musicCacheFirst=(musicCursor/2u)&~15u;}
 memoryBarrierBuffer();barrier();
 if(!musicEnabled)return;
 uint needed=musicCursor/2u-musicCacheFirst+(count+2u)/2u+2u,blocks=(needed+15u)/16u,frames=MEM(MUSIC+28u);
 for(uint job=lane;job<blocks;job+=256u){
  uint loaded=0xffffffffu;int values[16];
  for(uint j=0u;j<16u;j++){
   uint source=musicCacheFirst+job*16u+j;int value=0;
   if(source<frames||MEM(MUSIC+8u)!=0u){
    source%=frames;uint block=source/16u;
    if(block!=loaded){musicBlock(block,values);loaded=block;}
    value=values[source%16u];
   }
   musicCache[job*16u+j]=value;
  }
 }
}
int musicSample(uint frame){
 if(!musicEnabled)return 0;
 uint position=musicCursor+frame,index=position/2u-musicCacheFirst;
 int sampleValue=musicCache[index];
 if((position&1u)!=0u)sampleValue=(sampleValue+musicCache[index+1u])/2;
 return sampleValue*int(musicVolume)/15;
}
