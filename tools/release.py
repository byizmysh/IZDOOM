#!/usr/bin/env python3
"""Package the game, pinned AudioOut provider and complete corresponding source."""
from pathlib import Path
import argparse,gzip,hashlib,io,json,re,shutil,struct,tarfile,zipfile,zlib

ROOT=Path(__file__).resolve().parents[1]
VERSION='0.18.2'
FINGERPRINT='32fe9ee18df9e860cf13fb58e0d7b9674a447b48b233dc58f1b03600cddd4987'
IMAGE='a61d3ac8d05021acdcdce5f31bd60ea493c16bc002da512ea9d35ce20c8678af'
PROVIDER='04452e3dd09eaa792ff3602bda0746d71375b693ac2d10fe792685e013cc12c2'
WAD='1d7d43be501e67d927e415e0b8f3e29c3bf33075e859721816f652a526cac771'
sha=lambda b:hashlib.sha256(b).hexdigest()
def text_check(name,data):
    try:text=data.decode('utf-8')
    except UnicodeDecodeError:return
    if re.search('[\u0400-\u052f]',text):raise ValueError('Cyrillic text in distribution: '+name)
def write_json(path,value):path.write_text(json.dumps(value,indent=2)+'\n')
def zip_bytes(entries):
    target=io.BytesIO()
    with zipfile.ZipFile(target,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as archive:
        for name,data in sorted(entries.items()):
            text_check(name,data)
            info=zipfile.ZipInfo(name,(2026,10,28,0,0,0));info.compress_type=zipfile.ZIP_DEFLATED;info.external_attr=0o100644<<16
            archive.writestr(info,data)
    return target.getvalue()
def module_bytes(folder):
    entries={p.relative_to(folder).as_posix():p.read_bytes() for p in sorted(folder.rglob('*')) if p.is_file() and '__pycache__' not in p.parts and p.name!='checksums.json'}
    entries['checksums.json']=(json.dumps({'algorithm':'sha256','files':{n:sha(b) for n,b in entries.items()}},indent=2)+'\n').encode()
    return zip_bytes(entries)
def app_fingerprint(folder):
    manifest=(folder/'app.json').read_bytes();m=json.loads(manifest);h=hashlib.sha256(manifest)
    for stage,file in [('vertex',m['shaders']['vertex']),('fragment',m['shaders']['fragment']),('compute',m['shaders']['compute']),('computeBegin',m['computeSequence']['begin']),('computeAfter',m['computeSequence']['after'])]:
        h.update(stage.encode());h.update((folder/file).read_bytes())
    for name in [m['initialState'],m['data'],m['memory']['initial'],m['icon']]:h.update((folder/name).read_bytes())
    return h.hexdigest()
def verify_module(data):
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        assert z.testzip() is None
        entries={n:z.read(n) for n in z.namelist()}
    checks=json.loads(entries.pop('checksums.json'))
    assert checks['algorithm']=='sha256' and checks['files']=={n:sha(b) for n,b in entries.items()}
    for n,b in entries.items():text_check(n,b)
    return json.loads(entries['module.json'])
def sources():
    excluded={'.git','build','dist','__pycache__','.pytest_cache'}
    return {p.relative_to(ROOT).as_posix():p.read_bytes() for p in sorted(ROOT.rglob('*')) if p.is_file() and not any(x in excluded for x in p.relative_to(ROOT).parts) and p.suffix not in ['.pyc','.izm'] and p.name not in ['SOURCE_MANIFEST.json','SHA256SUMS']}
def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--build',type=Path,default=ROOT/'build');args=parser.parse_args()
    build=args.build.resolve();folder=build/'module';switch=folder/'switch'
    assert app_fingerprint(switch)==FINGERPRINT,'Rebuilt Switch assets differ from the qualified image'
    assert sha(zlib.decompress((switch/'memory.bin.deflate').read_bytes()))==IMAGE,'Initial image differs'
    assert sha((ROOT/'game-data/DOOM1.WAD').read_bytes())==WAD,'Bundled shareware IWAD differs'
    backend=ROOT/'dependencies/ims-gpu-pcm-cityfast/server/borrowed-player.cjs'
    assert sha(backend.read_bytes())==PROVIDER,'Pinned AudioOut backend differs'
    for name in ['README.md','RELEASE_NOTES.md','INSTALL-IZ2S.md','BUILD-FROM-SOURCE.md','LICENSE','COPYRIGHT','NOTICE.md','LICENSE-SCOPE.md','THIRD_PARTY.json']:
        shutil.copy2(ROOT/name,folder/name)
    shutil.copytree(ROOT/'LICENSES',folder/'LICENSES',dirs_exist_ok=True)
    game=module_bytes(folder);provider=module_bytes(ROOT/'dependencies/ims-gpu-pcm-cityfast')
    assert verify_module(game)['version']=='0.18.2-experimental'
    assert verify_module(provider)['id']=='ims-gpu-pcm-cityfast'
    out=ROOT/'dist';out.mkdir(exist_ok=True)
    game_name='IZDOOM-v'+VERSION+'-IZ2S.izm';provider_name='IZDOOM-v'+VERSION+'-AudioOut.izm'
    (out/game_name).write_bytes(game);(out/provider_name).write_bytes(provider)
    files={'modules/izdoom-prime18/izdoom-prime18.izm':game,'modules/ims-gpu-pcm-cityfast/ims-gpu-pcm-cityfast.izm':provider}
    install={'version':VERSION,'platform':'0.21.0','applicationFingerprint':FINGERPRINT,'files':{n:sha(b) for n,b in files.items()}}
    for n in ['install.cjs','INSTALL-IZ2S.md','LICENSE','NOTICE.md']:files[n]=(ROOT/n).read_bytes()
    files['README.md']=(ROOT/'distribution/README.md').read_bytes()
    files['installation.json']=(json.dumps(install,indent=2)+'\n').encode()
    files['LICENSES/DOOM1-SHAREWARE.txt']=(ROOT/'LICENSES/DOOM1-SHAREWARE.txt').read_bytes()
    files['LICENSES/AudioOut-MIT.txt']=(ROOT/'dependencies/ims-gpu-pcm-cityfast/LICENSE').read_bytes()
    (out/('IZDOOM-v'+VERSION+'-IZ2S-bundle.zip')).write_bytes(zip_bytes(files))
    source=sources()
    for n,b in source.items():text_check(n,b)
    manifest={'version':VERSION,'algorithm':'sha256','files':{n:sha(b) for n,b in source.items()}}
    write_json(ROOT/'SOURCE_MANIFEST.json',manifest)
    source['SOURCE_MANIFEST.json']=(ROOT/'SOURCE_MANIFEST.json').read_bytes()
    sums=''.join(sha(b)+'  '+n+'\n' for n,b in sorted(source.items()))
    (ROOT/'SHA256SUMS').write_text(sums);source['SHA256SUMS']=sums.encode()
    prefixed={'IZDOOM/'+n:b for n,b in source.items()}
    (out/('IZDOOM-v'+VERSION+'-source.zip')).write_bytes(zip_bytes(prefixed))
    packed=io.BytesIO()
    with gzip.GzipFile(fileobj=packed,mode='wb',mtime=0,filename='') as gz:
        with tarfile.open(fileobj=gz,mode='w') as tar:
            for n,b in sorted(prefixed.items()):
                info=tarfile.TarInfo(n);info.size=len(b);info.mode=0o644;info.mtime=1793145600;tar.addfile(info,io.BytesIO(b))
    (out/('IZDOOM-v'+VERSION+'-source.tar.gz')).write_bytes(packed.getvalue())
    for n in ['INSTALL-IZ2S.md','BUILD-FROM-SOURCE.md']:(out/n).write_bytes((ROOT/n).read_bytes())
    (out/'SHA256SUMS').write_text(''.join(sha(p.read_bytes())+'  '+p.name+'\n' for p in sorted(out.iterdir()) if p.is_file() and p.name!='SHA256SUMS'))
    print(json.dumps({'version':VERSION,'fingerprint':FINGERPRINT,'sourceFiles':len(source),'assets':[{ 'name':p.name,'bytes':p.stat().st_size} for p in sorted(out.iterdir()) if p.is_file()]},indent=2))
if __name__=='__main__':main()
