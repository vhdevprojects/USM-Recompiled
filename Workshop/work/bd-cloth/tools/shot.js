'use strict';const USM_ROOT=require('../../../root.js');// Offline picture of a suit with battle damage: the pictures of a damage set read with the coordinates of the atlas and the arithmetic of ps_figure_torn (work\battledamage\tools\torn.hlsl), all openings fully open
// shot(id,{level,yaw,pitch,pose,w,h,ss,zoom,cx,cy,...}) -> {w,h,data}. mesh/tex: face below, skin: tones, headMax: highest level of the head, partsTorn: decoded parts_torn.dds
const fs=require('fs'),LK=require('../../wardrobe2/tools/look.js'),{R,L,Q,SUITS}=LK,read=require('../../wardrobe2/tools/read.js'),{smp,game}=R;
const MAPS=require('../../damage/draft/tools/tears.js').MAPS,W0=(USM_ROOT+'work/'),OWN=W0+'bd-cloth/out/mods/suits/',BD=W0+'battledamage/out/mods/suits/_base/damage_cloth/';
const N=2048,LENS={x:900,y:1757,k:1690,u:-.0845,v:.7165},lensUV=p=>{const[u,v]=MAPS.head(p)||[0,.7];return[(LENS.x+(u-LENS.u)*LENS.k)/N,(LENS.y+(LENS.v-v)*LENS.k)/N]};
const LG=[-.45,.62,.64],lp=(a,b,t)=>a+(b-a)*t,mx=(a,b,t)=>[lp(a[0],b[0],t),lp(a[1],b[1],t),lp(a[2],b[2],t)],sat=x=>x<0?0:x>1?1:x,sst=(a,b,x)=>{x=sat((x-a)/(b-a));return x*x*(3-2*x)},fr=x=>x-Math.floor(x);
function bc4(f){const b=fs.readFileSync(f),h=b.readUInt32LE(12),w=b.readUInt32LE(16),d=new Uint8Array(w*h);let o=128;for(let y=0;y<h;y+=4)for(let x=0;x<w;x+=4,o+=8){const a=b[o],c=b[o+1],p=[a,c];if(a>c)for(let i=1;i<7;i++)p.push(((7-i)*a+i*c)/7);else{for(let i=1;i<5;i++)p.push(((5-i)*a+i*c)/5);p.push(0,255)}const lo=b.readUIntLE(o+2,3),hi=b.readUIntLE(o+5,3);for(let k=0;k<16;k++){const v=(k<8?lo>>(3*k):hi>>(3*(k-8)))&7;d[(y+(k>>2))*w+x+(k&3)]=p[v]}}return{w,h,data:d}}
const s1=(t,u,v)=>{const x=Math.min(t.w-1.001,Math.max(0,u*t.w-.5)),y=Math.min(t.h-1.001,Math.max(0,v*t.h-.5)),i=x|0,j=y|0,f=x-i,g=y-j,d=t.data,k=j*t.w+i;return((d[k]*(1-f)+d[k+1]*f)*(1-g)+(d[k+t.w]*(1-f)+d[k+t.w+1]*f)*g)/255};
const s4=(t,u,v)=>{const r=smp(t,u,v);return[r[0]/255,r[1]/255,r[2]/255,r[3]]};
const argb=f=>{const b=fs.readFileSync(f),h=b.readUInt32LE(12),w=b.readUInt32LE(16),d=new Uint8Array(w*h*4);for(let i=0;i<w*h;i++){const o=128+i*4;d[i*4]=b[o+2];d[i*4+1]=b[o+1];d[i*4+2]=b[o];d[i*4+3]=b[o+3]}return{w,h,data:d}};
const dd=f=>L.decodeDDS(fs.readFileSync(f)),SETS={};
// a set: list of folders, the first one that has the file
const set=dirs=>SETS[dirs]=SETS[dirs]||(()=>{const p=n=>[...dirs,BD].map(d=>d+n).find(f=>fs.existsSync(f));return{hole:[1,2,3].map(i=>bc4(p('hole'+i+'.dds'))),skin:bc4(p('skin.dds')),grow:argb(p('grow.dds')),top:[2,3].map(i=>dd(p('top'+i+'.dds')))}})();
const partSet=d=>SETS['P'+d]=SETS['P'+d]||{hole:[1,2,3].map(i=>bc4(d+'parts_hole'+i+'.dds')),skin:bc4(d+'parts_skin.dds'),grow:argb(d+'parts_grow.dds'),top:[2,3].map(i=>dd(d+'parts_top'+i+'.dds'))};
const small=t=>{const w=t.w>>4,h=t.h>>4,d=new Uint8Array(w*h*4);for(let y=0;y<h;y++)for(let x=0;x<w;x++)for(let c=0;c<4;c++){let s=0;for(let j=0;j<16;j++)for(let i=0;i<16;i++)s+=t.data[((y*16+j)*t.w+x*16+i)*4+c];d[(y*w+x)*4+c]=s/256}return{w,h,data:d}};
const hex=s=>[0,2,4].map(i=>parseInt(s.substr(i,2),16)/255),PETER=['cc9d7a','8c625a','5c3336','34181a'];
const FACES={},faceOf=(mesh,tex)=>FACES[mesh+tex]=FACES[mesh+tex]||{P:read(mesh).P.filter(p=>p.l&1),tex:(t=>{for(let i=0;i<t.data.length;i++)t.data[i]=i%4<3?Math.min(255,t.data[i]/.706):255;return t})(dd(tex))};
const CACHE=new Map();
function model(id,o){const key=id+'|'+(o.mesh||'')+(o.tex||'');if(CACHE.has(key))return CACHE.get(key);if(CACHE.size>3)CACHE.clear();const log=console.log;console.log=()=>{};
 const x=LK.load(id);console.log=log;const a=x.m,P=[...a.P],Nn=[...a.N],W=[...a.W],tris=a.tris.slice(),cuv=[...x.o.cuv],secs=a.secs.slice();let n=a.n;const bodySecs=x.nsec,face=secs.length;
 const lens=i=>i<bodySecs&&/^eye/.test(secs[i].mat);
 const F=faceOf(o.mesh||BD+'face.mesh',o.tex||BD+'face.dds');for(const p of F.P){for(let i=0;i<p.I.length;i+=3){const t=p.I.slice(i,i+3);tris.push([...t.map(v=>v+n),face]);cuv.push(...t.flatMap(v=>p.V[v].t))}for(const v of p.V){P.push(...v.p);Nn.push(...v.n);W.push(v.w)}n+=p.V.length}
 secs.push({mat:'under'});const N2=require('../../suitart/kernel/mesh.js').load(...Q.FG.FIG.spider).bones,bones=a.bones.map(p=>({name:N2.reduce((s,b)=>Math.hypot(...b.pos.map((v,k)=>v-p[k]))<Math.hypot(...s.pos.map((v,k)=>v-p[k]))?b:s).name,pos:p}));
 const lowc={},m={...a,n,P:Float32Array.from(P),N:Float32Array.from(Nn),W,tris,cuv:Float32Array.from(cuv),secs,bones,fig:x.fig,face,lens,bodySecs,tex:i=>i===face?F.tex:x.o.tex(i),low:i=>lowc[i]=lowc[i]||small(x.o.tex(i)),shade:i=>i===face?'mask':x.o.shade(secs[i])};
 const cu=__dirname+'/uv/'+id+'_uv.json';if(fs.existsSync(cu))m.spots=JSON.parse(fs.readFileSync(cu));m.lens=(i,ti)=>m.spots&&ti<m.spots.length?m.spots[ti].eye:lens(i);CACHE.set(key,m);return m}
function shot(id,o){const M=model(id,o),lv=o.level||0,hm=Math.min(lv,o.headMax===undefined?3:o.headMax),dmg=OWN+'spider/'+id+'/damage/',S1=set(o.sets||[dmg]),SP=o.partsTorn!==false&&fs.existsSync(dmg+'parts_hole1.dds')?partSet(dmg):null,ss=o.ss||2,W=o.w*ss,H=o.h*ss,q=o.anim?Q.posed(M,o.anim[0],o.anim[1]):R.pose(M,o.pose===undefined?58:o.pose);if(o.anim)o={...o,...Q.fit(M,q,o.yaw,o.pitch||0,o.w,o.h,.04)};
 const zoom=o.zoom*H,cx=o.cx||0,cy=o.cy||0,ya=(o.yaw||0)*Math.PI/180,pi=(o.pitch||0)*Math.PI/180,cY=Math.cos(ya),sY=Math.sin(ya),cP=Math.cos(pi),sP=Math.sin(pi),n=M.n,S=new Float32Array(n*3),NV=new Float32Array(n*3),V=(x,y,z)=>{const a=-(cY*x-sY*z),c=sY*x+cY*z;return[a,cP*y-sP*c,sP*y+cP*c]};
 for(let v=0;v<n;v++){const p=V(q.P[v*3],q.P[v*3+1]-cy,q.P[v*3+2]);S[v*3]=W/2+(p[0]-cx)*zoom;S[v*3+1]=H/2-p[1]*zoom;S[v*3+2]=p[2];NV.set(V(q.N[v*3],q.N[v*3+1],q.N[v*3+2]),v*3)}
 const Z=new Float32Array(W*H).fill(-1e9),TI=new Int32Array(W*H).fill(-1),BA=new Float32Array(W*H*2),px=1/zoom*.9,tone=(o.skin||PETER).map(hex),lineW=Math.max(.0014,px*.95),wideAt=(u,v)=>s4(S0.grow,u,v)[3];
 let S0=S1;const cv=M.cuv,uvOf=(ti,A,B,g)=>[A*cv[ti*6]+B*cv[ti*6+2]+g*cv[ti*6+4],A*cv[ti*6+1]+B*cv[ti*6+3]+g*cv[ti*6+5]],spotOf=(ti,A,B,g,sec,p)=>M.spots&&ti<M.spots.length?[0,1].map(k=>{const q=M.spots[ti].uv;return A*q[0][k]+B*q[1][k]+g*q[2][k]}):M.lens(sec)?lensUV(p):uvOf(ti,A,B,g);
 const dist=(u,v,l0)=>{let d=1e9,third=1e9;for(let l=1;l<=l0;l++){let x=(s1(S0.hole[l-1],u,v)-.5)*.04;if(l<l0)x+=.04;if(l===3)third=x;d=Math.min(d,x)}return[d,third]};
 const topOf=(u,v,l0)=>{if(l0<2)return null;const t=s4(S0.top[l0-2],u,v);return t[1]>.5?t:null};
 const pos=(t,A,B,g)=>[0,1,2].map(k=>A*M.P[t[0]*3+k]+B*M.P[t[1]*3+k]+g*M.P[t[2]*3+k]);
 M.tris.forEach((t,ti)=>{const under=t[3]===M.face,body=t[3]<M.bodySecs;if(under&&!(hm>2||o.bare))return;if(o.bare&&!under&&t.slice(0,3).every(v=>M.P[v*3+1]>.5))return;const[a,b,c]=t.map(v=>v*3),x0=S[a],y0=S[a+1],x1=S[b],y1=S[b+1],x2=S[c],y2=S[c+1],d=(x1-x0)*(y2-y0)-(x2-x0)*(y1-y0);if(Math.abs(d)<1e-6)return;
  const part=!body&&!under&&SP&&lv;S0=part?SP:S1;const opens=body&&hm>2&&t.slice(0,3).some(v=>M.P[v*3+1]>.47);
  for(let y=Math.max(0,Math.ceil(Math.min(y0,y1,y2)-.5));y<Math.min(H,Math.max(y0,y1,y2)+.5);y++)for(let x=Math.max(0,Math.ceil(Math.min(x0,x1,x2)-.5));x<Math.min(W,Math.max(x0,x1,x2)+.5);x++){const X=x+.5,Y=y+.5,B=((X-x0)*(y2-y0)-(x2-x0)*(Y-y0))/d,g=((x1-x0)*(Y-y0)-(X-x0)*(y1-y0))/d,A=1-B-g;if(A<-1e-5||B<-1e-5||g<-1e-5)continue;
   const z=A*S[a+2]+B*S[b+2]+g*S[c+2],i=y*W+x;if(z<=Z[i])continue;
   if(opens){const p=pos(t,A,B,g);if(p[1]>.49){const[u,v]=spotOf(ti,A,B,g,t[3],p),w=wideAt(u,v),un=-(dist(u,v,3)[1]+lineW*(.55+.9*w)+.0012*w),tp=topOf(u,v,3),k=tp?Math.round(tp[0]*5):3;if(!(tp&&(k<2||k>4))&&un>0)continue}}
   Z[i]=z;TI[i]=ti;BA[i*2]=B;BA[i*2+1]=g}});
 const C=new Uint8ClampedArray(W*H*4),G=new Uint8Array(W*H),bg=o.bg||[232,228,220];
 for(let i=0;i<W*H;i++){const ti=TI[i];C[i*4+3]=255;if(ti<0){C[i*4]=bg[0];C[i*4+1]=bg[1];C[i*4+2]=bg[2];continue}
  const t=M.tris[ti],sec=t[3],B=BA[i*2],g=BA[i*2+1],A=1-B-g,[a,b,c]=t.map(v=>v*3),uv=uvOf(ti,A,B,g),nn=[0,1,2].map(k=>A*NV[a+k]+B*NV[b+k]+g*NV[c+k]),nl=Math.hypot(...nn)||1;
  const x0=S[a],y0=S[a+1],x1=S[b],y1=S[b+1],x2=S[c],y2=S[c+1],D=(x1-x0)*(y2-y0)-(x2-x0)*(y1-y0),back=(D<0)===BACK,k=smp(M.tex(sec),...uv);let shade=M.shade(sec),col=[k[0],k[1],k[2]],al=k[3];const under=sec===M.face,body=sec<M.bodySecs;G[i]=under?2:1;const part=!body&&!under&&SP&&lv;S0=part?SP:S1;
  if((body||part)&&lv){const p=pos(t,A,B,g),head=p[1]>.49,l0=head?hm:lv;if(back&&hm>2&&head){C[i*4]=15;C[i*4+1]=13;C[i*4+2]=19;continue}
   if(l0){const at=(dx,dy)=>{const X=(i%W)+.5+dx,Y=(i/W|0)+.5+dy,b1=((X-x0)*(y2-y0)-(x2-x0)*(Y-y0))/D,g1=((x1-x0)*(Y-y0)-(X-x0)*(y1-y0))/D,p1=pos(t,1-b1-g1,b1,g1),s=spotOf(ti,1-b1-g1,b1,g1,sec,p1);return[p1,s,dist(s[0],s[1],l0)[0]]},e0=at(0,0);
    if(e0[2]<.0199||topOf(...e0[1],l0)){const e1=at(1,0),e2=at(0,1),d=e0[2],r=torn(d,{ex:e1[0].map((x,j)=>x-p[j]),ey:e2[0].map((x,j)=>x-p[j]),dx:e1[2]-d,dy:e2[2]-d,u:e0[1][0],v:e0[1][1],p,head,lens:M.lens(sec,ti),part,col,lv:l0,low:()=>smp(M.low(sec),...uv)});if(r){col=r.c;if(r.p>.5){al=1;shade='mask'}}}}}
  const r=game([...col,al],nn[0]/nl,nn[1]/nl,nn[2]/nl,LG,shade);C[i*4]=r[0];C[i*4+1]=r[1];C[i*4+2]=r[2]}
 function torn(d,q){const wide=wideAt(q.u,q.v),cr=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],ac=cr(q.ex,q.ey),r1=cr(q.ey,ac),r2=cr(ac,q.ex),L2=Math.max(ac[0]**2+ac[1]**2+ac[2]**2,1e-24);let sl=[0,1,2].map(j=>(q.dx*r1[j]+q.dy*r2[j])/L2);const ln=Math.max(Math.hypot(...sl),.3);sl=sl.map(x=>x/ln);
  const aa=Math.min(px*1.5,Math.max(px*.25,(Math.abs(q.dx)+Math.abs(q.dy))*.7)),ii=lineW*(.55+.9*wide),io=lineW*(.35+.75*wide),la=sl[0]*-.5+sl[1]*.86,f=q.low();let cl=[f[0]/255,f[1]/255,f[2]/255];if(o.lift)cl=o.lift(cl);
  const tp=topOf(q.u,q.v,q.lv),kind=tp?Math.round(tp[0]*5):-1;let paint=[0,0,0],pt=0,sh=1;
  const rim=.0026*Math.max(0,wide*1.7-.62);if(!q.lens){const k=(1-sst(io+rim-aa,io+rim+aa,d))*(rim>.0002);paint=mx(paint,o.rim?o.rim(cl,la):cl.map(x=>sat(x*(la>0?1.12:.66))),k);pt=Math.max(pt,k)}
  const ink=1-sst(io-aa,io+aa,d);paint=mx(paint,[.02,.02,.02],ink);pt=Math.max(pt,ink);
  const ins=1-sst(-ii-aa,-ii+aa,d);if(ins>0){const m=s1(S0.skin,q.u,q.v),[lit,dark,deep,pen]=tone,size=q.lv>2?1:q.lv>1?.75:.45,at=(q.p[0]*.8+q.p[1]*.6+q.p[2]*.5)/.0046,saw=(1-Math.abs(fr(at)-.5)*2)*(.2+1.2*fr(Math.abs(Math.sin(Math.floor(at)*12.99)*43758.5)))*sst(.45,.7,fr(wide*3.7)),re=.0072*size*(.55+.9*wide+saw)*Math.max(0,la);
   let is=sst(-re-aa,-re+aa,d);if(q.head&&q.lv<3)is*=.6;let s=mx(dark,lit,sst(.6,.9,m));s=mx(s,m<.75?deep:dark,is);s=mx(pen,s,sst(.1,.42,m));const ed=.0085*size*wide*Math.max(0,-(sl[0]*-.54+sl[1]*.84))+.0004;s=mx(s,mx(cl,[.98,.77,.69],.3),sst(-ii-ed-aa,-ii-ed+aa,d));paint=mx(paint,s,ins);pt=Math.max(pt,ins)}
  if(tp){if(kind===4){if(d<0)paint=mx(paint,tone[2],ins);else sh=.3}else{let c=kind===2?tone[1].map((x,j)=>x*[.87,.67,.6][j]):kind===3?mx(q.col.map(x=>x/255),[.62,.557,.502],.42):kind===5?[.98,.98,.98]:cl.map(x=>x*tp[3]);if(tp[3]<.12&&kind!==2&&kind!==3)c=[.02,.02,.02];paint=c;pt=1}}
  return pt>0||sh<1?{c:q.col.map((x,j)=>lp(x*sh,paint[j]*255,pt)),p:pt}:null}
 const r=Math.max(1,Math.round(ss*(o.line||1.2)*o.h/900)),K=Uint8ClampedArray.from(C);for(let y=r;y<H-r;y++)for(let x=r;x<W-r;x++){const i=y*W+x;let e=0;for(const j of[i-r,i+r,i-r*W,i+r*W])if(Z[j]-Z[i]>(G[i]===2&&G[j]===2?.035:.03)||Z[j]>-1e8&&Z[i]<-1e8)e=1;if(e)K[i*4]=K[i*4+1]=K[i*4+2]=8}
 const out=new Uint8Array(o.w*o.h*4);for(let y=0;y<o.h;y++)for(let x=0;x<o.w;x++)for(let c=0;c<4;c++){let s=0;for(let j=0;j<ss;j++)for(let i=0;i<ss;i++)s+=K[((y*ss+j)*W+x*ss+i)*4+c];out[(y*o.w+x)*4+c]=s/ss/ss}return{w:o.w,h:o.h,data:out}}
const BACK=(()=>{const m=LK.load('original').m;let s=0;for(let i=0;i<500;i++){const[a,b,c]=m.tris[i].map(v=>v*3),P=m.P,e=[0,1,2].map(k=>P[b+k]-P[a+k]),f=[0,1,2].map(k=>P[c+k]-P[a+k]);s+=(e[1]*f[2]-e[2]*f[1])*m.N[a]+(e[2]*f[0]-e[0]*f[2])*m.N[a+1]+(e[0]*f[1]-e[1]*f[0])*m.N[a+2]}return s>0})();
module.exports={shot,R,L,Q,LK,model,bc4,argb,s1,s4,dd,lensUV,SUITS,OWN,BD,W0,hex,small,read};
