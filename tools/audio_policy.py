"""Original WAD SFX metadata and typed guest hooks; no native calls."""
import struct,re,json,hashlib
AUDIO=0x1f20000
TABLE=AUDIO+0x400
VOICES=AUDIO+0x100
RING=AUDIO+0x1000
STRIDE=5504
COUNT=32
def fix_audio(text):
    replacements={
     'void S_Init(int sfxVolume, int musicVolume)':'snd_SfxVolume=sfxVolume; snd_MusicVolume=musicVolume; iz_audio_reset();',
     'void S_Start(void)':'iz_audio_reset();',
     'void S_StartSoundAtVolume(void* origin_p, int sfx_id, int volume)':'iz_audio_start(origin_p,sfx_id,volume);',
     'void S_StartSound(void* origin, int sfx_id)':'iz_audio_start(origin,sfx_id,snd_SfxVolume);',
     'void S_StopSound(void* origin)':'iz_audio_stop(origin);',
     'void S_UpdateSounds(void* listener_p)':'iz_audio_update(listener_p);',
     'void S_SetSfxVolume(int volume)':'snd_SfxVolume=volume<0?0:volume>15?15:volume;',
    }
    for signature,body in replacements.items():
        needle=signature+'\n{ /* Audio omitted from this build. */ }'
        assert text.count(needle)==1,signature
        text=text.replace(needle,signature+'\n{ '+body+' }')
    return text

def prepare_audio(memory,header,build):
    wadlen=struct.unpack_from('<I',memory,164)[0];wad=memory[0x100000:0x100000+wadlen]
    n,directory=struct.unpack_from('<II',wad,4);lumps={}
    for i in range(n):
        at,size,name=struct.unpack_from('<II8s',wad,directory+i*16)
        lumps[name.rstrip(b'\0').decode()]=(at,size)
    end=RING+COUNT*STRIDE
    if len(memory)<end:memory.extend(bytes(end-len(memory)))
    start=header.index('sfxinfo_t S_sfx[] =\n{');end=header.index('\n};',start)
    records=[v.split(',')for v in re.findall(r'\{\s*("[^"]+"[^{}]*)\}',header[start:end])]
    assert 0<len(records)<=128
    names=[v[0].strip().strip('"')for v in records];rows=[]
    for i,v in enumerate(records):
        name=names[i];alias=re.search(r'sfx_(\w+)',v[3]);source=alias[1]if alias else name
        at,size=lumps.get('DS'+source.upper(),(0,0));data=count=rate=0
        if size>=8:
            fmt,rate,count=struct.unpack_from('<HHI',wad,at)
            assert fmt==3 and 1<=rate<=48000 and 0<count<65536 and count<=size-8,(name,fmt,rate,count,size)
            data=0x100000+at+8
        priority=int(v[2].strip());pitch=int(v[4].strip());step=rate*65536//48000
        if alias and pitch>0:step=step*pitch//128
        struct.pack_into('<4I',memory,TABLE+i*16,data,count,step,priority)
        rows.append({'id':i,'name':name,'source':source,'samplePointer':data,'sampleFrames':count,'sampleRate':rate,'step16':step,'priority':priority})
    struct.pack_into('<14I',memory,AUDIO,0x41554431,0,0,0,0,0,len(records),0,1,0,0,0,0,1)
    report={'sampleRate':48000,'channels':2,'format':'s16le','voices':8,'ringBlocks':COUNT,'blockStride':STRIDE,'maximumBlockFrames':1372,'source':'Original bundled WAD DS lumps, unsigned 8-bit PCM; no external sample assets','sounds':rows,'availableSounds':sum(bool(q['samplePointer'])for q in rows),'metadataSha256':hashlib.sha256(memory[TABLE:TABLE+len(records)*16]).hexdigest()}
    (build/'audio-assets.json').write_text(json.dumps(report,indent=2)+'\n')
