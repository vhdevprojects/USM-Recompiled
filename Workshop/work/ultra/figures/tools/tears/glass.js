'use strict';// Battle Damage of goggles: glass that cracks and breaks, frames that get dents. Used by parts.js (pictures on the layout of parts.dds) and goggles.js (mask around the goggles).
// glass(tri, side) -> { at(u,v,l) } ; side 'R' = the lens that breaks (+x), 'L' = the lens that only cracks. Everything in metres in the plane of the lens: X to the right in a picture from the front, Y up.
const T=require('./tears.js');const rnd=s=>()=>{s=(s*1664525+1013904223)>>>0;return((s>>>8)&65535)/65536};
function glass(tri,side,dark){const K1=dark?'light':'dark',K2=dark?'dark':'light';const V=tri.flat(),b=[0,1].map(k=>[Math.min(...V.map(v=>v.t[k])),Math.max(...V.map(v=>v.t[k]))]),c=b.map(q=>(q[0]+q[1])/2);let du=0,dp=0;for(const t of tri){du+=Math.hypot(t[0].t[0]-t[1].t[0],t[0].t[1]-t[1].t[1]);dp+=Math.hypot(...[0,1,2].map(k=>t[0].p[k]-t[1].p[k]))}const m=dp/du,loc=(u,v)=>[(u-c[0])*m,(c[1]-v)*m];
 // rim of the lens as radius by direction, measured from its middle
 const K=180,rim=new Float64Array(K);for(const v of V){const q=loc(...v.t),r=Math.hypot(...q),k=((Math.atan2(q[1],q[0])/2/Math.PI+1)*K|0)%K;for(const j of[k-1,k,k+1])rim[(j+K)%K]=Math.max(rim[(j+K)%K],r)}for(let i=0;i<K;i++)if(!rim[i])rim[i]=rim[(i+K-1)%K]||rim[(i+1)%K];
 const RR=a=>{const x=((a/2/Math.PI+2)%1)*K,i=x|0,f=x-i;return rim[i%K]*(1-f)+rim[(i+1)%K]*f},HID=.0028/* edge of the glass that sits in the frame */,R=rim.reduce((s,x)=>s+x,0)/K-HID;
 const border=(a,o)=>{/* way from the point of impact o to the visible rim */let lo=0,hi=R*3;for(let i=0;i<24;i++){const r=(lo+hi)/2,x=o[0]+Math.cos(a)*r,y=o[1]+Math.sin(a)*r;Math.hypot(x,y)<RR(Math.atan2(y,x))-HID?lo=r:hi=r}return lo};
 const star=(o,n,seed)=>{const g=rnd(seed),A=[];let a=g()*6.28;for(let i=0;i<n;i++){A.push(a);a+=6.2832/n*(.62+.76*g())}const k=6.2832/(a-A[0]);return A.map(x=>A[0]+(x-A[0])*k)};
 // crack: broken line, thin at its end
 const ray=(o,a,r0,r1,g)=>{const p=[];const n=5;for(let i=0;i<=n;i++){const r=r0+(r1-r0)*i/n,j=(i&&i<n?1:.0)*(g()-.5)*.16;p.push([o[0]+Math.cos(a+j)*r,o[1]+Math.sin(a+j)*r])}return p};
 const web=(o,A,seed,full)=>{const g=rnd(seed),C=[];const B=A.map(a=>border(a,o));A.forEach((a,i)=>{const e=full||g()<.6?1:.45+.35*g();C.push({p:ray(o,a,R*.05,B[i]*e+(e===1?.002:0),g),w:R*.021});if(g()<.55){const s=.35+.3*g(),q=[o[0]+Math.cos(a)*B[i]*s,o[1]+Math.sin(a)*B[i]*s];C.push({p:ray(q,a+(g()<.5?-1:1)*(.35+.3*g()),0,B[i]*(.25+.2*g()),g),w:R*.013})}});
  // pieces of rings between neighbouring cracks
  for(const s of[.26,.52])A.forEach((a,i)=>{if(g()<(s<.3?.75:.45)){const j=(i+1)%A.length,b=A[j]+(j?0:6.2832);if(b-a>1.3)return;const e=s*(.85+.3*g()),f=s*(.85+.3*g());C.push({p:[[o[0]+Math.cos(a)*B[i]*e,o[1]+Math.sin(a)*B[i]*e],[o[0]+Math.cos(b)*B[j]*f,o[1]+Math.sin(b)*B[j]*f]],w:R*.013})}});return C};
 const line=(a,ra,b,rb,w)=>({p:[0,.5,1].map(t=>[Math.cos(a)*ra*R*(1-t)+Math.cos(b)*rb*R*t+(t===.5?R*.02:0),Math.sin(a)*ra*R*(1-t)+Math.sin(b)*rb*R*t]),w:R*w});
 const L=[[],[],[],[]];let hole=null,chip=null;
 if(side==='R'){const o=[R*.10,-R*.06],small=R<.030,A=star(o,small?8:11,17),g=rnd(91);L[1]=[line(2.5,.85,.9,.35,.014),line(2.7,.62,1.2,.12,.011),line(-.5,.9,-.9,.55,.012)];L[2]=[...L[1],...web(o,A,41,false)];
  // level 3: pieces of very different size still stand in the ring, with bare ring between them. [direction, width before and after, length, lean of the tip, kink in the edge]
  hole=[];const P=[[-2.72,.08,.11,.13,.02,0],[-1.95,.56,.36,.60,.16,.30],[-1.12,.08,.14,.24,-.05,0],[-.42,.13,.09,.17,.04,0],[1.02,.36,.58,.54,-.16,-.26],[1.98,.09,.12,.18,.03,0],[2.78,.30,.36,.42,.10,.22]],at=(z,q)=>{const B=border(z,[0,0])*q;hole.push([Math.cos(z)*B,Math.sin(z)*B])};
  P.forEach(([z,w0,w1,len,lean,kink],i)=>{const n=len*(small?.80:1),next=P[(i+1)%P.length],e=next[0]-next[1]+(i===P.length-1?6.2832:0);at(z-w0,1.05);if(kink>0)at(z-w0*.42,1-n*.42);at(z+lean,1-n);if(kink<0)at(z+w1*.40,1-n*.50);else if(kink>0)at(z+w1*.62,1-n*.22);at(z+w1,1.05);for(let q=z+w1+.2;q<e-.1;q+=.2)at(q,1.05)});
  L[3]=web(o,A,41,true).filter((_,i)=>i%2===0);
  {const a=2.05,B=border(a,[0,0])+.002;chip=[[Math.cos(a-.17)*B,Math.sin(a-.17)*B],[Math.cos(a-.03)*B*.84,Math.sin(a-.03)*B*.84],[Math.cos(a+.06)*B*.89,Math.sin(a+.06)*B*.89],[Math.cos(a+.18)*B,Math.sin(a+.18)*B]]}}
 else{const o=[-R*.22,R*.24],A=star(o,8,23);L[1]=[line(.7,.8,2.0,.45,.013),line(.45,.6,1.6,.2,.010)];L[2]=[...L[1],...web(o,[A[1],A[4]],5,true)];L[3]=[...L[1],...web(o,A,5,false)]}
 return{R,loc,hole,RR,HID,
  // -> {d: distance to the opening (level 3), r: what lies on top}
  at(u,v,l){const q=loc(u,v),rad=Math.hypot(...q),in_=rad-(RR(Math.atan2(q[1],q[0]))-HID);let d=1;if(l===3&&hole){d=T.sdf(hole,...q);if(d<=0)return{d,r:null};/* cut edge of the glass: bright line */const s=d-.0024;if(s>-.0009&&s<.0009&&in_<0)return{d,r:'light'}}
   if(chip&&l<3){const e=T.sdf(chip,...q);if(e<0)return{d,r:e>-R*.03?'dark':'glint'};if(e<R*.03)return{d,r:'dark'}}
   for(const c of L[l]){const e=T.pen(c.p,...q,c.w).d;if(e<0)return{d,r:K1}}for(const c of L[l]){if(T.pen(c.p,q[0]-R*.030,q[1]+R*.034,c.w*.75).d<0)return{d,r:K2}}return{d,r:null}}}}
// frame, bridge, strap: a few marks at fixed places, seen from the front. c = middle of the lens
const FR={R:[[1,[2.0,.004],[2.25,.012],.0016,'nick'],[1,[.5,.003],[.95,.010],.0007,'steel'],[2,[-1.0,.006],[-.45,.007],.0026,'dent'],[2,[-1.1,.011],[-.55,.013],.0008,'steel'],[2,[2.6,.004],[2.95,.012],.0008,'steel'],[3,[1.15,.005],[1.6,.006],.0024,'dent'],[3,[1.1,.010],[1.7,.012],.0008,'steel'],[3,[-2.2,.003],[-1.75,.011],.0009,'steel'],[3,[-2.5,.004],[-2.1,.012],.0007,'steel']],
 L:[[1,[.9,.004],[1.3,.011],.0007,'steel'],[2,[-2.1,.004],[-1.7,.012],.0008,'steel'],[2,[2.3,.005],[2.7,.007],.0020,'dent'],[3,[-.6,.004],[-.2,.012],.0008,'steel'],[3,[1.9,.003],[2.3,.010],.0008,'steel']]};
function frame(c,RR,side){const M=FR[side].map(([l,a,b,w,k])=>({l,w,k,p:[0,.25,.5,.75,1].map(t=>{const f=a[0]+(b[0]-a[0])*t,r=RR(f)+a[1]+(b[1]-a[1])*t;return[Math.cos(f)*r,Math.sin(f)*r]})}));return(p,l)=>{const q=[p[0]-c[0],p[1]-c[1]];for(const m of M){if(m.l>l)continue;const e=T.pen(m.p,...q,m.w);if(e.d<0)return m.k==='steel'?'steel':'dark';if(m.k!=='steel'&&e.d<.0011&&e.side>0)return'steel'}return null}}
module.exports={glass,frame};
