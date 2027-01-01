'use strict';
// Height of the web lines, found in the existing picture of a costume (nothing is drawn new).
// line(im) -> {h: 0..1 per texel, bright, ground, share}. Works for silver lines (2002) and for dark lines (comics).
// RELIEF: flat print, slightly raised, cord. h in metres on the figure, gloss 0..1, colour (optional) + share of it.
const KIND={flat:{h:0,gloss:0},slight:{h:.0008,gloss:0},raised:{h:.0014,gloss:.12},cord:{h:.0019,gloss:.18}};
// satin cloth: drawn shine on the blue parts (No Way Home, by the designer's own picture)
const SHEEN={final_swing:1};
const SUIT={webbed_2002:'cord',webbed_black:'cord',iron_spider:'flat',black_suit:'flat',noir:'flat',last_stand:'slight',scarlet_1:'slight',classic:'slight',final_swing:'flat',fresh_start:'raised','':'slight'};
function mm(a,w,h,r,max){const o=new Uint8Array(a.length),t=new Uint8Array(a.length),f=max?(x,y)=>x>y?x:y:(x,y)=>x<y?x:y;for(let y=0;y<h;y++)for(let x=0;x<w;x++){let m=a[y*w+x];for(let k=1;k<=r;k++){m=f(m,a[y*w+Math.max(0,x-k)]);m=f(m,a[y*w+Math.min(w-1,x+k)])}t[y*w+x]=m}for(let y=0;y<h;y++)for(let x=0;x<w;x++){let m=t[y*w+x];for(let k=1;k<=r;k++){m=f(m,t[Math.max(0,y-k)*w+x]);m=f(m,t[Math.min(h-1,y+k)*w+x])}o[y*w+x]=m}return o}
function blur(a,w,h,r){const n=2*r+1,t=new Float32Array(a.length),o=new Float32Array(a.length);for(let y=0;y<h;y++){let s=0;for(let k=-r;k<=r;k++)s+=a[y*w+Math.max(0,Math.min(w-1,k))];for(let x=0;x<w;x++){t[y*w+x]=s/n;s+=a[y*w+Math.min(w-1,x+r+1)]-a[y*w+Math.max(0,x-r)]}}for(let x=0;x<w;x++){let s=0;for(let k=-r;k<=r;k++)s+=t[Math.max(0,Math.min(h-1,k))*w+x];for(let y=0;y<h;y++){o[y*w+x]=s/n;s+=t[Math.min(h-1,y+r+1)*w+x]-t[Math.max(0,y-r)*w+x]}}return o}
const st=(a,b,x)=>{x=Math.max(0,Math.min(1,(x-a)/(b-a)));return x*x*(3-2*x)};
function line(im){const{w,h,data:d}=im,N=w*h,r=Math.max(3,Math.round(w/230)),lo=new Uint8Array(N),lu=new Uint8Array(N);for(let i=0;i<N;i++){const a=d[i*4],b=d[i*4+1],c=d[i*4+2];lo[i]=Math.min(a,b,c);lu[i]=.299*a+.587*b+.114*c}
 const op=mm(mm(lo,w,h,r,0),w,h,r,1),cl=mm(mm(lu,w,h,r,1),w,h,r,0);let nb=0,nd=0;const hist=new Map();for(let i=0;i<N;i++){if(lo[i]-op[i]>70&&lo[i]>110)nb++;if(cl[i]-lu[i]>30&&lu[i]<60)nd++}
 const bright=nb>.35*nd,o=new Float32Array(N);
 // ground: the colour the lines lie on = the most common colour a few texels beside them
 for(let y=r+2;y<h-r-2;y+=2)for(let x=r+2;x<w-r-2;x+=2){const i=y*w+x;if(!(bright?lo[i]-op[i]>70&&lo[i]>110:cl[i]-lu[i]>30&&lu[i]<60))continue;for(const j of[i-r-2,i+r+2,i-(r+2)*w,i+(r+2)*w]){const k=d[j*4]>>4<<8|d[j*4+1]>>4<<4|d[j*4+2]>>4;if(!bright&&lu[j]<45)continue;if(bright&&lo[j]>110)continue;hist.set(k,(hist.get(k)||0)+1)}}
 let k=0,best=0;for(const[a,b]of hist)if(b>best){best=b;k=a}const G=[(k>>8)*16+8,(k>>4&15)*16+8,(k&15)*16+8],gm=Math.min(...G),gl=.299*G[0]+.587*G[1]+.114*G[2];let used=0;
 // dark mode: only lines on the ground colour (ink strokes on the other cloth are folds, not web)
 let near=null;if(!bright){const m=new Uint8Array(N);for(let i=0;i<N;i++){const e=Math.abs(d[i*4]-G[0])+Math.abs(d[i*4+1]-G[1])+Math.abs(d[i*4+2]-G[2]);m[i]=e<90?1:0}near=mm(m,w,h,r,1)}
 for(let i=0;i<N;i++){let v;if(bright)v=lo[i]<189&&lo[i]-op[i]>40?st(.25,.7,(lo[i]-gm)/(165-gm)):0;else v=near[i]&&cl[i]-lu[i]>14?st(.3,.75,(gl-lu[i])/Math.max(20,gl-8)):0;o[i]=v;used+=v}
 if(bright){const e=new Uint8Array(N);for(let i=0;i<N;i++)e[i]=lo[i]>=189?1:0;const g=mm(mm(e,w,h,1,0),w,h,5,1);for(let i=0;i<N;i++)if(g[i])o[i]=0}
 const a=blur(o,w,h,1),b=blur(o,w,h,Math.max(2,r>>1));const u=new Uint8Array(N);for(let i=0;i<N;i++){o[i]=.45*a[i]+.75*b[i];u[i]=Math.min(255,o[i]*255)}/* thin lines on the body and crossings reach the same height as wide ones */const top=mm(u,w,h,3,1);for(let i=0;i<N;i++)o[i]=Math.min(1,o[i]*255/Math.max(75,top[i]));const z=blur(o,w,h,1);return{h:z,bright,ground:G,share:used/N}}
function image(im){const q=line(im),o=new Uint8Array(im.w*im.h*4);for(let i=0;i<q.h.length;i++){o[i*4]=o[i*4+1]=o[i*4+2]=q.h[i]*255;o[i*4+3]=255}return{im:{w:im.w,h:im.h,data:o},bright:q.bright,ground:q.ground,share:q.share}}
module.exports={line,image,KIND,SUIT,SHEEN};
