'use strict';const USM_ROOT=require('../../../root.js');
const fs=require('fs'),path=require('path');
const P=process.env.PK||(USM_ROOT+'test-game/data/packs/pc/');
const L=require((USM_ROOT+'work/textures/pipeline/lib.js'));
const RT={1:'ANIMATION',2:'NAL_SKL',3:'ALS',4:'ENTITY',5:'EXT_ENT',6:'TEXTURE',9:'DESC',10:'SCN_ENT',12:'AUDIOBOX',14:'BOXTRIG',15:'SCRIPT',16:'SCRIPT_INST',18:'PANEL',19:'TEXTFILE',21:'MESH',22:'MORPH',23:'MATERIAL',24:'COLL',25:'PACK',26:'SCANIM',42:'GV',43:'SV',51:'MESHFILE',53:'MATFILE',54:'FXCACHE',55:'STATEGRAPH',56:'BASEAI',57:'CUTSCENE',58:'AIINTER',59:'GAB',60:'SNDALIAS',67:'IFCATTR'};
const VN=['parents','res','tex','meshfile','mesh','morphfile','morph','matfile','mat','animfile','anim','scanim','skel'];
let D;const dict=()=>D||(D=L.loadDict());
const nm=h=>dict().get(h>>>0)||('0x'+(h>>>0).toString(16));
function parse(n){const b=fs.readFileSync(P+n+'.PCPACK'),u=o=>b.readUInt32LE(o),u16=o=>b.readUInt16LE(o);
 const dir=u(0x18),base=u(0x1c),m=dir+16,al=(p,k)=>{const r=(p-dir)%k;return r?p+k-r:p;};
 const V=i=>u16(m+i*8+4);let p=al(m+0x2BC,8);p=al(p,4)+4*V(0);p=al(p,4);p=al(p,8);
 const o={b,base,dir,res:[],tl:{}};
 for(let i=0;i<V(1);i++,p+=16)o.res.push({h:u(p),t:u(p+4),off:base+u(p+8),size:u(p+12)});
 p=al(p,4);
 for(let v=2;v<13;v++){p=al(p,8);const a=o.tl[VN[v]]=[];for(let i=0;i<V(v);i++,p+=12)a.push({h:u(p),t:u(p+4)&255,size:u(p+4)>>>8,off:base+u(p+8)});p=al(p,4);}
 return o;}
module.exports={parse,nm,dict,RT,VN,P,L};
if(require.main===module){for(const n of process.argv.slice(2)){const o=parse(n);console.log('##',n,o.b.length,'base',o.base.toString(16));
 console.log(' hdr',[...Array(11).keys()].map(i=>o.b.readUInt32LE(i*4).toString(16)).join(' '));
 for(const r of o.res)console.log(' R',RT[r.t]||r.t,nm(r.h),r.off.toString(16),r.size);
 for(const k in o.tl)for(const r of o.tl[k])console.log(' T',k,r.t,nm(r.h),r.off.toString(16),r.size);}}
