'use strict';const USM_ROOT=require('../../../../../root.js');// node bake.js : tears of the standard suit -> out\mods\suits\_base\damage_cloth. Design: work\damage\draft\tools (design.js, tears.js, anatomy.js), atlas: work\suits\vorlagen\spider
//  hole1..3.dds  BC4 2048  signed distance to the edge of the openings of a level, 0.5 = edge, range +-0.02 of the model
//  skin.dds      BC4 2048  what is below: 1 lit, 0.5 shadow, 0 pen line
//  grow.dds      ARGB 1024 when a point opens, 0..1, R G B = level 1..3; A = slow noise along the edges
//  top2/3.dds    DXT5 2048 things that lie on top: A shade (0 ink .. 1 light), G cover, R kind (see KIND), B when it appears
//  lens.atlas    second coordinates of the lenses, they are not in the atlas of the suits
//  points.bin    places where scraps come off: count, then {level, position, normal}
const{Worker,isMainThread,workerData,parentPort}=require('worker_threads'),fs=require('fs'),D=__dirname+'/',T=require(D+'tears.js'),body=require(D+'anatomy.js'),{noise,LEVELS}=T;
const OUT=(USM_ROOT+'work/ultra/figures/new/_base/damage_cloth/'),N=2048,RANGE=.02,MARGIN=7,JOBS=2,EYE=9,W=.0019;
const KIND={blue:0,red:.2,stroke:.4,dust:.6,shadow:.8,white:1};
const LENS={x:900,y:1757,k:1690,u:-.0845,v:.7165},lensUV=p=>{const[u,v]=T.MAPS.head(p);return[(LENS.x+(u-LENS.u)*LENS.k)/N,(LENS.y+(LENS.v-v)*LENS.k)/N]};
function triangles(){const A=JSON.parse(fs.readFileSync((USM_ROOT+'work/suits/basemodels/spider/atlas.json'))).triangles.map(t=>({p:t.p,n:t.n,uv:t.uv,s:t.section}));const s=require((USM_ROOT+'work/suits/tools/basefigure.js')).load('spider').lods[0].secs[EYE];
 for(const t of s.T){const v=t.map(i=>s.V[i]);A.push({p:v.map(q=>q.p),n:v.map(q=>q.n),uv:v.map(q=>lensUV(q.p)),s:EYE})}return A}
// When a point of an opening tears: first a cut along the middle from one end to the other, then both edges spring apart
function growth(t){if(t.g)return t.g;const P=t.poly,head=t.map==='head'&&P.length>80;let c=[0,0];for(const p of P){c[0]+=p[0]/P.length;c[1]+=p[1]/P.length}let xx=0,xy=0,yy=0;for(const p of P){const a=p[0]-c[0],b=p[1]-c[1];xx+=a*a;xy+=a*b;yy+=b*b}
 const q=.5*Math.atan2(2*xy,xx-yy);let ax=head?[0,1]:[Math.cos(q),Math.sin(q)];if(!head&&ax[1]>0)ax=ax.map(x=>-x);const nx=[-ax[1],ax[0]];const at=p=>[(p[0]-c[0])*ax[0]+(p[1]-c[1])*ax[1],(p[0]-c[0])*nx[0]+(p[1]-c[1])*nx[1]],L=P.map(at),lo=Math.min(...L.map(p=>p[0])),hi=Math.max(...L.map(p=>p[0])),K=60,mid=[],half=[];
 for(let i=0;i<=K;i++){const s=lo+(hi-lo)*Math.min(.995,Math.max(.005,i/K)),x=[];for(let a=0,b=L.length-1;a<L.length;b=a++){const u=L[a],v=L[b];if((u[0]>s)!==(v[0]>s))x.push(u[1]+(v[1]-u[1])*(s-u[0])/(v[0]-u[0]))}x.sort((a,b)=>a-b);let best=[0,0];for(let k=0;k+1<x.length;k+=2)if(x[k+1]-x[k]>best[1]-best[0])best=[x[k],x[k+1]];mid.push((best[0]+best[1])/2);half.push((best[1]-best[0])/2)}
 const soft=(a,r)=>a.map((_,i)=>{let s=0,n=0;for(let j=-r;j<=r;j++)if(a[i+j]!==undefined){s+=a[i+j];n++}return s/n});const m=soft(mid,4),h=soft(half,3);
 return t.g=p=>{const[l,v]=at(p),s=Math.min(1,Math.max(0,(l-lo)/(hi-lo))),i=Math.min(K-1,s*K|0),f=s*K-i,M=m[i]+(m[i+1]-m[i])*f,H=Math.max(.0025,h[i]+(h[i+1]-h[i])*f);let r=Math.abs(v-M)/H;r+=(noise(p[0]*230+t.i,p[1]*230)-.5)*.34*Math.min(1,r*3);
  return Math.min(1,Math.max(0,.36*s+.64*Math.min(1,Math.max(0,(r-.10)/.95))))}}
// One point: distances, skin, growth and what lies on top
function top(p,n,sec,l,H,d,B){const q0=H[0][1],blue=sec===8,lens=sec===EYE,cloth=blue?KIND.blue:KIND.red,o=(A,kind,when)=>[A,kind,1,when];let sh=0,when=.9;
 for(const[t,q]of H)for(const f of t.flaps){const e=T.sdf(f,...q),[a,tip,b]=f.base,m=[(a[0]+b[0])/2,(a[1]+b[1])/2],ax=tip[0]-m[0],ay=tip[1]-m[1],L=Math.hypot(ax,ay),s=((q[0]-m[0])*ax+(q[1]-m[1])*ay)/L/L,fold=Math.min(1,Math.max(0,.08+.86*s));
  if(e<W*.6){const tone=f.tone?KIND[f.tone]:cloth;if(e>-W*.75)return o(0,tone,fold);const w=Math.hypot(b[0]-a[0],b[1]-a[1]),z=((q[0]-m[0])*(b[0]-a[0])+(q[1]-m[1])*(b[1]-a[1]))/w/w,k=noise(z*7+t.i*3,1);
   if(s<.10+.30*k*k)return o(.2,tone,fold);if(Math.abs(z-.12*Math.sin(s*3)+.10)<.035*(1-s*1.1)&&s<.8)return o(.2,tone,fold);return o(e>-.0035-.002*k&&z>0?1:.58,tone,fold)}
  if(T.sdf(f,q[0]-.0045,q[1]+.0085)<0){sh=1;when=Math.max(0,fold)}}
 for(const[t,q]of H)for(const g of t.thread){const e=T.pen(g.p,...q,g.w).d;if(e<0)return o(.95,cloth,.3);if(e<W*.62)return o(0,cloth,.3);if(p[1]<.49&&T.pen(g.p,q[0]-.0022,q[1]+.004,g.w).d<.0006){sh=1;when=.3}}
 if(d<0){for(const[t,q]of H)for(const g of t.skin)if(T.pen(g.p,...q,g.w).d<0)return o(.5,KIND.stroke,.8);if(sh)return o(.5,KIND.shadow,when);return null}
 if(sh&&!lens)return o(.5,KIND.shadow,when);
 for(const[t,q]of H)for(const g of t.scratch){const e=T.pen(g.p,...q,lens?g.w*.9:g.w*1.2).d;if(e<0)return lens||!blue?o(0,cloth,.25):o(.55,cloth,.25);if(lens&&T.pen(g.p,q[0]+.0011,q[1]+.0009,g.w).d<0)return o(1,KIND.white,.25)}
 if(!lens)for(const[t,q]of H)for(const[x,y,r,ang,s]of t.dust||[]){const a=q[0]-x,b=q[1]-y,k=Math.hypot(a,b)/r;if(k>=1)continue;const C=Math.cos(ang),S=Math.sin(ang),f=noise((a*C+b*S)/.019+31,(-a*S+b*C)/.0021+x*99)*.62+noise((a*C+b*S)/.007,(-a*S+b*C)/.0045+9)*.38;if(f>1-(1-k*k)*s)return o(.5,KIND.dust,.6)}
 return null}
if(!isMainThread){const{job}=workerData,A=triangles(),y0=Math.floor(N*job/JOBS),y1=Math.floor(N*(job+1)/JOBS),own=new Int32Array(N*(y1-y0)).fill(-1),away=new Float32Array(N*(y1-y0)).fill(1e9);
 A.forEach((t,i)=>{const c=t.c=t.uv.map(q=>[q[0]*N,q[1]*N]),X=c.map(p=>p[0]),Y=c.map(p=>p[1]),a=Math.max(y0,Math.floor(Math.min(...Y))-MARGIN),b=Math.min(y1-1,Math.ceil(Math.max(...Y))+MARGIN);t.d=(c[1][0]-c[0][0])*(c[2][1]-c[0][1])-(c[2][0]-c[0][0])*(c[1][1]-c[0][1]);if(Math.abs(t.d)<1e-7)return;
  for(let y=a;y<=b;y++)for(let x=Math.max(0,Math.floor(Math.min(...X))-MARGIN);x<=Math.min(N-1,Math.ceil(Math.max(...X))+MARGIN);x++){const e=T.sdf(c,x+.5,y+.5),k=(y-y0)*N+x;if(e<MARGIN&&e<away[k]-1e-4&&(e>0?away[k]>0:true)){if(e<=0&&away[k]<=0)continue;away[k]=e;own[k]=i}}});
 const M=N*(y1-y0),holes=[0,1,2].map(()=>new Uint8Array(M).fill(255)),skin=new Uint8Array(M).fill(255),grow=new Uint8Array(M*4).fill(255),tops=[1,2,3].map(()=>new Uint8Array(M*4)),pts=[];
 for(let k=0;k<M;k++){const i=own[k];if(i<0)continue;const t=A[i],x=k%N,y=y0+(k/N|0),c=t.c,at=(px,py)=>{const b=((px-c[0][0])*(c[2][1]-c[0][1])-(c[2][0]-c[0][0])*(py-c[0][1]))/t.d,g=((c[1][0]-c[0][0])*(py-c[0][1])-(px-c[0][0])*(c[1][1]-c[0][1]))/t.d,e=1-b-g,m=q=>[0,1,2].map(j=>q[0][j]*e+q[1][j]*b+q[2][j]*g),p=m(t.p),n=m(t.n),l=Math.hypot(...n)||1;return[p,n.map(v=>v/l)]};
  const[p,n]=at(x+.5,y+.5);let near=false,wide=null;
  for(let l=1;l<4;l++){const H=T.hits(p,n,l);if(!H.length)continue;let d=1e9,B=null;for(const h of H)if(h[0].poly){const e=T.sdf(h[0].poly,...h[1]);if(e<d){d=e;B=h}}
   if(B){holes[l-1][k]=Math.max(0,Math.min(255,Math.round(127.5+d/RANGE*127.5)));if(d<.012){near=true;grow[k*4+l-1]=Math.round(growth(B[0])(B[1])*255)}if(wide===null||d<.004){const u=B[1];wide=noise(u[0]*95+7,u[1]*95+3)}
    if(d<-.003&&away[k]<=0&&Math.random()<.004)pts.push([l,...p,...n])}
   {let cov=0,best=null;for(const[a,b]of[[.25,.25],[.75,.25],[.25,.75],[.75,.75]]){const[q,m]=at(x+a,y+b),h=T.hits(q,m,l);if(!h.length)continue;let e=1e9;for(const g of h)if(g[0].poly)e=Math.min(e,T.sdf(g[0].poly,...g[1]));const r=top(q,m,t.s,l,h,e);if(r){cov++;if(!best||r[0]<best[0])best=r}}
     if(best)tops[l-1].set([best[1]*255,cov*63.75,best[3]*255,best[0]*255].map(Math.round),k*4)}}
  if(wide!==null)grow[k*4+3]=Math.round(wide*255);
  if(near&&t.s!==EYE){let s=0;for(const[a,b]of[[.25,.25],[.75,.25],[.25,.75],[.75,.75]]){const[q,m]=at(x+a,y+b),r=body(q,m,.0019);s+=r===2?0:r?128:255}skin[k]=Math.round(s/4)}}
 parentPort.postMessage({job,holes,skin,grow,tops,pts});return}
// ---- main: collect, fill around covered places, compress
const u32=(b,v,o)=>b.writeUInt32LE(v>>>0,o),head=(w,h,mips,size,cc)=>{const b=Buffer.alloc(128);b.write('DDS ',0);u32(b,124,4);u32(b,0xA1007,8);u32(b,h,12);u32(b,w,16);u32(b,size,20);u32(b,mips,28);u32(b,32,76);u32(b,cc?4:0x41,80);if(cc)b.write(cc,84);else{u32(b,32,88);u32(b,0xFF0000,92);u32(b,0xFF00,96);u32(b,0xFF,100);u32(b,0xFF000000,104)}u32(b,0x401008,108);return b};
function bc4(d,w,h){const o=Buffer.alloc((w+3>>2)*(h+3>>2)*8);let z=0;for(let y=0;y<h;y+=4)for(let x=0;x<w;x+=4,z+=8){let M=0,m=255;const a=[];for(let k=0;k<16;k++){const v=d[Math.min(h-1,y+(k>>2))*w+Math.min(w-1,x+(k&3))];a.push(v);if(v>M)M=v;if(v<m)m=v}o[z]=M;o[z+1]=m;if(M>m){let b=0n;for(let k=0;k<16;k++){const i=Math.round((M-a[k])*7/(M-m));b|=BigInt(i===0?0:i===7?1:i+1)<<BigInt(3*k)}for(let k=0;k<6;k++)o[z+2+k]=Number(b>>BigInt(8*k)&255n)}}return o}
function mips4(d){const p=[];let w=N;for(;;){p.push(bc4(d,w,w));if(w===1)break;const h=w>>1,e=new Uint8Array(h*h);for(let y=0;y<h;y++)for(let x=0;x<h;x++)e[y*h+x]=(d[2*y*w+2*x]+d[2*y*w+2*x+1]+d[(2*y+1)*w+2*x]+d[(2*y+1)*w+2*x+1]+2)>>2;d=e;w=h}return Buffer.concat([head(N,N,p.length,p[0].length,'ATI1'),...p])}
require('../low.js')();(async()=>{const t0=Date.now(),R=await Promise.all([...Array(JOBS).keys()].map(job=>new Promise((ok,no)=>{const w=new Worker(__filename,{workerData:{job}});w.on('message',ok);w.on('error',no)})));console.log('baked',(Date.now()-t0)/1000|0,'s');fs.mkdirSync(OUT,{recursive:true});
 const join=f=>{const a=R.map(f);const o=new Uint8Array(a.reduce((s,x)=>s+x.length,0));let k=0;for(const x of a){o.set(x,k);k+=x.length}return o};
 for(let i=0;i<3;i++)fs.writeFileSync(OUT+'hole'+(i+1)+'.dds',mips4(join(r=>r.holes[i])));fs.writeFileSync(OUT+'skin.dds',mips4(join(r=>r.skin)));
 {const g=join(r=>r.grow),h=N/2,o=Buffer.alloc(h*h*4);for(let y=0;y<h;y++)for(let x=0;x<h;x++)for(let c=0;c<4;c++)o[(y*h+x)*4+[2,1,0,3][c]]=(g[(2*y*N+2*x)*4+c]+g[(2*y*N+2*x+1)*4+c]+g[((2*y+1)*N+2*x)*4+c]+g[((2*y+1)*N+2*x+1)*4+c]+2)>>2;fs.writeFileSync(OUT+'grow.dds',Buffer.concat([head(h,h,1,h*4,null),o]))}
 const{dds,png}=require((USM_ROOT+'work/suits/tools/paintkit.js'));for(let i=0;i<3;i++){const t=join(r=>r.tops[i]);let have=new Uint8Array(N*N);for(let k=0;k<N*N;k++)have[k]=t[k*4+1]?1:0;for(let r=0;r<6;r++){const add=[];for(let k=N;k<N*N-N;k++){if(have[k])continue;for(const j of[k-1,k+1,k-N,k+N])if(have[j]){add.push(k,j);break}}for(let a=0;a<add.length;a+=2){const k=add[a]*4,j=add[a+1]*4;t[k]=t[j];t[k+2]=t[j+2];t[k+3]=t[j+3];have[add[a]]=1}}
  fs.writeFileSync(OUT+'top'+(i+1)+'.dds',dds({w:N,h:N,data:t},true));if(process.argv[2]){const v=Uint8Array.from(t);for(let k=3;k<v.length;k+=4)v[k]=255;png({w:N,h:N,data:v},process.argv[2]+'/top'+(i+1)+'.png')}}
 if(process.argv[2])for(let i=0;i<3;i++){const h=join(r=>r.holes[i]),g=join(r=>r.grow),v=new Uint8Array(N*N*4).fill(255);for(let k=0;k<N*N;k++){v[k*4]=h[k];v[k*4+1]=g[k*4+i];v[k*4+2]=h[k]<128?0:h[k]}png({w:N,h:N,data:v},process.argv[2]+'/hole'+(i+1)+'.png')}
 // scraps: about eight for a level, spread out
 const all=R.flatMap(r=>r.pts),pick=[];for(let l=1;l<4;l++){const P=all.filter(p=>p[0]===l);const c=[];while(P.length&&c.length<[0,10,16,22][l]){let b=0,bd=-1;for(let k=0;k<P.length;k++){const d=c.length?Math.min(...c.map(q=>Math.hypot(q[1]-P[k][1],q[2]-P[k][2],q[3]-P[k][3]))):Math.random();if(d>bd){bd=d;b=k}}c.push(P.splice(b,1)[0])}pick.push(...c)}
 {const b=Buffer.alloc(4+pick.length*28);u32(b,pick.length,0);pick.flat().forEach((v,i)=>b.writeFloatLE(v,4+i*4));fs.writeFileSync(OUT+'points.bin',b);console.log('points',pick.length)}
 // lenses, same format as the .atlas files
 const F=require((USM_ROOT+'work/suits/tools/basefigure.js')).load('spider'),parts=[];F.lods.forEach((l,i)=>l.secs.forEach(s=>{if(!/^eye/.test(s.mat))return;const b=Buffer.alloc(24+s.V.length*6+s.T.length*6);u32(b,i|s.index<<16,0);u32(b,s.vc,4);u32(b,s.ic,8);u32(b,s.sum,12);u32(b,s.V.length,16);u32(b,s.T.length*3,20);let o=24;s.V.forEach((v,k)=>{b.writeUInt16LE(k,o);lensUV(v.p).forEach((x,j)=>b.writeUInt16LE(Math.round(x*65535),o+2+j*2));o+=6});for(const t of s.T)for(const k of t){b.writeUInt16LE(k,o);o+=2}parts.push(b)}));
 const h=Buffer.alloc(16);h.write('USA1',0);u32(h,parts.length,4);const f=Buffer.concat([h,...parts]);u32(f,f.length,8);fs.writeFileSync(OUT+'lens.atlas',f);
 for(const n of['head_strained_under.mesh','face_strained.dds'])fs.copyFileSync((USM_ROOT+'work/damage/draft/face_strained/')+n,OUT+n.replace('head_strained_under','face').replace('face_strained','face'));fs.copyFileSync((USM_ROOT+'work/bd-cloth/out/mods/suits/_base/damage_cloth/face.mesh'),OUT+'face.mesh');// trimmed: nothing below the mask at the neck
 console.log('done',(Date.now()-t0)/1000|0,'s')})();
