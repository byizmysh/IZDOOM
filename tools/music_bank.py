"""Build-time original MUS+GENMIDI -> OPL3 -> seekable compact GPU music bank.

Music is rendered here once. No renderer, PC, MIDI synthesizer or streaming
service is used while the packaged game is running on the console.
"""
from pathlib import Path
import hashlib,json,re,struct,subprocess
RATE=24000
CONTROLLERS=[0,32,1,7,10,11,91,93,64,67,120,123,126,127,121]
def parse_mus(data):
    assert data[:4]==b'MUS\x1a'
    length,start=struct.unpack_from('<HH',data,4);end=start+length
    assert start>=14 and end<=len(data)
    pos=start;ticks=0;events=[];velocity=[127]*16
    def byte():
        nonlocal pos
        assert pos<end,'Truncated MUS event'
        v=data[pos];pos+=1;return v
    while pos<end:
        desc=byte();kind=(desc>>4)&7;channel=desc&15
        midi=9 if channel==15 else 15 if channel==9 else channel
        if kind==6:return events,max(1,ticks*RATE//140)
        status=a=b=0
        if kind==0:status=0x80;a=byte()&127
        elif kind==1:
            status=0x90;a=byte()
            if a&128:velocity[channel]=byte()&127
            a&=127;b=velocity[channel]
        elif kind==2:
            value=byte()*64;status=0xe0;a=value&127;b=(value>>7)&127
        elif kind==3:
            controller=byte();assert 10<=controller<=14
            status=0xb0;a=CONTROLLERS[controller];b=0
        elif kind==4:
            controller=byte();value=byte();assert controller<=9
            status=0xc0 if controller==0 else 0xb0
            a=value&127 if controller==0 else CONTROLLERS[controller];b=0 if controller==0 else min(value,127)
        else:raise ValueError('Unsupported MUS event '+str(kind))
        events.append((ticks*RATE//140,status|midi,a,b))
        if desc&128:
            delay=0
            for _ in range(5):
                v=byte();delay=(delay<<7)|(v&127)
                if not v&128:break
            else:raise ValueError('MUS delay overflow')
            ticks+=delay
            assert ticks<=140*600,'Music exceeds 10 minutes'
    raise ValueError('Missing MUS end')

def build(root,wad,header,out):
    cache=out/'music-cache';cache.mkdir(exist_ok=True)
    for tool,sources in [('render-opl',[root/'tools/render-opl.c',root/'vendor/opl/opl3.c']),('ima-pack',[root/'tools/ima-pack.c'])]:
        subprocess.run(['cc','-O3','-Wno-address-of-packed-member',*map(str,sources),'-o',str(out/tool)],check=True)
    gen=wad.get('GENMIDI');(cache/'GENMIDI.bin').write_bytes(gen)
    first=header.index('musicinfo_t S_music[] =\n{');last=header.index('\n};',first)
    names=['none']+re.findall(r'"([^"]+)"',header[first:last]);assert len(names)<=68
    bank=bytearray(4096);rows=[];seen={}
    sourcehash=hashlib.sha256(b''.join((p.read_bytes()for p in sorted((root/'vendor/opl').glob('*')) if p.is_file()))+(root/'tools/render-opl.c').read_bytes()).digest()
    for id,name in enumerate(names):
        lump='D_'+name.upper()
        if lump not in wad.names:continue
        score=wad.get(lump);events,frames=parse_mus(score)
        digest=hashlib.sha256(sourcehash+gen+score).hexdigest()
        if digest in seen:
            offset,n=seen[digest]
        else:
            eventsFile=cache/(name+'.events');eventsFile.write_bytes(struct.pack('<II',len(events),frames)+b''.join(struct.pack('<4I',*e)for e in events))
            pcm=cache/(digest+'.pcm');encodeDigest=hashlib.sha256(bytes.fromhex(digest)+(root/'tools/ima-pack.c').read_bytes()).hexdigest();encoded=cache/(encodeDigest+'.ima')
            if not encoded.exists():
                if not pcm.exists():subprocess.run([str(out/'render-opl'),str(cache/'GENMIDI.bin'),str(eventsFile),str(pcm)],check=True)
                assert pcm.stat().st_size==frames*2
                subprocess.run([str(out/'ima-pack'),str(pcm),str(encoded)],check=True)
            packed=encoded.read_bytes();assert len(packed)==((frames+15)//16)*12
            offset=len(bank);bank.extend(packed);n=frames;seen[digest]=(offset,n)
        struct.pack_into('<4I',bank,64+id*16,offset,n,0,0)
        rows.append({'id':id,'name':name,'frames':n,'seconds':n/RATE,'offset':offset,'bytes':((n+15)//16)*12,'events':len(events),'MUSSHA256':hashlib.sha256(score).hexdigest(),'renderKey':digest})
        print('Original OPL music:',name,round(n/RATE,2),'seconds',flush=True)
    assert rows and len(bank)<=32*1048576
    struct.pack_into('<8I',bank,0,0x444d4231,1,RATE,len(names),len(bank),16,12,0)
    report={'format':'izdoom-opl-ima16-bank-v1','sampleRate':RATE,'channels':1,'source':'Original MUS score and GENMIDI instruments from the supplied WAD','renderer':'Chocolate Doom DMX voice mapping + Nuked OPL3, build time only','encoding':'Independent 16-frame IMA blocks, 12 bytes each; GPU decoding during play','bytes':len(bank),'tracks':rows,'uniqueTracks':len(seen),'bankSHA256':hashlib.sha256(bank).hexdigest()}
    (out/'music-assets.json').write_text(json.dumps(report,indent=2)+'\n');(out/'music-bank.bin').write_bytes(bank)
    return bank
