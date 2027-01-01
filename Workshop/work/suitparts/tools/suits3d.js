'use strict';const USM_ROOT=require('../../../root.js');// Suits with 3D parts: node suits3d.js [ids] -> samples/spider/<id> (parts.mesh, parts.dds)
const P=require('./parts.js'),fs=require('fs'),{V}=require('../../suitart/kernel/paint.js'),{dds}=P.M,OUT=__dirname+'/../samples/spider/';
const arm=v=>v.w.reduce((s,w)=>s+(w[0]>=7&&w[0]<=54?w[1]:0),0),T=(a,b=.5)=>[b,a,a,b];
const spider=V.shape({scale:.01,res:1000,fill:['M2 41L5 39L5.6 35.6L3.4 33L5.6 30L5.8 25L3.0 19.4L-1.0 18L-3.6 21.4L-3.8 27L-1.6 31.4L-.2 33L-1.6 36L-.6 39.6Z'],
 stroke:[['M-1.2 35L-6 40L-11 42.4L-16 47',T(1.7)],['M-1.6 33L-7.6 35.6L-12.4 34.4L-17 30',T(1.7)],['M-2.6 29L-8 28L-11.4 21L-13 13',T(1.7)],['M-3.2 24L-6.6 19L-7.6 12L-10.4 6',T(1.6)],
 ['M4.6 36.6L8.6 41.6L12.6 43.4L16 48',T(1.7)],['M4.4 33.4L9.6 36L13.6 33.6L17 28',T(1.7)],['M5.4 29L10.4 27.4L12.6 20L13.4 11',T(1.7)],['M5.4 24L8.4 18.4L8.8 11L11.6 5',T(1.6)]]});
// Solid pieces: tubes, spikes, goggles. Each piece is rigid on the weights of its base point
const {add,sub,dot,cross,norm}=P;
function near(g,p){const l=g.B.V.map(v=>[Math.hypot(...sub(v.p,p)),v]).sort((a,b)=>a[0]-b[0]).slice(0,12),m=new Map();let s=0;for(const[d,v]of l){const k=1/(d+.01);for(const[b,w]of v.w){m.set(b,(m.get(b)||0)+w*k);s+=w*k}}const t=[...m].sort((a,b)=>b[1]-a[1]).slice(0,3),q=t.reduce((a,b)=>a+b[1],0);return t.map(([b,w])=>[b,w/q])}
// rings: [centre, radius, tag]; the tube follows them; a radius of 0 closes it to a point
function tube(g,{name,layer,rings,n=10,w,flat=false}){const P={name,layer,V:[],T:[]},C=rings.map(r=>r[0]);let u=null;const R=[];
 for(let i=0;i<C.length;i++){const d=norm(sub(C[Math.min(C.length-1,i+1)],C[Math.max(0,i-1)]));u=u?norm(sub(u,d.map(x=>x*dot(u,d)))):norm(cross(d,Math.abs(d[1])>.9?[1,0,0]:[0,1,0]));const v=cross(d,u);R.push([...Array(n)].map((_,k)=>{const a=k/n*2*Math.PI;return add(add(C[i],u,Math.cos(a)*rings[i][1]),v,Math.sin(a)*rings[i][1])}))}
 const vtx=(p,g2)=>{P.V.push({p,w,g:g2});return P.V.length-1},tri=(a,b,c,o)=>{const q=[a,b,c].map(i=>P.V[i].p),f=cross(sub(q[1],q[0]),sub(q[2],q[0])),m=add(add(q[0],q[1]),q[2]).map(x=>x/3);if(Math.hypot(...f)<1e-10)return;P.T.push(dot(f,sub(m,o))*g.sign>0?[a,b,c]:[a,c,b])};
 for(let i=0;i<C.length-1;i++){const o=C[i].map((x,k)=>(x+C[i+1][k])/2),tag=flat?'s'+i:'s';const A=R[i].map(p=>vtx(p,tag)),B=R[i+1].map(p=>vtx(p,tag));for(let k=0;k<n;k++){const j=(k+1)%n;tri(A[k],B[k],B[j],o);tri(A[k],B[j],A[j],o)}}
 for(const[i,o]of[[0,1],[C.length-1,C.length-2]])if(rings[i][1]>.0005){const A=R[i].map(p=>vtx(p,'c'+i)),m=vtx(C[i],'c'+i);for(let k=0;k<n;k++)tri(A[k],A[(k+1)%n],m,C[o])}
 const N=new Map(),key=v=>v.p.map(x=>Math.round(x*4000)).join()+v.g;for(const t of P.T){const[a,b,c]=t.map(i=>P.V[i].p),f=cross(sub(b,a),sub(c,a));for(const i of t){const k=key(P.V[i]),q=N.get(k)||[0,0,0];N.set(k,add(q,f,g.sign))}}for(const v of P.V)v.n=norm(N.get(key(v))||[0,1,0]);g.parts.push(P);return P}
const spike=(g,layer,p,dir,len,r,w)=>tube(g,{name:'spike',layer,w,n:8,rings:[[add(p,dir,-.008),r],[add(p,dir,len*.45),r*.62],[add(p,dir,len),.0003]]});
const skin=(g,o,d,ok)=>add(o,d,g.ray(o,d,ok));
// Jointed arm: points with a radius each, thicker joints between the segments
function claw(g,layer,pts,w){const rg=[];pts.forEach(([p,r],i)=>{if(i){const[a]=pts[i-1],d=norm(sub(p,a)),l=Math.hypot(...sub(p,a));for(const t of[.12,.30,.55,.80,.90])rg.push([add(a,d,l*t),r*(t<.2||t>.85?.72:1.04)])}rg.push([p,i===pts.length-1?.0003:r*1.45])});tube(g,{name:'claw',layer,rings:rg,n:10,w});for(const[p,r]of pts.slice(1,-1))tube(g,{name:'joint',layer:layer+'2',n:10,w,rings:[[add(p,[r*1.7,0,0],-1),r*1.05],[add(p,[r*1.2,0,0],-1),r*1.6],[add(p,[r*1.2,0,0]),r*1.6],[add(p,[r*1.7,0,0]),r*1.05]]})}
const S={
 iron_spider(){const g=P.garment('spider'),w=near(g,[0,.36,-.11]);
  tube(g,{name:'pack',layer:'pack',w,n:14,rings:[[[0,.36,-.09],.060],[[0,.36,-.125],.058],[[0,.36,-.142],.040],[[0,.36,-.146],.012]]});
  for(const s of[-1,1])claw(g,'arm',[[[s*.03,.385,-.13],.013],[[s*.13,.56,-.27],.015],[[s*.40,.74,-.20],.014],[[s*.47,.47,.07],.011]],w);
  claw(g,'arm',[[[0,.335,-.13],.013],[[.05,.42,-.33],.015],[[.17,.80,-.36],.014],[[.20,.93,-.06],.011]],w);
  return{g,paint:c=>c.layer==='arm2'||c.layer==='pack'?[150,96,26,150]:[226,164,46,190]}},
 superior(){const g=P.garment('spider'),w=near(g,[0,.36,-.11]);
  tube(g,{name:'pack',layer:'pack',w,n:14,rings:[[[0,.36,-.09],.066],[[0,.36,-.125],.064],[[0,.36,-.142],.044],[[0,.36,-.146],.012]]});
  for(const s of[-1,1]){claw(g,'arm',[[[s*.035,.395,-.13],.012],[[s*.15,.60,-.25],.014],[[s*.40,.80,-.18],.013],[[s*.50,.56,.10],.010]],w);claw(g,'arm',[[[s*.035,.325,-.13],.012],[[s*.19,.26,-.29],.014],[[s*.48,.36,-.26],.013],[[s*.56,.06,-.02],.010]],w)}
  return{g,paint:c=>c.layer==='arm2'||c.layer==='pack'?[46,48,58,150]:[128,134,150,190]}},
 punk(){const g=P.garment('spider');
  g.shell({name:'vest',layer:'vest',where:v=>v.p[1]>.075&&v.p[1]<.52&&Math.abs(v.p[0])<.158&&!(Math.hypot(v.p[0],v.p[2]-.01)<.088&&v.p[1]>.46)&&!(v.p[2]>0&&Math.abs(v.p[0])<.052+.03*(v.p[1]<.2)),gap:.019,smooth:14});
  g.shell({name:'collar',layer:'vest2',where:v=>v.p[1]>.455&&v.p[1]<.545&&Math.abs(v.p[0])<.105&&v.p[2]<.04,gap:.034,smooth:12,cover:false});
  const H=[0,.69,.10],hw=[[5,1]];for(const a of[-62,-40,-19,2,23,44,65,86]){const t=a*Math.PI/180,d=[0,Math.cos(t),-Math.sin(t)],p=skin(g,H,d,v=>v.p[1]>.56);spike(g,'metal',p,d,.092-.018*Math.abs(a-15)/60,.0135,hw)}
  for(const s of[-1,1])for(const[x,z]of[[.110,.028],[.110,-.028],[.140,.0],[.143,-.045]]){const o=[s*x,.38,z],d=norm([s*.35,1,z*2]),p=add(skin(g,o,d,v=>Math.abs(v.p[0])<.24&&v.p[1]>.3),d,.018);spike(g,'metal',p,d,.045,.0095,near(g,p))}
  return{g,paint:c=>{const s=Math.abs(c.x),J=[92,132,178,90],K=[44,66,104,90];if(c.layer==='metal')return[196,204,216,200];if(c.layer==='vest2')return J;
   if(c.back){const d=Math.hypot(c.x,c.y-.33)-.066;if(Math.abs(d)<.006)return[206,40,52,120];if(d<0){const q=spider(c.x*1.5,(c.y-.33)*1.5+.31);return q<0?[20,20,26,128]:[226,224,214,190]}}
   if(!c.back&&s>.07&&s<.125&&c.y>.30&&c.y<.375&&(Math.abs(c.y-.352)<.002||s<.073||s>.122||c.y<.303))return K;
   if(!c.back&&Math.hypot(c.x-.095,c.y-.405)<.013)return[232,196,48,190];if(!c.back&&Math.hypot(c.x+.098,c.y-.262)<.014)return[206,40,52,120];
   if(!c.back&&s>.058&&s<.068&&((c.y*28)%1)<.35)return[212,216,224,200];if(Math.abs(c.y-.105)<.0025)return K;return J}}},
 homemade(){const g=P.garment('spider');
  g.shell({name:'hoodie',layer:'vest',where:v=>v.p[1]>.03&&v.p[1]<.515&&Math.abs(v.p[0])<.168&&!(Math.hypot(v.p[0],v.p[2]-.01)<.085&&v.p[1]>.47),gap:.020,smooth:16});
  g.shell({name:'hood',layer:'hood',where:v=>v.p[1]>.425&&v.p[1]<.57&&Math.abs(v.p[0])<.128&&v.p[2]<.05,gap:.046,smooth:16,cover:false,thick:.022});
  g.shell({name:'shooter',layer:'cuff',where:v=>Math.abs(v.p[0])>.60&&Math.abs(v.p[0])<.69,gap:.012,smooth:6});
  return{g,paint:c=>{const R=[196,42,44,70],D=[112,20,26,90];if(c.layer==='frame')return[44,44,50,150];if(c.layer==='glass')return[222,230,238,255];if(c.layer==='strap')return[30,30,34,110];if(c.layer==='cuff')return[92,94,102,150];if(c.layer==='hood')return R;
   if(!c.back){const q=spider(c.x*1.7,(c.y-.40)*1.7+.31);if(q<0)return[18,18,22,128];if(Math.abs(c.x)<.0025&&c.y<.36)return D;const s=Math.abs(c.x);if(c.y<.17&&c.y>.055&&Math.abs(s-(.055+.45*Math.max(0,c.y-.12)))<.0028)return D}
   if(Math.abs(c.y-.052)<.003)return D;return R}}},
 scarlet_1(){const g=P.garment('spider');
  g.shell({name:'hoodie',layer:'vest',where:v=>v.p[1]>.085&&v.p[1]<.515&&Math.abs(v.p[0])<.163&&!(Math.hypot(v.p[0],v.p[2]-.01)<.085&&v.p[1]>.47),gap:.017,smooth:14});
  g.shell({name:'hood',layer:'hood',where:v=>v.p[1]>.435&&v.p[1]<.565&&Math.abs(v.p[0])<.125&&v.p[2]<.045,gap:.040,smooth:16,cover:false,thick:.02});
  g.shell({name:'shooter',layer:'cuff',where:v=>Math.abs(v.p[0])>.615&&Math.abs(v.p[0])<.695,gap:.011,smooth:6});
  return{g,paint:c=>{const B=[62,92,190,70],D=[30,44,104,90],K=[14,14,18,128];if(c.layer==='cuff'||c.layer==='pouch')return Math.abs((Math.abs(c.layer==='cuff'?c.x:c.y)*60)%1-.5)<.07?[40,36,34,128]:[150,146,140,160];
   if(c.layer==='hood')return B;if(!c.back){const d=spider(c.x,c.y);if(d<0)return K;if(d<.0035)return D}
   const low=c.y-.098-.007*Math.sin(c.x*150)-.005*Math.sin(c.x*67+1);if(low<.004)return D;if(Math.abs(Math.abs(c.x)-.155)<.003)return D;return B}}},
 noir(){const g=P.garment('spider');
  g.shell({name:'coat',layer:'coat',where:v=>v.p[1]>.04&&v.p[1]<.525&&Math.abs(v.p[0])<.655&&!(v.p[2]>.0&&Math.abs(v.p[0])<.028+.10*Math.max(0,v.p[1]-.20)&&v.p[1]>.18),gap:.022,smooth:14});
  g.skirt({name:'tail',layer:'coat',y0:.10,y1:-.46,rows:26,gap:.034,sigma:.03,blend:3,flare:.085,ok:v=>v.p[1]<.2&&Math.abs(v.p[0])<.33&&arm(v)<.5,open:y=>.02+.78*Math.max(0,Math.min(1,(.05-y)/.40))**.8,back:y=>y<-.14?.05:0});
  g.hide(v=>v.p[1]>-.09&&v.p[1]<.12&&arm(v)<.5);
  g.shell({name:'collar',layer:'collar',where:v=>v.p[1]>.455&&v.p[1]<.57&&Math.abs(v.p[0])<.115&&v.p[2]<.055,gap:.032,smooth:14,cover:false});
  g.dome({name:'hat',layer:'hat',center:[0,.665,.02],down:1.60,rows:24,cols:56,gap:.030,bone:5,soft:22,ok:v=>v.p[1]>.58,brim:(k,a)=>{const st=(x,a,b)=>{const t=Math.max(0,Math.min(1,(x-a)/(b-a)));return t*t*(3-2*t)},p=k*1.60,x=Math.sin(p)*Math.sin(a),z=Math.sin(p)*Math.cos(a);return .034*(1-st(k,.45,.74))-.036*Math.exp(-((x/.20)**2))*(1-st(k,.30,.52))-.014*Math.exp(-(((Math.abs(x)-.62)/.2)**2))*st(z,.1,.5)*(1-st(k,.55,.75))+(k>.82?st(k,.82,.93)*(.052+.022*Math.max(0,Math.cos(a))):0)}});
  return{g,paint:c=>{const C=[88,93,108,60],D=[26,28,35,90],s=Math.abs(c.x);if(c.layer==='hat')return c.y>.695&&c.y<.722?[16,17,21,128]:[84,89,104,66];if(c.layer==='collar')return[98,103,120,66];
   if(Math.abs(c.y-.085)<.018)return!c.back&&s<.022&&!(s<.013&&Math.abs(c.y-.085)<.010)?[176,172,160,190]:[30,28,30,110];
   if(!c.back&&s<.16&&c.y>.2){const l=s-(.05+.20*(c.y-.2));if(Math.abs(l)<.0028)return D}
   if(!c.back)for(const y of[.14,.03])if(Math.hypot(s-.045,c.y-y)<.0095)return[150,146,136,170];
   if(Math.abs(s-.585)<.004)return D;if(c.back&&s<.003&&c.y<.05)return D;return C}}}};
for(const id of process.argv.length>2?process.argv.slice(2):Object.keys(S)){const s=S[id](),d=OUT+id;s.g.write(d);const src=[__dirname+'/../../suitart/spider/mods/suits/spider/'+id,(USM_ROOT+'test-game/mods/suits/spider/')+id].find(x=>fs.existsSync(x+'/body.dds'));if(src)for(const n of['body.dds','eye.dds','suit.ini'])if(fs.existsSync(src+'/'+n))fs.copyFileSync(src+'/'+n,d+'/'+n);fs.writeFileSync(d+'/parts.dds',dds(s.g.texture(s.paint),true));require('./read.js')(d+'/parts.mesh')}
