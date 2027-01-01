// all parts of the original vehicles by file name, and how the cars are put together
const P=require('./pack.js');const lib=new Map(),pk=new Map();function load(n){if(pk.has(n))return;const p=P.open(n);pk.set(n,p);if(p)for(const e of p.meshfile)for(const m of P.meshes(p,e))if(!lib.has(m.name))lib.set(m.name,m)}
const pts=m=>m.secs.flatMap(s=>{const o=[];for(let i=0;i<s.pos.length;i+=3)o.push([s.pos[i],s.pos[i+1],s.pos[i+2]]);return o});
function align(A,B,x0,x1){const n=new Map();let bn=0,b=[0,0,0];for(const a of A)for(const c of B){const d=[a[0]-c[0],a[1]-c[1],a[2]-c[2]];if(d[0]<x0||d[0]>x1||Math.abs(d[1])>1.4||Math.abs(d[2])>2)continue;const k=d.map(x=>Math.round(x*50)).join();const q=(n.get(k)||0)+1;n.set(k,q);if(q>bn)bn=q,b=k.split(',').map(x=>x/50)}return[b,bn]}
module.exports={load,lib,pts,align,P};
