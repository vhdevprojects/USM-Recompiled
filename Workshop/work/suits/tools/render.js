'use strict';
// Small software renderer with cel shading and outline.
// view(mesh,{tex:(sec)=>{w,h,data}, uv:Float32Array (optional), yaw, pitch, w,h, cx,cy,zoom, pose, ss, flat, bg}) -> {w,h,data}
const {L}=require('../../suitart/kernel/mesh.js');
// lower the arms (only for the preview): grad = turn in the shoulder joint
function pose(m,grad){if(!grad)return{P:m.P,N:m.N};
 const T=m.bones.map(b=>{const n=b.name;const s=/ L /.test(n)?1:/ R /.test(n)?-1:0;if(!s||!/(UPPERARM|FOREARM|HAND|FINGER|TWIST|PROP)/.test(n))return null;
  const o=m.bones.find(q=>q.name===`BIP01 ${s>0?'L':'R'} UPPERARM`).pos;const side=Math.sign(o[0]);const a=-side*grad*Math.PI/180;return[Math.cos(a),Math.sin(a),o]});
 const P=new Float32Array(m.n*3),N=new Float32Array(m.n*3);
 for(let v=0;v<m.n;v++){const p=m.P.slice(v*3,v*3+3),q=m.N.slice(v*3,v*3+3);let r=[0,0,0],k=[0,0,0];
  for(const[b,w]of m.W[v]){const t=T[b];if(!t){for(let i=0;i<3;i++){r[i]+=w*p[i];k[i]+=w*q[i]}continue;}
   const[c,s,o]=t,x=p[0]-o[0],y=p[1]-o[1];r[0]+=w*(o[0]+c*x-s*y);r[1]+=w*(o[1]+s*x+c*y);r[2]+=w*p[2];k[0]+=w*(c*q[0]-s*q[1]);k[1]+=w*(s*q[0]+c*q[1]);k[2]+=w*q[2];}
  P.set(r,v*3);N.set(k,v*3);}
 return{P,N};}
function smp(t,u,v){u-=Math.floor(u);v-=Math.floor(v);const x=u*t.w-.5,y=v*t.h-.5,x0=Math.floor(x),y0=Math.floor(y),fx=x-x0,fy=y-y0,W=t.w,H=t.h,d=t.data;
 const a=(((y0+H)%H)*W+(x0+W)%W)*4,b=(((y0+H)%H)*W+(x0+1)%W)*4,c=(((y0+1)%H)*W+(x0+W)%W)*4,e=(((y0+1)%H)*W+(x0+1)%W)*4,r=[0,0,0,0];
 for(let i=0;i<4;i++)r[i]=(d[a+i]*(1-fx)+d[b+i]*fx)*(1-fy)+(d[c+i]*(1-fx)+d[e+i]*fx)*fy;r[3]/=255;return r;}
// Copy of the shading of figures in the game (look_shader.h, ps_figure): two hard steps of light and the sphere map (ink = large black areas, soft)
const fs=require('fs'),MAP={};for(const[k,f]of[['ink','us_char_spheremap_ink'],['soft','us_char_spheremap_noink_3']])MAP[k]=L.decodePNG(fs.readFileSync(__dirname+'/../basemodels/spider/'+f+'.png'));
const st=(a,b,x)=>{x=(x-a)/(b-a);x=x<0?0:x>1?1:x;return x*x*(3-2*x)};
function game(t,nx,ny,nz,l,kind){const M=MAP[kind],u=(nx*.5+.5)*63,v=(.5-ny*.5)*63,x=Math.min(62,u|0),y=Math.min(62,v|0),f=u-x,g=v-y;const lv=M=>{const A=(i,j)=>M.data[(j*64+i)*4+3]/255;return(A(x,y)*(1-f)+A(x+1,y)*f)*(1-g)+(A(x,y+1)*(1-f)+A(x+1,y+1)*f)*g};let left;if(kind==='mask'){const a=t[3],s=lv(MAP.soft);left=a<.5?lv(MAP.ink)*(1-2*a)+s*2*a:s+(1-s)*(2*a-1)}else left=lv(M);
 const q=nx*l[0]+ny*l[1]+nz*l[2],key=.62*st(.05,.07,q)+.38*st(.44,.46,q),dim=[.6*.82,.6*.8,.6*1.2],F=1.25;let c=[0,1,2].map(i=>t[i]/255*F*(dim[i]+(1-dim[i])*key));const lu=c[0]*.299+c[1]*.587+c[2]*.114,sat=z=>z<0?0:z>1?1:z,b=sat((t[2]-Math.max(t[0],t[1]))/255*2),vi=b*sat((t[0]-t[1])/255*4),w=[.7,1.18,2.7];
 const ink=1-st(.06,.34,left),e=sat(.2+.88*left);c=c.map((z,i)=>{z=(z+(lu*w[i]-z)*(b-vi)*.55)*(1-.55*vi)*e;return(z+(t[i]/255*F*.032+.007-z)*ink)*255});return c}
function view(m,o){
 const ss=o.ss||2,W=(o.w||512)*ss,H=(o.h||900)*ss,zoom=(o.zoom||.46)*H,cx=o.cx||0,cy=o.cy===undefined?-.18:o.cy;
 const ya=(o.yaw||0)*Math.PI/180,pi=(o.pitch||0)*Math.PI/180,cY=Math.cos(ya),sY=Math.sin(ya),cP=Math.cos(pi),sP=Math.sin(pi);
 const q=o.posed||pose(m,o.pose||0),n=m.n,S=new Float32Array(n*3),M=new Float32Array(n*3);
 // View from +z; screen x mirrors nothing: who stands before the figure sees its left side (-x) on the right
 const R=(x,y,z)=>{const a=-(cY*x-sY*z),c=sY*x+cY*z;return[a,cP*y-sP*c,sP*y+cP*c]};
 for(let v=0;v<n;v++){const p=R(q.P[v*3],q.P[v*3+1]-cy,q.P[v*3+2]);S[v*3]=W/2+(p[0]-cx)*zoom;S[v*3+1]=H/2-p[1]*zoom;S[v*3+2]=p[2];M.set(R(q.N[v*3],q.N[v*3+1],q.N[v*3+2]),v*3);}
 const Z=new Float32Array(W*H).fill(-1e9),C=new Uint8ClampedArray(W*H*4),NN=new Float32Array(W*H*3),uv=o.uv||m.UV;
 const bg=o.bg||[232,228,220];for(let i=0;i<W*H;i++){C[i*4]=bg[0];C[i*4+1]=bg[1];C[i*4+2]=bg[2];C[i*4+3]=o.alpha?0:255;}
 const LG=[-.45,.62,.64];
 m.tris.forEach((t,ti)=>{const a=t[0]*3,b=t[1]*3,c=t[2]*3;const x0=S[a],y0=S[a+1],x1=S[b],y1=S[b+1],x2=S[c],y2=S[c+1];const d=(x1-x0)*(y2-y0)-(x2-x0)*(y1-y0);if(Math.abs(d)<1e-6)return;
  const u=o.cuv?[0,1,2].map(k=>[o.cuv[ti*6+k*2],o.cuv[ti*6+k*2+1]]):[0,1,2].map(k=>[uv[t[k]*2],uv[t[k]*2+1]]);const T=o.tex?o.tex(t[3]):null;
  for(let y=Math.max(0,Math.ceil(Math.min(y0,y1,y2)-.5));y<Math.min(H,Math.max(y0,y1,y2)+.5);y++)for(let x=Math.max(0,Math.ceil(Math.min(x0,x1,x2)-.5));x<Math.min(W,Math.max(x0,x1,x2)+.5);x++){
   const px=x+.5,py=y+.5;const B=((px-x0)*(y2-y0)-(x2-x0)*(py-y0))/d,G=((x1-x0)*(py-y0)-(px-x0)*(y1-y0))/d,A=1-B-G;if(A<-1e-5||B<-1e-5||G<-1e-5)continue;
   const z=A*S[a+2]+B*S[b+2]+G*S[c+2],i=y*W+x;if(z<=Z[i])continue;if(o.cut&&o.cut(t[3])&&T&&smp(T,A*u[0][0]+B*u[1][0]+G*u[2][0],A*u[0][1]+B*u[1][1]+G*u[2][1])[3]<.5)continue;Z[i]=z;
   let nx=A*M[a]+B*M[b]+G*M[c],ny=A*M[a+1]+B*M[b+1]+G*M[c+1],nz=A*M[a+2]+B*M[b+2]+G*M[c+2];const l=Math.hypot(nx,ny,nz)||1;nx/=l;ny/=l;nz/=l;NN[i*3]=nx;NN[i*3+1]=ny;NN[i*3+2]=nz;
   let k;if(o.paint){const g=v=>A*m.P[a+v]+B*m.P[b+v]+G*m.P[c+v];let q=[0,1,2].map(v=>A*m.N[a+v]+B*m.N[b+v]+G*m.N[c+v]);const L=Math.hypot(...q)||1;o.ctx.set(g(0),g(1),g(2),q[0]/L,q[1]/L,q[2]/L,1.1/zoom/Math.max(.3,nz),/eye/i.test(m.secs[t[3]].mat));o.paint(o.ctx);k=o.ctx.col}else k=T?smp(T,A*u[0][0]+B*u[1][0]+G*u[2][0],A*u[0][1]+B*u[1][1]+G*u[2][1]):[190,190,190];
   let h=1;if(o.shade){k=game(k,nx,ny,nz,LG,o.shade(m.secs[t[3]]));C[i*4]=k[0];C[i*4+1]=k[1];C[i*4+2]=k[2];C[i*4+3]=255;continue}if(!o.flat){const q=nx*LG[0]+ny*LG[1]+nz*LG[2];h=q>.28?1:q>-.12?.78:.58;}
   C[i*4]=k[0]*h;C[i*4+1]=k[1]*h;C[i*4+2]=k[2]*h;C[i*4+3]=255;}});
 // outline from jumps in depth
 if(!o.noline){const r=Math.max(1,Math.round(ss*(o.line||1)*(o.h||900)/900)),K=Uint8ClampedArray.from(C);for(let y=r;y<H-r;y++)for(let x=r;x<W-r;x++){const i=y*W+x;let e=0;for(const j of[i-r,i+r,i-r*W,i+r*W])if(Z[j]-Z[i]>.035||Z[j]>-1e8&&Z[i]<-1e8)e=1;if(e){K[i*4]=K[i*4+1]=K[i*4+2]=8;K[i*4+3]=255}}C.set(K);}
 const w=W/ss,h=H/ss,out=new Uint8Array(w*h*4);for(let y=0;y<h;y++)for(let x=0;x<w;x++){const s=[0,0,0,0];for(let j=0;j<ss;j++)for(let i=0;i<ss;i++){const p=((y*ss+j)*W+x*ss+i)*4,a=C[p+3];s[0]+=C[p]*a;s[1]+=C[p+1]*a;s[2]+=C[p+2]*a;s[3]+=a}const p=(y*w+x)*4;if(s[3])for(let k=0;k<3;k++)out[p+k]=s[k]/s[3];out[p+3]=s[3]/ss/ss;}
 return{w,h,data:out};}
// Pictures side by side, rows = [[picture,..],..]
function sheet(rows,gap=6,bg=[60,60,66]){const W=Math.max(...rows.map(r=>r.reduce((a,i)=>a+i.w+gap,gap))),H=rows.reduce((a,r)=>a+Math.max(...r.map(i=>i.h))+gap,gap),d=new Uint8Array(W*H*4);for(let i=0;i<W*H;i++){d[i*4]=bg[0];d[i*4+1]=bg[1];d[i*4+2]=bg[2];d[i*4+3]=255}
 let y=gap;for(const r of rows){let x=gap;for(const im of r){for(let j=0;j<im.h;j++)d.set(im.data.subarray(j*im.w*4,(j+1)*im.w*4),((y+j)*W+x)*4);x+=im.w+gap}y+=Math.max(...r.map(i=>i.h))+gap}return{w:W,h:H,data:d};}
module.exports={view,pose,sheet,smp,game};
