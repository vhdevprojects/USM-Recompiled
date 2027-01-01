const USM_ROOT=require('../../../root.js');// Reads the mesh of a base figure from the original (only reads).
const K=require((USM_ROOT+'work/carnage/tools/pk.js')),L=K.L;
const FIG={spider:['ULTIMATE_SPIDERMAN','ULTIMATE_SPIDERMAN'],venom:['VENOM','VENOM'],carnage:['CH_VWR_CARNAGE','CARNAGE'],blacksuit:['USM_BLACKSUIT_COSTUME','USM_BLACKSUIT']};
let G;
function load(f){const [p,n]=FIG[f],q=K.parse(p);G=G||K.parse('GAME');
 const e=q.tl.meshfile.find(m=>K.nm(m.h).toUpperCase()===n),b=q.b.subarray(e.off,e.off+e.size),u=k=>b.readUInt32LE(k),fl=k=>b.readFloatLE(k),str=k=>b.subarray(k+4,k+32).toString('latin1').split('\0')[0];
 const texture=name=>{for(const o of [q,G]){const r=o.tl.tex.find(r=>K.nm(r.h).toLowerCase()===name.toLowerCase());if(r)return Buffer.from(o.b.subarray(r.off,r.off+r.size))}};
 const mats={};for(let j=0;j<u(8);j++)if(u(0x20+j*12)>>>24===1){const mm=u(0x24+j*12);mats[str(u(0x28+j*12))]={shader:str(u(mm+4)),tex:str(u(mm+0x18)),shade:str(u(mm+0x20)),tint:[0,1,2].map(k=>fl(mm+0x28+k*4)),flags:[0,1,2,3,4,5].map(k=>u(mm+0x38+k*4)),point:[fl(mm+0x50),fl(mm+0x54)]}}
 const lods=[];
 for(let i=0;i<u(8);i++){if(u(0x20+i*12)>>>24!==2)continue;const m=u(0x24+i*12),secs=[];
  const nl=u(m+24),lo=u(m+28),lod=[];for(let k=0;k<nl;k++)lod.push([u(lo+k*8).toString(16),fl(lo+k*8+4)]);
  for(let s=0;s<u(m+8);s++){const so=u(u(m+12)+s*8+4),mat=str(u(so)),st=u(so+0x48),vc=u(so+0x38),vo=u(so+0x3c),ic=u(so+0x2c),io=u(so+0x30),prim=u(so+0x28);
   const pal=[];for(let k=0;k<u(so+8);k++)pal.push(b.readUInt16LE(u(so+12)+k*2));
   const V=[];for(let v=0;v<vc;v++){const a=vo+v*st,w=[];for(let k=0;k<4;k++){const wt=fl(a+48+k*4);if(wt>0)w.push([pal[Math.round(fl(a+32+k*4))],wt])}V.push({p:[fl(a),fl(a+4),fl(a+8)],n:[fl(a+12),fl(a+16),fl(a+20)],t:[fl(a+24),fl(a+28)],w})}
   const T=[],I=[];let sum=0;for(let k=0;k<ic;k++){const x=b.readUInt16LE(io+k*2);I.push(x);sum=(Math.imul(sum,31)+x)>>>0}
   if(prim===5){for(let k=0;k+2<ic;k++){const [x,y,z]=I.slice(k,k+3);if(x!==y&&y!==z&&x!==z)T.push(k&1?[y,x,z]:[x,y,z])}}else for(let k=0;k+2<ic;k+=3)T.push(I.slice(k,k+3));
   secs.push({index:s,mat,m:mats[mat],prim,vc,ic,sum,V,T})}
  lods.push({secs,lod})}
 const bones=[];{let m;for(let i=0;i<u(8);i++)if(u(0x20+i*12)>>>24===2){m=u(0x24+i*12);break}for(let k=0;k<u(m+16);k++){const a=u(m+20)+k*64;bones.push([fl(a+48),fl(a+52),fl(a+56)])}}
 return{name:f,lods,mats,bones,texture}}
module.exports={load,L,K,FIG};
if(require.main===module)for(const f of ['spider','venom','carnage']){const g=load(f);const a=[9,9,9],b=[-9,-9,-9];for(const s of g.lods[0].secs)for(const v of s.V)for(let c=0;c<3;c++){a[c]=Math.min(a[c],v.p[c]);b[c]=Math.max(b[c],v.p[c])}console.log(f,a.map(x=>x.toFixed(2)),b.map(x=>x.toFixed(2)),g.lods.map(l=>l.lod));console.log(g.bones.map((b,i)=>i+':'+b.map(x=>x.toFixed(2))).join(' | '));for(const s of g.lods[0].secs){let c=0,o=[0,0,0];for(const t of s.T){const [p,q,r]=t.map(i=>s.V[i]);const e=[0,1,2].map(k=>q.p[k]-p.p[k]),f2=[0,1,2].map(k=>r.p[k]-p.p[k]);const n=[e[1]*f2[2]-e[2]*f2[1],e[2]*f2[0]-e[0]*f2[2],e[0]*f2[1]-e[1]*f2[0]];if(n[0]*p.n[0]+n[1]*p.n[1]+n[2]*p.n[2]>0)c++}console.log('  s',s.index,s.mat,'ccw',c,'/',s.T.length)}}
