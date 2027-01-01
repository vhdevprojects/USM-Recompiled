'use strict';// small 3D parts: node sharedparts3d.js [ids] -> parts.mesh, parts.dds in the folder of the costume
const P=require('./parts.js'),fs=require('fs'),{dds}=P.M,OUT=__dirname+'/../mods/suits/spider/';const{add,sub,dot,cross,norm}=P;
// near, tube as in suits3d.js
function near(g,p){const l=g.B.V.map(v=>[Math.hypot(...sub(v.p,p)),v]).sort((a,b)=>a[0]-b[0]).slice(0,12),m=new Map();let s=0;for(const[d,v]of l){const k=1/(d+.01);for(const[b,w]of v.w){m.set(b,(m.get(b)||0)+w*k);s+=w*k}}const t=[...m].sort((a,b)=>b[1]-a[1]).slice(0,3),q=t.reduce((a,b)=>a+b[1],0);return t.map(([b,w])=>[b,w/q])}
function tube(g,{name,layer,rings,n=8,w}){const Q={name,layer,V:[],T:[]},C=rings.map(r=>r[0]);let u=null;const R=[];
 for(let i=0;i<C.length;i++){const d=norm(sub(C[Math.min(C.length-1,i+1)],C[Math.max(0,i-1)]));u=u?norm(sub(u,d.map(x=>x*dot(u,d)))):norm(cross(d,Math.abs(d[1])>.9?[1,0,0]:[0,1,0]));const v=cross(d,u);R.push([...Array(n)].map((_,k)=>{const a=k/n*2*Math.PI;return add(add(C[i],u,Math.cos(a)*rings[i][1]),v,Math.sin(a)*rings[i][1])}))}
 const vtx=(p,t,i)=>{Q.V.push({p,w:(i!==undefined&&rings[i][2])||w,g:t});return Q.V.length-1},tri=(a,b,c,o)=>{const q=[a,b,c].map(i=>Q.V[i].p),f=cross(sub(q[1],q[0]),sub(q[2],q[0])),m=add(add(q[0],q[1]),q[2]).map(x=>x/3);if(Math.hypot(...f)<1e-10)return;Q.T.push(dot(f,sub(m,o))*g.sign>0?[a,b,c]:[a,c,b])};
 for(let i=0;i<C.length-1;i++){const o=C[i].map((x,k)=>(x+C[i+1][k])/2),A=R[i].map(p=>vtx(p,'s',i)),B=R[i+1].map(p=>vtx(p,'s',i+1));for(let k=0;k<n;k++){const j=(k+1)%n;tri(A[k],B[k],B[j],o);tri(A[k],B[j],A[j],o)}}
 const N=new Map(),key=v=>v.p.map(x=>Math.round(x*4000)).join();for(const t of Q.T){const[a,b,c]=t.map(i=>Q.V[i].p),f=cross(sub(b,a),sub(c,a));for(const i of t){const k=key(Q.V[i]);N.set(k,add(N.get(k)||[0,0,0],f,g.sign))}}for(const v of Q.V)v.n=norm(N.get(key(v))||[0,1,0]);g.parts.push(Q);return Q}
// Box with hard edges: middle, axes x (across), y (up), z (outwards), half sizes
function box(g,{name,layer,c,x,y,z,h,w}){const Q={name,layer,V:[],T:[]},ax=[x,y,z];for(let k=0;k<3;k++)for(const s of[-1,1]){const n=ax[k].map(v=>v*s),a=ax[(k+1)%3],b=ax[(k+2)%3],m=add(c,ax[k],s*h[k]),i=Q.V.length;for(const[p,q]of[[-1,-1],[1,-1],[1,1],[-1,1]])Q.V.push({p:add(add(m,a,p*h[(k+1)%3]*(k===2&&s>0?.92:1)),b,q*h[(k+2)%3]*(k===2&&s>0?.92:1)),w,g:'b',n});const f=cross(sub(Q.V[i+1].p,Q.V[i].p),sub(Q.V[i+2].p,Q.V[i].p)),t=dot(f,n)*g.sign>0;Q.T.push(...(t?[[i,i+1,i+2],[i,i+2,i+3]]:[[i,i+2,i+1],[i,i+3,i+2]]))}g.parts.push(Q)}
const skin=(g,o,d,ok)=>add(o,d,g.ray(o,d,ok));
// bent spike or tentacle: start, direction, bend (direction), length, thickness
function horn(g,layer,p,d,bend,len,r,{k=6,n=8,w,curl=1,grund=.012,name='horn'}={}){const rg=[];let q=add(p,d,-grund),v=[...d];for(let i=0;i<=k;i++){const t=i/k;rg.push([q,i===k?.0003:r*(1-t)**.75*(1+(i===0?.25:0))]);v=norm(add(v,bend,curl/k*(.5+t)));q=add(q,v,(len+grund)/k)}tube(g,{name,layer,rings:rg,n,w:w||near(g,p)})}
const rnd=(a,b)=>{const s=Math.sin(a*127.1+b*311.7)*43758.5;return s-Math.floor(s)};
const T0=require('./sharedparts.js'),lin=T0.lin,poly=T0.poly;
const HD=[[5,1]],halb=v=>Math.abs(v.p[0])<.13;
// closed ring around a point: p(a) gives the place
function hoop(g,name,layer,p,r,{n=8,k=28,w}={}){const rg=[];for(let i=0;i<=k;i++){const q=p(i/k*2*Math.PI);rg.push([q,r,w||near(g,q)])}rg[k][2]=rg[0][2];tube(g,{name,layer,rings:rg,n})}
// tufts of fur on a line: place, direction outwards, direction of the hair
function furry(g,layer,p,d,strokeOf,len,r){const v=norm(add(d,strokeOf,1));horn(g,layer,p,v,strokeOf,len,r,{k:2,n:4,curl:.7,grund:.010})}
const fan=lin(['M0 69.6L0 79','M0 69.6L2.4 78.4','M0 69.6L4.8 77.4','M0 69.6L7.6 76.4'],[.34,.30]);
const S={
 arachnid_rider(){const g=P.garment('spider'),headPart=v=>v.p[1]>.56,arm=v=>Math.abs(v.p[0])>.13&&v.p[1]>.3;
  {const d=norm([0,.35,1]),p=skin(g,[0,.68,.03],d,headPart);horn(g,'blueTone',p,norm([0,1,.42]),[0,.15,-1],.120,.0185,{k:7,n:6,curl:.95,w:HD,name:'head_blade'})}
  for(const s of[-1,1]){const d=norm([s,.10,-.05]),p=skin(g,[0,.665,.068],d,headPart);horn(g,'rot',add(p,d,-.004),norm([s*.55,1,-.35]),[s*.1,1,-.5],.130,.0190,{k:6,n:6,curl:.4,w:HD,name:'head_horn'});
   {const o=[s*.20,.42,-.02],q=norm([s*.75,1,0]),u=skin(g,o,q,arm);horn(g,'rot',add(u,q,-.006),norm([s*1,.45,0]),[0,1,0],.078,.030,{k:4,n:7,curl:.35,w:near(g,u)})}
   {const o=[s*.128,-.445,.02],q=norm([s*.12,0,1]),u=skin(g,o,q,v=>v.p[1]<-.3&&v.p[0]*s>0);horn(g,'blueTone',add(u,q,-.004),norm([s*.1,.75,1]),[0,1,-.2],.072,.0190,{k:4,n:6,curl:.8,w:near(g,u)})}}
  return{g,paint:c=>c.layer==='blueTone'?[50,132,236,150]:[214,40,48,150]}},
 stone_monkey(){const g=P.garment('spider'),neckPart=v=>Math.abs(v.p[0])<.15&&v.p[1]>.38&&v.p[1]<.60;
  const K=g.shell({name:'cape',layer:'cape',where:v=>{const x=Math.abs(v.p[0]);return x<.262&&v.p[1]<(x<.12?.505:.6)&&v.p[1]>.366},gap:.026,smooth:9,cover:false,thick:.012});
  for(const s of[-1,1]){const o=[s*.215,.42,-.02],q=norm([s*.6,1,0]),u=skin(g,o,q,v=>Math.abs(v.p[0])>.13&&v.p[1]>.3);horn(g,'gold',add(u,q,.016),norm([s*1,.55,0]),[-s*.1,1,0],.085,.030,{k:5,n:7,curl:1.1,w:near(g,u)})}
  const nk=(a,y,off)=>{const d=[Math.sin(a),0,Math.cos(a)];const o=[0,y,-.015],l=Math.hypot(...sub(skin(g,o,d,neckPart),o));return add(o,d,Math.min(l,.098)+off)};
  hoop(g,'fur','furry',a=>nk(a,.500-.018*Math.cos(a),.018),.027,{n:8});
  for(let r=0;r<4;r++)for(let i=0;i<24;i++){const a=(i+(r&1)*.5)/24*2*Math.PI+rnd(i,r)*.08,d=[Math.sin(a),0,Math.cos(a)];furry(g,'furry',nk(a,.515-.016*r-.018*Math.cos(a),.026+.005*r),d,[d[0]*.5,-1+.65*(3-r)/1.5*(r<1?1:.4),d[2]*.5],.040+.018*rnd(i,r+7),.0125)}
  for(const s of[-1,1]){// wrist and calf
   for(let r=0;r<2;r++)for(let i=0;i<12;i++){const a=(i+r*.5)/12*2*Math.PI,d=[0,Math.cos(a),Math.sin(a)],p=skin(g,[s*(.600+.012*r),.385,-.03],d,v=>v.p[0]*s>.5&&v.p[0]*s<.70);furry(g,'furry',add(p,d,.006),d,[s*.9,0,0],.030+.012*rnd(i,r),.0110)}
   const cx=.158,legOne=v=>v.p[0]*s>0&&v.p[1]<-.5&&v.p[1]>-.85;for(let r=0;r<2;r++)for(let i=0;i<18;i++){const a=(i+r*.5)/18*2*Math.PI,d=[Math.sin(a),0,Math.cos(a)],y=-.668+.050*Math.max(0,Math.cos(a-s*.2))-.014*r,p=skin(g,[s*cx,y,-.035],d,legOne);furry(g,'furry',add(p,d,.004),d,[d[0]*.4,-1,d[2]*.4],.042+.016*rnd(i,r+3),.0120)}}
  const X=lin(['M4 60L6 43L5.6 34','M6 56L11.6 42L13.4 34','M8 52L17.6 43.4L20.2 34','M10 50L24 46L28 42','M0 45L6 43L11.6 42.2L17.6 44L23 47.6','M0 39.6L5.8 38.6L12.6 38L19 39.2L25.6 43'],[.26,.26]);
  return{g,paint:c=>{const x=Math.abs(c.x);if(c.layer==='furry'){const v=Math.sin(x*170+c.y*60)+Math.sin(c.y*210-x*80);return v>.9?[250,222,150,150]:v<-1.0?[156,104,48,120]:[222,176,100,140]}
   if(c.layer==='gold')return[230,172,46,170];
   const rimLine=.386+.007*Math.abs(Math.sin(x*48));if(c.y<rimLine)return[230,172,46,170];if(c.y<rimLine+.005)return[70,12,20,120];
   if(X(c.x,c.y)<0)return[226,224,236,180];return[206,38,46,140]}}},
 century_25(){const g=P.garment('spider'),headPart=v=>v.p[1]>.56,neckPart=v=>Math.abs(v.p[0])<.15&&v.p[1]>.40&&v.p[1]<.60;
  const nk=(a,y,off)=>{const d=[Math.sin(a),0,Math.cos(a)],o=[0,y,-.015],p=skin(g,o,d,neckPart),l=Math.hypot(...sub(p,o));return add(o,d,Math.min(l,.082+.02*Math.max(0,Math.cos(a)))+off)};
  hoop(g,'collar','steelTone',a=>nk(a,.486-.022*Math.cos(a),.018),.0165);hoop(g,'glow','lightBit',a=>nk(a,.506-.022*Math.cos(a),.020),.0085);
  for(const s of[-1,1]){const d=[s,0,0],p=skin(g,[0,.655,.062],d,headPart),R=(k,r)=>[add(p,d,k),r];tube(g,{name:'head_ear',layer:'steelTone',n:14,w:HD,rings:[R(-.012,.030),R(.010,.030),R(.0101,.024),R(.018,.022),R(.0181,.0004)]});tube(g,{name:'head_lamp',layer:'lightBit',n:10,w:HD,rings:[R(.010,.011),R(.0225,.0095),R(.0226,.0003)]})}
  g.shell({name:'pads',layer:'pads',where:v=>{const x=Math.abs(v.p[0]);return x>.140&&x<.272&&v.p[1]>.385+.30*Math.max(0,.17-x)},gap:.020,smooth:9,cover:false,thick:.016});
  {const z=skin(g,[0,.36,-.02],[0,0,-1],v=>v.p[1]>.2)[2]-.020,w=near(g,[0,.36,z]);tube(g,{name:'tank',layer:'steelTone',n:14,w,rings:[[[0,.448,z],.0005],[[0,.4479,z],.020],[[0,.434,z],.036],[[0,.300,z],.036],[[0,.286,z],.020],[[0,.2859,z],.0005]]});for(const y of[.415,.319])tube(g,{name:'strap',layer:'pads2',n:14,w,rings:[[[0,y+.008,z],.034],[[0,y+.0079,z],.0405],[[0,y-.0079,z],.0405],[[0,y-.008,z],.034]]})}
  const sp=lin(['M0 39.4L0 34.6','M.4 37.6L2.4 39.6','M.4 37.2L3.0 37.2','M.4 36.6L2.4 34.0'],[.7,.35]);
  return{g,paint:c=>{const x=Math.abs(c.x);if(c.layer==='lightBit')return[150,246,238,255];if(c.layer==='pads2')return[52,55,66,90];
   if(c.layer==='steelTone'){if(c.back&&x<.04&&c.y<.46&&sp(c.x,c.y)<0)return[150,246,238,255];return Math.abs(x-.05)<.0014&&c.y>.4&&c.y<.6?[60,66,78,120]:[146,153,167,140]}
   const q=((x/.0215)%1+1)%1;if(Math.hypot(x-.205,c.y-(c.back?.452:.448))<.0085)return[150,246,238,255];if(Math.hypot(x-.205,c.y-(c.back?.452:.448))<.0125)return[14,15,20,90];return q<.17?[12,13,18,60]:q<.27?[128,136,154,120]:[74,78,92,90]}}},
 fluro(){const g=P.garment('spider');
  g.dome({name:'head_helmet',layer:'helm',center:[0,.665,.030],down:2.70,hole:(a,p)=>1+(2.12+.50*((1+Math.cos(a))/2)**.8-p)*4,rows:28,cols:44,gap:.020,thick:.014,soft:10,ok:v=>v.p[1]>.515&&Math.abs(v.p[0])<.12,bone:5,brim:(t,a)=>.012*Math.max(0,Math.cos(a))**2*Math.max(0,Math.min(1,(t-.55)/.2))});
  const vis=poly('M0 72.2L4.6 71.8L8.8 70.2L10.6 67.2L10.2 62.8L7.6 59.8L3.6 58.2L0 57.6'),band=lin(['M0 73.8L5.0 73.4L9.6 71.6L13 70.6','M0 69.6','M5.4 73.2L6.8 78L7.2 82','M8.6 59.4L6.4 56.6L3.8 55.2L2.2 52.6L0 51.4'].filter(q=>q.includes('L')),[.42,.42]);
  const wf=lin(['M0 73.6L0 82','M1.2 73.6L2.0 82','M2.8 73.6L4.4 82','M0 75.4L1.5 75.1L3.2 75.6L5.8 74.8','M0 77.6L1.7 77.2L3.8 77.8L6.6 76.8','M0 79.6L1.9 79.2L4.2 79.8L7 78.8'],[.24,.24]),fe=poly('M0 73.8L5.4 73.2L6.8 78L7.2 84L0 84'),gl=lin(['M2.2 70.4L6.0 69.4L8.2 67.4','M7.6 63.6L6.6 61.8'],[.7,.35]);
  const hint=lin(['M0 60L5 61.6L8.6 66L9 71L7.2 76L6.6 82','M0 56.4L6 57.4L11 60'],[.42,.42]);
  return{g,paint:c=>{const N=[226,240,70,255],D=[70,78,22,160],K=[58,61,72,60];if(c.back){const h=Math.max(hint(c.x,c.y),Math.abs(c.x)-.094);return h<0?N:h<.004?D:K}
   const v=vis(c.x,c.y);if(v<0){if(v>-.0035)return[4,4,6,60];return gl(c.x,c.y)<0?[222,232,246,255]:[17,18,24,60]}
   const b=band(c.x,c.y);if(b<0)return N;if(fe(c.x,c.y)<0)return wf(c.x,c.y)<0?[24,26,20,120]:N;if(b<.0035)return D;return K}}},
 tokon(){const g=P.garment('spider');
  g.shell({name:'cuffs',layer:'cuff',where:v=>{const x=Math.abs(v.p[0]);return x>.596&&x<.676&&v.p[1]>.2},gap:.013,smooth:5,thick:.012,cover:false});
  return{g,paint:c=>{const x=Math.abs(c.x),q=((c.y/.030)%1+1)%1;if(Math.abs(x-.638)<.0085)return q<.42&&Math.abs(x-.638)<.0042?[244,220,46,240]:[20,21,28,90];return Math.abs(Math.abs(x-.638)-.021)<.0016?[120,128,146,170]:[226,230,238,190]}}},
};
module.exports=S;
if(require.main===module)for(const id of process.argv.length>2?process.argv.slice(2):Object.keys(S)){const s=S[id](),d=OUT+id;fs.mkdirSync(d,{recursive:true});s.g.write(d);fs.writeFileSync(d+'/parts.dds',dds(s.g.texture(s.paint),true));require('./read.js')(d+'/parts.mesh')}
