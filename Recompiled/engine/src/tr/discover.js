const fs=require('fs');const F=require('./func');const {flow,D,inT,rd32,TEXT,DATA,buf,BASE}=F;
const B=a=>buf[a-BASE];const starts=new Map();const queue=[];const fn=new Map();const isS=a=>starts.has(a);
const add=(a,why)=>{if(!starts.has(a)&&inT(a)){starts.set(a,why);queue.push(a)}};
const clean=a=>{const p=B(a-1);if(p===0xcc||p===0x90||p===0xc3)return true;if(B(a-3)===0xc2&&B(a-1)===0)return true;if(B(a-5)===0xe9||B(a-2)===0xeb)return true;return (a&15)===0};
// protection-like stubs of the original exe (return address used as data): left out on purpose, only counted
const stub=a=>B(a)===0xb8&&B(a+5)===0x59&&B(a+6)===0x8d&&B(a+7)===0x04&&B(a+8)===0x08&&B(a+9)===0x8b&&B(a+10)===0x00&&B(a+11)===0xff&&B(a+12)===0xe0;
const excluded=new Set();for(let a=TEXT[0];a<TEXT[1]-16;a++)if(stub(a))excluded.add(a);
const callers=new Set();const tryF=a=>{const f=flow(a,isS);return f.bad.length?null:f};
const why={};
function run(){while(queue.length){const a=queue.pop();if(excluded.has(a))continue;const f=flow(a,isS);fn.set(a,f);for(const c of f.calls){add(c,'call');if(excluded.has(c))callers.add(a)}for(const c of f.tails)add(c,'tail');for(const p of f.ptrs)if(!f.ins.has(p)&&clean(p)&&D(p).op!=='bad')cand.set(p,'imm')}}
const cand=new Map();
function good(a){if(starts.has(a)||excluded.has(a))return false;const f=flow(a,isS);return f.bad.length===0}
function cands(){for(const[a,w]of cand)if(good(a))add(a,w);cand.clear()}
add(0x8223d6,'entry');run();const s0=starts.size;
for(let a=DATA[0];a<DATA[1];a+=4){const v=rd32(a);if(inT(v)&&clean(v)&&!excluded.has(v)&&good(v))add(v,'data')}
if(fs.existsSync('../out/extra.txt'))for(const x of fs.readFileSync('../out/extra.txt','utf8').split(/\s+/).filter(Boolean))add(parseInt(x,16),'found at run time');
run();for(let i=0;i<10&&cand.size;i++){cands();run()}
const s1=starts.size;
// EH handler tables: pointers into the middle of code (funclets)
for(let a=0x8dc000;a<DATA[1];a+=4){const v=rd32(a);if(inT(v)&&!starts.has(v)&&!excluded.has(v)&&v>=0x828000&&good(v))add(v,'eh')}run();for(let i=0;i<10&&cand.size;i++){cands();run()}
const s2=starts.size;
// gaps
const cov=new Uint8Array(TEXT[1]-TEXT[0]);const mark=()=>{cov.fill(0);for(const f of fn.values()){for(const[a,d]of f.ins)if(d.op!=='bad')cov.fill(1,a-TEXT[0],a-TEXT[0]+d.n);for(const t of f.tables.values())cov.fill(2,t.base-TEXT[0]-t.neg.length*4,t.base-TEXT[0]+t.pos.length*4);
  for(const d of f.ins.values())if((d.op==='movzx'||d.op==='mov')&&d.o[1]?.t==='m'&&d.o[1].sz===1&&inT(d.o[1].d)){let a=d.o[1].d-TEXT[0];while(cov[a]===0&&a<cov.length&&buf[a+TEXT[0]-BASE]!==0xcc)cov[a++]=2}}};
let rounds=0,gapn=0;for(;rounds<8;rounds++){mark();let n=0;for(let a=TEXT[0];a<TEXT[1];a++){if(cov[a-TEXT[0]])continue;if(a>TEXT[0]&&!cov[a-1-TEXT[0]]&&!clean(a))continue;const b=B(a);if(b===0xcc||b===0x90||b===0)continue;if(good(a)){add(a,'gap');n++;const f=flow(a,isS);a=f.hi-1}}run();for(let i=0;i<10&&cand.size;i++){cands();run()}gapn+=n;if(!n)break}
mark();let code=0,tab=0,pad=0,gap=0,gaps=[];for(let i=0;i<cov.length;i++){if(cov[i]===1)code++;else if(cov[i]===2)tab++;else{const b=buf[i+0x1000];if(b===0xcc||b===0x90)pad++;else{gap++;if(!gaps.length||gaps[gaps.length-1][1]!==i+TEXT[0])gaps.push([i+TEXT[0],i+TEXT[0]+1]);else gaps[gaps.length-1][1]++}}}
let ij=0,ijf=0,jt=0,ic=0,icf=0,bad=0,calls=0;for(const f of fn.values()){ij+=f.ij.length;if(f.ij.length)ijf++;jt+=f.tables.size;ic+=f.icalls;if(f.icalls)icf++;if(f.bad.length)bad++;calls+=[...f.ins.values()].filter(d=>d.op==='call').length}
for(const w of starts.values())why[w]=(why[w]||0)+1;
const st={functions:fn.size,why,fromEntry:s0,afterData:s1,afterEH:s2,textBytes:cov.length,code,tab,pad,gap,gapCount:gaps.length,jumpTables:jt,unresolvedIndirectJumps:ij,functionsWithThem:ijf,indirectCallSites:ic,functionsWithICalls:icf,directCallSites:calls,functionsWithBadOpcodes:bad,excludedStubs:excluded.size,functionsCallingStubs:callers.size};
console.log(st);fs.mkdirSync('../out',{recursive:true});
// False starts: constants that look like addresses in the middle of a function (005F0070 = "p_" in two byte letters), found by
// the mods agent. A function never runs into the next one and never jumps there on a condition, so such a start is no border:
// the function around it stays whole, the start stays as an entry of its own (gen: rt_middle reports it if it is ever used).
const into=new Map();for(const a of [...starts.keys()].sort((x,y)=>x-y)){if(!fn.has(a))continue;const f=flow(a,isS);for(const d of f.ins.values()){const go=t=>{if(isS(t)&&t!==a&&a<t&&!into.has(t))into.set(t,a)};if(d.op==='jcc'||d.op==='jecxz'||d.op==='loop')go(d.to);if(!['jmp','ret','int3','ijmp','bad','call','icall'].includes(d.op))go(d.a+d.n)}}
const direct=new Set();for(const f of fn.values())for(const c of f.calls)direct.add(c);const FS=new Map();for(const[t,a]of into)if(!direct.has(t))FS.set(t,a);for(const[t,a]of FS){let r=a;while(FS.has(r))r=FS.get(r);FS.set(t,r)}
console.log('false starts '+FS.size+', called directly although run into: '+[...into.keys()].filter(t=>direct.has(t)).map(t=>t.toString(16)).join(' '));
fs.writeFileSync('../out/functions.json',JSON.stringify({st,falseStarts:[...FS],starts:[...starts].filter(x=>fn.has(x[0])),excluded:[...excluded],callers:[...callers],gaps:gaps.filter(g=>g[1]-g[0]>16)}));
const big=gaps.sort((a,b)=>(b[1]-b[0])-(a[1]-a[0])).slice(0,30);console.log(big.map(g=>g[0].toString(16)+'+'+(g[1]-g[0])).join(' '));
const IJ={};for(const f of fn.values())for(const a of f.ij){const d=D(a);const k=d.o[0].t+':'+(d.o[0].d>=0x86f000&&d.o[0].b<0&&d.o[0].x<0?'abs':d.o[0].b+','+d.o[0].x);IJ[k]=(IJ[k]||0)+1}console.log(IJ);
console.log([...fn.values()].filter(f=>f.bad.length).slice(0,40).map(f=>f.start.toString(16)+':'+starts.get(f.start)+':'+f.bad[0][1]).join(' '));
