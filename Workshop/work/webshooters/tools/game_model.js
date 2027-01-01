'use strict';// The game's own web shooter: S02_IGC2_PACK, vertices of 24 bytes (place, texture place, colour)
const F=require('../../suits/tools/basefigure.js'),fs=require('fs'),{K,L}=F;
function load(){const q=K.parse('S02_IGC2_PACK'),e=q.tl.meshfile.find(m=>K.nm(m.h)==='WEB_SHOOTER'),b=q.b.subarray(e.off,e.off+e.size),u=k=>b.readUInt32LE(k),f=k=>b.readFloatLE(k),M=[];
 for(let i=0;i<u(8);i++){if(u(0x20+i*12)>>>24!==2)continue;const m=u(0x24+i*12),so=u(u(m+12)+4),vc=u(so+0x38),vo=u(so+0x3c),ic=u(so+0x2c),io=u(so+0x30),V=[],I=[],T=[];for(let v=0;v<vc;v++){const a=vo+v*24;V.push({p:[f(a),f(a+4),f(a+8)],t:[f(a+12),f(a+16)]})}for(let k=0;k<ic;k++)I.push(b.readUInt16LE(io+k*2));for(let k=0;k+2<ic;k++){const[x,y,z]=I.slice(k,k+3);if(x!==y&&y!==z&&x!==z)T.push(k&1?[y,x,z]:[x,y,z])}M.push({V,T})}
 const t=q.tl.tex.find(r=>K.nm(r.h)==='ITM_WEB_SHOOTER');return{M,tex:L.decodeDDS(Buffer.from(q.b.subarray(t.off,t.off+t.size)))}}
module.exports={load};
if(require.main===module){const{M}=load();for(const m of M){for(const a of['p','t'])console.log(a,[0,1,2].map(c=>m.V.map(v=>v[a][c]).filter(x=>x!==undefined)).filter(l=>l.length).map(l=>Math.min(...l).toFixed(3)+'..'+Math.max(...l).toFixed(3)).join('  '))}
 const q=M[0].V.filter(v=>v.p[1]>.096);for(let y=.09;y<.19;y+=.012){const l=q.filter(v=>Math.abs(v.p[1]-y)<.007);if(l.length)console.log('trigger y',y.toFixed(3),'x',Math.min(...l.map(v=>v.p[0])).toFixed(3),Math.max(...l.map(v=>v.p[0])).toFixed(3),'z',Math.min(...l.map(v=>v.p[2])).toFixed(3),Math.max(...l.map(v=>v.p[2])).toFixed(3))}
 for(const m of M)console.log('shell ring y~.09',m.V.filter(v=>v.p[1]>.088&&v.p[1]<.095).map(v=>v.p[0].toFixed(3)+','+v.p[2].toFixed(3)).filter((x,i,a)=>a.indexOf(x)===i).join(' '))}
