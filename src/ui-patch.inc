  if(op==5u){
   bool valid=(dest&3u)==0u&&(src&3u)==0u&&dest<=LIMIT-64000u&&
    a<320u&&b<200u&&c>0u&&d>0u&&c<=320u-a&&d<=200u-b&&n==c*d&&
    src<=LIMIT-(8u+4u*c)&&!overlaps(dest,64000u,src,8u+4u*c)&&
    !overlaps(dest,64000u,QUEUE,CAPACITY*STRIDE)&&!overlaps(dest,64000u,STATE,32u);
   if(valid)valid=(byteAt(src)|(byteAt(src+1u)<<8u))==c&&(byteAt(src+2u)|(byteAt(src+3u)<<8u))==d;
   if(!valid&&lane==0u)errorCode=7u;
   barrier();if(errorCode!=0u)break;
   // Validate every source column before any output word is written.
   for(uint col=lane;col<c;col+=256u){
    uint offset=MEM(src+8u+col*4u),post=0u;bool good=offset<LIMIT-src,ended=false;
    if(good)post=src+offset;
    for(uint j=0u;j<256u&&good;j++){
     if(post>=LIMIT||overlaps(dest,64000u,post,1u)){good=false;break;}
     uint top=byteAt(post);if(top==255u){ended=true;break;}
     if(post>LIMIT-4u){good=false;break;}
     uint len=byteAt(post+1u);
     if(top+len>d||post>LIMIT-(len+4u)||overlaps(dest,64000u,post,len+4u)){good=false;break;}
     post+=len+4u;
    }
    if(!good||!ended)atomicOr(errorCode,7u);
   }
   barrier();if(errorCode!=0u)break;
   uint first=(b*320u+a)>>2u,last=((b+d-1u)*320u+a+c-1u)>>2u;
   // One lane owns each complete framebuffer word, including partial edges.
   for(uint word=first+lane;word<=last;word+=256u){
    uint packed=MEM(dest+word*4u);
    for(uint j=0u;j<4u;j++){
     uint pixel=word*4u+j,x=pixel%320u,y=pixel/320u;
     if(x<a||x>=a+c||y<b||y>=b+d)continue;
     uint post=src+MEM(src+8u+(x-a)*4u),row=y-b,value=(packed>>(j*8u))&255u;
     for(uint k=0u;k<256u;k++){
      uint top=byteAt(post);if(top==255u)break;
      uint len=byteAt(post+1u);
      if(row>=top&&row<top+len)value=byteAt(post+3u+row-top);
      post+=len+4u;
     }
     uint shift=j*8u;packed=(packed&~(255u<<shift))|(value<<shift);
    }
    MEM(dest+word*4u)=packed;
   }
   memoryBarrierBuffer();barrier();continue;
  }
