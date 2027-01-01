'use strict';const USM_ROOT=require('../../../../root.js');
// triangles of the refined Spider-Man body in the layout of the atlas: {p,n,uv,old}. Painting on them keeps symbols, borders and web straight on the mesh that is really shown
// (the coarse mesh lies up to some millimetres beside it, which made the ends of emblems wavy, above all in the narrow folds of waist and back).
const fs=require('fs'),S=require('./source.js'),{refine}=require('./refine.js');
module.exports=(id='classic')=>{const at=JSON.parse(fs.readFileSync((USM_ROOT+'work/suits/basemodels/spider/atlas.json'))).triangles,N=128,cell=new Map();
 at.forEach(t=>{const X=t.uv.map(u=>u[0]),Y=t.uv.map(u=>u[1]);t.d=(X[1]-X[0])*(Y[2]-Y[0])-(X[2]-X[0])*(Y[1]-Y[0]);if(Math.abs(t.d)<1e-12)return;for(let y=Math.floor(Math.min(...Y)*N);y<=Math.max(...Y)*N;y++)for(let x=Math.floor(Math.min(...X)*N);x<=Math.max(...X)*N;x++){const k=y*4096+x;if(!cell.has(k))cell.set(k,[]);cell.get(k).push(t)}});
 const bc=(t,u)=>{const[a,b,c]=t.uv,B=((u[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(u[1]-a[1]))/t.d,C=((b[0]-a[0])*(u[1]-a[1])-(u[0]-a[0])*(b[1]-a[1]))/t.d;return[1-B-C,B,C]};
 const g=S.figure('spider',id),o=refine(g,{levels:2}),out=[];let miss=0,far=0;for(const t of o.T){if(o.secs[t[3]].kind!=='body')continue;const V=t.slice(0,3).map(k=>o.V[k]),uv=V.map(v=>[v.t[0],v.t[1]]),m=[0,1].map(k=>(uv[0][k]+uv[1][k]+uv[2][k])/3);let r=null,b=-9;for(const q of cell.get(Math.floor(m[1]*N)*4096+Math.floor(m[0]*N))||[]){const e=Math.min(...bc(q,m));if(e>b){b=e;r=q}}if(!r||b<-.02){miss++;continue}
  const w=uv.map(u=>bc(r,u));out.push({p:V.map(v=>v.p),n:V.map(v=>v.n),uv,old:w.map(c=>[0,1].map(k=>c[0]*r.old[0][k]+c[1]*r.old[1][k]+c[2]*r.old[2][k])),head:r.head})
  const p=[0,1,2].map(k=>w[0][0]*r.p[0][k]+w[0][1]*r.p[1][k]+w[0][2]*r.p[2][k]);far=Math.max(far,Math.hypot(...p.map((x,i)=>x-V[0].p[i])))}
 module.exports.info={triangles:out.length,miss,far};return out};
if(require.main===module){module.exports(process.argv[2]);console.log(module.exports.info)}
