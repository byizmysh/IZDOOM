'use strict';
// Initial/close adapter only. The provider is an unchanged installed music
// module, restricted by finite-owner to its existing 13 AudioOut operations.
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
exports.create=async function(context){
 let root=process.env.IZ2S_ROOT||process.env.IZ15_ROOT||__dirname;
 while(!fs.existsSync(path.join(root,'core/module-adapter.cjs'))){const parent=path.dirname(root);if(parent===root)throw Error('RUN18 platform root missing');root=parent;}
 const registry=require(path.join(root,'core/modules.cjs'));
 const providerId='ims-gpu-pcm-cityfast';await registry.verify(root,[providerId]);
 const provider=await registry.read(root,providerId),source=path.join(provider.folder,'server/borrowed-player.cjs');
 const spec=JSON.parse(fs.readFileSync(path.join(__dirname,'audio-spec.json'),'utf8'));
 const digest=crypto.createHash('sha256').update(fs.readFileSync(source)).digest('hex');
 if(digest!==spec.providerSHA256)throw Error('The qualified music AudioOut provider differs');
 return require('./finite-owner.cjs').create(context,{common:require(source),spec,
  createClient:(rpc,definitions,bytes)=>require(path.join(root,'core/console/native/client.cjs')).create(rpc,definitions,bytes)});
};
