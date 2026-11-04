/* GPL-2.0-or-later. Build-time MUS event renderer. No device or network I/O.
 * Uses Chocolate Doom's DMX voice/register mapping and Nuked OPL3, with the
 * original IWAD GENMIDI instruments. The console receives only an audio bank.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
typedef uint8_t byte;
typedef bool boolean;
#define PACKED_STRUCT(...) struct __attribute__((packed)) __VA_ARGS__
#define SHORT(x) ((uint16_t)(x)) /* This build tool requires a little-endian host. */
typedef enum {opl_doom1_1_666,opl_doom2_1_666,opl_doom_1_9} opl_driver_ver_t;
#include "../vendor/opl/opl.h"
#include "../vendor/opl/midifile.h"
#include "../vendor/opl/opl3.h"
#include "../vendor/opl/dmx-voices.inc"
static opl3_chip chip;
void OPL_WriteRegister(int reg,int value){OPL3_WriteRegBuffered(&chip,reg,value);}
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"OPL bank error at %d: %s\n",__LINE__,#x);exit(2);}}while(0)
static void *load(const char*p,size_t*bytes){FILE*f=fopen(p,"rb");REQUIRE(f);fseek(f,0,SEEK_END);*bytes=ftell(f);rewind(f);void*d=malloc(*bytes);REQUIRE(d&&fread(d,1,*bytes,f)==*bytes);fclose(f);return d;}
int main(int argc,char**argv){
 REQUIRE(argc==4);uint16_t endian=1;REQUIRE(*(uint8_t*)&endian==1);
 size_t n;byte*gen=load(argv[1],&n);REQUIRE(n>=8+175*36&&!memcmp(gen,"#OPL_II#",8));
 main_instrs=(genmidi_instr_t*)(gen+8);percussion_instrs=main_instrs+128;
 uint32_t*events=load(argv[2],&n);REQUIRE(n>=8&&n==8+(size_t)events[0]*16);
 uint32_t count=events[0],total=events[1],pos=0,index=0;REQUIRE(total>0&&total<=24000*600);
 OPL3_Reset(&chip,24000);OPL3_WriteReg(&chip,0x105,1);OPL3_WriteReg(&chip,1,0x20);
 opl_opl3mode=1;num_opl_voices=18;opl_stereo_correct=true;
 current_music_volume=start_music_volume=127;music_initialized=true;InitVoices();
 for(int i=0;i<16;i++){channels[i].instrument=&main_instrs[0];channels[i].volume=100;channels[i].volume_base=100;channels[i].pan=0x30;channels[i].bend=0;}
 FILE*out=fopen(argv[3],"wb");REQUIRE(out);opl_track_data_t track={0};int16_t stereo[1024],mono[512];
 while(pos<total){
  while(index<count&&events[2+index*4]<=pos){
   uint32_t*e=events+2+index*4;uint32_t status=e[1];midi_event_t event={0};event.data.channel.channel=status&15;event.data.channel.param1=e[2];event.data.channel.param2=e[3];
   switch(status&0xf0){case 0x80:KeyOffEvent(&track,&event);break;case 0x90:KeyOnEvent(&track,&event);break;case 0xb0:ControllerEvent(&track,&event);break;case 0xc0:ProgramChangeEvent(&track,&event);break;case 0xe0:PitchBendEvent(&track,&event);break;default:REQUIRE(0);}
   index++;
  }
  uint32_t end=index<count?events[2+index*4]:total;REQUIRE(end>=pos&&end<=total);
  uint32_t step=end-pos;if(step>512)step=512;if(!step)continue;
  OPL3_GenerateStream(&chip,stereo,step);for(uint32_t i=0;i<step;i++)mono[i]=((int)stereo[i*2]+stereo[i*2+1])/2;
  REQUIRE(fwrite(mono,2,step,out)==step);pos+=step;
 }
 REQUIRE(fclose(out)==0);free(events);free(gen);return 0;
}
