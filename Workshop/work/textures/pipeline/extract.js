'use strict'; // usage: node extract.js   -> ../extracted/{dds,png}/ + manifest.json
const fs=require('fs'),path=require('path'),crypto=require('crypto');const L=require('./lib');
const src=path.join(L.GAME,'data/packs/pc'),out=path.join(L.ROOT,'extracted');
for(const d of['dds','png'])fs.mkdirSync(path.join(out,d),{recursive:true});
const dict=L.loadDict(),seen=new Map(),errs=[],ifl=new Map();let refs=0,bytes=0;
for(const f of fs.readdirSync(src).filter(f=>/\.PCPACK$/i.test(f))){
  const b=fs.readFileSync(path.join(src,f)),pk=f.replace(/\.PCPACK$/i,'');let t;
  try{t=L.packTextures(b);}catch(e){errs.push(pk+': '+e.message);continue;}
  for(const e of t){refs++;const d=b.subarray(e.off,e.off+e.size),name=dict.get(e.hash)||null,mg=d.toString('latin1',0,3);
    if(mg!=='DDS'){const k=e.hash;if(!ifl.has(k))ifl.set(k,{hash:k.toString(16).padStart(8,'0'),name,size:e.size,head:mg,text:mg==='DSM'?null:d.toString('latin1',0,Math.min(e.size,4000)),packs:[]});ifl.get(k).packs.push(pk);continue;}
    const md5=crypto.createHash('md5').update(d).digest('hex');
    let g=seen.get(e.hash);if(!g)seen.set(e.hash,g=[]);
    let v=g.find(x=>x.md5===md5);
    if(!v){const i=L.ddsInfo(d);v={md5,i,data:Buffer.from(d),packs:[],name,size:e.size};g.push(v);bytes+=e.size;}
    v.packs.push(pk);}
}
const man=[];
for(const[h,g]of seen){const hx=h.toString(16).padStart(8,'0');g.sort((a,b)=>b.packs.length-a.packs.length);
  g.forEach((v,n)=>{const id=hx+(n?'_v'+n:''),i=v.i;
    fs.writeFileSync(path.join(out,'dds',id+'.dds'),v.data);
    let al='none',err;
    if(!i.cube)try{const im=L.decodeDDS(v.data);fs.writeFileSync(path.join(out,'png',id+'.png'),L.encodePNG(im));
      let mn=255,mid=0;for(let k=3;k<im.data.length;k+=4){const a=im.data[k];if(a<mn)mn=a;if(a>8&&a<247)mid++;}
      al=mn>=250?'none':mid/(im.w*im.h)>0.05?'blend':'cutout';}catch(e){err=e.message;}
    man.push({id,hash:hx,variant:n,variants:g.length,name:v.name,w:i.w,h:i.h,fmt:i.fmt,magic:i.magic,mips:i.mips,cube:i.cube,alpha:al,palettes:i.npal||0,palNames:i.palNames,size:v.size,md5:v.md5,packs:v.packs,err});});}
fs.writeFileSync(path.join(out,'manifest.json'),JSON.stringify({textures:man,ifl:[...ifl.values()]},null,1));
const cnt=(k)=>{const o={};for(const m of man){const x=k(m);o[x]=(o[x]||0)+1;}return o;};
console.log({refs,unique:man.length,names:seen.size,MB:bytes/1e6|0,errs,ifl:ifl.size,noName:man.filter(m=>!m.name).length,multi:man.filter(m=>m.variant).length});
console.log(cnt(m=>m.magic+m.fmt),cnt(m=>m.w+'x'+m.h),cnt(m=>m.alpha),cnt(m=>'mips'+m.mips),cnt(m=>'cube'+m.cube),man.filter(m=>m.err).slice(0,5));
