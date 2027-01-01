'use strict';const USM_ROOT=require('../../../../../root.js');
// Reads the two figures (Venom mesh 0 / Carnage mesh 0) and renders previews. Read-only on game data.
const CT=(USM_ROOT+'work/carnage/tools/');const {mesh,bones}=require(CT+'bones.js'),K=require(CT+'pk.js'),L=K.L;
function load(fig){const [p,n]=fig==='venom'?['VENOM','VENOM']:['CH_VWR_CARNAGE','CARNAGE'];const m=mesh(p,n),b=m.b,M=m.M[0],u=o=>b.readUInt32LE(o);const secs=[];
 for(let s=0;s<M.nsec;s++){const o=u(M.sec+s*8+4),nv=u(o+0x38),vb=u(o+0x3c),ni=u(o+0x2c),io=u(o+0x30),pr=u(o+0x28);const v=[];
  for(let i=0;i<nv;i++){const a=[];for(let k=0;k<8;k++)a.push(b.readFloatLE(vb+i*64+k*4));v.push(a);}
  const id=i=>b.readUInt16LE(io+i*2),t=[];const add=(a,c,d)=>{if(a!==c&&c!==d&&a!==d)t.push([a,c,d]);};
  if(pr===5)for(let i=0;i+2<ni;i++)(i&1)?add(id(i+1),id(i),id(i+2)):add(id(i),id(i+1),id(i+2));else for(let i=0;i+2<ni;i+=3)add(id(i),id(i+1),id(i+2));
  secs.push({s,mat:u(o),v,t});}
 const bn=bones(p,n);const J={};for(let i=0;i<M.nb;i++)if(bn[i])J[bn[i].replace(/^BIP01[ _]/,'')]=[0,1,2].map(k=>b.readFloatLE(M.bo+i*64+48+k*4));
 return {fig,secs,J};}
// shade(section, tri interpolated [x,y,z,nx,ny,nz,u,v]) -> [r,g,b]
function render(F,o){const {W,H,yaw=0,scale,cx=0,cy=0,col,bg=[228,230,236]}=o;const D=new Float32Array(W*H).fill(-1e9),A=Buffer.alloc(W*H*4,255),N=new Float32Array(W*H*3);for(let i=0;i<W*H;i++)for(let c=0;c<3;c++)A[i*4+c]=bg[c];
 const ca=Math.cos(yaw),sa=Math.sin(yaw);for(const s of F.secs){const P=s.v.map(a=>[W/2+(a[0]*ca+a[2]*sa-cx)*scale,H/2-(a[1]-cy)*scale,-a[0]*sa+a[2]*ca,a[3]*ca+a[5]*sa,a[4],-a[3]*sa+a[5]*ca]);
  for(const t of s.t){const [p,q,r]=t.map(i=>P[i]),[a,b,c]=t.map(i=>s.v[i]);const den=(q[1]-r[1])*(p[0]-r[0])+(r[0]-q[0])*(p[1]-r[1]);if(Math.abs(den)<1e-7)continue;
   const y0=Math.max(0,Math.ceil(Math.min(p[1],q[1],r[1]))),y1=Math.min(H-1,Math.max(p[1],q[1],r[1])),x0=Math.max(0,Math.ceil(Math.min(p[0],q[0],r[0]))),x1=Math.min(W-1,Math.max(p[0],q[0],r[0]));
   for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){const l=((q[1]-r[1])*(x-r[0])+(r[0]-q[0])*(y-r[1]))/den,k=((r[1]-p[1])*(x-r[0])+(p[0]-r[0])*(y-r[1]))/den,j=1-l-k;if(l<-1e-4||k<-1e-4||j<-1e-4)continue;const z=l*p[2]+k*q[2]+j*r[2],i=y*W+x;if(z<=D[i])continue;
    const n=[3,4,5].map(e=>l*p[e]+k*q[e]+j*r[e]),m=Math.hypot(...n)||1;for(let e=0;e<3;e++)N[i*3+e]=n[e]/m;    const C=col(s,a.map((g,e)=>l*g+k*b[e]+j*c[e]),t);if(!C)continue;D[i]=z;if(o.game){const G=o.game([C[0],C[1],C[2],C[3]],n[0]/m,n[1]/m,n[2]/m,[-.45,.62,.64],'mask');for(let e=0;e<3;e++)A[i*4+e]=Math.max(0,Math.min(255,G[e]));continue}const li=(n[2]*.62+n[1]*.55-n[0]*.35)/m,sh=li>.28?1:li>-.05?.74:.55;for(let e=0;e<3;e++)A[i*4+e]=Math.min(255,C[e]*sh);}}}
 // ink outline at depth steps
 const B=Buffer.from(A);const th=.05*(F.fig==='venom'?1:.6);for(let y=1;y<H-1;y++)for(let x=1;x<W-1;x++){const i=y*W+x;let e=0;for(const d of [1,-1,W,-W])if(D[i]<-1e8?D[i+d]>-1e8:D[i]-D[i+d]>th||D[i+d]-D[i]>th)e=1;if(e)for(let c=0;c<3;c++)B[i*4+c]=14;}
 return {w:W,h:H,data:B};}
function sheet(rows,file){const w=rows[0].reduce((a,i)=>a+i.w,0),h=rows.reduce((a,r)=>a+r[0].h,0),O=Buffer.alloc(w*h*4,255);let Y=0;for(const r of rows){let X=0;for(const im of r){for(let y=0;y<im.h;y++)im.data.copy(O,((Y+y)*w+X)*4,y*im.w*4,(y+1)*im.w*4);X+=im.w;}Y+=r[0].h;}require('fs').writeFileSync(file,L.encodePNG({w,h,data:O}));}
module.exports={load,render,sheet,L,K};
