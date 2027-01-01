'use strict';const USM_ROOT=require('../../../../../root.js');
// Shared painter for the symbiotes of Venom and Carnage (used by suits/venom/<id>.paint.js and suits/carnage/<id>.paint.js).
// run(figure, design, outDir, size). Surface place q: see canon() in work/suits3/venom/tools/designs.js; s = arc around the body (0 = middle of the front), y = height (0 pelvis, 1 neck), both in units of the body height.
const fs=require('fs'),W=(USM_ROOT+'work/'),M=require(W+'suits/tools/paintkit.js'),{build}=require(W+'suitart/symbiote/suitindex/tools/layout.js'),V=require(W+'suitart/kernel/vec.js');
const {canon,hex,ns,fb,sm,mix,tip,hs,fr}=require(W+'suits3/venom/tools/designs.js');
const INK=[8,8,11],cl=(x,a=0,b=1)=>x<a?a:x>b?b:x,TINT=.706;
const half=(fill,o={})=>V.shape({sym:true,scale:.01,res:900,fill,...o});
const FC={};
function basefigure(f){if(FC[f])return FC[f];const F=build(f),A=M.atlas(f),key=p=>p.slice(0,3).map(x=>Math.round(x*2000)).join(),K=new Map;
 for(const s of F.secs)if(s.w)s.w.forEach((e,j)=>K.set(key(s.v[j]),e));
 const E=[...new Set(K.values())],go=(a,b,n)=>{for(const e of E)e[b]=e[a];for(let k=0;k<n;k++){for(const e of E){let q=e[b]*2,m=2;for(const o of e.nb){q+=o[b];m++}e.t=q/m}for(const e of E)e[b]=e.t}};go('c','f',1);go('c','b',4);
 const sd=k=>Math.sqrt(E.reduce((a,e)=>a+e[k]*e[k],0)/E.length),a=sd('f'),b=sd('b');for(const e of E){e.f=cl(e.f/a,-3,3);e.b=cl(e.b/b,-3,3)}
 for(const t of A.triangles)t.old=t.p.map(p=>{const e=K.get(key(p));return e?[e.f,e.b]:[0,0]});return FC[f]={F,A,cn:canon(F)}}
// fibre coordinate: v across the strands, l along them, m how strong
function fibre(q){const w=fb(q.x*5,q.y*5,q.z*5)+1.1*ns(q.x*2.2+4,q.y*2.2,q.z*2.2);
 if(q.head){const dy=q.hy-.02,a=Math.atan2(q.ax,Math.max(-.2,dy)+.03);return{v:a*4.6+w*.45,l:q.hz*9,m:sm(.03,.10,Math.hypot(q.ax,dy))*(1-.75*sm(.02,-.05,q.hy)*sm(0,.12,q.hz))}}
 if(q.arm>=0)return{v:q.ang/6.2832*15+w*1.3+q.arm*2.5,l:q.arm*5,m:1};
 if(q.leg>=0)return{v:Math.abs(q.ang)/6.2832*17+q.leg*1.1+w*1.4,l:q.leg*4,m:sm(.02,.3,q.leg)*sm(.06,.4,Math.abs(q.ang))*(q.leg>1.6?1-sm(-.45,-.75,q.ny):1)}/* strands fade on the sole, else they meet in a star */;
 const side=sm(.04,.22,Math.abs(q.nz));
 if(q.nz>0){const p=sm(.56,.62,q.y);return p>.5?{v:Math.atan2(q.y-.84,.66-q.ax)*7.5+w*1.1,l:q.ax*8,m:side*sm(.58,.66,q.y)}:{v:(q.y+q.ax*.55)*15+w*1.1,l:q.ax*9,m:side*sm(.05,.16,q.ax)*sm(.10,.26,q.y)*(1-sm(.52,.58,q.y))}}
 return{v:Math.atan2(q.ax+.02,q.y+.25)*11+w*1.2,l:q.y*6,m:side*sm(.03,.1,q.ax)*sm(0,.2,q.y)}}
function strokes(q,o){const{v,l,m}=fibre(q),id=Math.floor(v),e=Math.abs(fr(v)-.5)*2,g=ns(id*7.3+1,l*.8+id,2.2),n=fb(q.x*11,q.y*11,q.z*11);
 const d=q.head?.5+g*.9:q.b*.42+g*.55-q.ny*.35+(typeof o.more==='function'?o.more(q):o.more||0)-hs(id,3,1,2)*.35,w=q.head?.30*cl(d):.62*cl(d-.08);let k=w>.05?(1-sm(w,w+.12,e))*m:0;
 const fold=q.head?0:sm(1.35+n*.3,1.6+n*.3,q.f*.75+q.b*.45);k=Math.max(k,fold);
 const wl=.30*cl((q.head?.05:-q.b*.55)+ns(id*5.1+9,l*.7,7)*.8-.42),h=wl>.05?(1-sm(wl,wl+.14,1-e))*m:0;const L=q.sf*(o.lines===undefined?1:o.lines);return[k*L,h*(1-k)*q.sf]}
// design: base(q)->[colour,shade,light,shadow share]; border(q)->distance to a colour border (ink line, width edge); draw(q,c)->[r,g,b,a]|null over the skin; eyes(u,h,q)->[r,g,b,a]|null; claw, gum, teeth colours
// ragged edge along the strands: long tongues that run with the flow of the body; add it to the value that decides a border
function rag(q,k=1.7){const{v,l,m}=fibre(q),x=v*k+.35*ns(l*1.7,v*.4,4),i=Math.floor(x),f=1-Math.abs(fr(x)-.5)*2,t=.25+.75*hs(i,2,5,3);return(t*Math.pow(f,1.4)*(.65+.6*ns(i*3.1,l*1.5,8))-.22)*m*q.sf}
// fine living strands: thin threads beside each other, more of them near a colour border b
function threads(q,b){const{v,l,m}=fibre(q);let r=0;for(const[k,o]of[[2.6,0],[4.3,9]]){const x=v*k+.55*ns(l*1.6+o,v*.3,2),i=Math.floor(x),g=ns(i*5.7+o,l*1.1+i,3)+.75*(1-sm(0,.06,Math.abs(b)))-(q.fig==='carnage'?-.06:.12),w=.20*cl(g*1.3);if(w>.03)r=Math.max(r,1-sm(w,w+.22,Math.abs(fr(x)-.5)*2))}return r*m*q.sf}
let SOFT=.0016;const soft=(d,w)=>1-sm(w-SOFT,w+SOFT,Math.abs(d)),blend=(d,A,B)=>{const t=1-sm(-SOFT,SOFT,d);return A.map((x,i)=>typeof x==='number'?x+(B[i]-x)*t:mix(x,B[i],t))};
// design: base(q)->[colour,shade,light,shadow share]; border(q)->distance to a colour border (ink line, width edge); draw(q,c)->[r,g,b,a]|null over the skin; eyes(u,h,q)->[r,g,b,a]|null; claw; fine 0..1 = amount of thin strands
function skin(q,o){let[c,sh,hi,al]=o.base(q);const n=fb(q.x*9,q.y*9,q.z*9),b=o.border?o.border(q):9;
 c=mix(c,sh,.62*sm(-.20,-.42,q.ny*.55+q.nz*.12-n*.14-q.b*.06));
 const x=o.draw&&o.draw(q,c);let r;if(x)r=x;else{const[k,h]=strokes(q,o),g=h*(o.gleam===undefined?.35:o.gleam);c=mix(c,hi,g*.7);al=al+(.5-al)*g;const lum=(c[0]+c[1]+c[2])/765,t=q.head?0:threads(q,b)*(o.fine===undefined?.4:o.fine)*(q.fig==='carnage'?2.2:1);c=mix(c,lum<.16?hi:mix(sh,INK,.55),t*(lum<.16?.34:.8));r=[...mix(c,INK,k),al]}
 if(b<8){const k=soft(b,(o.edge||.006)*(1+.6*n));if(k>0)r=[...mix(r,INK,k),r[3]]}return r}
const half2=im=>{const n=im.w/2,o=new im.data.constructor(n*n*4),d=im.data;for(let y=0;y<n;y++)for(let x=0;x<n;x++)for(let k=0;k<4;k++){const q=(y*2*im.w+x*2)*4+k;o[(y*n+x)*4+k]=(d[q]+d[q+4]+d[q+im.w*4]+d[q+im.w*4+4]+2)>>2}return{...im,w:n,h:n,data:o}};
function run(fig,o,dir,N){const{F,A,cn}=basefigure(fig),SX=F.J['R UPPERARM'][0]*.98/F.J.NECK[1],ve=fig==='venom';SOFT=N>2048?.0011:.0017;dir=dir.replace(/\\/g,'/').replace(/\/?$/,'/');
 const put=(x,part)=>{const q=cn([...x.p,...x.n,0],0,part||(ve&&x.section===15?'claw':'skin'));q.f=x.old[0];q.b=x.old[1];q.s=q.ta*.26;q.sb=(Math.PI-q.ta)*.26;q.sf=q.head?1:q.arm>=0?sm(.0,.10,q.arm):q.leg<0&&q.y>.55?1-sm(SX-.09,SX-.005,q.ax):1;q.fig=fig;if(!part)q.head=x.head;return q};
 const eye=q=>(q.part==='eye'||q.head)&&q.fz>0?o.eyes(q.u,q.hy,q):null;
 const body=x=>{const q=put(x);if(q.part==='claw')return[...hex(o.claw),.35];return eye(q)||skin(q,o)};
 const ey=(x,clear)=>{const q=put(x,'eye'),e=eye(q);if(clear)return e?[e[0],e[1],e[2],1]:[...INK,0];q.head=true;const c=e||skin(q,o),k=e&&e[3]>.9?1:TINT;return[c[0]*k,c[1]*k,c[2]*k,1]};
 const bake=(a,fn,p)=>{const q=[];let k=0;const im=M.paint(a,x=>{const v=fn(x);q.push(v[3]);return v},p),al=M.paint(a,()=>{const v=q[k++]*255;return[v,v,v]},p);for(let i=0;i<im.w*im.h;i++)im.data[i*4+3]=al.data[i*4];return im};
 // body: one sample per texel, five on colour edges, so that lines and bands have no saw teeth
 const smooth=(a,fn)=>{const C=new Float32Array(N*N*4),I=new Int32Array(N*N).fill(-1),at=x=>Math.floor(x.v*N)*N+Math.floor(x.u*N),im=M.paint(a,x=>{const v=fn(x),i=at(x);for(let k=0;k<4;k++)C[i*4+k]=v[k];I[i]=x.tri;return v},{size:N,ss:1}),al=M.paint(a,x=>{const v=C[at(x)*4+3]*255;return[v,v,v]},{size:N,ss:1});for(let i=0;i<N*N;i++)im.data[i*4+3]=al.data[i*4];
  const edge=new Uint8Array(N*N),far=(i,j)=>I[j]>=0&&(Math.abs(C[i*4]-C[j*4])+Math.abs(C[i*4+1]-C[j*4+1])+Math.abs(C[i*4+2]-C[j*4+2])>42);for(let y=1;y<N-1;y++)for(let x=1;x<N-1;x++){const i=y*N+x;if(I[i]<0)continue;if(far(i,i+1)||far(i,i-1)||far(i,i+N)||far(i,i-N))edge[i]=1}
  for(let i=0;i<N*N;i++){if(!edge[i])continue;const t=a.triangles[I[i]],c=t.uv.map(u=>[u[0]*N,u[1]*N]),d=(c[1][0]-c[0][0])*(c[2][1]-c[0][1])-(c[2][0]-c[0][0])*(c[1][1]-c[0][1]),X=i%N,Y=i/N|0,sum=[C[i*4],C[i*4+1],C[i*4+2],C[i*4+3]];
   for(const[sx,sy]of[[.125,.375],[.375,.875],[.625,.125],[.875,.625]]){const px=X+sx,py=Y+sy,b=((px-c[0][0])*(c[2][1]-c[0][1])-(c[2][0]-c[0][0])*(py-c[0][1]))/d,g=((c[1][0]-c[0][0])*(py-c[0][1])-(px-c[0][0])*(c[1][1]-c[0][1]))/d,e=1-b-g,m=(q,n)=>{const r=[];for(let k=0;k<n;k++)r.push(q[0][k]*e+q[1][k]*b+q[2][k]*g);return r},n=m(t.n,3),l=Math.hypot(...n)||1,v=fn({p:m(t.p,3),n:n.map(q=>q/l),old:m(t.old,2),material:t.material,section:t.section,head:t.head,bones:t.bones[e>=b&&e>=g?0:b>=g?1:2],tri:I[i],u:px/N,v:py/N});for(let k=0;k<4;k++)sum[k]+=v[k]}
   for(let k=0;k<3;k++)im.data[i*4+k]=Math.max(0,Math.min(255,sum[k]/5));im.data[i*4+3]=Math.max(0,Math.min(255,sum[3]/5*255))}return im};
 const B=smooth(A,body);fs.writeFileSync(dir+'body.dds',M.dds(B,true));if(N>2048){fs.mkdirSync(dir+'today',{recursive:true});fs.writeFileSync(dir+'today/body.dds',M.dds(half2(B),true))}
 const own=part=>({triangles:F.secs.filter(s=>s.part===part).flatMap(s=>s.t.filter(t=>part!=='eye'||!ve||s.v[t[0]][0]+s.v[t[1]][0]+s.v[t[2]][0]>0).map(t=>({p:t.map(i=>s.v[i].slice(0,3)),n:t.map(i=>s.v[i].slice(3,6)),uv:t.map(i=>s.ov[s.src[i]].slice(6,8)),old:t.map(i=>s.w?[s.w[i].f,s.w[i].b]:[0,0]),bones:[0,0,0],section:s.s,material:'',head:true})))});
 const E=own('eye');for(const[n,d]of[[1024,dir],...(N>2048?[[512,dir+'today/']]:[])]){/* cut out around the eye: always for Venom; for Carnage only in the new renderer (today's game needs the opaque plate) */const cut=ve||d===dir;fs.writeFileSync(d+'eye.dds',M.dds(bake(E,x=>ey(x,cut),{size:n,ss:2}),cut))}
 const old=(USM_ROOT+'test-game/mods/suits/')+fig+'/'+o.id+'/mouth.dds';let im=M.readDds(old);
 if(o.mouth)for(let i=0;i<im.w*im.h;i++){const c=o.mouth([im.data[i*4],im.data[i*4+1],im.data[i*4+2]],i%im.w/im.w);for(let k=0;k<3;k++)im.data[i*4+k]=cl(c[k],0,255)}
 fs.writeFileSync(dir+'mouth.dds',M.dds(im));if(N>2048)fs.writeFileSync(dir+'today/mouth.dds',M.dds(im))}
// eye from an outline: colour runs from bright at the lower inside to blue grey at the upper outside; ink rim r
const eyes=(d,o={})=>{const f=half([d]),c=hex(o.color||'#f4f5f8'),r=o.rim===undefined?.010:o.rim;return(u,h)=>{const e=f(u,h);if(e<0){const t=o.flat?0:sm(.12,.27,h*.9+u*.25+.012*fb(u*30,h*30,1));return[...mix(c,[c[0]*.60,c[1]*.64,c[2]*.76],t),1]}return e<r?[...INK,.5]:null}};
// band that runs over the shoulder from the front to the back, at the distance x from the middle
const strap=(q,x,w)=>q.arm<0&&q.leg<0&&!q.head?Math.max(Math.abs(q.ax-x-.05*(.95-q.y))-w,.84-q.y):9;
// net of cracks or veins: distance to the zero lines of a warped noise, about even width; k = size, o = seed
const net=(q,k,o=0,fl=.35)=>{const f=(x,y,z)=>{const w=.35*ns(x*k*.5+o,y*k*.5,z*k*.5+5);return ns(x*k+w+o,y*k*.8+w,z*k-w+o)},e=.004,a=f(q.x,q.y,q.z),g=Math.hypot(f(q.x+e,q.y,q.z)-a,f(q.x,q.y+e,q.z)-a,f(q.x,q.y,q.z+e)-a)/e;return Math.abs(a)/Math.max(g,k*fl)};
// classic Venom spider: slim body, four parallel banded legs on each side that run over the chest and round the ribs; same heights in front and behind so that they meet at the side
const LEGS=[['M3 76L9 79L17 85L30 78L41 58L46 50',[3,3.6,4.4,4.4,4,3.6]],['M4 72L9 73L17 78L28.5 71L40 51L46 41',[3,3.4,4,4,3.8,3.4]],['M4 68L9 67L17 71L27 64L39 44L46 32',[3,3.4,4,4,3.8,3.4]],['M4 64L9 61L17 64L25.5 57L37 37L44 24',[3,3.4,4,4,3.6,1]]];
let SP;const classic=()=>SP||(SP=(()=>{const mk=d=>V.shape({sym:true,scale:.01,res:900,fillM:[d],stroke:LEGS});const f=mk('M0 88L2.2 87L4.2 82L3.2 78L6.6 75L7.4 68L5.6 61L7.8 54L7.4 46L4.4 37L2.2 31L0 29Z'),b=mk('M0 90L2.4 89L4.6 83L3.4 78L7.0 75L7.8 67L6 60L9 50L8.4 38L5 24L2.4 15L0 12Z');return q=>q.head||q.leg>=0||q.arm>.12?9:q.nz>-.05?f(q.s,q.y):b(q.sb,q.y)})());
const patch=q=>Math.max(Math.abs(q.arm-.97)-.07,(.45-q.ny)*.12);
module.exports={net,classic,patch,strap,rag,threads,soft,blend,run,eyes,half,V,INK,hex,ns,fb,sm,mix,tip,hs,fr,cl};
