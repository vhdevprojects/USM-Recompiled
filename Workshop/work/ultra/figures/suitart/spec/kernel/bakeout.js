'use strict';const USM_ROOT=require('../../../../../../root.js');
// Bakes a costume and looks at it again. Writes body.dds, eye.dds, suit.ini
const fs=require('fs'),path=require('path'),{execFileSync:x}=require('child_process'),{L}=require('./mesh.js'),{Ctx}=require('./paint.js'),{bake}=require('./bake.js');
const TC=path.resolve(__dirname,(USM_ROOT+'tools/texconv/texconv.exe'));
// Convert in a folder in between, then write into the same file: hard links of the game folder stay intact
function dds(im,file,fmt){const d=fs.mkdtempSync(path.join(require('os').tmpdir(),'costumeOne-')),t=path.join(d,'b.png');fs.writeFileSync(t,L.encodePNG(im));x(TC,['-nologo','-y','-m','0','-sepalpha','-f',fmt,'-o',d,t],{stdio:'ignore'});fs.writeFileSync(file,fs.readFileSync(path.join(d,'b.dds')));fs.unlinkSync(t);fs.unlinkSync(path.join(d,'b.dds'));fs.rmdirSync(d)}
function bakeout(s,o){const ctx=new Ctx(o.F);fs.mkdirSync(o.out,{recursive:true});
 const T=o.atlas.triangles.map(t=>({p:t.p,n:t.n.map(n=>{const l=Math.hypot(...n)||1;return n.map(v=>v/l)}),uv:t.uv}));
 const w=o.werte||{},hell=(im,k)=>{if(k&&k!==1)for(let i=0;i<im.data.length;i++)if(i%4<3)im.data[i]=Math.min(255,im.data[i]*k+.5)};ctx.count=new Map();bake(T,256,ctx,s);const big=[...ctx.count].sort((a,b)=>b[1]-a[1])[0];ctx.count=null;ctx.main=big&&big[0];const body=bake(T,o.size||2048,ctx,s,{web:true});
 {const N=body.w/2,q=Buffer.alloc(8+N*N*4);q.writeUInt32LE(N,0);q.writeUInt32LE(N,4);for(let y=0;y<N;y++)for(let x=0;x<N;x++){const i=y*2*body.w+x*2,v=(body.web[i]+body.web[i+1]+body.web[i+body.w]+body.web[i+body.w+1]+2)>>2,k=8+(y*N+x)*4;const m=(body.sign[i]+body.sign[i+1]+body.sign[i+body.w]+body.sign[i+body.w+1]+2)>>2;q[k]=v;q[k+1]=m;q[k+2]=255;q[k+3]=255}fs.writeFileSync(path.join(o.out,'web.raw'),q);fs.writeFileSync(path.join(o.out,'web.json'),JSON.stringify(big?{color:big[0],width:+(ctx.wsum/ctx.wn).toFixed(5)}:{color:'none',width:0}))}
 ctx.main=null;hell(body,w.bodyPart);dds(body,path.join(o.out,'body.dds'),'BC3_UNORM');
 let eye;if(o.eyeTex){const m=o.mesh,E=m.tris.filter(t=>m.secs[t[3]].tex===o.eyeTex).filter(t=>o.eyeSide?t.slice(0,3).every(v=>m.P[v*3]*o.eyeSide>=0):true).map(t=>({eye:true,p:[0,1,2].map(k=>m.P.slice(t[k]*3,t[k]*3+3)),n:[0,1,2].map(k=>m.N.slice(t[k]*3,t[k]*3+3)),uv:[0,1,2].map(k=>[m.UV[t[k]*2],m.UV[t[k]*2+1]])}));
  eye=bake(E,1024,ctx,s,{wrap:true});hell(eye,w.eyeOne);for(let i=3;i<eye.data.length;i+=4)eye.data[i]=255;dds(eye,path.join(o.out,'eye.dds'),'BC1_UNORM');}
 const N={soft:'soft',ink:'ink',mask:'mask'};fs.writeFileSync(path.join(o.out,'suit.ini'),['[Suit]','Name='+s.name,'Origin='+s.origin,'Price='+s.price,'Order='+s.order,'Tint='+(w.tint||''),'Shade='+(N[s.shade]||''),'Outline=1',''].join('\r\n'));
 return{body,eye}}
module.exports={bakeout,dds};
