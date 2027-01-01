// Control flow of one function: blocks, jump tables, calls, code pointers used as constants
const X=require('./x86');const {dec,rd32,TEXT,buf,BASE}=X;const inT=a=>a>=TEXT[0]&&a<TEXT[1];
const cache=new Map();const D=a=>{let d=cache.get(a);if(!d){d=dec(a);cache.set(a,d)}return d};
function table(ins,start){const m=ins.o[0];if(m.t!=='m'||m.x<0||m.sc!==4||!inT(m.d))return null;const r=[];
 // entries stand behind the code of the function; asm copies may use negative indexes (table end + reg*4)
 let a=m.d;while(r.length<2048){const v=rd32(a);if(!inT(v)||v<start-0x4000||v>m.d+0x8000)break;if(r.length&&tabs.has(a)&&a!==m.d)break;const q=dec(v);if(q.op==='bad'||q.op==='int3')break;r.push(v);a+=4}
 let neg=[];if(!r.length||m.b<0&&r.length<9){let b=m.d-4;while(neg.length<16){const v=rd32(b);if(!inT(v)||Math.abs(v-m.d)>0x400)break;neg.unshift(v);b-=4}}
 return{base:m.d,pos:r,neg}}
// a DLL of a mod: jump tables lie in its data, every entry is a relocated place; the jump may use the memory directly or a register
const MJ=X.MJ,REL=MJ?new Set(MJ.rel):null;
function mtable(ins,prev,start,isStart){let m=ins.o[0],reg=-1;if(m.t==='r'){for(let i=prev.length-1;i>=0&&i>prev.length-7;i--){const p=prev[i];if(p.op==='mov'&&p.o[0].t==='r'&&p.o[0].r===m.r){m=p.o[1];break}if(['call','icall','jcc'].includes(p.op))return null}}
 if(m.t!=='m'||m.x<0||m.sc!==4||m.b>=0||!REL.has(m.d)&&!(m.d>=X.DATA[0]&&m.d<X.DATA[1]))return null;const r=[];for(let a=m.d;REL.has(a)&&r.length<4096;a+=4){const v=rd32(a);if(!inT(v)||a!==m.d&&tabs.has(a)||isStart(v))break;r.push(v)}return r.length?{base:m.d,pos:r,neg:[],reg:ins.o[0].t==='r'?ins.o[0].r:-1}:null}
const tabs=new Set();const setD=(a,d)=>cache.set(a,d);
function flow(start,isStart,low=start){const ins=new Map(),lead=new Set([start]),work=[start],calls=new Set(),tails=new Set(),ptrs=new Set(),tables=new Map();const f={start,bad:[],ij:[],icalls:0,ins,lead,calls,tails,ptrs,tables,hi:start};
 const jump=(from,to)=>{if(to!==start&&isStart(to)||!MJ&&to<low-0x10&&!ins.has(to)||!inT(to)){tails.add(to);return}lead.add(to);if(!ins.has(to))work.push(to)};
 while(work.length){let a=work.pop();const prev=[];while(!ins.has(a)){const d=D(a);prev.push(d);if(d.op==='bad'){f.bad.push([a,d.why]);ins.set(a,d);break}ins.set(a,d);if(a+d.n>f.hi)f.hi=a+d.n;
   for(const o of d.o){if(o.t==='i'&&o.sz===4&&inT(o.v))ptrs.add(o.v)}
   const nx=a+d.n;
   if(d.op==='ret'||d.op==='int3')break;
   if(d.op==='jmp'){jump(a,d.to);break}
   if(d.op==='ijmp'){const t=MJ?mtable(d,prev.slice(0,-1),start,isStart):table(d,start);if(t&&(t.pos.length||t.neg.length)){tables.set(a,t);tabs.add(t.base);for(const v of [...t.pos,...t.neg]){lead.add(v);if(!ins.has(v))work.push(v)}}else f.ij.push(a);break}
   if(d.op==='call')calls.add(d.to);if(d.op==='icall')f.icalls++;
   if(d.op==='jcc'||d.op==='jecxz'||d.op==='loop'){jump(a,d.to);lead.add(nx)}
   if(nx!==start&&isStart(nx)&&d.op!=='call'){lead.add(nx)}
   if(isStart(nx)&&nx!==start){tails.add(nx);f.fall=nx;break}
   a=nx}}
 return f}
module.exports={tabs,setD,flow,D,inT,...X};
