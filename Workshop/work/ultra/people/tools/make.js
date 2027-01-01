'use strict';
// node make.js <person>[:look,look] [size] : fit, small corrections of shape, atlas, refine, paint, three distance versions
const F=require('./fit.js'),A=require('./people.js'),{atlas,bake}=require('./atlas.js'),W=require('./write.js'),{refine}=require('../../figures/tools/refine.js'),low=require('./low.js'),fs=require('fs');
const{smooth,add,sub,mul,dot,unit,cross,len}=F,cl=(x,a=0,b=1)=>Math.max(a,Math.min(b,x)),mix=(a,b,t)=>a.map((x,i)=>x+(b[i]-x)*t);
const K=require('./paint.js');
const hash=(x,y,z)=>{let h=Math.imul(x|0,374761393)^Math.imul(y|0,668265263)^Math.imul(z|0,2147483647-1274126177);h=Math.imul(h^h>>>13,1274126177);return((h^h>>>16)>>>0)/4294967296};
const noise=(x,y,z)=>{const i=Math.floor(x),j=Math.floor(y),k=Math.floor(z),s=t=>t*t*(3-2*t),u=s(x-i),v=s(y-j),w=s(z-k);let r=0;for(let a=0;a<2;a++)for(let b=0;b<2;b++)for(let c=0;c<2;c++)r+=hash(i+a,j+b,k+c)*(a?u:1-u)*(b?v:1-v)*(c?w:1-w);return r};
const lum=c=>.299*c[0]+.587*c[1]+.114*c[2];
// what a triangle belongs to
const CLASS=(s,o)=>{const m=s.mat,t=s.tex||'';if(m==='bag')return'bag';if(m==='hat')return'hat';if(/glasses len/i.test(m))return'lens';if(/glasses/i.test(m))return'frame';if(s.kind==='eye')return'eye';if(o.palette){if(/_hair/i.test(t))return'hair';if(/_cloth/i.test(t))return'cloth';if(/head|skin|flesh/i.test(t)||/flesh|morph|skin/i.test(m))return'skin';return'cloth'}if(/black/i.test(m))return'black';if(/hair/i.test(t)||/hair/i.test(m))return'hair';if(/head/i.test(t))return'skin';if(/tie/i.test(m))return'tie';if(/pants/i.test(t))return'pants';if(/shirt/i.test(t))return'top';return'skin'};
const X=require('./extra.js');
function build(o,parts){const g=F.fit({...o,parts});g.o=o;X.drop(g,o);/* back seam of the coat: its two sides are 1 mm apart, smoothing would open it */for(const v of g.V)if(v.p[2]<-.03&&Math.abs(v.p[0])<.0026)v.p=[-.001,v.p[1],v.p[2]];X.shape(g,o);if(o.bag)X.bag(g,o);if(o.hat)X.hat(g,o);g.cls=g.secs.map(s=>CLASS(s,o));const j=g.joints;
 for(const t of g.T){const s=g.secs[t[3]];if(s.solid)for(let k=0;k<3;k++)g.V[t[k]].t=[...s.point]}
 for(const[pt,d]of o.push||[]){const S=new Set();for(const t of g.T)if(g.secs[t[3]].part===pt)for(let k=0;k<3;k++)S.add(g.V[t[k]]);for(const v of S)v.p=[v.p[0],v.p[1],v.p[2]+d]}
 // the shirt picture is used for shoes as well
 g.secs.forEach((s,i)=>s.i=i);const extra={};const secOf=(i,c)=>{const k=i+c;if(!(k in extra)){extra[k]=g.secs.length;g.secs.push({...g.secs[i]});g.cls.push(c)}return extra[k]};
 for(const t of g.T){const y=Math.max(...[0,1,2].map(k=>g.V[t[k]].p[1])),c=g.cls[t[3]];if((c==='top'||c==='eye')&&y<-.75)t[3]=secOf(t[3],'shoes');else if(c==='black'&&y<-.75)t[3]=secOf(t[3],'shoesole')}
 const wrist=[j[8],j[12]];
 // hair with some body: pushed outwards, in tufts
 if(o.hair){const hd=[0,j[4][1]+.12,j[4][2]+.02];const isHair=v=>v.hairy;const key=p=>p.map(x=>Math.round(x*5000)).join();const M=new Map();g.T.forEach(t=>{const c=g.cls[t[3]];for(let k=0;k<3;k++){const v=g.V[t[k]],a=M.get(key(v.p))||[0,0];a[1]++;if(c==='hair'||c==='skin'&&hairUV(o,v.t)&&v.p[1]>j[4][1]+.05)a[0]++;M.set(key(v.p),a)}});
  for(const v of g.V){const a=M.get(key(v.p));if(!a||!a[0])continue;const f=a[0]/a[1],d=unit(sub(v.p,hd)),top=smooth(-.1,.8,d[1]);const n=noise(v.p[0]*38+7,v.p[1]*38,v.p[2]*38);v.p2=add(v.p,mul(d,o.hair*f*f*(o.style?(.12+1.2*smooth(.45,.95,d[1])*(o.style==='side'?1+.55*Math.max(-1,Math.min(1,v.p[0]*16))+.5*smooth(.02,.09,v.p[2]):1)):(.45+.85*top))*(.65+.7*n)))}for(const v of g.V)if(v.p2){v.p=v.p2;delete v.p2}}
 const f=o.face,y0=j[4][1]+(o.headY||0);
 // move = [x,h, dx,dh,dz, reach] in millimetres, both sides alike
 for(const v of g.V){const h=(v.p[1]-y0)*1e3,x=Math.abs(v.p[0])*1e3,s=v.p[0]<0?-1:1;let d=[0,0,0];if(v.p[2]>.06&&h>-40)for(const[X,H,a,b,c,r]of f.move||[]){const k=Math.hypot(x-X,h-H)/r;if(k<1){const w=(1-k*k)**2;d[0]+=a*w;d[1]+=b*w;d[2]+=c*w}}v.d=d.map((q,i)=>q*1e-3*(i?1:s))}
 if(o.open)for(let r=0;r<7;r++){const D=K.lids(g,y0);if(!D)break;const want=o.open*D.w,over=D.open-want;if(over<.3)break;/* upper lid comes down two thirds, the lower one goes up one third */if(!r)for(const v of new Set(g.T.filter(t=>g.cls[t[3]]==='eye').flatMap(t=>[0,1,2].map(k=>g.V[t[k]]))))v.p=[v.p[0],v.p[1],v.p[2]-.0012];const n=D.U.length;const at=(C,q)=>C[Math.round(q*(n-1))];const mv=[.25,.5,.75].flatMap(q=>[[...at(D.U,q),-over*.70*(q===.5?1:.8)],[...at(D.D,q),over*.36*(q===.5?1:.8)]]);const eye=new Set();g.T.forEach(t=>{if(g.cls[t[3]]==='eye')for(let k=0;k<3;k++)eye.add(g.V[t[k]])});for(const v of g.V){if(eye.has(v)||v.p[2]<.06)continue;const h=(v.p[1]-y0)*1e3,x=Math.abs(v.p[0])*1e3;let up=0,dn=0;for(const[X,H,d]of mv){const k=Math.hypot((x-X)/1.3,h-H)/Math.max(6,D.open*.62);if(k<1){const w=(1-k*k)**2*d;w<0?up=Math.min(up,w):dn=Math.max(dn,w)}}v.p=[v.p[0],v.p[1]+(up+dn)*1e-3,v.p[2]+(r<4&&up?1.0e-3*Math.min(1,up/-over):0)+(r<2&&dn?.6e-3:0)]}}
 g.T.forEach(t=>{const e=g.cls[t[3]]==='eye';for(let k=0;k<3;k++){const v=g.V[t[k]];if(v.d){if(!e)v.p=add(v.p,v.d);v.d=0}}});
 const nk=j[3],ax2=[0,0,nk[2]+(o.neckBack||.018)];const seen=new Set();g.T.forEach(t=>{const c=g.cls[t[3]];for(let k=0;k<3;k++){const v=g.V[t[k]];if(seen.has(v))continue;seen.add(v);const y=v.p[1];
  if((c==='top'||c==='black')&&o.collar&&y>o.collar.y&&Math.abs(v.p[0])<.13){const w=smooth(o.collar.y,o.collar.y+.05,y),k2=1-(1-o.collar.k)*w;v.p=[v.p[0]*k2,y-(o.collar.down||0)*w,ax2[2]+(v.p[2]-ax2[2])*k2]}
  if(c==='skin'&&o.neckW&&Math.abs(v.p[0])<.13){const w=smooth(.55,.60,y)*(1-smooth(y0-.01,y0+.035,y)),k2=1+(o.neckW-1)*w;v.p=[v.p[0]*k2,y,ax2[2]+(v.p[2]-ax2[2])*k2]}}});
 return g}
const hairUV=(o,t)=>{if(o.woman)return false;const u=t[0]-Math.floor(t[0]),v=t[1]-Math.floor(t[1]);return u>.70&&u<.995&&v<.76};
function shoulders(g){// the top of the shoulder stays with the collar bone, else it swells when the arm hangs down
 const j=g.joints,dn=g.o.shoulder||0;for(const v of g.V){const wu=v.w.filter(x=>x[0]===6||x[0]===10||x[0]===5||x[0]===9).reduce((a,x)=>a+x[1],0),ax=Math.abs(v.p[0]);if(wu>0)v.p[1]-=dn*wu*smooth(.08,.19,ax)*(1-smooth(.24,.42,ax));for(const[c,u,s]of[[5,6,-1],[9,10,1]]){const w=v.w.find(x=>x[0]===u);if(!w)continue;const d=(v.p[0]*s-j[6][0]*-1),up=v.p[1]-j[6][1];const k=(1-smooth(-.02,.085,d))*smooth(-.03,.05,up)*.75;if(k<=0)continue;const q=v.w.find(x=>x[0]===c),m=w[1]*k;w[1]-=m;if(q)q[1]+=m;else v.w.push([c,m])}v.w=v.w.filter(x=>x[1]>1e-4).sort((a,b)=>b[1]-a[1]).slice(0,4);const s=v.w.reduce((a,x)=>a+x[1],0);v.w.forEach(x=>x[1]/=s)}}
const texs={};function sampler(key,name){const k=key+name;if(k in texs)return texs[k];let im;try{im=F.Q.texture(key,name)}catch(e){}if(!im)return texs[k]=()=>[200,200,200];return texs[k]=t=>{const x=(t[0]-Math.floor(t[0]))*im.w-.5,y=(t[1]-Math.floor(t[1]))*im.h-.5,i=Math.round(x),j=Math.round(y),u=x-i,v=y-j,U=[.5*(.5-u)**2,.75-u*u,.5*(.5+u)**2],V=[.5*(.5-v)**2,.75-v*v,.5*(.5+v)**2],r=[0,0,0];for(let a=0;a<3;a++)for(let b=0;b<3;b++){const o=(((j+b-1+im.h)%im.h)*im.w+(i+a-1+im.w)%im.w)*4,q=U[a]*V[b];for(let c=0;c<3;c++)r[c]+=im.data[o+c]*q}return r}}
// most frequent colour of a picture = its ground
const grounds={};function ground(key,name,point){if(point){return sampler(key,name)(point)}const k=key+name;if(k in grounds)return grounds[k];const f=sampler(key,name),M=new Map();for(let y=0;y<64;y++)for(let x=0;x<64;x++){const c=f([(x+.5)/64,(y+.5)/64]),q=c.map(v=>v>>4).join();const a=M.get(q)||[0,0,0,0];a[0]++;for(let i=0;i<3;i++)a[i+1]+=c[i];M.set(q,a)}const b=[...M.values()].sort((a,b)=>b[0]-a[0])[0];return grounds[k]=[b[1]/b[0],b[2]/b[0],b[3]/b[0]]}
const dens=(g,q)=>{let y=0,x=0,n=0;const c=g.cls[g.T[q[0]][3]];for(const i of q){const v=g.V[g.T[i][0]];y+=v.p[1];x+=Math.abs(v.p[0]);n++}y/=n;x/=n;return dens.base*(c==='eye'?.3:y>.66&&x<.2?3.2:x>.72?1.5:c==='shoes'||c==='tie'?1.3:c==='shoesole'||c==='black'?.6:1)};dens.base=900;
const NAMES={skin:[0,0],hair:[0,0],eye:[2,0],top:[+(process.env.KIND||0),0],pants:[+(process.env.KIND||0),0],tie:[0,0],shoes:[0,0],shoesole:[0,0],black:[0,0],cloth:[0,0],bag:[0,0],hat:[0,0],lens:[0,0],frame:[0,0]};
const clamped=f=>q=>f(q).map(x=>x<0?0:x>255?255:x);
const half=im=>{const n=im.w,h=n/2,d=new Uint8Array(h*h*4);for(let y=0;y<h;y++)for(let x=0;x<h;x++)for(let c=0;c<4;c++){const o=(y*2*n+x*2)*4+c;d[(y*h+x)*4+c]=(im.data[o]+im.data[o+4]+im.data[o+n*4]+im.data[o+n*4+4]+2)>>2}return{w:h,h,data:d}};
function run(arg,size=2048,after){const[n,lk]=arg.split(':'),o=A[n],t0=Date.now(),res={};const looks=lk?lk.split(','):Object.keys(o.looks);
 const prep=parts=>{const g=build(o,parts);shoulders(g);require('./posed.js')(g);g.group=i=>g.cls[i]==='eye'?'eye':g.cls[i];return g};
 const near0=atlas(prep(o.parts),size,dens);low();near0.V.forEach(v=>v.t0=v.t);
 // refine carries two texture places: t = game picture, s = atlas
 near0.secs.forEach((s,i)=>{s.kind=near0.cls[i]==='eye'?'eye':'plain'});const near=refine(near0,{levels:1,hold:.8});near.cls=near0.cls;near.key=near0.key;near.joints=near0.joints;near.o=o;near.bag=near0.bag;near.hat=near0.hat;res.near=near.T.length;res.mid=near0.T.length;
 const place=(g,w)=>{g.V.forEach(v=>{if(v.w.length>4)v.w.length=4});return g};
 const farG=atlas(prep(o.farParts),256,(g,q)=>dens(g,q)/8);farG.key=near0.key;farG.o=o;res.far=farG.T.length;
 let ar=0,an=0;const jj=near.joints;near.V.forEach(v=>{const x=Math.abs(v.p[0]);if(x>.27&&x<.38&&v.p[1]>.3){ar+=Math.hypot(v.p[1]-jj[6][1],v.p[2]-jj[6][2]);an++}});let neckY=-9;near.T.forEach(t=>{if(near.cls[t[3]]==='top')for(let k=0;k<3;k++){const p=near.V[t[k]].p;if(Math.abs(p[0])<.012&&p[2]>.05)neckY=Math.max(neckY,p[1])}});
 let hemY=.13;const LD=K.lids(near,jj[4][1]+(o.headY||0));res.eye=LD&&[+LD.open.toFixed(1),+LD.w.toFixed(1)];
 const TT={dots:near.cls.includes('top')?K.scatter(near,.026):null,lids:LD,collarY:o.collar?o.collar.y-.03:9,hemY:o.hemY||.128,sample:sampler,ink:(key,name,pal)=>{let im;try{im=F.Q.texture(key,name)}catch(e){}return require('./ink.js')(im||{w:4,h:4,data:new Uint8Array(64).fill(200)},key+name,pal)},ground,isHair:t=>hairUV(o,t),around:near.cls.includes('top')?K.around(near):null,armR:an?ar/an:.06,armX:o.armX||.205,armDrop:0,neckY};res.arm=[+(ar/(an||1)).toFixed(3),+neckY.toFixed(2)];
 for(const l of looks){const L=o.looks[l],pic=W.D+n+'_'+l+'.raw',ey=W.D+n+'_'+l+'_eye.raw';low();{const im=bake(near,size,clamped(K.painter(near,L,TT)));W.raw(pic,im);W.raw(pic.replace('.raw','_mid.raw'),half(im))}W.raw(ey,K.eyeOf(L,o));const eyeS=g=>s=>g.cls[s.index2]==='eye';const line=g=>(s,i)=>{const c=g.cls[i],[k,sh]=NAMES[c];return c==='eye'?`2 0 0 0 ${ey} - -`:`${k} ${sh} ${c==='shoes'||c==='black'?3:0} 0 ${pic} - -`};
  const eyeT=g=>({...g,V:g.V.map(v=>v),T:g.T});const w=(g,name,mid)=>{// eyes keep the place in their own picture
   const V=g.V.map(v=>({...v,u:v.s}));const isE=new Uint8Array(V.length);g.T.forEach(t=>{if(g.cls[t[3]]==='eye')for(let k=0;k<3;k++)isE[t[k]]=1});V.forEach((v,i)=>{if(isE[i])v.u=v.t});const ln=line(g);return W.write(name,{...g,V},mid?(s,i)=>ln(s,i).replace(pic,pic.replace('.raw','_mid.raw')):ln,'u')};
 const fp=W.D+n+'_'+l+'_far.raw';W.raw(fp,bake(farG,256,clamped(K.painter(farG,{...L,far:1,pattern:'none',top:!L.stripe||L.pattern==='none'?L.top:mix(L.top,L.stripe,.22)},TT))));const fl=(s,i)=>line(farG)(s,i).replace(pic,fp);const fV=farG.V.map(v=>({...v,u:v.s}));farG.T.forEach(t=>{if(farG.cls[t[3]]==='eye')for(let k=0;k<3;k++)fV[t[k]].u=farG.V[t[k]].t});W.write(n+'_'+l+'_far',{...farG,V:fV},fl,'u');
  res[l]=[w(near,n+'_'+l+'_near'),w({...near0},n+'_'+l+'_mid',1)]}
 if(after)after(K,near,farG,TT,size);
 res.pieces=near0.info2;res.ms=Date.now()-t0;console.log(n,JSON.stringify(res),JSON.stringify(near.info));return{near,near0}}
module.exports={run,build,shoulders};
if(require.main===module){low();run(process.argv[2],+process.argv[3]||2048)}
