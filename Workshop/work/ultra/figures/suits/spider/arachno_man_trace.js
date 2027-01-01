'use strict';
// node suits/spider/arachno_man_trace.js : border between yellow and green of the game's own model (partly pieces of the mesh, partly its picture) -> arachno_man_lines.json {seg: pieces of the border [from, to, direction to the green side], pt: points with their colour (1 = green), one per 4 mm}
const S=require('../../tools/source.js'),fs=require('fs'),g=S.figure('arachno_man'),im=S.Q.texture('arachno_man','arachno_man'),W=im.w,H=im.h,N=W*H,D=im.data;
const G=new Uint8Array(N),Y=new Uint8Array(N);
for(let i=0;i<N;i++){const r=D[i*4],q=D[i*4+1],b=D[i*4+2];if(Math.max(r,q,b)>110){if(q>r*1.4)G[i]=1;else if(r>140)Y[i]=1}}
// distance in pixels, the picture repeats at its edges
const dist=z=>{const d=new Float32Array(N).fill(1e6);for(let i=0;i<N;i++)if(z[i])d[i]=0;
 for(let r=0;r<2;r++){
  for(let y=0;y<H;y++)for(let x=0;x<W;x++){const i=y*W+x,a=y*W+(x+W-1)%W,b=((y+H-1)%H)*W+x;d[i]=Math.min(d[i],d[a]+1,d[b]+1)}
  for(let y=H-1;y>=0;y--)for(let x=W-1;x>=0;x--){const i=y*W+x,a=y*W+(x+1)%W,b=((y+1)%H)*W+x;d[i]=Math.min(d[i],d[a]+1,d[b]+1)}}
 return d};
const dg=dist(G),dy=dist(Y);
// minus = green
const f=(u,v)=>{const x=((u%1+1)%1)*W-.5,y=((v%1+1)%1)*H-.5,X=Math.floor(x),Z=Math.floor(y),a=x-X,b=y-Z,at=(i,j)=>{const k=((j+H)%H)*W+(i+W)%W;return Math.max(-9,Math.min(9,(dg[k]-dy[k])/2))};
 return(at(X,Z)*(1-a)+at(X+1,Z)*a)*(1-b)+(at(X,Z+1)*(1-a)+at(X+1,Z+1)*a)*b};
const seg=[],pt=[],E=new Map(),SEEN=new Set(),R=a=>a.map(v=>+v.toFixed(5));
const add=(a,b,q)=>{/* q: a point on the green side */const e=b.map((v,k)=>v-a[k]),l=e.reduce((m,v)=>m+v*v,0);if(l<1e-10)return;const w=q.map((v,k)=>v-a[k]),t=w.reduce((m,v,k)=>m+v*e[k],0)/l,n=w.map((v,k)=>v-e[k]*t),z=Math.hypot(...n)||1;seg.push(R([...a,...b,...n.map(v=>v/z)]))};
for(const t of g.T){const m=g.secs[t[3]].mat;if(/^eye/.test(m))continue;
 const v=t.slice(0,3).map(i=>g.V[i]),P=v.map(q=>q.p),L=Math.max(...[0,1,2].map(i=>Math.hypot(...P[i].map((x,k)=>x-P[(i+1)%3][k])))),n=Math.max(2,Math.ceil(L/.003));
 const F=/yellow/.test(m)?()=>9:/green/.test(m)?()=>-9:(a,b,c)=>f(v[0].t[0]*a+v[1].t[0]*b+v[2].t[0]*c,v[0].t[1]*a+v[1].t[1]*b+v[2].t[1]*c);
 const p=(i,j)=>{const a=i/n,b=j/n,c=1-a-b;return{p:[0,1,2].map(k=>P[0][k]*a+P[1][k]*b+P[2][k]*c),f:F(a,b,c)}};
 for(let i=0;i<n;i++)for(let j=0;j<n-i;j++)for(const q of j<n-i-1?[[[i,j],[i+1,j],[i,j+1]],[[i+1,j],[i+1,j+1],[i,j+1]]]:[[[i,j],[i+1,j],[i,j+1]]]){
  const K=q.map(([a,b])=>p(a,b)),z=[];
  for(let k=0;k<3;k++){const A=K[k],B=K[(k+1)%3];if(A.f<0!==B.f<0){const s=A.f/(A.f-B.f);z.push(A.p.map((x,h)=>x+(B.p[h]-x)*s))}}
  if(z.length===2)add(z[0],z[1],K.reduce((m,k)=>k.f<m.f?k:m).p);
  const c=K.reduce((s,k)=>s+k.f,0)/3;{const q=[0,1,2].map(k=>K.reduce((s,q)=>s+q.p[k],0)/3),h=q.map(v=>Math.round(v/.004)).join();if(Math.abs(c)>2&&!SEEN.has(h)){SEEN.add(h);pt.push([...R(q),c<0?1:0])}}}
 // edges of the mesh in small steps: here two pieces of different colour may meet
 for(let e=0;e<3;e++){const A=v[e],B=v[(e+1)%3],k=q=>q.map(x=>Math.round(x*2000)).join(),a=k(A.p),b=k(B.p);if(a===b)continue;
  const fw=a<b,key=fw?a+'|'+b:b+'|'+a,M=16,c=[];
  for(let s=0;s<M;s++){const u=(s+.5)/M,r=[0,0,0];r[e]=.97*(1-u)+.01;r[(e+1)%3]=.97*u+.01;r[(e+2)%3]=.01;c.push(F(r[0],r[1],r[2])<0?1:0)}
  if(!fw)c.reverse();const o=E.get(key);const mid=[0,1,2].map(k=>(P[0][k]+P[1][k]+P[2][k])/3);if(!o){E.set(key,{c,mid,p:fw?[A.p,B.p]:[B.p,A.p]});continue}
  for(let s=0;s<M;s++)if(o.c[s]!==c[s]){const q=u=>o.p[0].map((x,h)=>x+(o.p[1][h]-x)*u);add(q(s/M),q((s+1)/M),c[s]?mid:o.mid)}}}
fs.writeFileSync(__dirname+'/arachno_man_lines.json',JSON.stringify({seg,pt}));
console.log('pieces',seg.length,'points',pt.length,'green',pt.filter(p=>p[3]).length);
