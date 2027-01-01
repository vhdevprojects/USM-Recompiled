'use strict';// Skeletons and animations of the figures as files into d\
const fs=require('fs'),K=require('../../carnage/tools/pk.js');
const find=(want)=>{for(const f of fs.readdirSync(K.P).filter(f=>/PCPACK$/i.test(f)&&fs.statSync(K.P+f).size<4e6)){let q;try{q=K.parse(f.slice(0,-7))}catch(e){continue}for(const r of [...q.tl.skel,...q.res.filter(r=>r.t===2)])if(K.nm(r.h).toUpperCase()===want&&r.size>1000)return{q,r,f}}};
for(const n of ['ULTIMATE_SPIDERMAN','VENOM','CARNAGE','USM_BLACKSUIT','USM_WRESTLING','ARACHNO_MAN','PETER_HOODED','PETER_PARKER','VENOM_SPIDER']){const x=find(n);if(!x){console.log('no skeleton',n);continue}console.log(n,x.f,x.r.size);fs.writeFileSync('d/'+n+'.skel',x.q.b.subarray(x.r.off,x.r.off+x.r.size))}
for(const n of ['ULTIMATE_SPIDERMAN','VENOM','CH_VWR_CARNAGE']){const p=K.parse(n),f=p.tl.animfile[0];for(const a of p.tl.anim){const z=p.b.readUInt32LE(a.off+4)||0;fs.writeFileSync('d/'+K.nm(a.h)+'.anim',p.b.subarray(a.off,z?a.off+z:f.off+f.size))}}
