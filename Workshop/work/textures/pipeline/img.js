'use strict';
const P=16; // rim in source pixels
// Does it tile? Compare the jump over the seam with jumps inside.
function wraps(im,ax){const{w,h,data:d}=im,n=ax?h:w,m=ax?w:h;let s=0,a=0;const at=(i,j,c)=>d[((ax?i*w+j:j*w+i)*4)+c];
  for(let j=0;j<m;j++)for(let c=0;c<4;c++){s+=Math.abs(at(0,j,c)-at(n-1,j,c));a+=(Math.abs(at(1,j,c)-at(0,j,c))+Math.abs(at(n-1,j,c)-at(n-2,j,c)))/2;}
  return s<=a*1.6+m*4*1.5;}
const ix=(i,n,w)=>w?((i%n)+n)%n:i<0?Math.min(n-1,-1-i):i>=n?Math.max(0,2*n-1-i):i;
function pad(im,wx,wy){const{w,h,data:d}=im,W=w+2*P,H=h+2*P,o=new Uint8Array(W*H*4);
  for(let y=0;y<H;y++){const sy=ix(y-P,h,wy);for(let x=0;x<W;x++){const s=(sy*w+ix(x-P,w,wx))*4,q=(y*W+x)*4;o[q]=d[s];o[q+1]=d[s+1];o[q+2]=d[s+2];o[q+3]=d[s+3];}}
  return{w:W,h:H,data:o};}
// Spread colour into fully transparent pixels (DXT1 gives black there)
function bleed(im){const{w,h}=im,d=Uint8Array.from(im.data),ok=new Uint8Array(w*h);let todo=0;
  for(let i=0;i<w*h;i++){ok[i]=d[i*4+3]>0?1:0;todo+=!ok[i];}
  if(!todo||todo===w*h)return{w,h,data:d};
  for(let it=0;it<8;it++){const nk=Uint8Array.from(ok);
    for(let y=0;y<h;y++)for(let x=0;x<w;x++){const i=y*w+x;if(ok[i])continue;let r=0,g=0,b=0,n=0;
      for(let dy=-1;dy<2;dy++)for(let dx=-1;dx<2;dx++){const X=x+dx,Y=y+dy;if(X<0||Y<0||X>=w||Y>=h)continue;const k=Y*w+X;if(ok[k]){r+=d[k*4];g+=d[k*4+1];b+=d[k*4+2];n++;}}
      if(n){d[i*4]=r/n;d[i*4+1]=g/n;d[i*4+2]=b/n;nk[i]=1;}}
    ok.set(nk);}
  return{w,h,data:d};}
// enlarge one channel bilinearly (centres of pixels)
function up(src,w,h,f){const W=w*f,H=h*f,o=new Float32Array(W*H);
  for(let y=0;y<H;y++){const v=(y+.5)/f-.5,y0=Math.floor(v),fy=v-y0,a=Math.max(0,y0)*w,b=Math.min(h-1,y0+1)*w;
    for(let x=0;x<W;x++){const u=(x+.5)/f-.5,x0=Math.floor(u),fx=u-x0,l=Math.max(0,x0),r=Math.min(w-1,x0+1);
      o[y*W+x]=(src[a+l]*(1-fx)+src[a+r]*fx)*(1-fy)+(src[b+l]*(1-fx)+src[b+r]*fx)*fy;}}
  return o;}
// Match the base colour to the original: add the blurred difference (limited, so that darker ink lines make no halos).
function matchColor(big,low,f,ch){const{w,h}=low,W=w*f;
  for(let c=0;c<ch;c++){const df=new Float32Array(w*h),R=6;
    for(let y=0;y<h;y++)for(let x=0;x<w;x++){let s=0;for(let j=0;j<f;j++){let q=((y*f+j)*W+x*f)*4+c;for(let i=0;i<f;i++,q+=4)s+=big.data[q];}{const e=low.data[(y*w+x)*4+c]-s/(f*f);df[y*w+x]=e>7?7:e<-7?-7:e;}}
    let t=df;for(let pass=0;pass<2;pass++){const n=new Float32Array(w*h);
      for(let y=0;y<h;y++)for(let x=0;x<w;x++){let s=0;for(let k=-R;k<=R;k++)s+=pass?t[Math.min(h-1,Math.max(0,y+k))*w+x]:t[y*w+Math.min(w-1,Math.max(0,x+k))];n[y*w+x]=s/(2*R+1);}t=n;}
    const u=up(t,w,h,f);for(let i=0,q=c;i<u.length;i++,q+=4){const v=big.data[q]+u[i];big.data[q]=v<0?0:v>255?255:v+.5;}}
}
function crop(im,x0,y0,w,h){const o=new Uint8Array(w*h*4);for(let y=0;y<h;y++){const s=((y0+y)*im.w+x0)*4;o.set(im.data.subarray(s,s+w*4),y*w*4);}return{w,h,data:o};}
function half(im){const w=im.w>>1,h=im.h>>1,o=new Uint8Array(w*h*4),d=im.data;for(let y=0;y<h;y++)for(let x=0;x<w;x++)for(let c=0;c<4;c++){const q=((y*2)*im.w+x*2)*4+c,r=q+im.w*4;o[(y*w+x)*4+c]=(d[q]+d[q+4]+d[r]+d[r+4]+2)>>2;}return{w,h,data:o};}
function tga(im){const n=im.w*im.h,b=Buffer.alloc(18+n*4);b[2]=2;b.writeUInt16LE(im.w,12);b.writeUInt16LE(im.h,14);b[16]=32;b[17]=0x28;const d=im.data;for(let i=0,q=0,p=18;i<n;i++,q+=4,p+=4){b[p]=d[q+2];b[p+1]=d[q+1];b[p+2]=d[q];b[p+3]=d[q+3];}return b;}
function bicubic(im,f){const{w,h}=im,W=w*f,H=h*f,t=new Float32Array(W*h*4),o=new Uint8Array(W*H*4);const k=(x)=>{x=Math.abs(x);return x<1?1.5*x*x*x-2.5*x*x+1:x<2?-.5*x*x*x+2.5*x*x-4*x+2:0;};
  for(let x=0;x<W;x++){const u=(x+.5)/f-.5,b=Math.floor(u);for(let i=-1;i<3;i++){const c=k(u-b-i),X=Math.min(w-1,Math.max(0,b+i));for(let y=0;y<h;y++)for(let z=0;z<4;z++)t[(y*W+x)*4+z]+=c*im.data[(y*w+X)*4+z];}}
  const r=new Float32Array(W*4);for(let y=0;y<H;y++){r.fill(0);const u=(y+.5)/f-.5,b=Math.floor(u);for(let i=-1;i<3;i++){const c=k(u-b-i),Y=Math.min(h-1,Math.max(0,b+i))*W*4;for(let x=0;x<W*4;x++)r[x]+=c*t[Y+x];}for(let x=0;x<W*4;x++)o[y*W*4+x]=r[x]<0?0:r[x]>255?255:r[x]+.5;}
  return{w:W,h:H,data:o};}
module.exports={bicubic,P,wraps,pad,bleed,up,matchColor,crop,half,tga};
