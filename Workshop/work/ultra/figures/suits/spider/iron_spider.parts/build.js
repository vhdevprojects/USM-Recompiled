'use strict';
// Iron Spider Armor (The Amazing Spider-Man #529, 2006): pack on the back with exactly three gold arms, one on his right, two on his left (over the head, beside the hip).
// References: refs/pics/B/iron_spider_comic_529.jpg (cover), iron_spider_comic.jpg (drawing of the armour, figure): slim ribbed segments between disc joints with a spur, large crescent claws.
const S=require('../_solid.js'),{P,add,sub,norm,cross,dot,mix,len}=S,g=P.garment('spider');
const o=[0,.36,-.11],W=(()=>{const l=g.B.V.map(v=>[len(sub(v.p,o)),v]).sort((a,b)=>a[0]-b[0]).slice(0,12),m=new Map();let s=0;for(const[d,v]of l){const k=1/(d+.01);for(const[b,w]of v.w){m.set(b,(m.get(b)||0)+w*k);s+=w*k}}const q=[...m].filter(x=>x[1]/s>.04).slice(0,4),t=q.reduce((a,x)=>a+x[1],0);return q.map(x=>[x[0],x[1]/t])})();
const add3=(c,x,a,y,b)=>add(add(c,x,a),y,b),dim=(c,v,u=.25)=>({p:c,uv:[u,v]});
// round body along an axis: [distance, radius, brightness]
function lathe(c,z,x,pro,n,name='arm'){const y=cross(z,x);S.solid(g,{name,layer:'arm',w:W,crease:30,polys:S.loft(pro.map(([d,r,v])=>[...Array(n)].map((_,i)=>{const a=(i+.5)/n*2*Math.PI;return dim(add3(add(c,z,d),x,Math.cos(a)*r,y,Math.sin(a)*r),v)})))})}
// curved claw: start, direction, bending, length, height, thickness; cross-section with a sharp inner edge
function claw(p,d,b,L,h,t,K,turn){let v=norm(d),q=p;const s=norm(cross(d,b)),R=[],k=dot(norm(cross(s,v)),b)>0?1:-1;for(let i=0;i<=K;i++){const e=i/K,H=h*(i===K?.02:Math.pow(1-e,.72)*(1+.35*Math.sin(Math.PI*Math.min(1,e*2.6)))),T=t*(i===K?.02:Math.pow(1-e,.6)),n=norm(cross(s,v));
  R.push([dim(add(q,n,-k*H*.50),.95),dim(add3(q,n,-k*H*.22,s,T),.80),dim(add3(q,n,k*H*.12,s,T*.62),.62),dim(add(q,n,k*H*.58),.98),dim(add3(q,n,k*H*.12,s,-T*.62),.62),dim(add3(q,n,-k*H*.22,s,-T),.80)]);
  const a=turn/K,c=Math.cos(a),w=Math.sin(a);v=norm(add(v.map(x=>x*c),n.map(x=>x*k),w));q=add(q,v,L/K)}S.solid(g,{name:'arm',layer:'arm',w:W,crease:24,polys:S.loft(R)})}
function segment(a,b,r){const z=norm(sub(b,a)),L=len(sub(b,a)),x=norm(cross(z,Math.abs(z[1])>.9?[1,0,0]:[0,1,0])),u=.024,v=L-.024,n=Math.max(3,Math.round((v-u-.036)/.0165)),p=[[u-.012,r*1.25,.5],[u,r*1.42,.9],[u+.013,r*1.42,.9],[u+.018,r*.86,.1]];
 for(let i=0;i<n;i++){const m=u+.018+(i+.5)*(v-u-.036)/n;p.push([m-.0042,r*1.06,.75],[m+.0042,r*1.06,.85]);if(i<n-1)p.push([m+(v-u-.036)/n/2,r*.82,.08])}
 p.push([v-.018,r*.86,.1],[v-.013,r*1.42,.9],[v,r*1.42,.9],[v+.012,r*1.25,.5]);lathe(a,z,x,p,8)}
function joint(c,ax,r,h){const x=norm(cross(ax,Math.abs(ax[1])>.9?[1,0,0]:[0,1,0]));lathe(c,ax,x,[[-h-.004,r*.30,.3],[-h-.004,r*.42,.85],[-h,r*.50,.15],[-h,r*.84,.75],[-h+.005,r,.95],[h-.005,r,.95],[h,r*.84,.75],[h,r*.50,.15],[h+.004,r*.42,.85],[h+.004,r*.30,.3]],14)}
// pack: flat disc on the back, raised core
lathe([0,.362,-.085],[0,0,-1],[1,0,0],[[-.02,.060,.3],[.030,.060,.5],[.036,.055,.95],[.038,.046,.2],[.046,.043,.9],[.052,.034,.95],[.053,.022,.15],[.058,.018,.9],[.060,.006,.8]],18,'pack');
const ARMS=[
 {p:[[-.034,.368,-.128],[-.200,.440,-.285],[-.440,.510,-.275],[-.660,.500,-.130]],d:[-.35,-.35,.62],b:[.75,-.62,.30]},
 {p:[[.026,.396,-.128],[.215,.440,-.290],[.480,.520,-.285],[.575,.780,-.225],[.360,.985,-.130]],d:[-.85,.22,.32],b:[-.25,-.90,.35]},
 {p:[[.034,.334,-.128],[.220,.275,-.275],[.440,.110,-.285],[.520,-.150,-.215]],d:[-.05,-.72,.50],b:[-.85,-.05,.42]}];
// +x is his right side
for(const A of ARMS){A.p=A.p.map(([x,y,z])=>[-x,y,z]);A.d[0]*=-1;A.b[0]*=-1;const n=A.p.length;let ax=[0,1,0];for(let i=0;i<n;i++){const a=i?norm(sub(A.p[i],A.p[i-1])):null,b=i<n-1?norm(sub(A.p[i+1],A.p[i])):norm(A.d);if(a){const c=cross(a,b);if(len(c)>.1)ax=norm(c);joint(A.p[i],ax,.0275,.0165);
   // spur on the outer side of the bend
   const out=norm(sub(a,b));claw(add(A.p[i],out,.018),norm(add(out,b,.35)),b,.052,.021,.0085,4,.55)}
  if(i<n-1)segment(A.p[i],A.p[i+1],.0128)}
 const e=A.p[n-1];claw(add(e,norm(A.d),.012),A.d,norm(A.b),.300,.046,.0135,12,1.75)}
S.write(g,__dirname,c=>{const l=g.finish(1024).L[0],t=(l.h-(c.y-l.a[1]))/l.h,k=Math.max(0,Math.min(1,t)),a=[92,54,16],b=[190,128,34],h=[238,182,62];return[...(k<.5?mix(a,b,k*2):mix(b,h,k*2-1)),190]},{arms:true});
