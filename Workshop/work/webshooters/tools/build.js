'use strict';
// Web shooters: geometry on the forearm of Spider-Man (rest pose), bones FOREARM and HAND, own small texture.
// Local place on the arm: s = along the arm (0 = wrist, negative = towards the elbow, positive = palm),
// a = angle around the arm in degrees (0 = palm side, 90 = thumb, 180 = back of the hand), h = height above the skin.
const PA=require('../../suitparts/tools/parts.js'),{add,sub,dot,cross,norm}=PA,F=require('../../suits/tools/basefigure.js'),L=F.L,fs=require('fs');
const lerp=(a,b,t)=>a+(b-a)*t,D=Math.PI/180;
let ARM,PLAIN;
// over: triangles (rest pose, arm at +x) of a costume; the shooter is then built on their surface instead of the bare arm
// soft: over loose sleeves the radius is that of a stiff tube around them, without steps and folds; its open ends reach down to the glove
function use(over,soft){PLAIN=PLAIN||arm();ARM=over?make(over,soft):PLAIN;return ARM}
function arm(){return ARM||(ARM=PLAIN=make())}
function make(over,soft){const g=PA.garment('spider'),B=g.g.bones,e=B[33],w=B[34],ax=norm(sub(w,e)),pl=norm(sub([0,-1,0],ax.map(x=>x*dot([0,-1,0],ax)))),th=norm(sub([0,0,1],ax.map(x=>x*dot([0,0,1],ax)).map((x,i)=>x+pl[i]*dot([0,0,1],pl))));
 const T=over||g.B.T.filter(t=>t.every(i=>g.B.V[i].p[0]>.40)).map(t=>t.map(i=>g.B.V[i].p));
 const O=add(w,add(pl.map(x=>x*.0025),th.map(x=>x*-.003)));// middle of the wrist
 const hit=(o,d)=>{let best=0;for(const[a,b,c]of T){const e1=sub(b,a),e2=sub(c,a),h=cross(d,e2),q=dot(e1,h);if(Math.abs(q)<1e-14)continue;const s=sub(o,a),u=dot(s,h)/q;if(u<0||u>1)continue;const k=cross(s,e1),v=dot(d,k)/q;if(v<0||u+v>1)continue;const x=dot(e2,k)/q;if(x>best)best=x}return best};
 const dir=a=>add(pl.map(x=>x*Math.cos(a*D)),th,Math.sin(a*D));
 // radius of the skin, smooth and convex: a rigid cuff does not follow every edge of the low mesh
 const S=[],N=36;for(let k=0;k<=49;k++){const s=-.18+k*.0065;S.push([...Array(N)].map((_,i)=>hit(add(O,ax,s),dir(i*360/N))))}
 const smooth=S.map((r,k)=>r.map((x,i)=>{let m=0,w=0;for(const[j,q]of[[0,3],[1,2],[-1,2],[2,1],[-2,1]]){m+=r[(i+j+N)%N]*q;w+=q}return Math.max(x,m/w)}));
 const real=smooth.map(r=>[...r]);if(soft){const K=S.length,most=smooth.map((r,k)=>r.map((_,i)=>{let m=0;for(let y=Math.max(0,k-3);y<=Math.min(K-1,k+2);y++)for(let j=-1;j<=1;j++)m=Math.max(m,smooth[y][(i+j+N)%N]);return m}));let A=most;for(let n=0;n<3;n++)A=A.map((r,k)=>r.map((x,i)=>(2*x+A[Math.max(0,k-1)][i]+A[Math.min(K-1,k+1)][i]+r[(i+1)%N]+r[(i+N-1)%N])/6));for(let k=0;k<K;k++){const s=-.18+k*.0065,f=Math.max(0,Math.min(1,(.006-s)/.009));for(let i=0;i<N;i++)smooth[k][i]=Math.max(real[k][i],real[k][i]*(1-f)+(A[k][i]+(soft===true?.0006:soft))*f)}}
 const radOf=grid=>(s,a)=>{const k=Math.max(0,Math.min(48.999,(s+.18)/.0065)),i=((a%360)+360)%360/360*N,k0=k|0,i0=i|0,at=(y,x)=>grid[y][x%N];return lerp(lerp(at(k0,i0),at(k0,i0+1),i-i0),lerp(at(k0+1,i0),at(k0+1,i0+1),i-i0),k-k0)};
 const rad=radOf(smooth),hard=soft?radOf(real):rad;
 return{g,O,ax,pl,th,dir,rad,hit,
  root:(s,a,h)=>add(add(O,ax,s),dir(a),hard(s,a)+h),                     // the same without "soft", for what has to touch the skin
  at:(s,a,h)=>add(add(O,ax,s),dir(a),rad(s,a)+h),                       // on the skin
  loc:(s,p,t)=>add(add(add(O,ax,s),pl,p),th,t)}}                          // free: p towards the palm side, t towards the thumb

const axisPoint=p=>{const A=arm();return add(A.O,A.ax,dot(sub(p,A.O),A.ax))};
class Model{
 constructor(id,size=256){this.id=id;this.size=size;this.V=[];this.T=[];this.mats=[];this.nm=0}
 // Area of the texture (w x h pixels). paint(u,v) -> [r,g,b,shine]; u,v 0..1
 mat(w,h,paint){const m={w,h,paint};this.mats.push(m);return m}
 vert(p,u,v,m,g,w,emb){this.V.push({p,uv:[u,v],m,g:''+g,w,emb:emb||false});return this.V.length-1}
 // every face is turned away from the point from(p)
 face(t,from){const[a,b,c]=t.map(i=>this.V[i].p),n=cross(sub(b,a),sub(c,a));if(Math.hypot(...n)<1e-12)return;const m=add(add(a,b),c).map(x=>x/3);this.T.push(dot(n,sub(m,from(m)))>=0?t:[t[0],t[2],t[1]])}
 quad(q,from){this.face([q[0],q[1],q[2]],from);this.face([q[0],q[2],q[3]],from)}
 grid(pts,m,{close=false,flat=false,from=axisPoint}={}){const R=pts.length,C=pts[0].length,g=++this.nm,n=close?C:C-1,id=(r,c,k='')=>{const q=pts[r][c%C];return this.vert(q.p,c/n,R>1?r/(R-1):0,m,g+k,q.w,q.emb)};
  if(!flat){const I=pts.map((_,r)=>[...Array(n+1)].map((_,c)=>id(r,c)));for(let r=0;r<R-1;r++)for(let c=0;c<n;c++)this.quad([I[r][c],I[r][c+1],I[r+1][c+1],I[r+1][c]],from)}
  else for(let r=0;r<R-1;r++)for(let c=0;c<n;c++){const k='f'+r+'_'+c;this.quad([id(r,c,k),id(r,c+1,k),id(r+1,c+1,k),id(r+1,c,k)],from)}}
 // band around the arm. prof = [[s,h],...] from the elbow to the hand; angles a0..a1
 band(m,prof,{a0=0,a1=360,n=20,rim=null,w}={}){const A=arm(),full=a1-a0>=360,cols=[...Array(full?n:n+1)].map((_,c)=>a0+(a1-a0)*c/n),pt=(s,a,h,emb)=>({p:emb?A.root(s,a,h):A.at(s,a,h),emb,w}),rm=rim||m;
  this.grid(prof.map(([s,h])=>cols.map(a=>pt(s,a,h))),m,{close:full});
  for(const[i,k]of[[0,1],[prof.length-1,-1]]){const[s,h]=prof[i];this.grid([cols.map(a=>pt(s,a,h)),cols.map(a=>pt(s,a,-.001,'rim'))],rm,{close:full,from:p=>add(p,A.ax,k)})}
  if(!full){const mid=(a0+a1)/2;for(const a of[a0,a1])this.grid([prof.map(([s,h])=>pt(s,a,h)),prof.map(([s])=>pt(s,a,-.001,true))],rm,{from:p=>A.at(dot(sub(p,A.O),A.ax),mid,0)})}}
 // raised curved plate on the arm
 plate(m,s0,s1,a0,a1,h0,h1,{n=3,bev=.0025,side=null,deg=3}={}){const A=arm(),c=[...Array(n+1)].map((_,i)=>i/n),at=(s,a,h)=>({p:A.at(s,a,h),emb:h<=h0}),lo=s=>c.map(k=>at(s,lerp(a0,a1,k),h0)),hi=s=>c.map(k=>at(s,lerp(a0+deg,a1-deg,k),h1)),X=[hi(s0+bev),hi(s1-bev)],sd=side||m,mid=A.at((s0+s1)/2,(a0+a1)/2,h0-.004),o={from:()=>mid};
  this.grid(X,m,o);this.grid([lo(s0),X[0]],sd,o);this.grid([X[1],lo(s1)],sd,o);this.grid([[at(s0,a0,h0),at(s1,a0,h0)],[X[0][0],X[1][0]]],sd,o);this.grid([[X[0][n],X[1][n]],[at(s0,a1,h0),at(s1,a1,h0)]],sd,o)}
 // round part: rings [[r,h],...] around "dir" from "o"; caps close it
 lathe(m,o,dir,rings,{n=14,flat=false,cap=null,w,turn=0,embed=.0005}={}){dir=norm(dir);const A=arm(),q0=Math.abs(dot(A.ax,dir))>.9?A.th:A.ax,u=norm(sub(q0,dir.map(x=>x*dot(q0,dir)))),v=cross(dir,u),pt=(r,h,i)=>{const a=(i+turn)/n*2*Math.PI;return{p:add(add(add(o,dir,h),u,Math.cos(a)*r),v,Math.sin(a)*r),w,emb:h<=embed&&!w}},ax=p=>{const h=dot(sub(p,o),dir),hs=rings.map(r=>r[1]),mi=Math.min(...hs),ma=Math.max(...hs);return add(o,dir,Math.max(mi+.0005,Math.min(ma-.0005,h)))};
  for(let i=0;i+1<rings.length;i++){const[a,b]=[rings[i],rings[i+1]],inner=a[1]===b[1]||b[2]==='in';this.grid([a,b].map(([r,h])=>[...Array(n)].map((_,k)=>pt(r,h,k))),a[3]||m,{close:true,flat,from:a[1]===b[1]?p=>add(p,dir,-1):b[2]==='in'?p=>sub([2*p[0],2*p[1],2*p[2]],ax(p)):ax})}
  if(cap)for(const[i,k]of[[0,1],[rings.length-1,-1]]){const[r,h]=rings[i];if(r<.0004)continue;const g=++this.nm,q=[...Array(n)].map((_,i)=>{const a=(i+turn)/n*2*Math.PI;return this.vert(pt(r,h,i).p,.5+.5*Math.cos(a),.5+.5*Math.sin(a),i<0?m:cap,g,w,h<=embed&&!w)}),c=this.vert(add(o,dir,h),.5,.5,cap,g,w,h<=embed&&!w);for(let i=0;i<n;i++)this.face([q[i],q[(i+1)%n],c],p=>add(p,dir,k))}}
 // flat bar along a path [{p,w,half,th}], flat side towards "up"
 strip(m,path,up){const R=path.map((q,i)=>{const d=norm(sub(path[Math.min(path.length-1,i+1)].p,path[Math.max(0,i-1)].p)),sd=norm(cross(d,up)),nn=norm(cross(sd,d)),x=q.half,t=q.th||.002;return[[x,t],[-x,t],[-x,-t],[x,-t]].map(([a,b])=>({p:add(add(q.p,sd,a),nn,b),w:q.w}))}),near=p=>path.reduce((a,b)=>Math.hypot(...sub(a.p,p))<Math.hypot(...sub(b.p,p))?a:b).p;
  const seg=(i)=>p=>path[i].p.map((x,k)=>(x+path[i+1].p[k])/2);for(let i=0;i+1<R.length;i++)this.grid([R[i],R[i+1]],m,{close:true,flat:true,from:seg(i)});for(const i of[0,R.length-1]){const g=++this.nm,j=i?i-1:1;this.quad(R[i].map((x,k)=>this.vert(x.p,[1,0,0,1][k],[1,1,0,0][k],m,g,x.w)),()=>path[j].p)}}
 // box on the arm: c = middle of its foot, e = its long direction, d = upwards; hx, hy half sizes, z0..z1 heights, bev = slanted border of the top
 box(c,e,d,hx,hy,z0,z1,top,sd,{bev=0,w,taper=1}={}){d=norm(d);const f=norm(cross(d,e)),e1=norm(cross(f,d)),pt=(x,y,z)=>({p:add(add(add(c,e1,x),f,y),d,z),w,emb:!w&&z<=z0}),fr=()=>add(c,d,(z0+z1)/2),X=[[-1,-1],[1,-1],[1,1],[-1,1]],y=q=>q[0]>0?hy*taper:hy,lo=q=>pt(q[0]*hx,q[1]*y(q),z0),mi=q=>pt(q[0]*hx,q[1]*y(q),z1-bev),hi=q=>pt(q[0]*(hx-bev),q[1]*(y(q)-bev),z1);
  this.grid([[hi(X[0]),hi(X[1])],[hi(X[3]),hi(X[2])]],top,{from:fr});for(let i=0;i<4;i++){const a=X[i],b=X[(i+1)%4];this.grid([[lo(a),lo(b)],[mi(a),mi(b)]],sd,{from:fr});if(bev)this.grid([[mi(a),mi(b)],[hi(a),hi(b)]],sd,{from:fr})}}
 // round wire through points [{p,w}]
 wire(m,path,r,n=5){const K=path.length,nr=this.near(path);let u=null;this.grid(path.map((q,i)=>{const d=norm(sub(path[Math.min(K-1,i+1)].p,path[Math.max(0,i-1)].p));u=norm(u?sub(u,d.map(x=>x*dot(u,d))):sub(arm().pl,d.map(x=>x*dot(arm().pl,d))));const v=cross(d,u);return[...Array(n)].map((_,k)=>({p:add(add(q.p,u,Math.cos(k/n*2*Math.PI)*r),v,Math.sin(k/n*2*Math.PI)*r),w:q.w}))}),m,{close:true,from:nr})}
 near(path){return p=>{let b=null,bd=9;for(let i=0;i+1<path.length;i++){const a=path[i].p,e=sub(path[i+1].p,a),k=Math.max(0,Math.min(1,dot(sub(p,a),e)/dot(e,e))),q=add(a,e,k),l=Math.hypot(...sub(p,q));if(l<bd){bd=l;b=q}}return b}}
 // piece of sheet metal following the arm: A = list of angles, s0(a), s1(a) its ends, h(a,t) height, rows ts 0..1; walls down to h0
 sheet(m,A,s0,s1,h,{ts=[0,1],side=null,h0=.0005,bev=0,uv}={}){const R=arm(),sd=side||m,N=A.length-1,H=typeof h==='function'?h:()=>h,mid=(A[0]+A[N])/2,at=(a,t,q,k)=>{const x=s0(a),y=s1(a),b=bev/(Math.abs(y-x)||1);return{p:(q&&h0<=.001?R.root:R.at)(lerp(x,y,q?t:lerp(b,1-b,t)),a+(q?0:k||0),q?h0:H(a,t)),emb:!!q&&h0<=.001}},da=bev/.034/D,sh=i=>i===0?da:i===N?-da:0;
  const top=ts.map(t=>A.map((a,i)=>at(a,t,0,sh(i)))),low=ts.map(t=>A.map(a=>at(a,t,1)));this.grid(top,m);
  this.grid([low[0],top[0]],sd,{from:p=>add(p,R.ax,1)});const e=ts.length-1;this.grid([top[e],low[e]],sd,{from:p=>add(p,R.ax,-1)});
  for(const i of[0,N])this.grid([ts.map((_,k)=>low[k][i]),ts.map((_,k)=>top[k][i])],sd,{from:p=>R.at(dot(sub(p,R.O),R.ax),mid+(Math.abs(A[N]-A[0])>200?(i?-60:60)+(i?A[N]-mid:A[0]-mid):0),0)})}
 pack(){if(this.packed)return;this.packed=1;const L=[...this.mats].sort((a,b)=>b.h-a.h);let x=1,y=1,row=0;for(const m of L){if(x+m.w+1>this.size){x=1;y+=row+2;row=0}m.x=x;m.y=y;x+=m.w+2;row=Math.max(row,m.h);if(y+m.h+1>this.size)throw Error('texture full '+this.id)}}
 texture(){this.pack();const S=this.size,d=new Uint8Array(S*S*4),ss=3;for(let i=3;i<d.length;i+=4)d[i]=150;for(const m of this.mats)for(let y=-1;y<=m.h;y++)for(let x=-1;x<=m.w;x++){const c=[0,0,0,0],X=Math.max(0,Math.min(m.w-1,x)),Y=Math.max(0,Math.min(m.h-1,y));for(let j=0;j<ss;j++)for(let i=0;i<ss;i++){const q=m.paint((X+(i+.5)/ss)/m.w,(Y+(j+.5)/ss)/m.h);for(let k=0;k<4;k++)c[k]+=q[k]/ss/ss}d.set(c,((m.y+y)*S+m.x+x)*4)}return{w:S,h:S,data:d}}
 // both arms: list of {p,n,t,w,emb}, triangles. The left arm is the mirror picture
 done(){if(this.out)return this.out;this.pack();const K=new Map(),key=v=>v.p.map(x=>Math.round(x*50000)).join()+'|'+v.g;for(const t of this.T){const[a,b,c]=t.map(i=>this.V[i].p),n=cross(sub(b,a),sub(c,a));for(const i of t){const k=key(this.V[i]);K.set(k,add(K.get(k)||[0,0,0],n))}}
  const V=[],T=[];for(const s of[1,-1]){const o=V.length;for(const v of this.V){const n=norm(K.get(key(v))||[0,1,0]),h=v.w||0,m=v.m;V.push({p:[v.p[0]*s,v.p[1],v.p[2]],n:[n[0]*s,n[1],n[2]],t:[(m.x+v.uv[0]*(m.w-1)+.5)/this.size,(m.y+v.uv[1]*(m.h-1)+.5)/this.size],w:[[s>0?33:9,1-h],[s>0?34:10,h]].filter(x=>x[1]>.001),emb:v.emb,hand:h>0,side:s})}for(const t of this.T)T.push(s>0?t.map(i=>i+o):[t[0]+o,t[2]+o,t[1]+o])}
  // the figure of the game has the other winding if "sign" says so
  if(arm().g.sign<0)for(const t of T)[t[1],t[2]]=[t[2],t[1]];return this.out={V,T}}
}
module.exports={arm,use,Model,lerp,D,add,sub,dot,cross,norm,PA,L,F};
