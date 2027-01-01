'use strict';const USM_ROOT=require('../../../../root.js');
// Portraits for the health bar: head from the files of the costume, drawn style, one portrait.dds per costume (256x256 DXT5, 87 KB).
//   node portrait.js                     everything that is still missing (costumes, originals, costumes of the game)
//   node portrait.js spider [id,id,...]  only this figure (spider|venom|carnage), original = without a costume
//   node portrait.js gamecostumes            costumes of the game
//   --renew   make existing ones anew      --via=<folder>  other costume files (laid out like mods\suits)
//   --contactsheet only make the contact sheet contactsheet.png anew (otherwise done at the end)
// Result: suits\<figure>\<id>\portrait.dds and suits\_base\portrait_<name>.dds, to be copied to mods\suits.
const fs=require('fs'),path=require('path'),T=(USM_ROOT+'work/suits/tools/');
const Q=require(T+'pose.js'),B=require(T+'cardpictures.js'),{R,L}=Q,{dds}=require((USM_ROOT+'work/suitart/kernel/bakeout.js'));
const args=process.argv.slice(2),flag=n=>args.find(a=>a.startsWith('--'+n)),plain=args.filter(a=>!a.startsWith('--'));
const IN=((flag('via=')||'').slice(6)||(USM_ROOT+'test-game/mods/suits')).replace(/\\/g,'/').replace(/\/?$/,'/'),OUT=__dirname.replace(/\\/g,'/')+'/../mods/suits/';
const FIGURES=['spider','venom','carnage'],COSTUMES=['usm_blacksuit','usm_wrestling','arachno_man','peter_hooded','peter_parker','venom_spider'];
const S=256,BIG=4,W=S*BIG;                 // worked out at four times the size
const YAW={venom:24,carnage:20},INK=[11,10,20],PAPER=[247,241,227];
const read=f=>L.decodeDDS(fs.readFileSync(f)),solid=t=>{for(let i=3;i<t.data.length;i+=4)t.data[i]=255;return t};

// Only the head: bone of the highest point and all that hangs on the head
function head(m){let top=0;for(let v=0;v<m.n;v++)if(m.P[v*3+1]>m.P[top*3+1])top=v;
 const b=[...m.W[top]].sort((a,c)=>c[1]-a[1])[0][0],y=m.bones[b][1],near=new Set(m.bones.map((p,i)=>i).filter(i=>m.bones[i][1]>=y-.02&&Math.abs(m.bones[i][0])<.35));
 const in_=v=>m.W[v].reduce((s,[k,w])=>s+(near.has(k)?w:0),0)>.5,keep=[];m.tris.forEach((t,i)=>{if(in_(t[0])+in_(t[1])+in_(t[2])>=2)keep.push(i)});return keep}
function part(m,keep,cuv){const c=cuv&&new Float32Array(keep.length*6);if(c)keep.forEach((k,i)=>c.set(cuv.subarray(k*6,k*6+6),i*6));return{m:{...m,tris:keep.map(k=>m.tris[k])},cuv:c}}

// Median per channel: takes away fine web lines that only turn grey in 45 pixels, eyes and patterns stay
function median(im,r){const n=im.w,o=new Uint8Array(im.data),s=Math.max(1,r>>2),v=[[],[],[]];for(let y=0;y<n;y++)for(let x=0;x<n;x++){const i=(y*n+x)*4;if(!im.data[i+3])continue;v[0].length=v[1].length=v[2].length=0;
  for(let b=-r;b<=r;b+=s)for(let a=-r;a<=r;a+=s){const X=x+a,Y=y+b;if(X<0||Y<0||X>=n||Y>=n)continue;const j=(Y*n+X)*4;if(im.data[j+3]<128)continue;for(let c=0;c<3;c++)v[c].push(im.data[j+c])}
  if(v[0].length)for(let c=0;c<3;c++){v[c].sort((p,q)=>p-q);o[i+c]=v[c][v[c].length>>1]}}return o}
// Distance of every pixel to the figure, roughly in two passes
function distance(a,n){const d=new Float32Array(n*n);for(let i=0;i<n*n;i++)d[i]=a[i*4+3]>127?0:1e6;const s=(i,j,k)=>{if(d[j]+k<d[i])d[i]=d[j]+k};
 for(let y=1;y<n-1;y++)for(let x=1;x<n-1;x++){const i=y*n+x;s(i,i-1,1);s(i,i-n,1);s(i,i-n-1,1.414);s(i,i-n+1,1.414)}
 for(let y=n-2;y>0;y--)for(let x=n-2;x>0;x--){const i=y*n+x;s(i,i+1,1);s(i,i+n,1);s(i,i+n+1,1.414);s(i,i+n-1,1.414)}return d}

function portrait(m,o,file){
 const keep=m.head=m.head||head(m),{m:h,cuv}=part(m,keep,o.cuv),yaw=YAW[m.f]||YAW[m.f.split('_')[0]]||18,q={P:m.P,N:m.N};
 const c=Q.fit(h,q,yaw,0,W,W,.075),im=R.view(h,{tex:o.tex,cut:o.cut,shade:o.shade,cuv,posed:q,yaw,pitch:0,w:W,h:W,ss:1,line:3,alpha:true,...c});
 const flat=median(im,12),D=im.data,dist=distance(D,W),out=new Uint8Array(W*W*4);
 for(let i=0;i<W*W;i++){const j=i*4;let k;
  if(D[j+3]>127){k=[0,1,2].map(c=>D[j+c]*.35+flat[j+c]*.65);
   // strong, bright colours; very dark costumes get a little blue, so that the shape stays visible
   const l=(k[0]*3+k[1]*6+k[2])/10;k=k.map((v,c)=>{v=l+(v-l)*1.15;v=255*Math.pow(Math.min(1,Math.max(0,v/255*1.42)),.86);return v+[14,16,30][c]*(1-Math.min(1,l/70))})}
  else if(dist[i]<20)k=INK;else if(dist[i]<34)k=PAPER;else{out.set([...INK,0],j);continue}
  out.set(k.map(v=>Math.max(0,Math.min(255,v))),j);out[j+3]=255}
 const res=new Uint8Array(S*S*4);for(let y=0;y<S;y++)for(let x=0;x<S;x++){const s=[0,0,0,0];for(let b=0;b<BIG;b++)for(let a=0;a<BIG;a++){const j=((y*BIG+b)*W+x*BIG+a)*4,w=out[j+3];for(let c=0;c<3;c++)s[c]+=out[j+c]*w;s[3]+=w}const j=(y*S+x)*4;for(let c=0;c<3;c++)res[j+c]=s[3]?s[c]/s[3]:INK[c];res[j+3]=s[3]/BIG/BIG}
 fs.mkdirSync(path.dirname(file),{recursive:true});dds({w:S,h:S,data:res},file,'BC3_UNORM');console.log(path.relative(OUT,file))}

// Without a costume. With the large black areas Carnage only looks dark in a small space
function plainLook(m){const o=Q.original(m);if(m.f==='carnage'){const s=o.shade;o.shade=x=>s(x)==='ink'?'soft':s(x)}return o}
function suit(m,A,d){const ini=f=>fs.existsSync(d+f)?read(d+f):null,b=ini('body.dds'),e=ini('eye.dds'),mo=ini('mouth.dds'),fig=m.f,sh=((fs.readFileSync(d+'suit.ini','latin1').match(/^Shade=\s*(\w*)/m)||[])[1])||'ink';if(e&&fig!=='venom')solid(e);if(mo)solid(mo);
 const org=m.org=m.org||Q.original(m),kind=i=>A.has.has(i)?'b':/eye/i.test(m.secs[i].mat)?'e':'m';
 return{cuv:A.cuv,tex:i=>({b,e,m:mo})[kind(i)]||org.tex(i),cut:i=>fig==='venom'&&kind(i)==='e',shade:s=>kind(m.secs.indexOf(s))==='b'?sh:'soft'}}
function sheet(){const F=require('fs'),all=[...FIGURES.flatMap(f=>[OUT+'_base/portrait_'+f+'.dds',...(F.existsSync(OUT+f)?F.readdirSync(OUT+f).map(i=>OUT+f+'/'+i+'/portrait.dds'):[])]),...COSTUMES.map(c=>OUT+'_base/portrait_'+c+'.dds')].filter(f=>F.existsSync(f)),rows=[];
 const BG=f=>/\/venom\/|_venom/.test(f)?[74,36,117]:/\/carnage\/|_carnage/.test(f)?[58,10,24]:[42,63,143];
 all.forEach((f,i)=>{const im=read(f),o=(n,W2)=>{const d=new Uint8Array(W2*n*4),bg=BG(f);for(let y=0;y<n;y++)for(let x=0;x<n;x++){const s=[0,0,0],k=S/n,x0=x*k|0,y0=y*k|0,x1=Math.max(x0+1,(x+1)*k|0),y1=Math.max(y0+1,(y+1)*k|0);let c=0;for(let b=y0;b<y1;b++)for(let a=x0;a<x1;a++){const j=(b*S+a)*4,w=im.data[j+3]/255;for(let q=0;q<3;q++)s[q]+=im.data[j+q]*w+bg[q]*(1-w);c++}d.set([s[0]/c,s[1]/c,s[2]/c,255],(y*W2+x)*4)}return{w:W2,h:n,data:d}};
  const g=o(128,128),s=o(45,45),d=new Uint8Array(180*128*4);for(let j=3;j<d.length;j+=4)d[j]=255;for(let y=0;y<128;y++)d.set(g.data.subarray(y*512,y*512+512),y*720);for(let y=0;y<45;y++)d.set(s.data.subarray(y*180,y*180+180),((y+41)*180+131)*4);
  (rows[i/8|0]=rows[i/8|0]||[]).push({w:180,h:128,data:d})});
 F.writeFileSync(__dirname+'/contactsheet.png',L.encodePNG(R.sheet(rows)));console.log(all.length+' portraits -> contactsheet.png')}

if(!flag('contactsheet')){const one=(file,make)=>{if(flag('renew')||!fs.existsSync(file))portrait(...make(),file)};
 const pick=plain[1]&&plain[1].split(',');
 for(const f of FIGURES.filter(f=>!plain[0]||plain[0]===f)){let m,A;const need=()=>{m=m||Q.load(f);A=A||B.atlas(m)};
  if(!pick||pick.includes('original'))one(OUT+'_base/portrait_'+f+'.dds',()=>{need();return[m,plainLook(m)]});
  for(const id of (fs.existsSync(IN+f)?fs.readdirSync(IN+f):[]).filter(i=>(!pick||pick.includes(i))&&fs.existsSync(IN+f+'/'+i+'/body.dds')))one(OUT+f+'/'+id+'/portrait.dds',()=>{if(fs.existsSync(IN+f+'/'+id+'/parts.mesh')){const x=require('./poses.js').load(id);return[x.m,{...x.o,shade:s=>s.mat==='cloth'?'mask':x.o.shade(s)}]}need();return[m,suit(m,A,IN+f+'/'+id+'/')]})}
 if(!plain[0]||plain[0]==='gamecostumes')for(const c of COSTUMES)if(!pick||pick.includes(c))one(OUT+'_base/portrait_'+c+'.dds',()=>{const m=Q.load(c);return[m,Q.original(m)]})}

