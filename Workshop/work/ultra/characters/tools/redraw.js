'use strict';// the pictures of the game, twice as large with clean pen lines; the eyes drawn anew in the same colours
const cl=(x,a=0,b=1)=>x<a?a:x>b?b:x,ss=(a,b,x)=>{x=cl((x-a)/(b-a));return x*x*(3-2*x)},mix=(a,b,t)=>a.map((x,i)=>x+(b[i]-x)*t);
// Catmull-Rom to twice the size, then the blurred steps are pushed back to edges, never beyond the colours around them
function twice(im,steps=5){const{w,h,data:d}=im,W=w*2,H=h*2;const K=[];for(const f of[.75,.25]){const t=f;K.push([(-t+2*t*t-t*t*t)/2,(2-5*t*t+3*t*t*t)/2,(t+4*t*t-3*t*t*t)/2,(-t*t+t*t*t)/2])}
 let P=[0,1,2].map(c=>{const A=new Float32Array(W*h),B=new Float32Array(W*H);for(let y=0;y<h;y++)for(let x=0;x<W;x++){const i=(x-1)>>1,k=K[x&1?1:0];let s=0;for(let j=0;j<4;j++)s+=k[j]*d[(y*w+(i-1+j+w)%w)*4+c];A[y*W+x]=s}for(let y=0;y<H;y++){const i=(y-1)>>1,k=K[y&1?1:0],r=[0,1,2,3].map(j=>((i-1+j+h)%h)*W);for(let x=0;x<W;x++)B[y*W+x]=k[0]*A[r[0]+x]+k[1]*A[r[1]+x]+k[2]*A[r[2]+x]+k[3]*A[r[3]+x]}return B});
 const N=W*H,blur=a=>{const t=new Float32Array(N),o=new Float32Array(N);for(let y=0;y<H;y++)for(let x=0;x<W;x++){const i=y*W;t[i+x]=(a[i+(x+W-2)%W]+4*a[i+(x+W-1)%W]+6*a[i+x]+4*a[i+(x+1)%W]+a[i+(x+2)%W])/16}for(let y=0;y<H;y++){const r=[-2,-1,0,1,2].map(j=>((y+j+H)%H)*W);for(let x=0;x<W;x++)o[y*W+x]=(t[r[0]+x]+4*t[r[1]+x]+6*t[r[2]+x]+4*t[r[3]+x]+t[r[4]+x])/16}return o};
 const lum=P=>{const l=new Float32Array(N);for(let i=0;i<N;i++)l[i]=.299*P[0][i]+.587*P[1][i]+.114*P[2][i];return l};
 // lines are smoothed along their own direction (no stairs), then their edges are drawn tight, the same in every direction (upwind differences, no steps of single dots)
 P=P.map(a=>{const b=blur(a);for(let i=0;i<N;i++)b[i]=a[i]*.35+b[i]*.65;return b});
 const along=(n,dt)=>{for(let s=0;s<n;s++){const l=blur(lum(P)),X=new Float32Array(N),Y=new Float32Array(N);for(let y=0;y<H;y++){const u=((y+H-1)%H)*W,m=y*W,q=((y+1)%H)*W;for(let x=0;x<W;x++){const e=(x+1)%W,f=(x+W-1)%W,gx=l[m+e]-l[m+f],gy=l[q+x]-l[u+x],g=Math.hypot(gx,gy);if(g>1){X[m+x]=-gy/g;Y[m+x]=gx/g}}}
  P=P.map(a=>{const o=new Float32Array(N);for(let y=0;y<H;y++){const u=((y+H-1)%H)*W,m=y*W,q=((y+1)%H)*W;for(let x=0;x<W;x++){const e=(x+1)%W,f=(x+W-1)%W,v=a[m+x],c=X[m+x],s=Y[m+x];o[m+x]=v+dt*(c*c*(a[m+e]-2*v+a[m+f])+s*s*(a[q+x]-2*v+a[u+x])+c*s*.5*(a[q+e]-a[q+f]-a[u+e]+a[u+f]))}}return o})}};
 along(10,.24);
 for(let s=0;s<steps*2;s++){const l=blur(lum(P)),b=blur(l),L=new Float32Array(N);for(let i=0;i<N;i++)L[i]=b[i]-l[i];
  P=P.map(a=>{const o=new Float32Array(N);for(let y=0;y<H;y++){const u=((y+H-1)%H)*W,m=y*W,q=((y+1)%H)*W;for(let x=0;x<W;x++){const v=a[m+x],E=a[m+(x+1)%W],F=a[m+(x+W-1)%W],U=a[u+x],Q=a[q+x],k=cl(L[m+x]/2.2,-1,1),g=k>0?Math.hypot(Math.max(v-E,v-F,0),Math.max(v-U,v-Q,0)):Math.hypot(Math.max(E-v,F-v,0),Math.max(U-v,Q-v,0));o[m+x]=v-k*g*.35}}return o});if(s%3===2)along(1,.24)}
 along(2,.24);
 const o=new Uint8Array(N*4);for(let i=0;i<N;i++){o[i*4]=cl(P[0][i],0,255);o[i*4+1]=cl(P[1][i],0,255);o[i*4+2]=cl(P[2][i],0,255);o[i*4+3]=255}return{w:W,h:H,data:o}}
const h1=n=>{const s=Math.sin(n*127.1)*43758.5453;return s-Math.floor(s)},n1=x=>{const i=Math.floor(x),f=x-i,k=f*f*(3-2*f);return h1(i)*(1-k)+h1(i+1)*k};
// e: centre u v, radii, colours; same drawing as in the game: ring, rays, black shadow at the upper side, two lights, pale reflection low at the inner side
function eye(im,e){const{w,h,data:d}=im;if(e.clean){const[a,b,c,q]=e.clean;for(let y=Math.floor(b*h);y<q*h;y++)for(let x=Math.floor(a*w);x<c*w;x++){const i=(y*w+x)*4;for(let k=0;k<3;k++)d[i+k]=e.white[k]}}const R=e.ring||.10,pr=e.pupil||.31,px=1.3/(e.r[0]*w);for(let y=Math.floor((e.c[1]-e.r[1]*1.08)*h);y<=(e.c[1]+e.r[1]*1.08)*h;y++)for(let x=Math.floor((e.c[0]-e.r[0]*1.08)*w);x<=(e.c[0]+e.r[0]*1.08)*w;x++){if(x<0||y<0||x>=w||y>=h)continue;const u=((x+.5)/w-e.c[0])/e.r[0],v=((y+.5)/h-e.c[1])/e.r[1],r=Math.hypot(u,v),a=Math.atan2(v,u);if(r>1.06)continue;const i=(y*w+x)*4,at=(t)=>ss(t-px,t+px,r);const old=[d[i],d[i+1],d[i+2]];
  const A=a/6.28318*1,ray=n1(A*38+50)*.55+n1(A*90+90)*.45;let c=mix(e.deep,e.light,cl(1.08-Math.abs(r-.52)*1.15-.35*ss(.1,-.8,v)+.30*ss(-.1,.7,v)));c=c.map(q=>q*(.74+.52*ray));
  // the black shadow of the lid: a wedge with drawn spokes at its two sides
  const da=Math.atan2(Math.sin(a+.78),Math.cos(a+.78)),sp=(e.wedge||.80)+.34*(n1(a*9+7)>.5?1:0)*ss(.3,.9,r)*0+.20*(n1(a*26+3)-.5);const wedge=1-ss(sp-.05,sp+.05,Math.abs(da));c=mix(c,[9,7,9],wedge);
  c=mix(c,[9,7,9],ss(-.62,-.80,v)*.0);
  // pupil, ring
  c=mix([9,7,9],c,ss(pr-px*1.2,pr+px*1.2,Math.hypot(u-.04,v+.01)));c=mix(c,[11,8,10],at(1-R));
  // lights
  const el=(cx,cy,rx,ry,t)=>{const U=u-cx,V=v-cy,s=Math.sin(t),q=Math.cos(t),z=Math.hypot((U*q+V*s)/rx,(-U*s+V*q)/ry);return 1-ss(1-px*4,1+px*4,z)};
  c=mix(c,[250,250,248],el(.20,-.22,.13,.095,-.8));c=mix(c,mix(e.light,[255,255,255],.35),el(-.12,-.14,.045,.05,0));
  const bite=el(-.40,.60,.30,.155,.75)*(r<1-R*.4?1:0);c=mix(c,e.white||[206,204,206],bite*.80);
  const k=1-at(1);c=mix(old[0]+old[1]+old[2]<e.dark?(e.white||old):e.white||old,c,k);for(let q=0;q<3;q++)d[i+q]=cl(c[q],0,255)}
 return im}
// lash band painted as one black field stretches to a black patch when the lid shuts: its upper part becomes the dark colour of the lid, a line stays along the crease
function lid(im,e){const{w,h,data:d}=im,dk=(x,y)=>{const i=(y*w+x)*4;return d[i]+d[i+1]+d[i+2]<60},x0=Math.round(e.x[0]*w),x1=Math.round(e.x[1]*w),A=[],B=[];for(let x=x0;x<x1;x++){let best=[0,0],s=-1;for(let y=Math.round(e.y[0]*h);y<=e.y[1]*h;y++){const k=dk(x,y);if(k&&s<0)s=y;if(!k&&s>=0){if(y-s>best[1]-best[0])best=[s,y];s=-1}}A.push(best[0]);B.push(best[1])}const sm=L=>L.map((_,i)=>{let s=0,n=0;for(let k=-12;k<=12;k++)if(L[i+k]>0){s+=L[i+k];n++}return n?s/n:0}),a=sm(A),b=sm(B);
 for(let x=x0;x<x1;x++){const i=x-x0,t=i/(x1-x0),z=ss(0,.18,t)*(1-ss(.80,1,t)),H=b[i]-a[i];if(H<20||!z)continue;const ya=a[i]+(e.edge<0?-6:Math.max(5,e.edge*H)),yb=a[i]+Math.max(e.edge,e.top*z)*H;for(let y=Math.floor(ya)-1;y<=yb+1;y++){const k=cl(Math.min(y+.5-ya,yb-y-.5)+.5);if(k<=0)continue;const g=.82+.35*(1-(y-ya)/Math.max(1,yb-ya)),j=(y*w+x)*4;for(let q=0;q<3;q++)d[j+q]+=(e.c[q]*g-d[j+q])*k}}return im}
module.exports={lid,twice,eye,mix,ss,cl};
