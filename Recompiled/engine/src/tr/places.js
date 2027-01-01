// node places.js DLL : every place the mod changes (out/scan0.bin, scan1.bin) -> out/places.json, one entry per instruction group
const fs=require('fs');const {flow,D,inT,buf,BASE}=require('./func');const J=JSON.parse(fs.readFileSync('../out/functions.json'));{const no=new Set((J.falseStarts||[]).map(x=>x[0]));J.starts=J.starts.filter(s=>!no.has(s[0]))}const S=new Map(J.starts);const isS=a=>S.has(a);
let A,B,dl=0,ds=0;
// COFF symbols of the DLL
const Y=[];// symbols of the DLL: not needed here
const sym=a=>{a-=dl;let l=0,h=Y.length;while(l<h){const m=l+h>>1;if(Y[m][0]<=a)l=m+1;else h=m}return l?Y[l-1][1]+(a-Y[l-1][0]?'+'+(a-Y[l-1][0]).toString(16):''):'?'};const inD=a=>a>=dl&&a<dl+ds;
const own=new Map();for(const[a]of J.starts){const f=flow(a,isS);for(const[x,d]of f.ins)for(let i=0;i<d.n;i++){const k=own.get(x+i);if(!k)own.set(x+i,[[x,a]]);else if(!k.some(q=>q[0]===x))k.push([x,a])}}
function analyze(a_,b_,l_,n_){A=a_;B=b_;dl=l_;ds=n_;const N=A.length,ch=[];for(let i=0x1000;i<N;i++)if(A[i]!==B[i])ch.push(i+BASE);
const R=[];let seen=new Set();const hex=(q,a,n)=>q.toString('hex',a-BASE,a-BASE+n);
for(const a of ch){if(seen.has(a))continue;const own1=own.get(a)||[null];const mark=R.length;for(const q of own1){one(a,q);}if(own1.length>1){const good=R.slice(mark).filter(r=>r.k!=='other'&&r.k!=='nop');if(good.length)R.splice(mark,R.length,...good)}}
function one(a,q){
 if(!inT(a)){const b=a&~3;for(let i=0;i<4;i++)seen.add(b+i);const v=B.readUInt32LE(b-BASE);R.push({a:b,k:inD(v)?'data->dll':'data',n:4,was:hex(A,b,4),now:hex(B,b,4),to:inD(v)?sym(v):undefined});return}
 if(!q){const b=a;let n=1;while(A[b-BASE+n]!==B[b-BASE+n]&&n<4)n++;for(let i=0;i<n;i++)seen.add(b+i);const v=B.readUInt32LE((a&~3)-BASE);R.push({a,k:'text-data',n,was:hex(A,a,n),now:hex(B,a,n),to:inD(v)?sym(v):undefined});return}
 const s=q[0],d=D(s),c=B[s-BASE];const put=(k,n,x)=>{for(let i=0;i<n;i++)seen.add(s+i);R.push({a:s,k,n,f:q[1],op:d.op,was:hex(A,s,n),now:hex(B,s,n),...x})};
 if((c===0xe8||c===0xe9)&&(s!==a||A[s-BASE]!==c||d.op==='call'||d.op==='jmp')){// call or jump, whole instructions and nops behind it
  let n=d.n;while(n<5)n+=D(s+n).n;while(B[s+n-BASE]===0x90&&A[s+n-BASE]!==0x90)n+=D(s+n).n;let bad=0;for(let i=5;i<n;i++)if(B[s-BASE+i]!==0x90)bad++;const to=s+5+B.readInt32LE(s-BASE+1)>>>0;
  put(c===0xe8?'call':S.has(s)?'head':'jump',n,{to:inD(to)?sym(to):to.toString(16),rest:bad||undefined});return}
 if(c===0x90&&d.op!=='nop'){let n=0;while(B[s-BASE+n]===0x90&&n<64)n+=D(s+n).n;let part=0;for(let i=0;i<n;i++)if(B[s-BASE+i]!==0x90)part=1;put('nop',n,{part:part||undefined});return}
 // value inside of the instruction?
 let i0=a-s,i1=i0;for(let i=i0;i<d.n;i++)if(A[s-BASE+i]!==B[s-BASE+i])i1=i;let imm=0,disp=0;for(const o of d.o){if(o.t==='i')imm=(d.op==='shl'||d.op==='shr'||d.op==='sar')?1:o.sz===4&&d.n-1>=4&&!((d.op==='push'||B[s-BASE]===0x83||B[s-BASE]===0x6b)&&d.n<5||B[s-BASE]===0x83||B[s-BASE]===0x6b)?4:o.sz===2?2:1;if(o.t==='m')disp=o.d===0&&o.b>=0?0:((o.d|0)>=-128&&(o.d|0)<=127&&o.b>=0)?1:4}
 const e=d.n;if(imm&&i0>=e-imm){const v=imm===4?B.readUInt32LE(s-BASE+e-4):0;put('imm',d.n,{at:s+e-imm,sz:imm,to:inD(v)?sym(v):undefined});return}
 if(disp&&i0>=e-imm-disp&&i1<e-imm){const at=s+e-imm-disp;const v=disp===4?B.readUInt32LE(at-BASE):0;put('disp',d.n,{at,sz:disp,to:inD(v)?sym(v):undefined});return}
 put('other',d.n)}
return R}
const key=r=>[r.a,r.k,r.n,r.k==='other'?r.now:''].join();
module.exports={analyze,key};
if(require.main===module){const t=fs.readFileSync('../out/scan.txt','utf8').trim().split(' ').map(x=>parseInt(x,16));const R=analyze(fs.readFileSync('../out/scan0.bin'),fs.readFileSync('../out/scan1.bin'),...t);const C={};for(const r of R)C[r.k]=(C[r.k]||0)+1;console.log(R.length,C);console.log(R.filter(r=>r.a>=0x601ff0&&r.a<0x602010))}
