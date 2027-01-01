'use strict';const USM_ROOT=require('../../../root.js');
// node atlas_secondmesh.js : UV layout for the second Venom mesh (VENOM_SPIDER, after the end of the story), taken over from the atlas VENOM.
// Result: mods\suits\_base\venom_spider.atlas and basemodels\venom_spider\atlas.json. Bit 0x100 in the LOD = section with the picture of mouth or eyes, only new UV, stored as (uv+1)/3.
const F=require('./basefigure.js'),fs=require('fs');require('./pose.js');const D=(USM_ROOT+'work/suits/'),a=F.load('venom'),b=F.load('venom_spider'),A=JSON.parse(fs.readFileSync(D+'basemodels/venom/atlas.json')).triangles;
const sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]],dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],len=a=>Math.hypot(...a),mid=p=>[0,1,2].map(k=>(p[0][k]+p[1][k]+p[2][k])/3),R=p=>p.map(x=>Math.round(x*1e4)).join(),key=P=>P.map(R).sort().join('|');
// nearest point of a triangle, as weights
function near(p,[a,b,c]){const ab=sub(b,a),ac=sub(c,a),ap=sub(p,a),d1=dot(ab,ap),d2=dot(ac,ap);if(d1<=0&&d2<=0)return[1,0,0];const bp=sub(p,b),d3=dot(ab,bp),d4=dot(ac,bp);if(d3>=0&&d4<=d3)return[0,1,0];const vc=d1*d4-d3*d2;if(vc<=0&&d1>=0&&d3<=0){const v=d1/(d1-d3);return[1-v,v,0]}const cp=sub(p,c),d5=dot(ab,cp),d6=dot(ac,cp);if(d6>=0&&d5<=d6)return[0,0,1];const vb=d5*d2-d1*d6;if(vb<=0&&d2>=0&&d6<=0){const w=d2/(d2-d6);return[1-w,0,w]}const va=d3*d6-d5*d4;if(va<=0&&d4-d3>=0&&d5-d6>=0){const w=(d4-d3)/((d4-d3)+(d5-d6));return[0,1-w,w]}const n=1/(va+vb+vc);return n?[1-vb*n-vc*n,vb*n,vc*n]:[1,0,0]}
const at=(p,t)=>{const w=near(p,t.p),q=[0,1,2].map(k=>w[0]*t.p[0][k]+w[1]*t.p[1][k]+w[2]*t.p[2][k]);return{d:len(sub(p,q)),uv:[0,1].map(k=>w[0]*t.uv[0][k]+w[1]*t.uv[1][k]+w[2]*t.uv[2][k])}};
const chart={},exact=new Map();for(const t of A){t.m=mid(t.p);t.nn=mid(t.n);(chart[t.chart]=chart[t.chart]||[]).push(t);const k=key(t.p);(exact.get(k)||exact.set(k,[]).get(k)).push(t)}
const parts0=[],stat={};const small=re=>a.lods.flatMap((l,i)=>l.secs.filter(s=>re.test(s.mat)).flatMap(s=>s.T.map(t=>({lod:i,p:t.map(i=>s.V[i].p),uv:t.map(i=>s.V[i].t)})))).map(t=>({...t,m:mid(t.p)}));
const MOUTH=small(/venom_mouth/),EYE=small(/eye/);
const best=(L,m,n)=>{let e=1e9,r;for(const t of L){const d=len(sub(t.m,m))*(n&&t.nn&&dot(t.nn,n)<.2?4:1);if(d<e){e=d;r=t}}return r};
const J=[],parts=[],q16=x=>Math.max(0,Math.min(65535,Math.round(x*65535)));let range=[9,-9];
b.lods.forEach((l,lod)=>{for(const s of l.secs){if(!s.T.length)continue;const eye=/eye/.test(s.mat),mouth=/teeth|no_outline/.test(s.mat);const list=[];
 for(const t of s.T){const P=t.map(i=>s.V[i].p),n=mid(t.map(i=>s.V[i].n)),m=mid(P);let uv,k;
  if(eye||mouth){const c=best((eye?EYE:MOUTH).filter(q=>q.lod===Math.min(lod,1)),m);uv=P.map(p=>at(p,c).uv);k='partOne'}
  else{const E=exact.get(key(P));if(E&&lod===0){const e=E.length>1?E.reduce((a,b)=>dot(b.nn,n)>dot(a.nn,n)?b:a):E[0];uv=P.map(p=>e.uv[[0,1,2].reduce((x,y)=>len(sub(e.p[y],p))<len(sub(e.p[x],p))?y:x)]);k='same'}
   else{const c=best(A,m,n);if(lod){const u=[0,1].map(k=>(c.uv[0][k]+c.uv[1][k]+c.uv[2][k])/3);uv=[u,u,u];k='fern'}else{uv=P.map(p=>chart[c.chart].map(q=>at(p,q)).reduce((a,b)=>b.d<a.d?b:a).uv);k='closeup'}}}
  for(const u of uv)for(const x of u){range[0]=Math.min(range[0],x);range[1]=Math.max(range[1],x)}
  stat[k]=(stat[k]||0)+1;list.push({t,uv});if(lod===0)J.push({section:s.index,part:eye||mouth?1:0,p:P.map(p=>p.map(x=>+x.toFixed(5))),uv})}
 const map=new Map(),V=[],I=[];for(const t of list)for(let k=0;k<3;k++){const v=[t.t[k],q16(eye||mouth?(t.uv[k][0]+1)/3:t.uv[k][0]),q16(eye||mouth?(t.uv[k][1]+1)/3:t.uv[k][1])],q=v.join();let i=map.get(q);if(i===undefined){i=V.length;map.set(q,i);V.push(v)}I.push(i)}
 const o=Buffer.alloc(24+V.length*6+I.length*2);o.writeUInt16LE(lod|(eye||mouth?0x100:0),0);o.writeUInt16LE(s.index,2);[s.vc,s.ic,s.sum,V.length,I.length].forEach((x,i)=>o.writeUInt32LE(x>>>0,4+i*4));let z=24;for(const v of V)for(const x of v){o.writeUInt16LE(x,z);z+=2}for(const x of I){o.writeUInt16LE(x,z);z+=2}parts.push(o)}});
const head=Buffer.alloc(16);head.write('USA1',0);head.writeUInt32LE(parts.length,4);head.writeUInt32LE(Buffer.concat(parts).length+16,8);fs.mkdirSync(D+'renew/_base',{recursive:true});fs.writeFileSync(D+'renew/_base/venom_spider.atlas',Buffer.concat([head,...parts]));fs.mkdirSync(D+'basemodels/venom_spider',{recursive:true});fs.writeFileSync(D+'basemodels/venom_spider/atlas.json',JSON.stringify({triangles:J}));
console.log(stat,'sections',parts.length,'uv',range);
