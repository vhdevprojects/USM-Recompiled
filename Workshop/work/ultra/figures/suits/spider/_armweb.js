'use strict';
// Web under the arms as real thin strands between upper arm and side of the chest. Not a costume. Used by <id>.parts/build.js.
// Every point hangs between a point of the arm and a point of the side: its weights go over from arm to body, so the web opens and closes with the arm.
const S=require('./_solid.js'),{P,add,sub,norm,cross}=S;
module.exports=(dir,o={})=>{const g=P.garment('spider'),R=o.r||.0016,V=g.B.V,armW=v=>v.w.reduce((s,w)=>s+(w[0]>=7&&w[0]<=54?w[1]:0),0);
 const len=o.len||.165,down=o.down||.165,z0=o.z===undefined?-.012:o.z,top=[o.x0||.158,o.y0||.352];
 const nearest=(p,ok)=>{const l=[];for(const v of V)if(ok(v))l.push([Math.hypot(...sub(v.p,p)),v]);l.sort((a,b)=>a[0]-b[0]);return l.slice(0,10)};
 const w=(p,ok)=>{const l=nearest(p,ok),m=new Map();let s=0;for(const[d,v]of l){const k=1/(d+.01);for(const[b,x]of v.w){m.set(b,(m.get(b)||0)+x*k);s+=x*k}}return[...m].map(([b,x])=>[b,x/s])};
 const blend=(a,b,t)=>{const m=new Map();for(const[l,k]of[[a,1-t],[b,t]])for(const[i,x]of l)m.set(i,(m.get(i)||0)+x*k);const q=[...m].sort((x,y)=>y[1]-x[1]).slice(0,4),s=q.reduce((n,x)=>n+x[1],0);return q.map(([i,x])=>[i,x/s])};
 // under side of the arm at x, side of the chest at y: taken from the skin
 const under=(s,x)=>{const y=.42,d=g.ray([s*x,y,z0],[0,-1,0],v=>armW(v)>.35&&v.p[1]>.3);return[s*x,y-d+.004,z0]},side=(s,y)=>{const d=g.ray([0,y,z0],[s,0,0],v=>armW(v)<.5&&Math.abs(v.p[0])<.22);return[s*(d-.004),y,z0]};
 for(const s of[-1,1]){const isArm=v=>armW(v)>.6&&v.p[0]*s>0,isBody=v=>armW(v)<.3,N=o.spokes||6,M=o.rings||3;
  const at=(f,t)=>{const a=under(s,top[0]+len*f),b=side(s,top[1]-down*f),sag=(o.sag||.30)*4*t*(1-t)*.5*f;const c=[s*top[0],top[1],z0];const p=add(a,sub(b,a),t);return add(p,sub(c,p),sag)};
  const cache=new Map(),W=(f,t)=>{const k=f+'|'+t;if(!cache.has(k))cache.set(k,blend(w(under(s,top[0]+len*f),isArm),w(side(s,top[1]-down*f),isBody),t));return cache.get(k)};
  const strand=pts=>{const C=pts.map(([f,t])=>({p:at(f,t),w:W(f,t)})),n=5,rings=C.map((q,i)=>{const d=norm(sub(C[Math.min(C.length-1,i+1)].p,C[Math.max(0,i-1)].p)),u=norm(cross(d,[0,0,1])),v=cross(d,u);return[...Array(n)].map((_,k)=>{const a=k/n*2*Math.PI;return add(add(q.p,u,R*Math.cos(a)),v,R*Math.sin(a))})});
   S.solid(g,{name:'armweb',layer:'web',polys:S.loft(rings),crease:80,w:p=>{let b=C[0],e=9;for(const c of C){const d=Math.hypot(...sub(c.p,p));if(d<e){e=d;b=c}}return b.w}})};
  // threads from the armpit to the edge, then the rings between arm and side
  for(let i=1;i<N;i++)strand([...Array(9)].map((_,k)=>[.10+.90*k/8,i/N]));
  for(let r=1;r<=M;r++)strand([...Array(N*3+1)].map((_,k)=>[Math.pow(r/M,.9),k/(N*3)]));
 }
 const col=o.color||[196,206,226,120];S.write(g,dir,()=>col)};
