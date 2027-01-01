'use strict';// node v08.js : compares the cutscene Spider-Man with the second distance step of the playable one; bone table for the refined body
const S=require('./src.js'),{FG,K}=S,fs=require('fs');FG.FIG.v08=['PK_V08_ELECTRO_FINALE','ULTIMATE_SPIDEY_V08'];FG.FIG.spi=['CH_VWR_ULTIMATE_SPIDERMAN_VWR','ULTIMATE_SPIDERMAN'];
const a=FG.load('v08'),b=FG.load('spi');if(require.main===module)console.log(Object.keys(a),a.lods.length,b.lods.length,a.lods.map(l=>l.secs.map(s=>s.mat+'|'+s.m.tex+'|'+s.T.length+'|'+s.V.length)),b.lods.map(l=>l.secs.map(s=>s.mat+'|'+s.T.length).join(' ; ')));if(require.main===module)console.log(Object.keys(a.lods[0].secs[0]),JSON.stringify(a.lods[0].secs[0].V[0]).slice(0,400));
module.exports={a,b,S};
if(require.main===module){S.F.v08=['PK_V08_ELECTRO_FINALE','ULTIMATE_SPIDEY_V08'];S.F.spi=['CH_VWR_ULTIMATE_SPIDERMAN_VWR','ULTIMATE_SPIDERMAN'];const A=S.load('v08'),B=S.load('spi'),d=(x,y)=>Math.hypot(x[0]-y[0],x[1]-y[1],x[2]-y[2]);
 for(const l of[0,1]){const P=b.lods[l].secs.flatMap(s=>s.V),r=A.V.map(v=>Math.min(...P.map(p=>d(p.p,v.p)))).sort((x,y)=>x-y);console.log('V08 points to points of step',l,'median mm',(r[r.length>>1]*1000).toFixed(2),'90%',(r[r.length*.9|0]*1000).toFixed(2),'max',(r[r.length-1]*1000).toFixed(1))}
 const joint=i=>[0,1,2].map(c=>-(i.t[0]*i.R[c][0]+i.t[1]*i.R[c][1]+i.t[2]*i.R[c][2]));const ja=A.inv.map(joint),jb=B.inv.map(joint);
 // bones: same place, and turned the same way
 const near=ja.map((p,i)=>{const q=jb.map((x,j)=>[d(p,x),j]).sort((x,y)=>x[0]-y[0]);return[i,q[0][1],+(q[0][0]*1000).toFixed(1),+Math.max(...A.inv[i].R.flat().map((x,k)=>Math.abs(x-B.inv[q[0][1]].R.flat()[k]))).toFixed(3)]});console.log('bones',A.inv.length,B.inv.length);console.log(near.map(x=>x.join('/')).join(' '));
 // which bones hold the same points
 const M={};const P=b.lods[1].secs.flatMap(s=>s.V);for(const v of A.V){let e=9,w;for(const p of P){const x=d(p.p,v.p);if(x<e){e=x;w=p}}if(e>.0005)continue;const h=v=>v.w.slice().sort((x,y)=>y[1]-x[1])[0][0],k=h(v)+'>'+h(w);M[k]=(M[k]||0)+1}console.log(Object.entries(M).sort((x,y)=>y[1]-x[1]).map(x=>x.join(':')).join(' '))}
// table of bones: playable -> cutscene; its skeleton lacks 6, 27, 30, 51, 54..57
const TAB=(()=>{const t=new Map();for(let i=0;i<6;i++)t.set(i,i);for(let i=6;i<26;i++)t.set(i+1,i);t.set(28,26);t.set(29,27);for(let i=28;i<48;i++)t.set(i+3,i);t.set(52,48);t.set(53,49);for(let i=50;i<58;i++)t.set(i+8,i);return t})();
const joint=i=>[0,1,2].map(c=>-(i.t[0]*i.R[c][0]+i.t[1]*i.R[c][1]+i.t[2]*i.R[c][2]));
// helper bones without partner: what the nearest joint with a partner on the same side does
function table(A,B){const t=new Map(TAB),j=B.inv.map(joint);B.inv.forEach((_,i)=>{if(t.has(i))return;let e=9,k=0;for(const q of TAB.keys()){const x=Math.hypot(...j[i].map((v,c)=>v-j[q][c]));if(x<e){e=x;k=q}}t.set(i,TAB.get(k))});return t}
// place of a point of the playable rest pose in the rest pose of the cutscene figure
function mover(A,B){const t=table(A,B),M=B.inv.map((I,i)=>{const J=A.inv[t.get(i)];return{I,J}});const one=(m,p,w)=>{const q=[0,1,2].map(c=>m.I.R[0][c]*p[0]+m.I.R[1][c]*p[1]+m.I.R[2][c]*p[2]+(w?m.I.t[c]:0));const z=w?q.map((x,c)=>x-m.J.t[c]):q;/* inverse of a turn = its transpose */return[0,1,2].map(r=>m.J.R[r][0]*z[0]+m.J.R[r][1]*z[1]+m.J.R[r][2]*z[2])};
 return{t,point:(p,w)=>w.reduce((o,[b,x])=>one(M[b],p,1).map((y,c)=>o[c]+y*x),[0,0,0]),dir:(p,w)=>{const n=w.reduce((o,[b,x])=>one(M[b],p,0).map((y,c)=>o[c]+y*x),[0,0,0]),l=Math.hypot(...n)||1;return n.map(x=>x/l)}}}
Object.assign(module.exports,{table,mover,TAB});
if(require.main===module){const A=S.load('v08'),B=S.load('spi'),m=mover(A,B);const P=b.lods[1].secs.flatMap(s=>s.V).map(v=>({q:m.point(v.p,v.w),w:v.w,p:v.p}));const id=P.map(v=>Math.hypot(...m.point(v.p,[[v.w[0][0],1]]).map((x,c)=>x-v.p[c])));
 const r=A.V.map(v=>{let e=9,w;for(const x of P){const d=Math.hypot(...x.q.map((y,c)=>y-v.p[c]));if(d<e){e=d;w=x}}return[e,v.w[0][0],w]}).sort((x,y)=>x[0]-y[0]);console.log('after moving: median mm',(r[r.length>>1][0]*1000).toFixed(2),'90%',(r[r.length*.9|0][0]*1000).toFixed(2),'max',(r[r.length-1][0]*1000).toFixed(1));const h={};for(const x of r)if(x[0]>.003)h[x[1]]=(h[x[1]]||0)+1;console.log('off by more than 3 mm, per bone',JSON.stringify(h));console.log([...m.t].filter(([k])=>!TAB.has(k)).map(x=>x.join('>')).join(' '))}
