const USM_ROOT=require('../../../root.js');// Helpers for the painters. Example: see FORMAT.md
const fs=require('fs'),L=require((USM_ROOT+'work/textures/pipeline/lib.js'));
const V=(USM_ROOT+'work/suits/basemodels/');
function atlas(f){const a=JSON.parse(fs.readFileSync(V+f+'/atlas.json'));return a}
// Tiles: triangle and barycentric coordinates for every texel. ss: samples per axis
function paint(a,fn,{size=2048,ss=2,dilate=12}={}){const N=size,S=N*ss,acc=new Float32Array(N*N*4);
 a.triangles.forEach((t,ti)=>{const c=t.uv.map(u=>[u[0]*S,u[1]*S]),d=(c[1][0]-c[0][0])*(c[2][1]-c[0][1])-(c[2][0]-c[0][0])*(c[1][1]-c[0][1]);if(Math.abs(d)<1e-9)return;
  const x0=Math.max(0,Math.floor(Math.min(...c.map(p=>p[0])))),x1=Math.min(S-1,Math.ceil(Math.max(...c.map(p=>p[0])))),y0=Math.max(0,Math.floor(Math.min(...c.map(p=>p[1])))),y1=Math.min(S-1,Math.ceil(Math.max(...c.map(p=>p[1]))));
  for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){const px=x+.5,py=y+.5;const b=((px-c[0][0])*(c[2][1]-c[0][1])-(c[2][0]-c[0][0])*(py-c[0][1]))/d,g=((c[1][0]-c[0][0])*(py-c[0][1])-(px-c[0][0])*(c[1][1]-c[0][1]))/d,e=1-b-g;if(b<-1e-6||g<-1e-6||e<-1e-6)continue;
   const m=(q,n)=>{const r=[];for(let k=0;k<n;k++)r.push(q[0][k]*e+q[1][k]*b+q[2][k]*g);return r};
   const n=m(t.n,3),l=Math.hypot(...n)||1;const col=fn({p:m(t.p,3),n:n.map(v=>v/l),old:m(t.old,2),material:t.material,section:t.section,head:t.head,bones:t.bones[e>=b&&e>=g?0:b>=g?1:2],tri:ti,u:px/S,v:py/S});
   const o=((y/ss|0)*N+(x/ss|0))*4;acc[o]+=col[0];acc[o+1]+=col[1];acc[o+2]+=col[2];acc[o+3]++}});
 const out=new Uint8Array(N*N*4),have=new Uint8Array(N*N);let sum=[0,0,0],cnt=0;for(let i=0;i<N*N;i++){const w=acc[i*4+3];if(w){for(let k=0;k<3;k++){out[i*4+k]=Math.max(0,Math.min(255,acc[i*4+k]/w));sum[k]+=out[i*4+k]}cnt++;have[i]=1}out[i*4+3]=255}
 for(let r=0;r<dilate;r++){const add=[];for(let y=0;y<N;y++)for(let x=0;x<N;x++){const i=y*N+x;if(have[i])continue;let s=[0,0,0],n=0;for(let j=-1;j<=1;j++)for(let k=-1;k<=1;k++){const X=x+k,Y=y+j;if(X<0||Y<0||X>=N||Y>=N)continue;const q=Y*N+X;if(have[q]){for(let c=0;c<3;c++)s[c]+=out[q*4+c];n++}}if(n)add.push([i,s.map(v=>v/n)])}for(const [i,s] of add){have[i]=1;for(let c=0;c<3;c++)out[i*4+c]=s[c]}}
 for(let i=0;i<N*N;i++)if(!have[i])for(let c=0;c<3;c++)out[i*4+c]=sum[c]/Math.max(1,cnt);
 return{w:N,h:N,data:out}}
// DXT1 or DXT5 (alpha=true) with all mips
function dds(im,alpha=false){const lv=[];let {w,h,data}=im;data=Uint8Array.from(data);while(true){lv.push({w,h,data});if(w===1&&h===1)break;const W=Math.max(1,w>>1),H=Math.max(1,h>>1),d=new Uint8Array(W*H*4);for(let y=0;y<H;y++)for(let x=0;x<W;x++)for(let c=0;c<4;c++){const X=Math.min(w-1,x*2+1),Y=Math.min(h-1,y*2+1);d[(y*W+x)*4+c]=(data[(y*2*w+x*2)*4+c]+data[(y*2*w+X)*4+c]+data[(Y*w+x*2)*4+c]+data[(Y*w+X)*4+c]+2)>>2}w=W;h=H;data=d}
 const B=alpha?16:8,parts=lv.map(l=>enc(l,alpha)),head=Buffer.alloc(128);head.write('DDS ',0);const u=(v,o)=>head.writeUInt32LE(v>>>0,o);u(124,4);u(0xA1007,8);u(im.h,12);u(im.w,16);u(parts[0].length,20);u(lv.length,28);u(32,76);u(4,80);head.write(alpha?'DXT5':'DXT1',84);u(0x401008,108);return Buffer.concat([head,...parts])}
const p565=c=>(Math.round(c[0]*31/255)<<11)|(Math.round(c[1]*63/255)<<5)|Math.round(c[2]*31/255),un=v=>{const r=v>>11,g=v>>5&63,b=v&31;return[r<<3|r>>2,g<<2|g>>4,b<<3|b>>2]};
function enc({w,h,data},alpha){const bw=Math.max(1,w+3>>2),bh=Math.max(1,h+3>>2),B=alpha?16:8,o=Buffer.alloc(bw*bh*B);const px=new Float32Array(48),al=new Uint8Array(16);
 for(let by=0;by<bh;by++)for(let bx=0;bx<bw;bx++){let m=[0,0,0];for(let k=0;k<16;k++){const x=Math.min(w-1,bx*4+(k&3)),y=Math.min(h-1,by*4+(k>>2)),i=(y*w+x)*4;for(let c=0;c<3;c++){px[k*3+c]=data[i+c];m[c]+=data[i+c]/16}al[k]=data[i+3]}
  let cv=[0,0,0,0,0,0];for(let k=0;k<16;k++){const a=px[k*3]-m[0],b=px[k*3+1]-m[1],c=px[k*3+2]-m[2];cv[0]+=a*a;cv[1]+=a*b;cv[2]+=a*c;cv[3]+=b*b;cv[4]+=b*c;cv[5]+=c*c}
  let ax=[1,1,1];if(cv[0]>=cv[3]&&cv[0]>=cv[5])ax=[cv[0],cv[1],cv[2]];else if(cv[3]>=cv[5])ax=[cv[1],cv[3],cv[4]];else ax=[cv[2],cv[4],cv[5]];for(let r=0;r<5;r++){const a=[cv[0]*ax[0]+cv[1]*ax[1]+cv[2]*ax[2],cv[1]*ax[0]+cv[3]*ax[1]+cv[4]*ax[2],cv[2]*ax[0]+cv[4]*ax[1]+cv[5]*ax[2]],l=Math.hypot(...a);if(l<1e-6)break;ax=a.map(v=>v/l)}{const l=Math.hypot(...ax)||1;ax=ax.map(v=>v/l)}
  let lo=1e9,hi=-1e9;for(let k=0;k<16;k++){const d=(px[k*3]-m[0])*ax[0]+(px[k*3+1]-m[1])*ax[1]+(px[k*3+2]-m[2])*ax[2];lo=Math.min(lo,d);hi=Math.max(hi,d)}
  const cl=d=>m.map((v,c)=>Math.max(0,Math.min(255,v+ax[c]*d)));let a=p565(cl(hi)),b=p565(cl(lo));if(a<b)[a,b]=[b,a];let bits=0;const q=by*bw*B+bx*B+(alpha?8:0);
  if(a!==b){const A=un(a),D=un(b),pal=[A,D,A.map((v,c)=>(2*v+D[c])/3),A.map((v,c)=>(v+2*D[c])/3)];for(let k=0;k<16;k++){let best=0,bd=1e9;for(let j=0;j<4;j++){const e=(px[k*3]-pal[j][0])**2+(px[k*3+1]-pal[j][1])**2+(px[k*3+2]-pal[j][2])**2;if(e<bd){bd=e;best=j}}bits=(bits|best<<2*k)>>>0}}
  o.writeUInt16LE(a,q);o.writeUInt16LE(b,q+2);o.writeUInt32LE(bits>>>0,q+4);
  if(alpha){const M=Math.max(...al),n=Math.min(...al),z=q-8;o[z]=M;o[z+1]=n;if(M>n){let v=0n;for(let k=0;k<16;k++){const i=Math.round((M-al[k])*7/(M-n));v|=BigInt(i===0?0:i===7?1:i+1)<<BigInt(3*k)}for(let k=0;k<6;k++)o[z+2+k]=Number(v>>BigInt(8*k)&255n)}}}
 return o}
const png=(im,f)=>fs.writeFileSync(f,L.encodePNG(im)),readPng=f=>L.decodePNG(fs.readFileSync(f)),readDds=f=>L.decodeDDS(fs.readFileSync(f));
const sample=(im,u,v)=>{const x=((Math.floor(u*im.w)%im.w)+im.w)%im.w,y=((Math.floor(v*im.h)%im.h)+im.h)%im.h,o=(y*im.w+x)*4;return[im.data[o],im.data[o+1],im.data[o+2]]};
// Preview: views side by side (degrees around the vertical axis; 0 = from the front)
function preview(a,im,file,{views=[0,60,180,240],h=900}={}){const ys=a.triangles.flatMap(t=>t.p.map(p=>p[1])),y0=Math.min(...ys),y1=Math.max(...ys),s=h*.94/(y1-y0),w=Math.round(h*1.0),W=w*views.length,o=new Uint8Array(W*h*4).fill(200),z=new Float32Array(W*h).fill(-1e9);
 views.forEach((deg,vi)=>{const A=deg*Math.PI/180,c=Math.cos(A),q=Math.sin(A);const rot=p=>[-(p[0]*c-p[2]*q),p[1],p[0]*q+p[2]*c];for(const t of a.triangles){const P=t.p.map(rot).map(p=>[w/2+p[0]*s,h*.97-(p[1]-y0)*s,p[2]]),n=t.n.map(rot);const d=(P[1][0]-P[0][0])*(P[2][1]-P[0][1])-(P[2][0]-P[0][0])*(P[1][1]-P[0][1]);if(Math.abs(d)<1e-6)continue;
  for(let y=Math.max(0,Math.floor(Math.min(...P.map(p=>p[1]))));y<=Math.min(h-1,Math.ceil(Math.max(...P.map(p=>p[1]))));y++)for(let x=Math.max(0,Math.floor(Math.min(...P.map(p=>p[0]))));x<=Math.min(w-1,Math.ceil(Math.max(...P.map(p=>p[0]))));x++){const b=((x+.5-P[0][0])*(P[2][1]-P[0][1])-(P[2][0]-P[0][0])*(y+.5-P[0][1]))/d,g=((P[1][0]-P[0][0])*(y+.5-P[0][1])-(x+.5-P[0][0])*(P[1][1]-P[0][1]))/d,e=1-b-g;if(b<0||g<0||e<0)continue;const Z=P[0][2]*e+P[1][2]*b+P[2][2]*g,i=y*W+vi*w+x;if(Z<=z[i])continue;z[i]=Z;const nn=[0,1,2].map(k=>n[0][k]*e+n[1][k]*b+n[2][k]*g),l=Math.max(0,(nn[0]*-.35+nn[1]*.5+nn[2]*.8)/(Math.hypot(...nn)||1)),li=l>.45?1:l>.1?.75:.5,C=sample(im,t.uv[0][0]*e+t.uv[1][0]*b+t.uv[2][0]*g,t.uv[0][1]*e+t.uv[1][1]*b+t.uv[2][1]*g);for(let k=0;k<3;k++)o[i*4+k]=C[k]*li}}});
 for(let i=0;i<W*h;i++)o[i*4+3]=255;png({w:W,h,data:o},file)}
module.exports={atlas,paint,dds,png,readPng,readDds,sample,preview,V};
