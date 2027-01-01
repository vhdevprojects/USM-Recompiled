'use strict';const USM_ROOT=require('../../../root.js');
// Draws figures in a pose of the game: mesh and skin from the pack, bones from pose\d\*.out (code of the game, see pose\run.sh)
const fs=require('fs'),SA=(USM_ROOT+'work/suitart/'),D=(USM_ROOT+'work/suits/pose/d/'),T=(USM_ROOT+'test-game/mods/textures/'),VO=(USM_ROOT+'work/suits/basemodels/');
const R=require('./render.js'),FG=require('./basefigure.js'),{L,K}=FG;
Object.assign(FG.FIG,{venom_spider:['VENOM_SPIDER','VENOM_SPIDER'],usm_blacksuit:['USM_BLACKSUIT_COSTUME','USM_BLACKSUIT'],usm_wrestling:['USM_WRESTLING_COSTUME','USM_WRESTLING'],arachno_man:['ARACHNO_MAN_COSTUME','ARACHNO_MAN'],peter_hooded:['PETER_HOODED_COSTUME','PETER_HOODED'],peter_parker:['PETER_PARKER_COSTUME','PETER_PARKER']});
const G=()=>G.q=G.q||K.parse('GAME');
function texture(f,name){for(const q of[K.parse(FG.FIG[f][0]),G()]){const r=q.tl.tex.find(r=>K.nm(r.h).toLowerCase()===name.toLowerCase());if(!r)continue;const h=T+(r.h>>>0).toString(16).padStart(8,'0')+'.dds';let b=fs.existsSync(h)?fs.readFileSync(h):Buffer.from(q.b.subarray(r.off,r.off+r.size));if(b.toString('latin1',0,3)!=='DDS'){const n=b.toString('latin1',0,64).split(/\.tga/i)[0].replace(/\0.*/,'');return n&&n.toLowerCase()!==name.toLowerCase()?texture(f,n):null}return L.decodeDDS(b)}return null}
const mul=(p,A)=>[0,1,2].map(c=>p[0]*A.R[0][c]+p[1]*A.R[1][c]+p[2]*A.R[2][c]);
function load(f){const g=FG.load(f),[pk,n]=FG.FIG[f],q=K.parse(pk),e=q.tl.meshfile.find(m=>K.nm(m.h).toUpperCase()===n),b=q.b.subarray(e.off,e.off+e.size),u=k=>b.readUInt32LE(k),fl=k=>b.readFloatLE(k);
 let m;for(let i=0;i<u(8);i++)if(u(0x20+i*12)>>>24===2){m=u(0x24+i*12);break}
 const inv=[];for(let k=0;k<u(m+16);k++){const a=u(m+20)+k*64,M=(r,c)=>fl(a+r*16+c*4),R=[0,1,2].map(r=>[0,1,2].map(c=>M(c,r)));inv.push({R,t:[0,1,2].map(c=>-(M(3,0)*R[0][c]+M(3,1)*R[1][c]+M(3,2)*R[2][c]))})}
 const P=[],N=[],UV=[],W=[],tris=[],secs=[];g.lods[0].secs.forEach((s,i)=>{const o=W.length;secs.push({...s.m,mat:s.mat});for(const v of s.V){P.push(...v.p);N.push(...v.n);UV.push(...(s.m.shader==='uspersonsolid'?s.m.point:v.t));W.push(v.w)}for(const t of s.T)tris.push([o+t[0],o+t[1],o+t[2],i])});
 return{f,n:W.length,P:Float32Array.from(P),N:Float32Array.from(N),UV:Float32Array.from(UV),W,tris,secs,inv,bones:g.bones}}
const MAP={carnage:k=>k===7?39:k>7&&k<40?k-1:k};// the jawbone has another place in the skeleton
function posed(m,out,frame){const b=fs.readFileSync(D+out+'.out'),n=b.readUInt32LE(0),c=b.readUInt32LE(4);frame=Math.max(0,Math.min(c-1,frame));const mp=MAP[m.f]||(k=>k),f=(k,r,c)=>b.readFloatLE(16+frame*n*64+mp(k)*64+r*16+c*4);
 const S=m.inv.map((I,k)=>k>=n?null:({R:[0,1,2].map(r=>[0,1,2].map(c=>I.R[r][0]*f(k,0,c)+I.R[r][1]*f(k,1,c)+I.R[r][2]*f(k,2,c))),t:[0,1,2].map(c=>I.t[0]*f(k,0,c)+I.t[1]*f(k,1,c)+I.t[2]*f(k,2,c)+f(k,3,c))}));
 const P=new Float32Array(m.n*3),N=new Float32Array(m.n*3);for(let v=0;v<m.n;v++){const p=m.P.slice(v*3,v*3+3),q=m.N.slice(v*3,v*3+3),a=[0,0,0],d=[0,0,0];for(const[k,w]of m.W[v]){const A=S[k];if(!A)continue;const x=mul(p,A),y=mul(q,A);for(let c=0;c<3;c++){a[c]+=w*(x[c]+A.t[c]);d[c]+=w*y[c]}}const l=Math.hypot(...d)||1;P.set(a,v*3);N.set(d.map(x=>x/l),v*3)}return{P,N}}
// fit the picture to the frame of the figure
function fit(m,q,yaw,pitch,W,H,rimLine=.03){const ya=yaw*Math.PI/180,pi=pitch*Math.PI/180;let a=9,b=-9,c=9,d=-9;for(const t of m.tris)for(const v of t.slice(0,3)){const x=q.P[v*3],y=q.P[v*3+1],z=q.P[v*3+2],X=-(Math.cos(ya)*x-Math.sin(ya)*z),Z=Math.sin(ya)*x+Math.cos(ya)*z,Y=Math.cos(pi)*y-Math.sin(pi)*Z;a=Math.min(a,X);b=Math.max(b,X);c=Math.min(c,Y);d=Math.max(d,Y)}
 const z=Math.min(W*(1-2*rimLine)/(b-a),H*(1-2*rimLine)/(d-c))/H;return{zoom:z,cx:(a+b)/2,cy:(c+d)/2/Math.cos(pi)}}
const shadeOrg=(f,s)=>/eye|mouth|teeth/i.test(s.mat)?'soft':/noink/i.test(s.shade)?'soft':'ink';
function original(m){const C={};for(const s of m.secs)if(!(s.tex in C))C[s.tex]=texture(m.f,s.tex);const E={};m.secs.forEach((s,i)=>{const t=C[s.tex],k=s.tint;if(!t){return}const key=s.tex+k;if(!E[key]){const d=new Uint8Array(t.data);for(let j=0;j<d.length;j++)d[j]=j%4<3?Math.min(255,d[j]*k[j%4]/.706):255;E[key]={w:t.w,h:t.h,data:d}}E[i]=E[key]});return{tex:i=>E[i],shade:s=>shadeOrg(m.f,s)}}
module.exports={FG,load,posed,fit,original,texture,R,L,K,VO,D};
