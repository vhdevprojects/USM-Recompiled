'use strict';const USM_ROOT=require('../../../../root.js');
// Clothes for a figure: geometry with weights of the skeleton, file parts.mesh (format: see suits.cpp, parts_t).
// const P=require('./parts.js'),g=P.garment('spider'); g.shell(...); g.skirt(...); g.dome(...); g.write(folder)
const fs=require('fs'),FG=require((USM_ROOT+'work/suits/tools/basefigure.js')),M=require((USM_ROOT+'work/suits/tools/paintkit.js'));
const BASE=(USM_ROOT+'test-game/mods/suits/_base/'),MAXB=20;
const add=(a,b,k=1)=>[a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k],sub=(a,b)=>add(a,b,-1),dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],len=a=>Math.hypot(...a),norm=a=>{const l=len(a)||1;return[a[0]/l,a[1]/l,a[2]/l]};
const top4=W=>{const l=[...W].filter(x=>x[1]>.004).sort((a,b)=>b[1]-a[1]).slice(0,4),s=l.reduce((q,x)=>q+x[1],0);return l.map(x=>[x[0],x[1]/s])};
const mix=list=>{const m=new Map();let s=0;for(const[w,k]of list)for(const[b,x]of w){m.set(b,(m.get(b)||0)+x*k);s+=x*k}for(const[b,x]of m)m.set(b,x/s);return top4(m)};
// Atlas of the game (indices the covers are cut from)
function atlasFile(f){const b=fs.readFileSync(BASE+f+'.atlas'),out=[];let o=16;for(let i=0;i<b.readUInt32LE(4);i++){const s={lod:b.readUInt16LE(o),sec:b.readUInt16LE(o+2),nv:b.readUInt32LE(o+16),ni:b.readUInt32LE(o+20)};o+=24;s.old=[];for(let v=0;v<s.nv;v++)s.old.push(b.readUInt16LE(o+v*6));o+=s.nv*6;s.idx=[];for(let k=0;k<s.ni;k++)s.idx.push(b.readUInt16LE(o+k*2));o+=s.ni*2;out.push(s)}return out}
function garment(fig){
 const g=FG.load(fig),key=p=>p.map(x=>Math.round(x*4000)).join(),B={V:[],T:[]},map=new Map();
 for(const s of g.lods[0].secs)for(const t of s.T){const q=t.map(i=>{const v=s.V[i],k=key(v.p);let n=map.get(k);if(n===undefined){n=B.V.length;map.set(k,n);B.V.push({p:v.p,w:v.w,n:[0,0,0]})}for(let c=0;c<3;c++)B.V[n].n[c]+=v.n[c];return n});if(new Set(q).size===3)B.T.push(q)}
 for(const v of B.V)v.n=norm(v.n);
 let sign=0;for(const t of B.T){const[a,b,c]=t.map(i=>B.V[i]);sign+=Math.sign(dot(cross(sub(b.p,a.p),sub(c.p,a.p)),a.n))}sign=Math.sign(sign);
 const parts=[],covered=new Set();
 const near=(p,sig,ok)=>{const l=[];for(const v of B.V){if(ok&&!ok(v))continue;l.push([Math.hypot(v.p[0]-p[0],v.p[1]-p[1],v.p[2]-p[2]),v])}l.sort((a,b)=>a[0]-b[0]);const m=l[0][0];return mix(l.slice(0,40).map(([d,v])=>[v.w,Math.exp(-(((d-m)/sig)**2))]))};
 const normals=P=>{const N=new Map(),k=P.V.map(v=>key(v.p)+'|'+v.g);for(const t of P.T){const[a,b,c]=t.map(i=>P.V[i].p),n=cross(sub(b,a),sub(c,a));for(const i of t){let q=N.get(k[i]);if(!q)N.set(k[i],q=[0,0,0]);for(let c2=0;c2<3;c2++)q[c2]+=n[c2]*sign}}P.V.forEach((v,i)=>v.n=norm(N.get(k[i])||[0,1,0]))};
 const G={g,B,parts,covered,sign,
 // Clothing close to the body: the skin inside "where" moved outwards by "gap" and smoothed. The edge is turned in.
 shell({name,layer,where,gap=.016,smooth=12,margin=.035,thick=.014,cover=true}){
  const inside=B.V.map(v=>where(v)),T=B.T.filter(t=>t.every(i=>inside[i])),used=new Set(T.flat()),nb=new Map();for(const i of used)nb.set(i,new Set());
  const edge=new Map();for(const t of T)for(let e=0;e<3;e++){const a=t[e],b=t[(e+1)%3];nb.get(a).add(b);nb.get(b).add(a);const q=Math.min(a,b)+','+Math.max(a,b);if(!edge.has(q))edge.set(q,[]);edge.get(q).push([a,b])}
  const rim=[...edge.values()].filter(l=>l.length===1).map(l=>l[0]),rimV=new Set(rim.flat());
  let S=new Map([...used].map(i=>[i,B.V[i].p])),W=new Map([...used].map(i=>[i,B.V[i].w]));
  for(let r=0;r<smooth;r++){const Q=new Map();for(const i of used){const l=[...nb.get(i)].filter(j=>!rimV.has(i)||rimV.has(j));let s=[0,0,0];for(const j of l)s=add(s,S.get(j),1/l.length);Q.set(i,l.length?add(S.get(i).map(x=>x*.45),s,.55):S.get(i))}S=Q}
  for(let r=0;r<2;r++)W=new Map([...used].map(i=>[i,mix([[W.get(i),1],...[...nb.get(i)].map(j=>[W.get(j),.6/nb.get(i).size])])]));
  const P={name,layer,V:[],T:[]},id=new Map();for(const i of used){id.set(i,P.V.length);P.V.push({p:S.get(i),w:W.get(i),b:i,g:'o'})}
  for(const t of T)P.T.push(t.map(i=>id.get(i)));normals(P);
  for(const v of P.V){const h=dot(sub(v.p,B.V[v.b].p),v.n);if(h<gap)v.p=add(v.p,v.n,gap-h)}
  const lip=new Map();for(const i of rimV){const v=P.V[id.get(i)];lip.set('i'+i,P.V.length);P.V.push({p:add(v.p,v.n,-gap-thick),w:v.w,g:'l'});lip.set('o'+i,P.V.length);P.V.push({p:v.p,w:v.w,g:'l'})}
  for(const[a,b]of rim)P.T.push([lip.get('o'+a),lip.get('i'+b),lip.get('o'+b)],[lip.get('o'+a),lip.get('i'+a),lip.get('i'+b)]);
  normals(P);parts.push(P);
  if(cover){const R=[...rimV].map(i=>B.V[i].p);for(const i of used){const p=B.V[i].p;if(R.every(q=>Math.hypot(p[0]-q[0],p[1]-q[1],p[2]-q[2])>margin))covered.add(i)}}return P},
 // Sheet over a grid (row r, closed ring of columns c). Both sides and a border get drawn; cut = no cloth in this cell
 sheet({name,layer,rows,cols,at,inward}){
  const P={name,layer,V:[],T:[],grid:1},Q=[];for(let r=0;r<rows;r++)for(let c=0;c<cols;c++)Q.push(at(r,c));
  const cell=(r,c)=>r>=0&&r<rows-1&&!Q[r*cols+(c+cols)%cols].cut,id=new Map();
  const v=(r,c,s)=>{c=(c+cols)%cols;const k=r+','+c+','+s;if(!id.has(k)){id.set(k,P.V.length);const a=Q[r*cols+c];P.V.push({p:s[0]==='o'?a.p:inward(r,c),w:a.w,g:s})}return id.get(k)};
  const quad=(a,b,c,d)=>P.T.push([a,b,c],[a,c,d]);
  for(let r=0;r<rows-1;r++)for(let c=0;c<cols;c++){if(!cell(r,c))continue;
   quad(v(r,c,'o'),v(r+1,c,'o'),v(r+1,c+1,'o'),v(r,c+1,'o'));quad(v(r,c,'i'),v(r,c+1,'i'),v(r+1,c+1,'i'),v(r+1,c,'i'));
   const wall=(a,b,k)=>quad(v(...a,'o'+k),v(...b,'o'+k),v(...b,'i'+k),v(...a,'i'+k));
   if(!cell(r-1,c)&&r>0)wall([r,c],[r,c+1],'t');if(!cell(r+1,c))wall([r+1,c+1],[r+1,c],'b');if(!cell(r,c-1))wall([r+1,c],[r,c],'l');if(!cell(r,c+1))wall([r,c+1],[r+1,c+1],'r')}
  if(sign<0)P.T=P.T.map(t=>[t[0],t[2],t[1]]);normals(P);parts.push(P);return P},
 // Outermost skin along a ray
 ray(o,d,ok){let best=0;for(const t of B.T){const a=B.V[t[0]],b=B.V[t[1]],c=B.V[t[2]];if(ok&&!(ok(a)&&ok(b)&&ok(c)))continue;const e=sub(b.p,a.p),f=sub(c.p,a.p),h=cross(d,f),q=dot(e,h);if(Math.abs(q)<1e-12)continue;const s=sub(o,a.p),u=dot(s,h)/q;if(u<0||u>1)continue;const k=cross(s,e),w=dot(d,k)/q;if(w<0||u+w>1)continue;const x=dot(f,k)/q;if(x>best)best=x}return best},
 // Tube around the vertical axis from y0 down to y1. open(y): half width of the slit in front (radians)
 skirt({name,layer,y0,y1,rows=20,cols=56,gap=.022,flare=0,open=()=>0,back=()=>0,thick=.012,sigma=.07,ok,soft=6,blend=5}){
  const R=[],Y=[],ang=(c,r)=>{const o=open(y0+(y1-y0)*r/(rows-1));return o+c/(cols-1)*(2*Math.PI-2*o)};for(let r=0;r<rows;r++){const y=y0+(y1-y0)*r/(rows-1);Y.push(y);R.push([...Array(cols)].map((_,c)=>this.ray([0,y,0],[Math.sin(ang(c,r)),0,Math.cos(ang(c,r))],ok)))}
  for(let r=1;r<rows;r++)for(let c=0;c<cols;c++)R[r][c]=Math.max(R[r][c],R[r-1][c]*.992);
  let S=R;for(let k=0;k<soft;k++)S=S.map((l,r)=>l.map((x,c)=>Math.max(R[r][c],(x*2+l[(c+1)%cols]+l[(c+cols-1)%cols]+S[Math.max(0,r-1)][c]+S[Math.min(rows-1,r+1)][c])/6)));
  const pt=(r,c,off)=>{const k=r/(rows-1),q=S[r][c]+off+flare*k*k;return[Math.sin(ang(c,r))*q,Y[r],Math.cos(ang(c,r))*q]};
  let W=[];for(let r=0;r<rows;r++)for(let c=0;c<cols;c++)W.push(near(pt(r,c,0),sigma,ok));
  for(let k=0;k<blend;k++)W=W.map((w,i)=>{const r=i/cols|0,c=i%cols,at=(y,x)=>W[Math.max(0,Math.min(rows-1,y))*cols+(x+cols)%cols];return mix([[w,2],[at(r-1,c),.6],[at(r+1,c),.6],[at(r,c-1),1],[at(r,c+1),1]])});
  return this.sheet({name,layer,rows,cols,at:(r,c)=>{const a=(ang(c+.5,r)+Math.PI)%(2*Math.PI)-Math.PI;return{p:pt(r,c,gap),w:W[r*cols+c],cut:c===cols-1||Math.PI-Math.abs(a)<back(Y[r])}},inward:(r,c)=>pt(r,c,gap-thick)})},
 // Cap or hood around the head: rays from "center", rows from the top to "down" (radians). hole(theta,phi) = free
 dome({name,layer,center,down,rows=20,cols=40,gap=.02,thick=.012,soft=8,ok,hole=()=>9,stiff,bone,sigma=.05,brim}){
  const dir=(r,c)=>{const p=Math.max(.02,r/(rows-1)*down),a=c/cols*2*Math.PI;return[Math.sin(p)*Math.sin(a),Math.cos(p),Math.sin(p)*Math.cos(a)]};
  const R=[...Array(rows)].map((_,r)=>[...Array(cols)].map((_,c)=>this.ray(center,dir(r,c),ok)));let S=R;for(let k=0;k<soft;k++)S=S.map((l,r)=>l.map((x,c)=>Math.max(R[r][c],(x*2+l[(c+1)%cols]+l[(c+cols-1)%cols]+S[Math.max(0,r-1)][r?c:(c+cols/2)%cols]+S[Math.min(rows-1,r+1)][c])/6)));
  const val=(r,c)=>hole(((c/cols%1)+1)%1*2*Math.PI,r/(rows-1)*down),free=(r,c)=>val(r+.5,c+.5)<1;
  const spot=(r,c)=>{if(r<1||r>rows-2)return[r,c];const n=[free(r,c),free(r-1,c),free(r,c-1),free(r-1,c-1)];if(!n.includes(true)||!n.includes(false))return[r,c];let x=r,y=c;for(let k=0;k<12;k++){const v=val(x,y)-1,a=(val(x+.05,y)-val(x-.05,y))*10,b=(val(x,y+.05)-val(x,y-.05))*10,l=a*a+b*b;if(l<1e-9||l>1e6)break;x-=v*a/l;y-=v*b/l}const d=Math.hypot(x-r,y-c);return d<1.2?[x,y]:[r,c]};
  const pt=(r0,c0,off)=>{const[r,c]=spot(r0,c0),a=Math.max(0,Math.min(rows-2,Math.floor(r))),b=Math.floor(c),u=r-a,w=c-b,C=x=>((x%cols)+cols)%cols,q=(S[a][C(b)]*(1-w)+S[a][C(b+1)]*w)*(1-u)+(S[a+1][C(b)]*(1-w)+S[a+1][C(b+1)]*w)*u;return add(center,dir(r,c),q+off+(brim?brim(r/(rows-1),c/cols*2*Math.PI):0))};
  let W=[];for(let r=0;r<rows;r++)for(let c=0;c<cols;c++)W.push(bone!==undefined?[[bone,1]]:near(pt(r,c,0),sigma,ok));if(bone===undefined)for(let k=0;k<4;k++)W=W.map((w,i)=>{const r=i/cols|0,c=i%cols,at=(y,x)=>W[Math.max(0,Math.min(rows-1,y))*cols+(x+cols)%cols];return mix([[w,2],[at(r-1,c),1],[at(r+1,c),1],[at(r,c-1),1],[at(r,c+1),1]])});
  // stiff: [bone, from, to] = fixed to this bone above the angle "from", soft below "to"
  if(stiff)W=W.map((w,i)=>{const p=(i/cols|0)/(rows-1)*down,k=Math.max(0,Math.min(1,(stiff[2]-p)/(stiff[2]-stiff[1])));return mix([[w,1-k],[[[stiff[0],1]],k]])});
  return this.sheet({name,layer,rows,cols,at:(r,c)=>({p:pt(r,c,gap),w:W[r*cols+c],cut:free(r,c)}),inward:(r,c)=>pt(r,c,gap-thick)})},
 // Skin that nobody can see under loose cloth
 hide(where){B.V.forEach((v,i)=>{if(where(v))covered.add(i)})},
 // Texture: every layer has a picture from the front and one from behind, side by side
 layout(size){const L=[...new Set(parts.map(p=>p.layer))].map(l=>{const v=parts.filter(p=>p.layer===l).flatMap(p=>p.V),a=[0,1].map(k=>Math.min(...v.map(x=>x.p[k]))-.01),b=[0,1].map(k=>Math.max(...v.map(x=>x.p[k]))+.01);return{l,a,w:b[0]-a[0],h:b[1]-a[1]}});const k=Math.min(...L.map(l=>size/2/l.w),size/L.reduce((q,l)=>q+l.h,0));const KW=this.scaleOf;if(KW){const f=Math.min(...L.map(l=>size/2/(l.w*(KW[l.l]||1))),size/L.reduce((q,l)=>q+l.h*(KW[l.l]||1),0));for(const l of L)l.q=f*(KW[l.l]||1)}let y=0;for(const l of L){l.k=KW?l.q:k;l.y=y;y+=l.h*l.k}return L},
 finish(size=1024){if(this.done)return this.done;const L=this.layout(size),out=[];
  for(const P of parts){const l=L.find(x=>x.l===P.layer),id=new Map(),V=[],T=[];for(const t of P.T){const n=t.reduce((s,i)=>s+P.V[i].n[2],0),back=n<0?1:0;T.push(t.map(i=>{const k=i+'|'+back;if(!id.has(k)){const v=P.V[i];id.set(k,V.length);V.push({...v,uv:[(back*size/2+(v.p[0]-l.a[0])*l.k)/size,(l.y+(l.h-(v.p[1]-l.a[1]))*l.k)/size]})}return id.get(k)}))}out.push({name:P.name,layer:P.layer,V,T})}
  return this.done={pieces:out,L,size}},
 // paint({x,y,back,layer,px}) -> [r,g,b,shade 0..255]
 texture(paint,size=1024){const{L}=this.finish(size),d=new Uint8Array(size*size*4),S=2;for(let y=0;y<size;y++){const l=L.find(l=>y<l.y+l.h*l.k)||L[L.length-1];for(let x=0;x<size;x++){const c=[0,0,0,0];for(let j=0;j<S;j++)for(let i=0;i<S;i++){const X=x+(i+.5)/S,Y=y+(j+.5)/S,back=X>=size/2?1:0,q=paint({x:l.a[0]+(X-back*size/2)/l.k,y:l.a[1]+l.h-(Y-l.y)/l.k,back,layer:l.l,px:1/l.k});for(let k=0;k<4;k++)c[k]+=q[k]/S/S}d.set(c,(y*size+x)*4)}}return{w:size,h:size,data:d}},
 // Index lists of the body without the covered skin, for every level
 covers(){if(!covered.size)return[];const set=new Set([...covered].map(i=>key(B.V[i].p))),pts=B.V.map((v,i)=>[v.p,covered.has(i)]),res=[];
  for(const s of atlasFile(fig)){if(s.lod&0x100||!s.ni)continue;const sec=g.lods[s.lod].secs[s.sec],hid=sec.V.map(v=>{if(s.lod===0)return set.has(key(v.p));let b=9,h=false;for(const[p,c]of pts){const d=(p[0]-v.p[0])**2+(p[1]-v.p[1])**2+(p[2]-v.p[2])**2;if(d<b){b=d;h=c}}return h}),I=[];for(let k=0;k<s.ni;k+=3){const t=s.idx.slice(k,k+3);if(!t.every(i=>hid[s.old[i]]))I.push(...t)}
   if(I.length===s.ni)continue;if(!I.length)I.push(s.idx[0],s.idx[0],s.idx[0]);res.push({lod:s.lod,sec:s.sec,nv:s.nv,I,from:s.ni})}return res},
 write(dir,{size=1024,levels=7}={}){const F=this.finish(size),pad=b=>b.length%4?Buffer.concat([b,Buffer.alloc(4-b.length%4)]):b,u16=a=>{const b=Buffer.alloc(a.length*2);a.forEach((x,i)=>b.writeUInt16LE(x,i*2));return pad(b)},u32=(...a)=>{const b=Buffer.alloc(a.length*4);a.forEach((x,i)=>b.writeUInt32LE(x>>>0,i*4));return b};
  const V=[],T=[];for(const p of F.pieces){const o=V.length;for(const v of p.V)V.push(v);for(const t of p.T){const q=t.map(i=>i+o);q.head=/^head_/.test(p.name);T.push(q)}}
  T.sort((a,b)=>a.head-b.head);const bins=[];for(const t of T){const b=new Set(t.flatMap(i=>V[i].w.map(w=>w[0])));let k=bins.find(k=>k.head===t.head&&new Set([...k.b,...b]).size<=MAXB);if(!k)bins.push(k={b:new Set(),T:[],head:t.head});for(const x of b)k.b.add(x);k.T.push(t)}
  if(bins.length>8)throw Error('too many sections: '+bins.length);
  const body=[];for(const k of bins){const B2=[...k.b].sort((a,b)=>a-b),id=new Map(),vs=[],I=[];for(const t of k.T)for(const i of t){if(!id.has(i)){id.set(i,vs.length);vs.push(i)}I.push(id.get(i))}if(vs.length>65535)throw Error('too many vertices');const vb=Buffer.alloc(vs.length*64);vs.forEach((i,n)=>{const v=V[i],f=(x,o)=>vb.writeFloatLE(x,n*64+o);v.p.forEach((x,c)=>f(x,c*4));v.n.forEach((x,c)=>f(x,12+c*4));f(v.uv[0],24);f(v.uv[1],28);for(let c=0;c<4;c++){f(v.w[c]?B2.indexOf(v.w[c][0]):0,32+c*4);f(v.w[c]?v.w[c][1]:0,48+c*4)}});body.push(u32(levels,B2.length,vs.length,I.length),u16(B2),vb,u16(I))}
  const C=this.covers();for(const c of C)body.push(u32(c.lod|c.sec<<16,c.nv,c.I.length,0),u16(c.I));const all=Buffer.concat(body),head=Buffer.alloc(16);head.write('USP1');head.writeUInt32LE(bins.length,4);head.writeUInt32LE(C.length,8);head.writeUInt32LE(all.length+16,12);fs.mkdirSync(dir,{recursive:true});fs.writeFileSync(dir+'/parts.mesh',Buffer.concat([head,all]));
  console.log(dir.split(/[\\/]/).pop(),'pieces',F.pieces.map(p=>p.name+':'+p.T.length).join(' '),'sections',bins.map((b,i)=>(b.head?'HEAD':'')+'#'+i+':'+b.b.size+'b/'+b.T.length+'t').join(' '),'covers',C.map(c=>c.lod+'.'+c.sec+':-'+(c.from-c.I.length)/3).join(' '),(all.length/1024|0)+' KB')}};
 return G}
module.exports={garment,M,FG,add,sub,dot,cross,norm,len,atlasFile};
