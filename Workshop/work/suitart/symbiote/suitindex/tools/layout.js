'use strict';
// New UV layout for both figures: planar charts (body/arms front+back, head 4 sides, mouth), no overlap between zones.
const {load,L}=require('./basefigure.js');const fs=require('fs');
const CFG={venom:{keep:[0],eye:[14],claw:[15],mouth:[16],arm:.62,armY:.5,headY:1.12,headX:.27,k:1},
 carnage:{keep:[],eye:[9],claw:[],mouth:[8],arm:.27,armY:.3,headY:.6,headX:.125,k:.62}};
const smooth=(a,b,x)=>{x=Math.max(0,Math.min(1,(x-a)/(b-a)));return x*x*(3-2*x);};
function build(fig){const F=load(fig),C=CFG[fig];F.C=C;
 // welded curvature: >0 valley, <0 ridge
 const W=new Map,key=v=>v.slice(0,3).map(x=>Math.round(x*2000)).join();for(const s of F.secs){if(C.keep.includes(s.s)||C.mouth.includes(s.s))continue;s.w=s.v.map(v=>{const k=key(v);let e=W.get(k);if(!e)W.set(k,e={p:v.slice(0,3),n:[0,0,0],nb:new Set,c:0});for(let i=0;i<3;i++)e.n[i]+=v[3+i];return e;});for(const t of s.t)for(let i=0;i<3;i++)for(let j=0;j<3;j++)if(i!==j&&s.w[t[i]]!==s.w[t[j]])s.w[t[i]].nb.add(s.w[t[j]]);}
 for(const e of W.values()){const m=Math.hypot(...e.n)||1;let c=0,k=0;for(const q of e.nb){const d=[0,1,2].map(i=>q.p[i]-e.p[i]),l=Math.hypot(...d);if(l<1e-5)continue;c+=(d[0]*e.n[0]+d[1]*e.n[1]+d[2]*e.n[2])/m/l;k++;}e.c=k?c/k:0;}
 // charts
 const ch=new Map;for(const s of F.secs){if(C.keep.includes(s.s))continue;s.part=C.eye.includes(s.s)?'eye':C.claw.includes(s.s)?'claw':C.mouth.includes(s.s)?'mouth':'skin';
  s.tc=s.t.map(t=>{const c=[0,1,2,3,4,5].map(i=>(s.v[t[0]][i]+s.v[t[1]][i]+s.v[t[2]][i])/3);let z=s.part==='mouth'?'mouth':Math.abs(c[0])>C.arm&&c[1]>C.armY?(c[0]>0?'armR':'armL'):(s.part==='eye'||(c[1]>C.headY&&Math.abs(c[0])<C.headX&&c[2]>-.02*C.k))?'head':'body';
   let d;if(z==='head'){const a=[[c[3]*1.1,'R'],[-c[3]*1.1,'L'],[c[5],'F'],[-c[5],'B']];d=a.sort((x,y)=>y[0]-x[0])[0][1];}else d=c[5]>=0?'F':'B';
   const k=z+d;if(!ch.has(k))ch.set(k,{k,z,d,b:[9,9,-9,-9],sc:z==='head'?1.7:z==='mouth'?1:1});const g=ch.get(k);
   for(const i of t){const [a,b]=pr(g,s.v[i]);g.b=[Math.min(g.b[0],a),Math.min(g.b[1],b),Math.max(g.b[2],a),Math.max(g.b[3],b)];}return g;});}
 function pr(g,v){return g.d==='F'?[v[0],-v[1]]:g.d==='B'?[-v[0],-v[1]]:g.d==='R'?[-v[2],-v[1]]:[v[2],-v[1]];}
 // shelf packing, largest scale that fits (atlas 1x1), 10 px gap at 2048
 const list=[...ch.values()].map(g=>{g.w=(g.b[2]-g.b[0])*g.sc;g.h=(g.b[3]-g.b[1])*g.sc;return g;}).sort((a,b)=>b.h-a.h),gap=10/2048;
 const pack=S=>{const free=[[0,0,1,1]];for(const g of list){const w=g.w*S+gap*2,h=g.h*S+gap*2;let bi=-1,bs=9;free.forEach((f,i)=>{if(f[2]>=w&&f[3]>=h){const s=Math.min(f[2]-w,f[3]-h);if(s<bs){bs=s;bi=i;}}});if(bi<0)return false;const f=free.splice(bi,1)[0];g.x=f[0]+gap;g.y=f[1]+gap;if(f[2]-w>f[3]-h)free.push([f[0]+w,f[1],f[2]-w,f[3]],[f[0],f[1]+h,w,f[3]-h]);else free.push([f[0]+w,f[1],f[2]-w,h],[f[0],f[1]+h,f[2],f[3]-h]);}return true;};
 let lo=.01,hi=2;for(let i=0;i<30;i++){const m=(lo+hi)/2;pack(m)?lo=m:hi=m;}pack(lo);F.scale=lo*2048;
 // split vertices per chart
 let dup=0;for(const s of F.secs){if(!s.tc)continue;const map=new Map,nv=s.v.map(v=>v.slice()),src=s.v.map((_,i)=>i),used=new Map;s.nt=s.t.map((t,ti)=>t.map(i=>{const g=s.tc[ti],k=i+g.k;if(map.has(k))return map.get(k);let j=i;if(used.has(i)){j=nv.length;nv.push(s.v[i].slice());src.push(i);dup++;}else used.set(i,1);const [a,b]=pr(g,s.v[i]);nv[j][6]=g.x+(a-g.b[0])*g.sc*lo;nv[j][7]=g.y+(b-g.b[1])*g.sc*lo;map.set(k,j);return j;}));
  s.ov=s.v;s.ot=s.t;s.v=nv;s.t=s.nt;s.src=src;if(s.w)s.w=src.map(i=>s.w[i]);}
 F.dup=dup;F.charts=list;return F;}
// texel maps: position, normal, curvature, part
function maps(F,N){const n=N*N,P=new Float32Array(n*7),I=new Uint8Array(n),D=new Float32Array(n).fill(-1e9);const pid={skin:1,eye:2,claw:3,mouth:4};
 for(const s of F.secs){if(!s.tc)continue;s.t.forEach((t,ti)=>{const g=s.tc[ti],v=t.map(i=>s.v[i]),c=t.map(i=>s.w?s.w[i].c:0),q=v.map(a=>[a[6]*N-.5,a[7]*N-.5]);const [p0,p1,p2]=q,den=(p1[1]-p2[1])*(p0[0]-p2[0])+(p2[0]-p1[0])*(p0[1]-p2[1]);if(Math.abs(den)<1e-9)return;
  const pad=1.5,x0=Math.max(0,Math.ceil(Math.min(p0[0],p1[0],p2[0])-pad)),x1=Math.min(N-1,Math.max(p0[0],p1[0],p2[0])+pad),y0=Math.max(0,Math.ceil(Math.min(p0[1],p1[1],p2[1])-pad)),y1=Math.min(N-1,Math.max(p0[1],p1[1],p2[1])+pad);
  for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){let l=((p1[1]-p2[1])*(x-p2[0])+(p2[0]-p1[0])*(y-p2[1]))/den,k=((p2[1]-p0[1])*(x-p2[0])+(p0[0]-p2[0])*(y-p2[1]))/den,j=1-l-k;const inn=l>=-1e-4&&k>=-1e-4&&j>=-1e-4;
   if(!inn){l=Math.max(0,l);k=Math.max(0,k);j=Math.max(0,j);const m=l+k+j;l/=m;k/=m;j/=m;const ex=l*p0[0]+k*p1[0]+j*p2[0]-x,ey=l*p0[1]+k*p1[1]+j*p2[1]-y;if(ex*ex+ey*ey>pad*pad)continue;}
   const f=e=>l*v[0][e]+k*v[1][e]+j*v[2][e];const dz=g.d==='F'?f(2):g.d==='B'?-f(2):g.d==='R'?f(0):-f(0),i=y*N+x,z=inn?dz:dz-1000;if(z<=D[i])continue;D[i]=z;for(let e=0;e<6;e++)P[i*7+e]=f(e);P[i*7+6]=l*c[0]+k*c[1]+j*c[2];
   let id=pid[s.part];I[i]=id;}});}
 return {N,P,I};}
module.exports={build,maps,smooth,CFG};
if(require.main===module)for(const f of ['venom','carnage']){const F=build(f);console.log(f,'px/unit@2048',F.scale.toFixed(0),'dup',F.dup,'bytes',F.dup*64,'tris',F.secs.reduce((a,s)=>a+(s.tc?s.t.length:0),0),F.charts.map(g=>g.k).join());const m=maps(F,1024);let c=0,h=[];for(let i=0;i<m.I.length;i++)if(m.I[i]){c++;if(i%37===0)h.push(m.P[i*7+6]);}h.sort((a,b)=>a-b);console.log(' fill',(c/m.I.length).toFixed(2),'curv q',[.02,.1,.5,.8,.9,.95,.99].map(q=>h[h.length*q|0].toFixed(2)).join());}
