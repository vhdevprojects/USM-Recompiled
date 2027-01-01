'use strict';
// node upscale.js [--batch 192] [--workers 4] [--only NAME,NAME] [--force]
// Can be stopped: finished files are skipped. Result: ../mods/textures/<hash>.dds
const fs=require('fs'),path=require('path'),{spawn,execFileSync}=require('child_process');const L=require('./lib'),{classify}=require('./classify');
const arg=(n,d)=>{const i=process.argv.indexOf('--'+n);return i<0?d:process.argv[i+1];};
const B=+arg('batch',192),NW=Math.min(4,+arg('workers',4)),only=arg('only','').split(',').filter(Boolean),force=process.argv.includes('--force');
const out=path.join(L.ROOT,'mods/textures'),tmp=path.join(L.ROOT,'tmp/run'),model='realesrgan-x4plus-anime';
fs.mkdirSync(out,{recursive:true});
// models.json: exceptions by hash ('realesrgan-x4plus' or 'soft'), made by refine.js
const mf=path.join(L.ROOT,'models.json'),models=fs.existsSync(mf)?JSON.parse(fs.readFileSync(mf)):{};
const man=JSON.parse(fs.readFileSync(path.join(L.ROOT,'extracted/manifest.json'))).textures,skip=[];let jobs=[];
for(const t of man){if(only.length&&!only.includes(t.name))continue;
  const c=classify(t,L.decodePNG(fs.readFileSync(path.join(L.ROOT,'extracted/png',t.id+'.png'))));
  if(c.skip){skip.push({hash:t.hash,name:t.name,grund:c.skip});continue;}
  t.model=models[t.hash]||model;
  if(!force&&fs.existsSync(path.join(out,t.hash+'.dds')))continue;t.factor=c.factor;jobs.push(t);}
if(!only.length)fs.writeFileSync(path.join(L.ROOT,'skipped.json'),JSON.stringify(skip,null,1));
jobs.sort((a,b)=>a.model<b.model?-1:a.model>b.model?1:a.w*a.h-b.w*b.h);console.log(`open ${jobs.length}, skipped ${skip.length}`);
const run=(mode,js)=>Promise.all([...Array(NW).keys()].map(i=>new Promise((ok,no)=>{const s=js.filter((_,k)=>k%NW===i);if(!s.length)return ok();
  const f=path.join(tmp,`j${i}.json`);fs.writeFileSync(f,JSON.stringify(s));const p=spawn(process.execPath,[__dirname+'/worker.js',mode,f,tmp,out],{stdio:['ignore','inherit','inherit']});p.on('exit',c=>c?no(Error(mode+' '+c)):ok());})));
(async()=>{const t0=Date.now();
  for(let i=0;i<jobs.length;i+=B){let js=jobs.slice(i,i+B);js=js.filter(t=>t.model===js[0].model);i+=js.length-B;
    fs.rmSync(tmp,{recursive:true,force:true});for(const d of['in','up','tc'])fs.mkdirSync(path.join(tmp,d),{recursive:true});
    await run('prep',js);
    if(js[0].model!=='soft')execFileSync(path.join(L.TOOLS,'realesrgan/bin/realesrgan-ncnn-vulkan.exe'),['-i',tmp+'/in','-o',tmp+'/up','-n',js[0].model,'-s','4','-f','png','-j','2:2:2','-m',path.join(L.TOOLS,'realesrgan/bin/models')],{stdio:'ignore'});
    await run('post',js);console.log(`${Math.min(i+B,jobs.length)}/${jobs.length} ${((Date.now()-t0)/1000)|0}s`);}
  fs.rmSync(tmp,{recursive:true,force:true});console.log('done');})().catch(e=>{console.error(e);process.exit(1);});
