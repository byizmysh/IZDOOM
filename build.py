#!/usr/bin/env python3
"""Build IZDOOM from complete sources and bundled episode-one game data.

No network, console connection, native caller or launcher bootstrap is used.
The bundled shareware IWAD has its separate license in LICENSES.
Other supplied IWADs require their own data redistribution permission.
"""
from pathlib import Path
import argparse,hashlib,json,shutil,struct,subprocess,sys,zipfile,zlib

ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'tools'))
from assets import build as build_assets,BASE as ASSET_BASE,Wad
from audio_policy import prepare_audio
from music_bank import build as build_music

def run(args):subprocess.run([str(v) for v in args],check=True)
def sha(data):return hashlib.sha256(data).hexdigest()

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--wad',type=Path,default=ROOT/'game-data/DOOM1.WAD',help='DOOM1.WAD; defaults to the bundled shareware episode')
    parser.add_argument('--output',type=Path,default=ROOT/'build')
    args=parser.parse_args();out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
    wad=args.wad.read_bytes()
    if len(wad)>0x500000 or wad[:4]!=b'IWAD':raise SystemExit('This release requires an IWAD of at most 5 MiB (tested with DOOM1.WAD).')
    parsed=Wad(wad)
    for name in ['E1M1','PLAYPAL','COLORMAP','TEXTURE1','PNAMES']:
        if name not in parsed.names:raise SystemExit('Required lump missing: '+name)
    vendor=json.loads((ROOT/'vendor/upstream.json').read_text())
    assert sha((ROOT/'vendor/PureDOOM.h').read_bytes())==vendor['sha256'],'Pinned upstream header differs'
    elf=out/'izdoom-rv32.elf';binary=out/'izdoom-rv32.bin'
    run(['clang','--target=riscv32-unknown-elf','-march=rv32im','-mabi=ilp32','-O3',
         '-fno-builtin','-fno-strict-aliasing','-w','-std=c99','-ffreestanding',
         '-fno-stack-protector','-fno-pic','-ffunction-sections','-fdata-sections',
         '-DDOOM_LITE_ZEROED_HEAP=1',
         # Pin only the compile-time diagnostic filename for a byte-identical
         # guest in this shader-only experiment. The mapped path is not read.
         '-ffile-prefix-map='+str(ROOT)+'='+'/home/k2/Antigravity/PS5-HACK/ns2jb/iz2s-platform-run16/research/izdoom-thinker-dispatch-20261028/IZDOOM','-nostdlib','-fuse-ld=lld',
         '-Wl,--gc-sections,-T,'+str(ROOT/'src/rv.ld'),'-I',ROOT/'src',
         ROOT/'src/doom_lite.c',ROOT/'src/rv-entry.c','-o',elf])
    run(['llvm-objcopy','-O','binary',elf,binary]);guest=binary.read_bytes()
    assert len(guest)<0xf0000,'Guest overlaps IWAD'
    memory=bytearray(ASSET_BASE)
    for address,value in [(0,0x52563332),(4,0x10000),(24,0x5fff00),(164,len(wad))]:struct.pack_into('<I',memory,address,value)
    memory[0x10000:0x10000+len(guest)]=guest
    memory[0x100000:0x100000+len(wad)]=wad
    header=(ROOT/'engine/PureDOOM-izdoom.h').read_text()
    resources,assets=build_assets(memory,header)
    memory.extend(resources)
    assert memory[ASSET_BASE:]==resources and struct.unpack_from('<I',memory,0x1d8)[0]==0
    prepare_audio(memory,header,out)
    music=build_music(ROOT,parsed,header,out)
    memory.extend(bytes(32*1024*1024-len(memory)))
    cold=out/'cold-game.bin';prepared=out/'prepared-game.bin'
    cold.write_bytes(memory)
    run(['cc','-O2','-std=c11','-I',ROOT/'src',ROOT/'tools/prepare-start.c','-o',out/'prepare-start'])
    startup=json.loads(subprocess.check_output([str(out/'prepare-start'),str(cold),str(prepared)],text=True))
    memory=bytearray(prepared.read_bytes())
    assert len(memory)==32*1024*1024 and struct.unpack_from('<I',memory,160)[0]==3
    assert memory[ASSET_BASE:0x1f00000]==cold.read_bytes()[ASSET_BASE:0x1f00000]
    startup.update({'coldSHA256':sha(cold.read_bytes()),'preparedSHA256':sha(memory)})
    (out/'startup.json').write_text(json.dumps(startup,indent=2)+'\n')
    memory.extend(bytes(32*1024*1024-len(memory)));memory.extend(music)
    package=out/'module';sw=package/'switch'
    sw.mkdir(parents=True,exist_ok=True)
    for name in ['app.vert','app.frag','app.comp','begin.comp','after.comp']:
        run(['glslangValidator','-V',ROOT/'shaders'/name,'-o',sw/(name+'.spv')])
        run(['spirv-val',sw/(name+'.spv')])
    for name in ['app.json','state.bin','data.bin']:shutil.copy2(ROOT/'assets'/name,sw/name)
    shutil.copy2(ROOT/'assets/izdoom-icon.png',sw/'icon.png')
    state=bytearray((sw/'state.bin').read_bytes())
    control=[0]*44
    for i,v in {0:0x44413138,1:1,2:68*1024*1024,3:4194304,4:48000,5:2,6:1048576,7:256,33:31250000,34:32,35:33554432,37:8,36:len(music)//4,38:64*1024*1024,39:24000,40:32768,43:0x44313847}.items():control[i]=v
    struct.pack_into('<44I',state,784,*control);(sw/'state.bin').write_bytes(state)
    shutil.copytree(ROOT/'server',package/'server',dirs_exist_ok=True)
    audioSpec={'initialImageBytes':len(memory),'initialImageSHA256':sha(memory),'privateBytes':68*1024*1024,'pcmOffset':64*1024*1024,'pcmBytes':4194304,'bankBytes':len(music),'nominalQueuedSeconds':33554432/48000,'providerSHA256':'04452e3dd09eaa792ff3602bda0746d71375b693ac2d10fe792685e013cc12c2','qualifiedHardware':False}
    (package/'server/audio-spec.json').write_text(json.dumps(audioSpec,indent=2)+'\n')
    (sw/'memory.bin.deflate').write_bytes(zlib.compress(memory,6))
    for name in ['module.json','LICENSE','COPYRIGHT','NOTICE.md','LICENSE-SCOPE.md','THIRD_PARTY.json','README.md']:
        shutil.copy2(ROOT/name,package/name)
    shutil.copytree(ROOT/'LICENSES',package/'LICENSES',dirs_exist_ok=True)
    entries={p.relative_to(package).as_posix():p.read_bytes() for p in sorted(package.rglob('*'))if p.is_file()and p.name!='checksums.json'}
    checks={'algorithm':'sha256','files':{name:sha(data)for name,data in entries.items()}}
    entries['checksums.json']=(json.dumps(checks,indent=2)+'\n').encode()
    archive=out/'izdoom-prime18.izm'
    with zipfile.ZipFile(archive,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6)as z:
        for name,data in entries.items():
            info=zipfile.ZipInfo(name,(2026,10,28,0,0,0));info.compress_type=zipfile.ZIP_DEFLATED;info.external_attr=0o100644<<16;z.writestr(info,data)
    report={'built':True,'consoleExecuted':False,'producesGpuPcm':True,'audioOutputImplemented':True,
        'initialAudioSetupUsesHost':True,'postStartHostAudioServices':False,'postStartPcmTransfers':False,'generatorHasPlannedEnd':False,'audioOutQueueSeconds':33554432/48000,'continuousAudioOutEstablished':False,'installedInPanel':False,
        'id':json.loads((ROOT/'module.json').read_text())['id'],'version':'0.18.2-experimental',
        'archive':str(archive),'sha256':sha(archive.read_bytes()),'guestBytes':len(guest),
        'memoryBytes':len(memory),'privateAllocationBytes':68*1024*1024,'musicBankBytes':len(music),'musicTracks':len(json.loads((out/'music-assets.json').read_text())['tracks']),'assetBytes':len(resources),'wadSha256':sha(wad),
        'manualControls':True,'sourceVersion':'0.17.15 gameplay + 0.18.0 audio; expanded 16:9 projection; build-time prepared first scene',
        'distribution':'Source and prebuilt releases include original DOOM shareware v1.9 under its separate terms.'}
    (out/'build-report.json').write_text(json.dumps(report,indent=2)+'\n')
    (out/'assets.json').write_text(json.dumps(assets,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
