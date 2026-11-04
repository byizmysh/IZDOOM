/* GPL-2.0-or-later, IZMYSH contributors. Independent 16-frame IMA blocks. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static const int step[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int change[16]={-1,-1,-1,-1,2,4,6,8,-1,-1,-1,-1,2,4,6,8};
static int clip(int p,int a,int b){return p<a?a:p>b?b:p;}
static uint64_t encode(const int16_t*samples,int initial,uint8_t*block,int*finalIndex){
 int predictor=samples[0],index=initial;uint64_t error=0;
 for(int j=0;j<12;j++)block[j]=0;
 block[0]=predictor&255;block[1]=(predictor>>8)&255;block[2]=index;
 for(int i=1;i<16;i++){
  int delta=(int)samples[i]-predictor,nibble=delta<0?8:0;if(delta<0)delta=-delta;
  int s=step[index],diff=s>>3;
  if(delta>=s){nibble|=4;delta-=s;diff+=s;}if(delta>=(s>>1)){nibble|=2;delta-=s>>1;diff+=s>>1;}if(delta>=(s>>2)){nibble|=1;diff+=s>>2;}
  predictor=clip(predictor+((nibble&8)?-diff:diff),-32768,32767);index=clip(index+change[nibble],0,88);
  int j=i-1;block[4+j/2]|=nibble<<((j%2)*4);int64_t e=(int)samples[i]-predictor;error+=(uint64_t)(e*e);
 }
 *finalIndex=index;return error;
}
int main(int argc,char**argv){
 if(argc!=3)return 2;FILE*in=fopen(argv[1],"rb"),*out=fopen(argv[2],"wb");if(!in||!out)return 2;
 int16_t samples[16];int previous=0;size_t n;
 while((n=fread(samples,2,16,in))){
  for(size_t i=n;i<16;i++)samples[i]=samples[n-1];
  uint8_t best[12],candidate[12];int bestInitial=previous,bestFinal=previous,final;
  uint64_t bestError=encode(samples,previous,best,&bestFinal);
  // Independent restart headers also need independent step selection. Try a
  // coarse grid, then refine locally; abrupt attacks after silence stay clean.
  for(int index=0;index<=88;index+=8){uint64_t error=encode(samples,index,candidate,&final);if(error<bestError){bestError=error;bestInitial=index;bestFinal=final;for(int j=0;j<12;j++)best[j]=candidate[j];}}
  int low=clip(bestInitial-4,0,88),high=clip(bestInitial+4,0,88);
  for(int index=low;index<=high;index++){uint64_t error=encode(samples,index,candidate,&final);if(error<bestError){bestError=error;bestFinal=final;for(int j=0;j<12;j++)best[j]=candidate[j];}}
  previous=bestFinal;if(fwrite(best,1,12,out)!=12)return 2;
 }
 if(ferror(in)||fclose(in)||fclose(out))return 2;return 0;
}
