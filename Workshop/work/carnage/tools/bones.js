const K=require('./pk.js');
function bones(p,n){const o=K.parse(p);const r=o.res.find(r=>K.nm(r.h)===n&&r.t===4);const b=o.b.subarray(r.off,r.off+r.size);const out=[];
 for(let i=0;i<b.length-64;i+=4)if(b.readUInt32LE(i)===0x7ace5bad&&b.readUInt32LE(i+4)===0xc130){const nm=K.nm(b.readUInt32LE(i+16));for(let k=i+20;k<i+80;k+=4){if(b.readUInt32LE(k)===0xffff){const v=b.readUInt32LE(k+4);out[v&0xffff]=nm;break;}}}
 return out;}
function mesh(p,n){const o=K.parse(p);const r=o.tl.meshfile.find(r=>K.nm(r.h)===n);const b=Buffer.from(o.b.subarray(r.off,r.off+r.size));const u=x=>b.readUInt32LE(x);
 let d=u(12)*4===0x80?0:0;const ms=[];let e=0x20;for(let i=0;i<u(8);i++){}
 for(let k=0x20;k<0x20+u(8)*12;k+=12){if((u(k)>>>24)===2)ms.push(u(k+4));}
 const M=ms.map(m=>({off:m,name:u(m),nsec:u(m+8),sec:u(m+12),nb:u(m+16),bo:u(m+20)}));
 return {b,M};}
module.exports={bones,mesh};
if(require.main===module){const v=bones('VENOM','VENOM'),c=bones('CH_VWR_CARNAGE','CARNAGE');console.log(v.length,v.join());console.log(c.length,c.join());
for(const [p,n,bn] of [['VENOM','VENOM',v],['CH_VWR_CARNAGE','CARNAGE',c]]){const m=mesh(p,n);console.log(m.M.map(x=>JSON.stringify(x)).join('\n'));const M=m.M[0];for(let i=0;i<M.nb;i++){const f=[];for(let k=0;k<16;k++)f.push(m.b.readFloatLE(M.bo+i*64+k*4).toFixed(3));console.log(i,(bn[i]||'?').padEnd(18),f.join(' '));}}}
