'use strict';const USM_ROOT=require('../../../../root.js');
// Reads a figure (game pack), its costume (atlas picture, parts.mesh, covers) into one plain mesh. Read only.
const fs=require('fs'),U=USM_ROOT,P=require(U+'work/people/tools/ped.js'),Q=P.Q,read=require(U+'work/suitparts/tools/read.js');
const SU=U+'test-game/mods/suits/';
function atlasFile(name,p){const b=fs.readFileSync(p||SU+'_base/'+name+'.atlas'),n=b.readUInt32LE(4),r=[];let o=16;for(let i=0;i<n;i++){const s={lod:b.readUInt16LE(o),sec:b.readUInt16LE(o+2),vc:b.readUInt32LE(o+4)},nv=b.readUInt32LE(o+16),ni=b.readUInt32LE(o+20);o+=24;s.old=[];s.uv=[];s.I=[];for(let k=0;k<nv;k++,o+=6){s.old.push(b.readUInt16LE(o));s.uv.push([b.readUInt16LE(o+2)/65535,b.readUInt16LE(o+4)/65535])}for(let k=0;k<ni;k++,o+=2)s.I.push(b.readUInt16LE(o));r.push(s)}return r}
const lens={};const LENS=f=>{if(lens[f]===undefined){const p=SU+'_base/damage_'+(f==='venom'||f==='carnage'?f:f==='spider'?'cloth':'none')+'/lens.atlas';lens[f]=fs.existsSync(p)?atlasFile(0,p):null}return lens[f]};
// -> {f,V:[{p,n,t,s,w}],T:[[a,b,c,sec]],secs:[{mat,tex,kind}],inv}   t: texture place, s: atlas place (or -1)
// costumes with a model of their own: no atlas, the pictures of the model itself
const OWN=['usm_blacksuit','usm_wrestling','arachno_man','peter_hooded','peter_parker'];
// own new extra parts of a reworked costume: suits/<figure>/<id>.parts/ with parts.mesh, parts.dds and, if wanted, parts.json {"flat":[part numbers]} (these keep their exact shape and their own normals)
const ownParts=(f,suit)=>{const d=__dirname.replace(/\\/g,'/')+'/../suits/'+f+'/'+suit+'.parts/';return suit&&fs.existsSync(d+'parts.mesh')?d:null};
function figure(f,suit,variant=0,fresh=false){
 const passer=!['spider','venom','carnage',...OWN].includes(f),m=passer?P.load(f,variant):Q.load(f),V=[],T=[],secs=[];
 const start=[];{let o=0,last=-1;m.tris.forEach(t=>{const lo=Math.min(t[0],t[1],t[2]);if(start[t[3]]===undefined||lo<start[t[3]])start[t[3]]=lo})}
 const nw=f==='spider'&&require('./newsuits.js')[suit],dir=suit&&!(nw&&!nw.mesh)?SU+f+'/'+(nw?nw.mesh:suit)+'/':null,po=fresh?ownParts(f,suit):null,pj=po&&fs.existsSync(po+'parts.json')?JSON.parse(fs.readFileSync(po+'parts.json','utf8')):{},parts=po?read(po+'parts.mesh'):dir&&fs.existsSync(dir+'parts.mesh')?read(dir+'parts.mesh'):null;
 const at=passer||OWN.includes(f)?[]:atlasFile(f).filter(s=>s.lod===0);
 const base=[];if(!passer){let o=0;Q.FG.load(f).lods[0].secs.forEach((s,i)=>{base[i]=o;o+=s.V.length})}
 const vert=(v,t,s)=>{V.push({p:[...m.P.slice(v*3,v*3+3)],n:[...m.N.slice(v*3,v*3+3)],t,s,w:m.W[v].map(x=>[...x])});return V.length-1};
 m.secs.forEach((s,i)=>{const a=at.find(x=>x.sec===i);const tag={mat:s.mat,tex:s.tex,shade:s.shade,tint:s.tint,index:i};
  if(a){tag.kind='body';const c=parts&&parts.C.find(c=>c.lod===0&&c.sec===i),I=c?c.I:a.I,map=new Map();const g=k=>{if(!map.has(k)){const v=base[i]+a.old[k];map.set(k,vert(v,suit?a.uv[k]:[m.UV[v*2],m.UV[v*2+1]],a.uv[k]))}return map.get(k)};
   // whole surface is refined, hidden triangles are dropped afterwards, so that the cut never moves an edge
   const keep=new Set();for(let k=0;k<I.length;k+=3){const t=I.slice(k,k+3);keep.add([...t].sort((x,y)=>x-y).join())}
   for(let k=0;k<a.I.length;k+=3){const t=a.I.slice(k,k+3);T.push([...t.map(g),secs.length,!keep.has([...t].sort((x,y)=>x-y).join())])}}
  else if((f==='spider'?/eye/i.test(s.mat):/eye|mouth|teeth/i.test(s.mat))&&LENS(f)&&LENS(f).find(x=>x.lod===0&&x.sec===i)){tag.kind=/eye/i.test(s.mat)?'eye':'mouth';const a=LENS(f).find(x=>x.lod===0&&x.sec===i),map=new Map();const g=k=>{if(!map.has(k)){const v=base[i]+a.old[k];map.set(k,vert(v,[m.UV[v*2],m.UV[v*2+1]],a.uv[k]))}return map.get(k)};/* a cover for this section in parts.mesh hides the lens like it hides the body (skull of spirit_spider) */const c=parts&&parts.C.find(c=>c.lod===0&&c.sec===i),keep=c&&new Set();if(c)for(let k=0;k<c.I.length;k+=3)keep.add(c.I.slice(k,k+3).sort((x,y)=>x-y).join());for(let k=0;k<a.I.length;k+=3){const t=a.I.slice(k,k+3);T.push([...t.map(g),secs.length,!!keep&&!keep.has([...t].sort((x,y)=>x-y).join())])}}
  else{tag.kind=/eye|lens/i.test(s.mat)?'eye':/mouth|teeth/i.test(s.mat)?'mouth':'plain';const map=new Map();const g=v=>{if(!map.has(v))map.set(v,vert(v,[m.UV[v*2],m.UV[v*2+1]],[-1,-1]));return map.get(v)};for(const t of m.tris)if(t[3]===i)T.push([g(t[0]),g(t[1]),g(t[2]),secs.length,false])}
  secs.push(tag)});
 if(parts)parts.P.forEach((p,i)=>{if(!(p.l&(+process.env.PARTLOD||1)))return;const o=V.length;for(const v of p.V)V.push({p:v.p,n:v.n,t:v.t,s:[-1,-1],w:v.w});for(let k=0;k<p.I.length;k+=3)T.push([p.I[k]+o,p.I[k+1]+o,p.I[k+2]+o,secs.length,false]);secs.push({mat:'part'+i,kind:'part',tex:'parts',index:i,arm:!!(p.l&0x40000),flat:!!(pj.flat&&pj.flat.includes(i))})});
 /* layers that only exist from a damage level on (parts.json levels + rows) */const late=pj.levels?Object.entries(pj.levels).filter(([,q])=>q[0]>0).map(([l])=>pj.rows[l]):[];return{f,suit,V,T,secs,inv:m.inv,m,dir,partDir:po,late}}
module.exports={figure,ownParts,OWN,P,Q,SU,U,fs};
