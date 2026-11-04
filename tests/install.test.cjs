'use strict';
const {test}=require('node:test'),assert=require('node:assert/strict');
const fs=require('node:fs'),os=require('node:os'),path=require('node:path');
const {visibility,prepare}=require('../install.cjs');
const sample="function createPolicy() {\n  const hidden = new Set([\n    'other-game',\n    'izdoom-prime18',\n    'izdoom-wide18',\n  ]);\n  return hidden;\n}\n";
test('Expose only the new game and keep the service hidden',()=>{
 const changed=visibility(sample);
 assert(!changed.includes("'izdoom-prime18'"));
 assert(changed.includes("'ims-gpu-pcm-cityfast'"));
 assert(changed.includes("'other-game'"));assert(changed.includes("'izdoom-wide18'"));
 assert.equal(visibility(changed),changed);
});
test('Embedded UI policy retains unrelated code exactly',()=>{
 const before="'use strict';\nfunction workspace(){return 123;}\n",after='\nwindow.moduleState = 7;\n';
 assert.equal(visibility(before+sample+after),before+visibility(sample)+after);
});
test('Unknown or ambiguous visibility layouts are refused',()=>{
 assert.throws(()=>visibility('const hidden = [];'),/Unrecognized/);
 assert.throws(()=>visibility(sample+sample),/Unrecognized/);
 assert.throws(()=>visibility(sample.replace("    'izdoom-prime18',","    'izdoom-prime18', 'other',")),/Unrecognized/);
 assert.throws(()=>visibility(sample.replace("'izdoom-prime18'",'"izdoom-prime18"')),/Unrecognized/);
});
test('Unsupported platform versions fail without creating files',()=>{
 const root=fs.mkdtempSync(path.join(os.tmpdir(),'izdoom-installer-test-'));
 try{
  const data=JSON.stringify({name:'iz2s-platform',version:'0.20.0'});fs.writeFileSync(path.join(root,'package.json'),data);
  assert.throws(()=>prepare(root),/0.21.0 only/);
  assert.deepEqual(fs.readdirSync(root),['package.json']);
  assert.equal(fs.readFileSync(path.join(root,'package.json'),'utf8'),data);
 }finally{fs.rmSync(root,{recursive:true,force:true});}
});
