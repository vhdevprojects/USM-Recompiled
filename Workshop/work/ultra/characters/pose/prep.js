const USM_ROOT=require('../../../../root.js');const fs=require('fs'),K=require((USM_ROOT+'work/carnage/tools/pk.js'));const D=__dirname+'/d/';
const T=(process.argv[2]||'CITY_ARENA,CITY_GMU_WOMAN,CITY_GMU_MAN,ULTIMATE_SPIDERMAN').split(',');
for(const n of T){const p=K.parse(n);for(const r of p.tl.skel)if(r.size>600)fs.writeFileSync(D+K.nm(r.h)+'.skel',p.b.subarray(r.off,r.off+r.size)),console.log(n,K.nm(r.h),r.size);
 const F=p.tl.animfile;for(const a of p.tl.anim){const z=p.b.readUInt32LE(a.off+4)||0;const e=z?a.off+z:Math.min(...F.map(f=>f.off+f.size).filter(x=>x>a.off));fs.writeFileSync(D+K.nm(a.h)+'.anim',p.b.subarray(a.off,Math.min(e,a.off+60000)))}}
