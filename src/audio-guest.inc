/* Typed sound control in the ordinary RV32 guest. Pixel/gameplay code is unchanged. */
#define IZ_AUDIO 0x1f20000u
#define IZ_VOICES 0x1f20100u
#define IZ_SFX 0x1f20400u
#define IZ_AWORD(a) (*(volatile uint32_t*)(uintptr_t)(a))
static volatile uint32_t*iz_voice(int i){return(volatile uint32_t*)(uintptr_t)(IZ_VOICES+(uint32_t)i*44u);}
static void iz_audio_reset(void){for(int i=0;i<8;i++)iz_voice(i)[0]=0;IZ_AWORD(IZ_AUDIO+36u)++;}
static void iz_audio_stop(void*origin){
 if(!origin)return;
 for(int i=0;i<8;i++){volatile uint32_t*v=iz_voice(i);if(v[7]==(uint32_t)(uintptr_t)origin)v[0]=0;}
}
static void iz_audio_pan(volatile uint32_t*v,mobj_t*listener){
 int volume=(int)v[10],sep=128;
 mobj_t*source=(mobj_t*)(uintptr_t)v[7];
 if(source&&listener&&source!=listener){
  fixed_t dx=source->x-listener->x,dy=source->y-listener->y;
  int distance=P_AproxDistance(dx,dy)>>16;
  if(distance>=1200)volume=0;
  else{
   if(distance>160)volume=volume*(1200-distance)/1040;
   unsigned a=listener->angle>>ANGLETOFINESHIFT;
   int side=(FixedMul(dx,finesine[a])-FixedMul(dy,finecosine[a]))>>16;
   int offset=distance?side*96/distance:0;if(offset< -96)offset=-96;if(offset>96)offset=96;sep+=offset;
  }
 }
 int s=sep+1;v[5]=(uint32_t)(volume-((volume*s*s)>>16));s=sep-256;v[6]=(uint32_t)(volume-((volume*s*s)>>16));
}
static void iz_audio_update(void*listener){
 for(int i=0;i<8;i++){volatile uint32_t*v=iz_voice(i);if(v[0])iz_audio_pan(v,(mobj_t*)listener);}
}
static void iz_audio_start(void*origin,int id,int volume){
 if(id<=0||(unsigned)id>=IZ_AWORD(IZ_AUDIO+24u)||volume<=0)return;
 volatile uint32_t*s=(volatile uint32_t*)(uintptr_t)(IZ_SFX+(uint32_t)id*16u);
 if(!s[0]||!s[1]||!s[2])return;
 int chosen=-1;
 for(int i=0;i<8;i++){volatile uint32_t*v=iz_voice(i);if(origin&&v[0]&&v[7]==(uint32_t)(uintptr_t)origin){chosen=i;break;}if(!v[0]&&chosen<0)chosen=i;}
 if(chosen<0){for(int i=0;i<8;i++){volatile uint32_t*v=iz_voice(i);if(v[8]>=s[3]&&(chosen<0||v[9]<iz_voice(chosen)[9]))chosen=i;}}
 if(chosen<0)return;
 volatile uint32_t*v=iz_voice(chosen);v[0]=0;v[1]=s[0];v[2]=s[1];v[3]=0;v[4]=s[2];
 v[7]=(uint32_t)(uintptr_t)origin;v[8]=s[3];v[9]=IZ_AWORD(IZ_AUDIO+40u)++;
 if(volume>15)volume=15;v[10]=(uint32_t)(volume*127/15);
 iz_audio_pan(v,players[consoleplayer].mo);v[0]=(uint32_t)id;
}

/* Serialised, bounded music commands consumed by the native GPU mixer. */
#define IZ_MUSIC (IZ_AUDIO+0x80u)
static void iz_music_change(int id,int loop){
 if(id<0||id>=NUMMUSIC)id=0;
 if(IZ_AWORD(IZ_MUSIC)==(uint32_t)id&&IZ_AWORD(IZ_MUSIC+4u)!=0u)return;
 IZ_AWORD(IZ_MUSIC)=(uint32_t)id;IZ_AWORD(IZ_MUSIC+8u)=(uint32_t)(loop!=0);
 IZ_AWORD(IZ_MUSIC+12u)=0;IZ_AWORD(IZ_MUSIC+16u)=(uint32_t)(snd_MusicVolume<0?0:snd_MusicVolume>15?15:snd_MusicVolume);
 IZ_AWORD(IZ_MUSIC+4u)++;
}
static void iz_music_pause(int paused){IZ_AWORD(IZ_MUSIC+12u)=(uint32_t)(paused!=0);}
static void iz_music_volume(int volume){snd_MusicVolume=volume<0?0:volume>15?15:volume;IZ_AWORD(IZ_MUSIC+16u)=(uint32_t)snd_MusicVolume;}
