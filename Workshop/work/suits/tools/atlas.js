const USM_ROOT=require('../../../root.js');// New UV layout without overlaps for a base figure. Use: node atlas.js spider|venom|carnage
const F=require('./basefigure.js'),fs=require('fs');
if(!process.argv.includes('--renew')){console.error('The atlas is frozen (see FORMAT.md). New only with --renew, everything has to be baked again afterwards.');process.exit(1)}
const name=process.argv[2],g=F.load(name),OUT=(USM_ROOT+'work/suits/basemodels/')+name+'/';
const KEEP=/^(eye|eye no effects|venom_mouth|venom_mouth_no_outline|venom_eye|single eye frame|carnage_teeth|carnage_eyes)$/;
const HEADBONES={spider:[4,5,6],venom:[5,6,7],carnage:[5,6,7]}[name];
const N=2048,CELL=4,C=N/CELL;
const sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]],dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],len=a=>Math.hypot(...a),norm=a=>{const l=len(a)||1;return a.map(x=>x/l)};
const secs=g.lods[0].secs.filter(s=>!KEEP.test(s.mat)),tris=[];
for(const s of secs)for(const t of s.T){const v=t.map(i=>s.V[i]);let n=cross(sub(v[2].p,v[0].p),sub(v[1].p,v[0].p));const a=len(n)/2;if(!(a>1e-12))n=[...v[0].n];
 const head=v.every(x=>x.w.reduce((q,w)=>q+(HEADBONES.includes(w[0])?w[1]:0),0)>0.5);tris.push({s,t,v,n:norm(n),a,head,c:-1,part:s.index})}
// Neighbours over welded points; different surfaces (symbol on the chest) stay apart
const key=p=>p.map(x=>Math.round(x*5000)).join(),E=new Map();
tris.forEach((t,i)=>{const k=t.v.map(v=>key(v.p));t.nb=[];for(let e=0;e<3;e++){const a=k[e],b=k[(e+1)%3];if(a===b)continue;const q=a<b?a+'|'+b:b+'|'+a;(E.get(q)||E.set(q,[]).get(q)).push(i)}});
for(const [q,l] of E)for(const i of l)for(const j of l)if(i!==j)tris[i].nb.push(j);
let charts=[];
function grow(pool,lim){// pool: set of the free triangles
 const res=[];const order=[...pool].sort((a,b)=>tris[b].a-tris[a].a);
 for(const seed of order){if(!pool.has(seed))continue;let ax=[...tris[seed].n];const L=[];let q=[seed];pool.delete(seed);const seen=new Set([seed]);
  while(q.length){let bi=0,bd=-2;for(let k=0;k<q.length;k++){const d=dot(tris[q[k]].n,norm(ax));if(d>bd){bd=d;bi=k}}
   const i=q.splice(bi,1)[0];if(L.length&&bd<lim){continue}
   L.push(i);pool.delete(i);const w=tris[i].a;for(let c=0;c<3;c++)ax[c]+=tris[i].n[c]*w*(L.length===1?1/Math.max(w,1e-9)*0:1);
   if(L.length===1)ax=tris[i].n.map(x=>x*Math.max(w,1e-9));
   for(const j of tris[i].nb)if(pool.has(j)&&!seen.has(j)&&tris[j].head===tris[i].head){seen.add(j);q.push(j)}}
  res.push(L)}
 return res}
const axis=L=>{const a=[0,0,0];for(const i of L)for(let c=0;c<3;c++)a[c]+=tris[i].n[c]*Math.max(tris[i].a,1e-12);return norm(a)};
charts=grow(new Set(tris.keys()),0.55);
// give small islands to the neighbour with the longest border
const total=tris.reduce((q,t)=>q+t.a,0);
for(let pass=0;pass<6;pass++){charts.sort((a,b)=>a.length-b.length);const of=new Int32Array(tris.length);charts.forEach((L,c)=>L.forEach(i=>of[i]=c));
 for(let c=0;c<charts.length;c++){const L=charts[c];if(!L.length)continue;const ar=L.reduce((q,i)=>q+tris[i].a,0);if(ar>total*0.004)continue;const cnt={};for(const i of L)for(const j of tris[i].nb)if(of[j]!==c&&tris[j].head===tris[i].head)cnt[of[j]]=(cnt[of[j]]||0)+1;
  const best=Object.keys(cnt).map(Number).sort((a,b)=>cnt[b]-cnt[a]).find(d=>{const ax=axis(charts[d]);return L.every(i=>dot(tris[i].n,ax)>0.2||tris[i].a<1e-7)});
  if(best!==undefined){for(const i of L)of[i]=best;charts[best].push(...L);charts[c]=[]}}
 charts=charts.filter(L=>L.length)}
// projection
function project(L){const ax=axis(L);let up=Math.abs(ax[1])>0.9?[0,0,-1]:[0,1,0];const r=norm(cross(up,ax)),u=cross(ax,r);
 let k=1;if(tris[L[0]].head)k=name==='spider'?3.0:2.0;const P=L.map(i=>tris[i].v.map(v=>[dot(v.p,r)*k,-dot(v.p,u)*k]));return P}
// overlap inside an island: move covering triangles into islands of their own
function inside(p,t){let s=0;for(let e=0;e<3;e++){const a=t[e],b=t[(e+1)%3],c=(b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0]);if(Math.abs(c)<1e-9)return false;if(s===0)s=Math.sign(c);else if(Math.sign(c)!==s)return false}return true}
let work=charts;charts=[];const R=700;
for(let guard=0;work.length&&guard<12;guard++){const next=[];
 for(const L of work){const P=project(L),grid=new Map(),bad=[],good=[];const ord=L.map((_,i)=>i).sort((a,b)=>tris[L[b]].a-tris[L[a]].a);const H=(name==='venom'?500:R);
  for(const i of ord){const t=P[i].map(p=>p.map(x=>x*H));const x0=Math.floor(Math.min(...t.map(p=>p[0]))),x1=Math.ceil(Math.max(...t.map(p=>p[0]))),y0=Math.floor(Math.min(...t.map(p=>p[1]))),y1=Math.ceil(Math.max(...t.map(p=>p[1])));const cells=[];let hit=0;
   for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++)if(inside([x+.5,y+.5],t)){const k=x*65536+y;if(grid.has(k))hit++;cells.push(k)}
   if(hit>Math.max(1,cells.length*0.04))bad.push(L[i]);else{for(const k of cells)grid.set(k,1);good.push(L[i])}}
  charts.push(good);if(bad.length)next.push(...grow(new Set(bad),0.4))}
 work=next}
charts.push(...work);
// Rests that are no longer connected after that count as one island; this does no harm.
console.log(name,'triangles',tris.length,'islands',charts.length,'small',charts.filter(L=>L.length<4).length);
// packing
function packAll(scale){const occ=new Uint8Array(C*C),pl=[];
 const items=charts.map((L,i)=>{const P=project(L).map(t=>t.map(p=>p.map(x=>x*scale)));let x0=1e9,y0=1e9,x1=-1e9,y1=-1e9;for(const t of P)for(const p of t){x0=Math.min(x0,p[0]);x1=Math.max(x1,p[0]);y0=Math.min(y0,p[1]);y1=Math.max(y1,p[1])}return{i,P,x0,y0,w:x1-x0,h:y1-y0}}).sort((a,b)=>Math.max(b.w,b.h)*1e4+b.w*b.h-Math.max(a.w,a.h)*1e4-a.w*a.h);
 for(const it of items){let done=false;let tries=[];
  for(const rot of [0,1]){const Q=it.P.map(t=>t.map(p=>rot?[p[1]-it.y0,it.w-(p[0]-it.x0)]:[p[0]-it.x0,p[1]-it.y0]));const w=Math.ceil((rot?it.h:it.w)/CELL)+3,h=Math.ceil((rot?it.w:it.h)/CELL)+3;if(w>C||h>C)continue;
   const m=new Uint8Array(w*h);for(const t of Q){const c=t.map(p=>[p[0]/CELL+1.5,p[1]/CELL+1.5]);const a=Math.max(0,Math.floor(Math.min(...c.map(p=>p[0])))),b=Math.min(w-1,Math.floor(Math.max(...c.map(p=>p[0])))),d=Math.max(0,Math.floor(Math.min(...c.map(p=>p[1])))),e=Math.min(h-1,Math.floor(Math.max(...c.map(p=>p[1]))));
     for(let y=d;y<=e;y++)for(let x=a;x<=b;x++){if(m[y*w+x])continue;// cell against triangle (separating axes)
      let sep=false;for(let k=0;k<3&&!sep;k++){const A=c[k],B=c[(k+1)%3],nx=-(B[1]-A[1]),ny=B[0]-A[0];const pt=c.map(p=>p[0]*nx+p[1]*ny),bx=[[x,y],[x+1,y],[x,y+1],[x+1,y+1]].map(p=>p[0]*nx+p[1]*ny);if(Math.max(...pt)<Math.min(...bx)-1e-9||Math.max(...bx)<Math.min(...pt)-1e-9)sep=true}if(!sep)m[y*w+x]=1}}
   const M=[];for(let y=0;y<h;y++)for(let x=0;x<w;x++){let on=0;for(let j=-1;j<=1&&!on;j++)for(let i=-1;i<=1;i++){const X=x+i,Y=y+j;if(X>=0&&Y>=0&&X<w&&Y<h&&m[Y*w+X]){on=1;break}}if(on)M.push([x,y])}
   tries.push({Q,w,h,M,rot})}
  if(!tries.length)return null;let best=null;
  for(const T of tries){const off=T.M.map(p=>p[1]*C+p[0]);
   out:for(let y=0;y+T.h<=C;y++){if(best&&y>=best.y)break;for(let x=0;x+T.w<=C;x++){const o=y*C+x;let ok=true;for(let k=0;k<off.length;k++)if(occ[o+off[k]]){ok=false;break}if(ok){if(!best||y<best.y)best={T,x,y};break out}}}}
  if(!best)return null;for(const p of best.T.M)occ[(best.y+p[1])*C+best.x+p[0]]=1;
  pl[it.i]=best.T.Q.map(t=>t.map(p=>[(p[0]+(best.x+1.5)*CELL)/N,(p[1]+(best.y+1.5)*CELL)/N]))}
 return pl}
const area=charts.reduce((q,L)=>q+project(L).reduce((r,t)=>r+Math.abs((t[1][0]-t[0][0])*(t[2][1]-t[0][1])-(t[2][0]-t[0][0])*(t[1][1]-t[0][1]))/2,0),0);
let s=Math.sqrt(0.72*N*N/area),pl=null;while(!(pl=packAll(s)))s*=0.96;
console.log('texels per unit',s.toFixed(0),'filled',(area*s*s/N/N*100).toFixed(0)+'%');
charts.forEach((L,c)=>L.forEach((i,k)=>{tris[i].uv=pl[c][k];tris[i].c=c}));
// Far model: every triangle gets one fixed point, the nearest of the near figure
const far=[];
g.lods.slice(1).forEach((l,li)=>{for(const s2 of l.secs){if(KEEP.test(s2.mat))continue;const T=[];for(const t of s2.T){const v=t.map(i=>s2.V[i]),m=[0,1,2].map(k=>(v[0].p[k]+v[1].p[k]+v[2].p[k])/3),n=norm([0,1,2].map(k=>v[0].n[k]+v[1].n[k]+v[2].n[k]));let b=1e9,bt=null;for(const q of tris){if(q.a<1e-9)continue;const c=[0,1,2].map(k=>(q.v[0].p[k]+q.v[1].p[k]+q.v[2].p[k])/3);const d=len(sub(c,m))*(1.6-dot(n,q.n));if(d<b){b=d;bt=q}}
   T.push({t,uv:[0,1].map(k=>(bt.uv[0][k]+bt.uv[1][k]+bt.uv[2][k])/3)})}far.push({lod:li+1,s:s2,T})}});
// Files: data for the game
const parts=[];const q16=x=>Math.max(0,Math.min(65535,Math.round(x*65535)));
function section(lod,s,list){const map=new Map(),V=[],I=[];for(const t of list)for(let k=0;k<3;k++){const a=t.t[k],u=q16(t.uv[k][0]),v=q16(t.uv[k][1]),key=a+','+u+','+v;let i=map.get(key);if(i===undefined){i=V.length;map.set(key,i);V.push([a,u,v])}I.push(i)}
 if(V.length>65535)throw Error('too many points');const b=Buffer.alloc(24+V.length*6+I.length*2);b.writeUInt16LE(lod,0);b.writeUInt16LE(s.index,2);b.writeUInt32LE(s.vc,4);b.writeUInt32LE(s.ic,8);b.writeUInt32LE(s.sum,12);b.writeUInt32LE(V.length,16);b.writeUInt32LE(I.length,20);let o=24;for(const v of V)for(const x of v){b.writeUInt16LE(x,o);o+=2}for(const x of I){b.writeUInt16LE(x,o);o+=2}parts.push(b);return V.length}
let nv=0;for(const s2 of secs)nv+=section(0,s2,tris.filter(t=>t.s===s2));for(const f of far)nv+=section(f.lod,f.s,f.T.map(t=>({t:t.t,uv:[t.uv,t.uv,t.uv]})));
const head=Buffer.alloc(16);head.write('USA1',0);head.writeUInt32LE(parts.length,4);head.writeUInt32LE(Buffer.concat(parts).length+16,8);fs.mkdirSync((USM_ROOT+'work/suits/mods/suits/_base'),{recursive:true});fs.writeFileSync((USM_ROOT+'work/suits/mods/suits/_base/')+name+'.atlas',Buffer.concat([head,...parts]));
console.log('for the game',parts.length,'sections',nv,'points');
// Data for the painters
fs.writeFileSync(OUT+'atlas.json',JSON.stringify({name,size:N,triangles:tris.map(t=>({section:t.s.index,material:t.s.mat,chart:t.c,head:t.head,p:t.v.map(v=>v.p.map(x=>+x.toFixed(5))),n:t.v.map(v=>v.n.map(x=>+x.toFixed(4))),uv:t.uv.map(u=>u.map(x=>+x.toFixed(6))),old:t.v.map(v=>v.t.map(x=>+x.toFixed(5))),bones:t.v.map(v=>v.w.map(w=>[w[0],+w[1].toFixed(3)]))}))}));
const obj=[];let b=1;for(const s2 of secs){obj.push('g s'+s2.index+'_'+s2.mat.replace(/ /g,'_'));for(const t of tris.filter(t=>t.s===s2)){for(let k=0;k<3;k++)obj.push('v '+t.v[k].p.map(x=>x.toFixed(5)).join(' '),'vn '+t.v[k].n.map(x=>x.toFixed(4)).join(' '),'vt '+t.uv[k][0].toFixed(6)+' '+(1-t.uv[k][1]).toFixed(6));obj.push(`f ${b}/${b}/${b} ${b+1}/${b+1}/${b+1} ${b+2}/${b+2}/${b+2}`);b+=3}}
fs.writeFileSync(OUT+'atlas.obj',obj.join('\n'));
