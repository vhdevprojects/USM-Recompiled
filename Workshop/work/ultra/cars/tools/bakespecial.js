'use strict';
// node bakespecial.js [filter]   refines the game's own special vehicle meshes and writes special\<mesh>.bin/.json
// bin: per version all corners (8 floats: position, normal, uv), then all indices (uint32). json: sections with material, shader, texture
const fs=require('fs'),O=require('./orig.js'),{refine}=require('./refine.js'),SP=require('../src/special.js');require('../../figures/tools/low.js')();
const L=[['PK_V02_WOLVERINE','vcl_wolvcycle',4],['CITY_SHIELDVAN_PACK','vcl_shieldvan',5],['HOT_PURSUIT_SABLE_PACK','vcl_sablecopter',10],['PK_S13_FINAL_BATTLE','vcl_traskcopter',6],['V07_IGC1_02_PACK','vcl_venom_carrier',9],['V09_CUTSCENE2_PACK','vcl_airlift_sable',23],['PK_VMG_HOT_PURSUIT','vcl_helicarrier',1],['V09_EXTRA_PACK','vcl_airlift_sable_lite',23],['PK_V09_ENDING_IGC','vcl_airlift_cockpit',-1],['V09_CUTSCENE1_PACK','vcl_airlift_sable_int',-1]];
const out=__dirname+'/../special/';fs.mkdirSync(out,{recursive:true});const flt=process.argv[2]||'';let bad=0;
for(const[pk,base,n]of L){if(!base.includes(flt))continue;O.load(pk);const all=n<0?[...O.lib.keys()].filter(k=>k.startsWith(base)).length:n;for(let i=0;i<all;i++){const name=base+String(i).padStart(3,'0'),m=O.lib.get(name);if(!m){console.log(name,'MISSING');bad++;continue}
 try{const B=[],lods=[];let off=0;const box=[];for(let l=0;l<3;l++){const sec=refine(m,SP.opt(name),l).filter(s=>s.i.length),v=[],id=[],ss=[];const lo=[9e9,9e9,9e9],hi=[-9e9,-9e9,-9e9];
   for(const s of sec){const b=v.length/8,first=id.length;for(let k=0;k<s.p.length/3;k++){for(let a=0;a<3;a++){lo[a]=Math.min(lo[a],s.p[k*3+a]);hi[a]=Math.max(hi[a],s.p[k*3+a])}v.push(s.p[k*3],s.p[k*3+1],s.p[k*3+2],s.n[k*3],s.n[k*3+1],s.n[k*3+2],s.uv[k*2],s.uv[k*2+1])}for(const q of s.i)id.push(q+b);ss.push({mat:s.mat,shader:s.shader,tex:s.tex,first,count:s.i.length})}
   if(v.some(x=>!Number.isFinite(x)))throw Error('not a number in version '+l);
   const vb=Buffer.from(Float32Array.from(v).buffer),ib=Buffer.from(Uint32Array.from(id).buffer);B.push(vb,ib);lods.push({corners:v.length/8,triangles:id.length/3,vertexOffset:off,indexOffset:off+vb.length,sections:ss});off+=vb.length+ib.length;box.push([...lo,...hi])}
  const dev=Math.max(...box[0].map((x,k)=>Math.abs(x-box[2][k])));fs.writeFileSync(out+name+'.bin',Buffer.concat(B));fs.writeFileSync(out+name+'.json',JSON.stringify({name,pack:pk,stride:32,lods},null,1));console.log(name,lods.map(l=>l.triangles).join(' / '),'box differs by',dev.toFixed(3))}catch(e){bad++;console.log(name,'FAILED',e.message)}}}
console.log('problems',bad);
