'use strict';
// Offline bundle installer. No console, network, bootstrap or engine changes.
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const GAME='izdoom-prime18',PROVIDER='ims-gpu-pcm-cityfast';
const PROVIDER_SHA='04452e3dd09eaa792ff3602bda0746d71375b693ac2d10fe792685e013cc12c2';
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const check=(value,message)=>{if(!value)throw Error(message);};
function visibility(source){
 const pattern=/const hidden\s*=\s*new Set\(\[([\s\S]*?)\]\);/g;
 const matches=[...source.matchAll(pattern)];
 check(matches.length===1,'Unrecognized 0.21 app visibility rules; no changes made');
 const match=matches[0],lines=match[1].split('\n');
 const kept=lines.filter(line=>!/^\s*'izdoom-prime18',?\s*$/.test(line));
 check(!/(['"])izdoom-prime18\1/.test(kept.join('\n')),'Unrecognized game visibility entry');
 if(!kept.some(line=>/^\s*'ims-gpu-pcm-cityfast',?\s*$/.test(line)))kept.splice(1,0,"    'ims-gpu-pcm-cityfast',");
 return source.slice(0,match.index)+match[0].replace(match[1],kept.join('\n'))+source.slice(match.index+match[0].length);
}
function targetPath(root,relative){
 const target=path.join(root,relative);let cursor=target;
 while(cursor!==root){
  if(fs.existsSync(cursor))check(!fs.lstatSync(cursor).isSymbolicLink(),'Symlink installation target: '+relative);
  cursor=path.dirname(cursor);
 }
 return target;
}
function prepare(root,bundle=__dirname){
 root=fs.realpathSync(root);
 const version=JSON.parse(fs.readFileSync(path.join(root,'package.json'),'utf8'));
 check(version.name==='iz2s-platform'&&version.version==='0.21.0','This installer supports IZ2S Platform 0.21.0 only');
 const manifest=JSON.parse(fs.readFileSync(path.join(bundle,'installation.json'),'utf8'));
 check(manifest.version==='0.18.2'&&manifest.files&&Object.keys(manifest.files).length===2,'Invalid installation manifest');
 const wanted=[GAME,PROVIDER].map(id=>'modules/'+id+'/'+id+'.izm');
 check(wanted.every(name=>/^[a-f0-9]{64}$/.test(manifest.files[name])),'Invalid package inventory');
 const inspect=require(path.join(root,'core/archive.cjs')).inspect;
 const writes=[],retained=[];
 for(const name of wanted){
  const bytes=fs.readFileSync(path.join(bundle,name));
  check(sha(bytes)===manifest.files[name],'Package checksum mismatch: '+name);
  const pkg=inspect(bytes),id=path.basename(name,'.izm');
  check(pkg.descriptor.id===id,'Package identity mismatch: '+name);
  if(id===PROVIDER){
   const backend=pkg.files.find(f=>f.name==='server/borrowed-player.cjs');
   check(backend&&sha(backend.bytes)===PROVIDER_SHA,'AudioOut backend differs from the pinned source');
  }
  const target=targetPath(root,name),previous=fs.existsSync(target)?fs.readFileSync(target):null;
  if(id===PROVIDER&&previous){
   try{
    const existing=inspect(previous),backend=existing.files.find(f=>f.name==='server/borrowed-player.cjs');
    if(existing.descriptor.id===PROVIDER&&existing.descriptor.version==='0.1.1'&&backend&&sha(backend.bytes)===PROVIDER_SHA){retained.push(name);continue;}
   }catch{}
  }
  if(!previous||!previous.equals(bytes))writes.push({relative:name,target,bytes,previous});
 }
 for(const relative of ['core/packages/store-catalog.cjs','panel/ui/app.js']){
  const target=targetPath(root,relative),previous=fs.readFileSync(target);
  const bytes=Buffer.from(visibility(previous.toString('utf8')));
  if(!bytes.equals(previous))writes.push({relative,target,bytes,previous});
 }
 return {root,writes,retained};
}
function atomic(target,bytes){
 fs.mkdirSync(path.dirname(target),{recursive:true});
 const temporary=target+'.izdoom-'+crypto.randomUUID()+'.tmp';
 try{fs.writeFileSync(temporary,bytes,{flag:'wx'});fs.renameSync(temporary,target);}
 finally{if(fs.existsSync(temporary))fs.unlinkSync(temporary);}
}
function install(root,bundle=__dirname,{dryRun=false}={}){
 const plan=prepare(root,bundle);
 const result={version:'0.18.2',changed:plan.writes.map(w=>w.relative),retained:plan.retained,dryRun};
 if(dryRun||!plan.writes.length)return result;
 const relative='data/backups/izdoom-0.18.2/'+new Date().toISOString().replace(/[:.]/g,'-')+'-'+crypto.randomUUID().slice(0,8);
 const backup=targetPath(plan.root,relative);fs.mkdirSync(backup,{recursive:true});
 for(const item of plan.writes)if(item.previous){const name=path.join(backup,item.relative);fs.mkdirSync(path.dirname(name),{recursive:true});fs.writeFileSync(name,item.previous,{flag:'wx'});}
 const changed=[];
 try{
  for(const item of plan.writes){atomic(item.target,item.bytes);changed.push(item);}
 }catch(error){
  const failures=[];
  for(const item of changed.reverse())try{if(item.previous)atomic(item.target,item.previous);else fs.unlinkSync(item.target);}catch(recovery){failures.push(item.relative+': '+recovery.message);}
  if(failures.length)error.message+='; restore backups from '+relative+': '+failures.join(', ');
  throw error;
 }
 result.backup=relative;fs.writeFileSync(path.join(backup,'installation-report.json'),JSON.stringify(result,null,2)+'\n');
 return result;
}
module.exports={visibility,prepare,install};
if(require.main===module){
 try{
  const args=process.argv.slice(2),dryRun=args.includes('--check'),roots=args.filter(a=>a!=='--check');
  check(roots.length===1,'Usage: node install.cjs /path/to/IZ2S-Platform [--check]');
  const result=install(roots[0],__dirname,{dryRun});
  console.log(JSON.stringify(result,null,2));
  console.log(dryRun?'Preflight passed; no files changed.':'IZDOOM and AudioOut are installed. Start the panel and refresh the app library.');
 }catch(error){console.error('Installation failed: '+error.message);process.exitCode=1;}
}
