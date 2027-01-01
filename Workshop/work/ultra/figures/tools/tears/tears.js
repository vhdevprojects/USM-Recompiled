'use strict';// Battle damage: tears of the suit as polygons in small flat maps laid on the figure in its bind pose (T-pose, y up, face to +z, left side of the body = -x).
// No texture coordinates are used, so seams and mirrored halves do not matter. dist(p,n,level) -> {d: distance to the edge of the nearest hole (inside < 0), ...}
const rnd=seed=>()=>{seed=(seed*1664525+1013904223)>>>0;return((seed>>>8)&65535)/65536};
// Maps: position on the figure -> flat coordinates in metres of the model. null = not on this part
const lerpBone=(pts,k,v)=>{let i=0;while(i<pts.length-2&&(pts[i+1][k]-v)*(pts[1][k]-pts[0][k])<0)i++;const a=pts[i],b=pts[i+1],t=(v-a[k])/(b[k]-a[k]);return a.map((x,j)=>x+(b[j]-x)*t)};
const ARM=[[.18,.44,-.01],[.43,.41,-.02],[.70,.38,-.03]],LEG=[[.085,0,0],[.12,-.30,.03],[.147,-.50,.012],[.172,-.60,-.029],[.172,-.70,-.045],[.176,-.80,-.037],[.185,-.90,-.034],[.19,-1.03,-.02]];
const wrap=a=>a>Math.PI?a-2*Math.PI:a<-Math.PI?a+2*Math.PI:a;
const OVAL=[.15,.10],ARC=(()=>{const a=[0];for(let i=1;i<=180;i++){const q=(i-.5)*Math.PI/180;a.push(a[i-1]+Math.hypot(OVAL[0]*Math.cos(q),OVAL[1]*Math.sin(q))*Math.PI/180)}return a})(),oval=(x,z)=>{const q=Math.min(179.99,Math.abs(Math.atan2(x/OVAL[0],z/OVAL[1]))*180/Math.PI),i=q|0;return Math.sign(x)*(ARC[i]+(ARC[i+1]-ARC[i])*(q-i))};
const MAPS={
 // around the trunk: u = way along an oval cross section from the middle of the chest / of the back, v = height. Nothing is stretched at the flanks
 front:(p,n)=>p[1]>-.12&&p[1]<.5&&Math.abs(p[0])<.24?[oval(p[0],p[2]-.01),p[1]]:null,
 back:(p,n)=>p[1]>-.12&&p[1]<.5&&Math.abs(p[0])<.24?[oval(p[0],.01-p[2]),p[1]]:null,
 // around the limb: u along the arm outwards, v around it (0 = front, up = positive)
 arm:(p,n,T)=>{const x=p[0]*T.s;if(x<.13||p[1]>.52)return null;const c=lerpBone(ARM,0,x);return[x,wrap(Math.atan2(p[1]-c[1],p[2]-c[2])-(T.at||0))*T.r]},
 // u around the leg (0 = front, outwards = positive), v = height
 leg:(p,n,T)=>{if(p[1]>.03||p[0]*T.s<0)return null;const c=lerpBone(LEG,1,p[1]);return[wrap(Math.atan2(p[0]*T.s-c[0],p[2]-c[2])-(T.at||0))*T.r,p[1]]},
 // around the head: u = angle * .1, v = height
 head:(p,n)=>p[1]>.49&&Math.abs(p[0])<.14?[Math.atan2(p[0],p[2]-.05)*.1,p[1]]:null};
// Noise 0..1, soft between the points of a grid of size 1
const hash=(x,y)=>{const s=Math.sin(x*127.1+y*311.7)*43758.5453;return s-Math.floor(s)},noise=(x,y)=>{const i=Math.floor(x),j=Math.floor(y),f=x-i,g=y-j,a=f*f*(3-2*f),b=g*g*(3-2*g);return(hash(i,j)*(1-a)+hash(i+1,j)*a)*(1-b)+(hash(i,j+1)*(1-a)+hash(i+1,j+1)*a)*b};
// Long tear from a to b: thin points at both ends, widest at `at`, the two edges of different shape. Coarse corners, ragged() makes the edge
function slash(o){const R=rnd(o.seed||1),[ax,ay]=o.a,[bx,by]=o.b,L=Math.hypot(bx-ax,by-ay),dx=(bx-ax)/L,dy=(by-ay)/L,m=o.at||.45,bend=o.bend||0,N=o.n||5,P=(t,h)=>{const b=bend*4*t*(1-t)*L;return[ax+dx*L*t-dy*(b+h),ay+dy*L*t+dx*(b+h)]},prof=t=>{const s=t<m?t/m:(1-t)/(1-m);return o.w/2*Math.pow(s,.95)*(1.25-.25*s)};
 const side=sg=>{const out=[];for(let i=1;i<N;i++){const t=(i+(R()-.5)*.6)/N;out.push(P(t,sg*prof(t)*(.72+.56*R())))}return out};return[P(0,0),...side(1),P(1,0),...side(-1).reverse()]}
const area=P=>{let s=0;for(let i=0,j=P.length-1;i<P.length;j=i++)s+=P[j][0]*P[i][1]-P[i][0]*P[j][1];return s};
// Torn edge: clean stretches, here and there a nick into the cloth or a strip that still stands into the hole. k = size
function ragged(P,seed,k=1){const R=rnd(seed*77+5),s=Math.sign(area(P)),o=[];P.forEach((a,i)=>{const b=P[(i+1)%P.length],L=Math.hypot(b[0]-a[0],b[1]-a[1]),e=[(b[0]-a[0])/L,(b[1]-a[1])/L],n=[s*e[1],-s*e[0]],busy=R();o.push(a);let d=.004+.012*R();const put=(d,h)=>o.push([a[0]+e[0]*d+n[0]*h,a[1]+e[1]*d+n[1]*h]);
  while(d<L-.005){const q=R();if(q<.30*busy&&d<L-.012){const w=.0025+.003*R(),h=(.004+.010*R()*R())*k,l=(R()-.5)*.010;put(d,0);put(d+w/2+l,h);put(d+w,0);d+=w}else if(q<.62*busy&&d<L-.012){const w=.004+.005*R(),h=(.004+.012*R()*R())*k,l=(R()-.3)*.009;put(d,.0005);put(d+w/2+l,-h);put(d+w,.0005);d+=w}else put(d,(R()-.5)*.0022*k);d+=.004+.020*R()*(1.5-busy)}});return o}
// Between two corners the cloth is torn in a hollow curve (mask)
function hollow(P,k=.07){const s=Math.sign(area(P)),o=[];P.forEach((a,i)=>{const b=P[(i+1)%P.length],ex=b[0]-a[0],ey=b[1]-a[1],m=a.end||b.end?-.35:1,h=m*k*(.6+.8*Math.abs(Math.sin(i*7.3+a[0]*90)));o.push(a);for(const q of[.2,.4,.6,.8])o.push([a[0]+ex*q+s*ey*h*4*q*(1-q)*(1.3-.6*q),a[1]+ey*q-s*ex*h*4*q*(1-q)*(1.3-.6*q)])});return o}
// Quadratic curve as points
const curve=(a,c,b,n=10)=>[...Array(n+1)].map((_,i)=>{const t=i/n;return[0,1].map(k=>a[k]*(1-t)**2+2*c[k]*t*(1-t)+b[k]*t*t)});
// Piece of cloth folded over the edge: base from a to b, hangs to tip, the sides curve by c
const flap=([a,b,tip,c=.18,tone])=>{c*=(b[0]-a[0])*(tip[1]-a[1])-(b[1]-a[1])*(tip[0]-a[0])>0?1:-1;const s=(p,q,k)=>{const x=q[0]-p[0],y=q[1]-p[1];return curve(p,[(p[0]+q[0])/2-y*k,(p[1]+q[1])/2+x*k],q,8)};return Object.assign([...s(a,tip,c),...s(tip,b,c*.35).slice(1)],{base:[a,tip,b],tone})};
const inside=(P,x,y)=>{let c=false;for(let i=0,j=P.length-1;i<P.length;j=i++)if(P[i][1]>y!==P[j][1]>y&&x<(P[j][0]-P[i][0])*(y-P[i][1])/(P[j][1]-P[i][1])+P[i][0])c=!c;return c};
function sdf(P,x,y){let m=1e9;for(let i=0,j=P.length-1;i<P.length;j=i++){const a=P[j],b=P[i],ex=b[0]-a[0],ey=b[1]-a[1],t=Math.max(0,Math.min(1,((x-a[0])*ex+(y-a[1])*ey)/(ex*ex+ey*ey||1e-12))),q=(x-a[0]-ex*t)**2+(y-a[1]-ey*t)**2;if(q<m)m=q}m=Math.sqrt(m);return inside(P,x,y)?-m:m}
// Tapered pen stroke along points: {d: < 0 inside, t: 0..1 along, side: distance with sign}
function pen(S,x,y,w){let m=1e9,tt=0,sg=1;const n=S.length-1;for(let i=0;i<n;i++){const a=S[i],b=S[i+1],ex=b[0]-a[0],ey=b[1]-a[1],t=Math.max(0,Math.min(1,((x-a[0])*ex+(y-a[1])*ey)/(ex*ex+ey*ey||1e-12))),q=(x-a[0]-ex*t)**2+(y-a[1]-ey*t)**2;if(q<m){m=q;tt=(i+t)/n;sg=ex*(y-a[1])-ey*(x-a[0])}}m=Math.sqrt(m);return{d:m-w*Math.sin(Math.PI*(.06+.88*tt)),t:tt,side:sg<0?-m:m}}
const LIST=require('./design.js'),line=q=>q.length>2&&Array.isArray(q[2])?curve(q[0],q[1],q[2]):[q[0],q[1]];
const LEVELS=[[],...[1,2,3].map(l=>LIST(l).map((T,i)=>{const c=T.poly||(T.w?slash(T):null),t={...T,i,f:MAPS[T.map],poly:c&&(T.hollow?hollow(c,T.hollow):ragged(c,(T.seed||i)+(T.same?1:l),T.rag||1)),flaps:(T.flaps||[]).map(flap)};for(const k of['skin','scratch','thread'])t[k]=(T[k]||[]).map(q=>({p:line(q),w:q[q.length-1]}));
  const all=[...(t.poly||[]),...t.flaps.flat(),...[...t.skin,...t.scratch,...t.thread].flatMap(q=>q.p),...(T.dust||[]).flatMap(d=>[[d[0]-d[2],d[1]-d[2]],[d[0]+d[2],d[1]+d[2]]])];t.bb=[0,1].map(k=>[Math.min(...all.map(q=>q[k]))-.03,Math.max(...all.map(q=>q[k]))+.03]);return t}))];
function hits(p,n,l){const r=[];for(const T of LEVELS[l]){const q=T.f(p,n,T);if(q&&q[0]>T.bb[0][0]&&q[0]<T.bb[0][1]&&q[1]>T.bb[1][0]&&q[1]<T.bb[1][1])r.push([T,q])}return r}
module.exports={hits,sdf,pen,noise,curve,MAPS,LEVELS,slash,ragged};
