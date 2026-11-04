"""Desktop Vulkan audio and canvas checks; no console access or native caller."""
from pathlib import Path
import json,os,struct,subprocess,tempfile,zlib

ROOT=Path(__file__).resolve().parents[1];B=ROOT/'build/module/switch'
SIZE=68*1048576;A=0x1f20000;V=A+0x100;M=A+0x80;BANK=32*1048576;PCM=64*1048576;N=8192
STEP=[7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
CHANGE=[-1,-1,-1,-1,2,4,6,8,-1,-1,-1,-1,2,4,6,8]
def get(m,a):return struct.unpack_from('<I',m,a)[0]
def put(m,a,v):struct.pack_into('<I',m,a,v&0xffffffff)
def cw(s,i,v):put(s,784+i*4,v)
def gw(s,i):return get(s,784+i*4)
def initial():
 m=bytearray(zlib.decompress((B/'memory.bin.deflate').read_bytes()).ljust(SIZE,b'\0'));s=bytearray((B/'state.bin').read_bytes().ljust(8*1048576,b'\0'))
 put(m,0x400,0);put(m,160,0);struct.pack_into('<III',s,0x700d70,1000000,0,31250000);cw(s,26,1)
 return m,s
def gpu(m,s):
 with tempfile.TemporaryDirectory(prefix='izdoom-vulkan-') as directory:
  d=Path(directory);(d/'in').write_bytes(m);(d/'state').write_bytes(s)
  env=dict(os.environ,DOOM_CONTROL_IN=str(d/'state'),DOOM_CONTROL_OUT=str(d/'state-out'))
  result=subprocess.run([str(ROOT/'build/gpu-stage'),str(d/'in'),str(B/'after.comp.spv'),str(d/'out'),str(d/'report'),'1','3600'],env=env,capture_output=True,text=True,timeout=60)
  assert result.returncode==0,result.stderr
  return bytearray((d/'out').read_bytes()),bytearray((d/'state-out').read_bytes())
def decode(m,offset,frame):
 p=BANK+offset+(frame//16)*12;predictor,index=struct.unpack_from('<hB',m,p)
 assert index<=88
 for i in range(frame%16):
  nibble=(m[p+4+i//2]>>((i%2)*4))&15;step=STEP[index]
  diff=(step>>3)+(step if nibble&4 else 0)+(step>>1 if nibble&2 else 0)+(step>>2 if nibble&1 else 0)
  predictor=max(-32768,min(32767,predictor+(-diff if nibble&8 else diff)));index=max(0,min(88,index+CHANGE[nibble]))
 return predictor
def music(m,track,position,count):
 def sample(at):return decode(m,track['offset'],at%track['frames'])
 pcm=bytearray()
 for i in range(count):
  p=position+i;value=sample(p//2)
  if p%2:value=int((value+sample(p//2+1))/2)
  value=int(value*8/15);pcm.extend(struct.pack('<hh',value,value))
 return pcm
def effects(m,count):
 out=[]
 for i in range(count):
  left=right=0
  for channel in range(8):
   voice=V+channel*44
   if not get(m,voice):continue
   source,n,cursor,step,gl,gr=[get(m,voice+j*4) for j in range(1,7)]
   at=(cursor>>16)+(((cursor&65535)+i*step)>>16)
   if at<n:left+=(m[source+at]-128)*gl;right+=(m[source+at]-128)*gr
  out.extend([max(-32768,min(32767,left)),max(-32768,min(32767,right))])
 return struct.pack('<'+'h'*len(out),*out)
def main():
 if hasattr(os,'sched_getaffinity'):os.sched_setaffinity(0,sorted(os.sched_getaffinity(0))[:4])
 subprocess.run(['cc','-O2','-std=c11','-D_POSIX_C_SOURCE=200809L',str(ROOT/'tests/gpu-stage.c'),'-lvulkan','-o',str(ROOT/'build/gpu-stage')],check=True)
 tracks=json.loads((ROOT/'build/music-assets.json').read_text())['tracks'];sounds=json.loads((ROOT/'build/audio-assets.json').read_text())['sounds'];rows=[]
 m,s=initial();m[PCM:]=b'\xa5'*(SIZE-PCM);m,s=gpu(m,s)
 assert gw(s,9)==6 and gw(s,10)==1048576 and not any(m[PCM:]) and gw(s,23)==0
 cw(s,26,1);before=m[:];m,s=gpu(m,s);expected=music(before,tracks[0],0,N)
 assert m[PCM:PCM+N*4]==expected and any(expected) and not any(m[PCM+N*4:]) and gw(s,9)==1 and gw(s,23)==N
 rows.append('clear-prefill-ready');before=m[:];cw(s,26,1);m,s=gpu(m,s);assert m==before and gw(s,23)==N;rows.append('stable-ready')
 pistol=next(x for x in sounds if x['name']=='pistol')
 for track in tracks:
  m,s=initial();cw(s,9,6);struct.pack_into('<10I',m,M,track['id'],1,1,0,8,0,0,0,0,0)
  struct.pack_into('<11I',m,V,pistol['id'],pistol['samplePointer'],pistol['sampleFrames'],0,pistol['step16'],95,96,0,64,1,127)
  score=music(m,track,0,N);sfx=effects(m,N);values=[max(-32768,min(32767,a[0]+b[0])) for a,b in zip(struct.iter_unpack('<h',score),struct.iter_unpack('<h',sfx))]
  expected=struct.pack('<'+'h'*len(values),*values);m,s=gpu(m,s)
  assert m[PCM:PCM+N*4]==expected and gw(s,9)==1 and gw(s,23)==N and get(m,8)==0
  rows.append('music-and-pistol-'+track['name']);print(rows[-1],flush=True)
 m,s=initial();cw(s,9,6);m,s=gpu(m,s);cw(s,14,1)
 for tick in [1000000,1520833]:struct.pack_into('<III',s,0x700d70,tick,0,31250000);cw(s,26,1);m,s=gpu(m,s)
 assert gw(s,9)==2 and gw(s,11)==2 and gw(s,23)==N
 cw(s,15,1520833);cw(s,16,0);cw(s,8,1);struct.pack_into('<III',s,0x700d70,1520833+2500000,0,31250000);cw(s,26,1)
 before=m[:];m,s=gpu(m,s);count=gw(s,23)-N
 assert count>0 and gw(s,9)==3 and gw(s,12)==0 and gw(s,28)==0
 assert m[PCM+N*4:PCM+(N+count)*4]==music(before,tracks[0],N,count) and m[PCM:PCM+N*4]==before[PCM:PCM+N*4]
 rows.append('first-live-continuation')
 m,s=initial();cw(s,9,1);cw(s,14,0);put(m,160,2)
 dst=0x700000;original=bytes((x*13+y*17)%256 for y in range(200) for x in range(320));m[dst:dst+64000]=original
 struct.pack_into('<10I',m,0x2000,8,dst,0x1f40000,0,64000,0,0,0,0,0);put(m,0x100,1);put(m,0x104,1);m,s=gpu(m,s)
 expected=bytes(original[y*320+((x-40)*4+2)//3] if 40<=x<280 else 0 for y in range(200) for x in range(320))
 assert m[dst:dst+64000]==expected and get(m,8)==0;rows.append('classic-2d-fit')
 report={'passed':True,'cases':rows,'originalMusicEntries':len(tracks),'realGpuShader':True,'consoleExecuted':False,'hostPcmTransfers':0}
 (ROOT/'build/gpu-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
