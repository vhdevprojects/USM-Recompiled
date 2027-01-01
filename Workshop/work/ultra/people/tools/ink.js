'use strict';
// Splits a picture of the game into areas of colour (index into the palette of the person) and ink lines. The old lines are
// one or two texels wide and break up when enlarged: here every place asks along 16 directions how much ink lies on a short
// line through it, so that beads join to a stroke with a smooth edge.
const smooth=(a,b,x)=>{x=Math.max(0,Math.min(1,(x-a)/(b-a)));return x*x*(3-2*x)},Z=3,C={};
module.exports=function(im,key,pal){if(key in C)return C[key];const w=im.w,h=im.h,lab=new Int8Array(w*h).fill(-1),ink=new Float32Array(w*h);
 for(let i=0;i<w*h;i++){const c=[0,1,2].map(k=>im.data[i*4+k]);let m=1e9,b=0,kb=0;pal.forEach((e,q)=>{const n=e[0]**2+e[1]**2+e[2]**2,k=(c[0]*e[0]+c[1]*e[1]+c[2]*e[2])/n,u=Math.min(k,1.5),r=Math.hypot(...c.map((x,j)=>x-u*e[j]))+Math.max(0,k-1.15)*60+Math.max(0,.85-k)*25;if(r<m){m=r;b=q;kb=k}});ink[i]=1-smooth(.28,.82,kb);if(kb>.7)lab[i]=b}
 // colour under the ink = nearest colour beside it
 for(let r=0;r<14;r++){const o=lab.slice();let left=0;for(let y=0;y<h;y++)for(let x=0;x<w;x++){const i=y*w+x;if(o[i]>=0)continue;const n={};let b=-1,m=0;for(let a=-1;a<2;a++)for(let e=-1;e<2;e++){const q=o[((y+a+h)%h)*w+(x+e+w)%w];if(q>=0){n[q]=(n[q]||0)+1;if(n[q]>m){m=n[q];b=q}}}lab[i]=b;if(b<0)left++}if(!left)break}
 const at=(x,y)=>{const i=Math.floor(x),j=Math.floor(y),u=x-i,v=y-j,I=(a,b)=>ink[((b%h)+h)%h*w+((a%w)+w)%w];return(I(i,j)*(1-u)+I(i+1,j)*u)*(1-v)+(I(i,j+1)*(1-u)+I(i+1,j+1)*u)*v};
 const N=16,D=[];for(let n=0;n<N;n++){const a=n*Math.PI/N;D.push([Math.cos(a),Math.sin(a)])}
 const W=w*Z,H=h*Z,L=new Float32Array(W*H);for(let Y=0;Y<H;Y++)for(let X=0;X<W;X++){const x=(X+.5)/Z-.5,y=(Y+.5)/Z-.5;let near=0;for(let a=-1;a<2&&near<.12;a++)for(let b=-1;b<2;b++)near=Math.max(near,ink[((Math.round(y)+a+h)%h)*w+(Math.round(x)+b+w)%w]);if(near<.12)continue;let m=0;for(const[c,s]of D){let q=0;for(let t=-3;t<4;t++)q+=at(x+c*t,y+s*t)*(1-Math.abs(t)*.12);m=Math.max(m,q/5.56)}L[Y*W+X]=m}
 const line=t=>{const x=(t[0]-Math.floor(t[0]))*W-.5,y=(t[1]-Math.floor(t[1]))*H-.5,i=Math.floor(x),j=Math.floor(y),u=x-i,v=y-j,I=(a,b)=>L[((b+H)%H)*W+(a+W)%W];return(I(i,j)*(1-u)+I(i+1,j)*u)*(1-v)+(I(i,j+1)*(1-u)+I(i+1,j+1)*u)*v};
 // weights of the colours around a place, smooth borders
 const area=t=>{const x=(t[0]-Math.floor(t[0]))*w-.5,y=(t[1]-Math.floor(t[1]))*h-.5,i=Math.round(x),j=Math.round(y),r=new Float32Array(pal.length);for(let a=-2;a<3;a++)for(let b=-2;b<3;b++){const q=lab[((j+b+h)%h)*w+(i+a+w)%w];if(q>=0)r[q]+=Math.exp(-((i+a-x)**2+(j+b-y)**2)/1.3)}return r};
 return C[key]={line,area}};
