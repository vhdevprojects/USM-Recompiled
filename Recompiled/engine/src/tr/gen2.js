// x86 -> C, second generation. node gen2.js OUTDIR [hooks=A,..] [calls=A,..] [exact=1] [lim=]
// Calling convention inside: u64 g_ADDR(CPU*c,u32 esp,u32 ecx) returns esp | eax<<32. void f_ADDR(CPU*) stays as the
// interface for hosts and mods. For the whole program is worked out which registers a function reads (LI), changes (CL) and
// which of the changed ones somebody reads afterwards (RL): only those go through memory at a call.
// ebx, ebp, esi, edi: if it is shown that a function restores them, saving and restoring are left out.
// live=FILE as in gen.js: functions with places a mod can change, late entries and false starts are written by gen.js in the
// first form (void f_ADDR, all registers in memory); here they count as functions that read and change everything.
// exact=1: everything is written back and nothing is left out (for the comparison with the original code).
const fs=require('fs');const F=require('./func');const {flow,D}=F;
const WRITTEN=new Set();const WF=(f,t)=>{WRITTEN.add(f.split('/').pop());let o=null;try{o=fs.readFileSync(f,'utf8')}catch{}fs.writeFileSync(f,t)};
const MJ=F.MJ;const COLD=/\.(cold|part\.0\.cold)(\.\d+)?$/;const J=MJ?{starts:MJ.fn.filter(x=>!COLD.test(x[1])).map(x=>[x[0],'sym'])}:JSON.parse(fs.readFileSync('../out/functions.json'));const starts=new Map(J.starts.map(s=>[s[0],s[1]]));const FIRST=!MJ&&fs.existsSync(__dirname+'/first.json')?JSON.parse(fs.readFileSync(__dirname+'/first.json','utf8')):{middles:[],tables:[]},FALSE=new Set((J.falseStarts||[]).map(x=>x[0])),frag=new Map([...J.falseStarts||[],...FIRST.middles]);for(const x of FIRST.tables)require('./func').tabs.add(x);const isS=a=>starts.has(a)&&!frag.has(a);// frag: start in the middle of a function, no border
if(MJ){// functions without a typed symbol: called ones, and addresses in the data that lie in no known function
 const inT=v=>v>=MJ.text[0]&&v<MJ.text[1];const seen=new Set();let work=[...starts.keys()],added=0;const own=f=>{for(const[x,d]of f.ins)for(let i=0;i<d.n;i++)seen.add(x+i)};
 const run=()=>{while(work.length){const w=work;work=[];for(const a of w){const f=flow(a,isS);own(f);for(const[,d]of f.ins)if(d.op==='call'&&d.to&&inT(d.to)&&!starts.has(d.to)){starts.set(d.to,'called');work.push(d.to);added++}}}};
 run();for(const r of MJ.rel){const v=F.buf.readUInt32LE((Array.isArray(r)?r[0]:r)-F.BASE);if(inT(v)&&!starts.has(v)&&!seen.has(v)){starts.set(v,'pointer');work.push(v);added++;run()}}console.log('functions without a symbol',added)}
const A=Object.fromEntries(process.argv.slice(3).map(x=>x.split('=')));const OUT=process.argv[2];fs.mkdirSync(OUT,{recursive:true});
const HOOK=A.table==='1';
const NOOPT=new Set([]);
const HOOKS=new Set((A.hooks||'').split(',').filter(Boolean).map(x=>parseInt(x,16)));
const CALLH=new Set((A.calls||'').split(',').filter(Boolean).map(x=>parseInt(x,16)));
const MB=MJ?MJ.base.toString(16):'';const DH=MJ?`mdecl_${MB}.h`:'decl.h';const SETJMP=MJ?-1:0x8226fa;
// live=FILE: places that are read from the memory of the game while it runs, so that a mod can change them (see INTERFACE.md)
// several lists: live=A,B (union by address)
const LV={sites:[],fields:[],heads:[],entries:[],alts:[]};{const key={sites:x=>x.a,fields:x=>x.at,heads:x=>x,entries:x=>x.a,alts:x=>x.a};
 for(const f of (A.live||'').split(',').filter(Boolean)){const L=JSON.parse(fs.readFileSync(f));for(const k in LV)for(const x of L[k]||[]){const o=LV[k].find(y=>key[k](y)===key[k](x));if(!o)LV[k].push(x);else if(k==='alts'&&o.now!==x.now){console.log('CONFLICT: two mods change the code at '+x.a.toString(16)+' in different ways, '+f);process.exit(3)}else if(k==='sites'){if(x.n>o.n)o.n=x.n;if(x.j)o.j=[...new Set([...(o.j||[]),...x.j])]}}}for(const k in LV)LV[k].sort((a,b)=>key[k](a)-key[k](b))}
const SITE=new Map(LV.sites.map(s=>[s.a,s])),HEAD=new Set(LV.heads),ENTRY=new Map([...LV.entries.map(e=>[e.a,e.f])]),ALT=new Map(LV.alts.map(s=>[s.a,s]));
const fieldAt=(d,x)=>{if(x.k==='imm'){const i=d.o.map(o=>o.t).lastIndexOf('i');if(i<0)return false;const o=d.o[i];d.o[i]=['shl','shr','sar'].includes(d.op)?{t:'L',sz:1,at:x.at}:{...o,at:x.at,w:x.sz}}else{const i=d.o.findIndex(o=>o.t==='m');if(i<0)return false;d.o[i]={...d.o[i],at:x.at,w:x.sz}}return true};
for(const x of LV.fields)if(!fieldAt(D(x.a),x))console.log('field?',x);
for(const[t,a]of J.falseStarts||[])if(!ENTRY.has(t))ENTRY.set(t,a);// stay callable, the function around them is whole
const OLD=new Set([...LV.sites.map(x=>x.f),...LV.alts.map(x=>x.f),...LV.heads,...ENTRY.keys()]);SITE.clear();ALT.clear();HEAD.clear();const LATE=[...ENTRY.keys()].filter(a=>!starts.has(a)).sort((a,b)=>a-b);for(const a of LATE)ENTRY.delete(a);
let altOf=null;const ownerOf=new Map([...ENTRY,...LV.alts.map(s=>[s.a,s.f])]);
const hx=v=>'0x'+(v>>>0).toString(16)+'u',nm=a=>'f_'+a.toString(16);
const U={1:'u8',2:'u16',4:'u32'},S={1:'i8',2:'i16',4:'i32'},BITS={1:8,2:16,4:32};
const FC=1,FZ=2,FS=4,FO=8,FP=16,ALLF=31;
const CCF={o:FO,no:FO,b:FC,ae:FC,e:FZ,ne:FZ,be:FC|FZ,a:FC|FZ,s:FS,ns:FS,p:FP,np:FP,l:FS|FO,ge:FS|FO,le:FZ|FS|FO,g:FZ|FS|FO};
const NEG={o:'no',b:'ae',e:'ne',be:'a',s:'ns',p:'np',l:'ge',le:'g'};const INV={...NEG,...Object.fromEntries(Object.entries(NEG).map(x=>[x[1],x[0]]))};
const flagL=[];const stats={ok:0,gaps:0,trap:{},insns:0,flagIn:0,setjmp:0,mmxf:new Set()};
const ownRet=(v,i)=>{const r=v[i-1].o[0];if(r.t!=='r')return false;for(let j=i-2;j>=0;j--){const o=v[j].o&&v[j].o[0];if(v[j].op==='call'||v[j].op==='icall')return false;if(o&&o.t==='r'&&o.r===r.r)return v[j].op==='pop'}return false};// pop r .. push r; ret: the own return address again
const isHook=(v,i)=>MJ&&v[i].op==='ret'&&i>0&&v[i-1].op==='push'&&!ownRet(v,i);// push address; ret = a jump
function flagDU(d){// [use,def]
 if(d.hook)return[ALLF,0];
 switch(d.op){case 'add':case 'sub':case 'cmp':case 'and':case 'or':case 'xor':case 'test':case 'neg':case 'mul':case 'imul1':case 'imul3':case 'comiss':case 'fcomi':case 'popf':case 'cmpxchg':case 'xadd':case 'bsf':case 'bsr':case 'div':case 'idiv':return[0,ALLF];
 case 'adc':case 'sbb':return[FC,ALLF];case 'inc':case 'dec':return[0,ALLF&~FC];
 case 'shl':case 'shr':case 'sar':case 'shld':case 'shrd':{const q=d.o[d.o.length-1];return q.t==='i'?((q.v&31)?[0,ALLF]:[0,0]):[0,0]}
 case 'rol':case 'ror':return d.o[1].t==='i'&&(d.o[1].v&31)?[0,FC|FO]:[0,0];case 'rcl':case 'rcr':return[FC,d.o[1].t==='i'&&(d.o[1].v&31)?FC|FO:0];
 case 'bt':case 'bts':case 'btr':case 'btc':case 'clc':case 'stc':return[0,FC];case 'cmc':return[FC,FC];
 case 'sahf':return[0,ALLF&~FO];case 'lahf':return[ALLF&~FO,0];case 'pushf':return[ALLF,0];
 case 'cmps':case 'scas':return d.rep?[0,0]:[0,ALLF];
 case 'jcc':case 'setcc':case 'cmov':case 'fcmov':return[CCF[d.cc],0];case 'call':case 'icall':return[0,ALLF];}return[0,0]}
// effect on the x87 stack depth
function fdelta(d){switch(d.op){case 'fld':case 'fild':case 'fldst':case 'fld1':case 'fldz':case 'fldpi':case 'fldlg2':case 'fldln2':case 'fldl2e':case 'fldl2t':case 'fptan':case 'fsincos':return 1;case 'fstp':case 'fistp':case 'fisttp':case 'fpatan':case 'fyl2x':return -1;case 'fcompp':return -2;case 'fm':return d.f==='fcomp'?-1:0;case 'fr':return d.pop||d.f==='fcomp'?-1:0;case 'fstst':case 'fcomi':return d.pop?-1:0}return 0}
const isF=d=>d.op[0]==='f'&&!['fnstcw','fldcw'].includes(d.op);
// DLL: does the code really run on into the next function? No, if only fill (nop, lea r,[r]) lies between the last call and it
const IAT=new Set(MJ?MJ.imp.map(x=>x.iat>>>0):[]);const fallL=new Set();const FALLS=(start,b)=>{const q=[...b.v].reverse().find(q=>!(q.op==='nop'||q.op==='lea'&&q.o[1].b===q.o[0].r&&!q.o[1].d&&q.o[1].x<0||q.op==='xchg'&&q.o[0].t==='r'&&q.o[1].t==='r'&&q.o[0].r===q.o[1].r));if(!q||q.op==='call'||q.op==='icall')return false;fallL.add(start.toString(16)+':'+q.op);return true};
function gen(start){const part=ENTRY.has(start);const RA=part?'c->ra=LD32(R4);':'';const f=flow(start,part?a=>a!==start&&isS(a):isS,part?ownerOf.get(start):start);for(const d of f.ins.values())if(d.o.some(o=>o.at))OLD.add(start);for(const a of f.ins.keys()){const s=SITE.get(a)||ALT.get(a);if(s&&!(altOf===a)){f.lead.add(a);if(s.n)f.lead.add(a+s.n)}if(SITE.get(a)?.j&&!altOf)for(const y of SITE.get(a).j)if(f.ins.has(y))f.lead.add(y)}const L=[];let uid=0,fin=0;const hasCall=f.calls.size||f.icalls;let calledB=false;const T=()=>++uid;
 const lead=[...f.lead].filter(a=>f.ins.has(a)).sort((x,y)=>x-y);const blocks=new Map();
 for(const b of lead){const v=[];let a=b;for(;;){const d=f.ins.get(a);if(!d)break;v.push(d);const nx=a+d.n;if(['ret','int3','jmp','ijmp','bad'].includes(d.op)||d.op==='jcc'||d.op==='jecxz'||d.op==='loop'){break}if(f.lead.has(nx)||isS(nx)||!f.ins.has(nx))break;a=nx}
  const l=v[v.length-1],nx=l.a+l.n,succ=[];if(l.op==='jmp'){if(!f.tails.has(l.to)||f.lead.has(l.to)&&!isS(l.to))succ.push(l.to)}else if(l.op==='ijmp'){const t=f.tables.get(l.a);if(t)succ.push(...t.pos,...t.neg)}else if(l.op!=='ret'&&l.op!=='int3'&&l.op!=='bad'){if(l.to!==undefined&&l.op!=='call'&&f.ins.has(l.to)&&(l.to===start||!isS(l.to)))succ.push(l.to);if(f.ins.has(nx)&&(nx===start||!isS(nx)))succ.push(nx)}
  blocks.set(b,{b,v,l,nx,succ,out:0,in:0,d0:null})}
 for(const b of blocks.values())for(let i=1;i<b.v.length;i++)if(isHook(b.v,i))b.v[i].hook=1;
 // DLL: naked hooks (flags or all registers saved, "push address; ret", another return address, a jump through a fixed place) stay in the first form
 if(MJ)for(const b of blocks.values())for(let i=0;i<b.v.length;i++){const q=b.v[i],pp=b.v[i-1];if(q.hook||['pushf','popf','pusha','popa'].includes(q.op)||q.op==='ret'&&pp&&pp.op==='mov'&&pp.o[0].t==='m'&&pp.o[0].b===4&&pp.o[0].x===-1&&!pp.o[0].d&&pp.o[1].t==='i'||q.op==='ijmp'&&q.o[0].t==='m'&&q.o[0].b<0&&q.o[0].x<0&&!IAT.has(q.o[0].d>>>0)||q.op==='jmp'&&(q.to<MJ.text[0]||q.to>=MJ.text[1]))OLD.add(start)}
 // flags alive
 for(let ch=true;ch;){ch=false;for(const b of [...blocks.values()].reverse()){let o=0;for(const s of b.succ)o|=blocks.get(s)?.in||0;b.out=o;let l=o;for(let i=b.v.length-1;i>=0;i--){const[u,de]=flagDU(b.v[i]);l=l&~de|u}if(l!==b.in){b.in=l;ch=true}}}
 if(blocks.get(start).in&&!frag.has(start)){if(MJ)OLD.add(start);stats.flagIn++;flagL.push(start.toString(16))}
 // x87 depth
 let anyF=false;for(const d of f.ins.values())if(isF(d)&&d.op!=='fnstsw')anyF=true;
 if(anyF){const w=[start];blocks.get(start).d0=0;while(w.length){const b=blocks.get(w.pop());let d=b.d0;for(const i of b.v)d+=fdelta(i);b.d1=d;for(const s of b.succ){const q=blocks.get(s);if(q.d0===null){q.d0=d;w.push(s)}}}}
 const used=new Set([4]),mod=new Set([4]),xu=new Set(),xm=new Set();let df=false,usesSw=false;let tu=0,tm=0;const ru=r=>{tu|=1<<r;return'R'+r},rm=r=>{tm|=1<<r;return'R'+r};
 const xr=r=>{tu|=256<<r;return'X'+r},xw=r=>{tm|=256<<r;return'X'+r};
 const ea0=o=>{const p=[];if(o.b>=0)p.push(ru(o.b));if(o.x>=0)p.push(o.sc>1?ru(o.x)+'*'+o.sc+'u':ru(o.x));if(o.d||!p.length)p.push(hx(o.d));if(o.seg==='fs')p.push('c->fsbase');return'(u32)('+p.join('+')+')'};
 // for memory: with a small distance the sum needs no cut to 32 bits, it could only wrap to places where the original faults too. So x64 can use base+distance
 const ea=o=>{const k=o.d|0;return k&&k>-65536&&k<65536&&(o.b>=0||o.x>=0)?`AD(${ea0({...o,d:0}).slice(5)},${k})`:ea0(o)};
 const rd=o=>{if(o.t==='r')return o.sz===4?ru(o.r):o.sz===2?`(u16)${ru(o.r)}`:o.r<4?`(u8)${ru(o.r)}`:`(u8)(${ru(o.r-4)}>>8)`;if(o.t==='i')return hx(o.v);return`LD${BITS[o.sz]}(${ea(o)})`};
 const wr=(o,v)=>{if(o.t==='r'){if(axsw&&o.r%4===0&&(o.sz<4?(o.r===0||o.r===4):o.r===0))axsw=null;if(o.sz===4)return`${rm(o.r)}=${v};`;if(o.sz===2)return`${rm(o.r)}=(R${o.r}&0xffff0000u)|(u16)(${v});`;return o.r<4?`${rm(o.r)}=(R${o.r}&0xffffff00u)|(u8)(${v});`:`${rm(o.r-4)}=(R${o.r-4}&0xffff00ffu)|((u32)(u8)(${v})<<8);`}return`ST${BITS[o.sz]}(${ea(o)},${v});`};
 let axsw=null,out=null;const e=s=>out.push(s);let mustTrap=null;
 const body=[];
 const sp=[];const SPX=o=>{sp.push(o);return'@'+(sp.length-1)+'@'};
 for(const b of [...blocks.values()].sort((x,y)=>x.b-y.b)){out=[];const ch=b.ch=[];let m0=0;const cut=d=>{const t=out.slice(m0).join('\n');m0=out.length;ch.push({d,t,tu,tm});tu=tm=0};axsw=null;let lastcmp=null;let depth=b.d0||0;const fc=new Map();
  const src={C:null,Z:null,S:null,O:null,P:null};// null = variable
  const live=[];{let l=b.out;for(let i=b.v.length-1;i>=0;i--){live[i]=l;const[u,de]=flagDU(b.v[i]);l=l&~de|u}}
  const setAll=r=>{src.C=src.Z=src.S=src.O=src.P=r};const VN={C:'cf',Z:'zf',S:'sf',O:'of',P:'pf'};
  const fl=k=>src[k]?src[k][k]():VN[k];
  const cond=cc=>{const need={o:'O',b:'C',e:'Z',be:'CZ',s:'S',p:'P',l:'SO',le:'ZSO'};let n=false,k=cc;if(!need[k]){k=INV[cc];n=true}const nd=need[k];const r=src[nd[0]];let x;
   if(r&&[...nd].every(q=>src[q]===r)&&r.cc&&r.cc[cc])return r.cc[cc];
   if(r&&[...nd].every(q=>src[q]===r)&&r.cc&&r.cc[k])x=r.cc[k];else if(nd.length===1)x=fl(nd);else if(k==='be')x=`(${fl('C')}|${fl('Z')})`;else if(k==='l')x=`(${fl('S')}!=${fl('O')})`;else x=`(${fl('Z')}|(${fl('S')}!=${fl('O')}))`;return n?`!(${x})`:x};
  const base=(r,sz)=>({Z:()=>`(${r}==0)`,S:()=>`((${S[sz]})${r}<0)`,P:()=>`PAR(${r})`});
  const recSub=(a,bb,r,sz)=>({...base(r,sz),Z:()=>`(${a}==${bb})`,C:()=>`(${a}<${bb})`,O:()=>`((((${a}^${bb})&(${a}^${r}))>>${BITS[sz]-1})&1)`,cc:{b:`${a}<${bb}`,ae:`${a}>=${bb}`,e:`${a}==${bb}`,ne:`${a}!=${bb}`,be:`${a}<=${bb}`,a:`${a}>${bb}`,l:`(${S[sz]})${a}<(${S[sz]})${bb}`,ge:`(${S[sz]})${a}>=(${S[sz]})${bb}`,le:`(${S[sz]})${a}<=(${S[sz]})${bb}`,g:`(${S[sz]})${a}>(${S[sz]})${bb}`}});
  const recAdd=(a,bb,r,sz)=>({...base(r,sz),C:()=>`(${r}<${a})`,O:()=>`(((~(${a}^${bb})&(${a}^${r}))>>${BITS[sz]-1})&1)`});
  const recLog=(r,sz)=>({...base(r,sz),C:()=>'0',O:()=>'0',cc:{e:`${r}==0`,ne:`${r}!=0`,be:`${r}==0`,a:`${r}!=0`,l:`(${S[sz]})${r}<0`,ge:`(${S[sz]})${r}>=0`,le:`(${S[sz]})${r}<=0`,g:`(${S[sz]})${r}>0`,b:'0',ae:'1',s:`(${S[sz]})${r}<0`,ns:`(${S[sz]})${r}>=0`}});
  const mat=mask=>{for(const[k,m]of[['C',FC],['Z',FZ],['S',FS],['O',FO],['P',FP]])if(mask&m&&src[k]){e(`${VN[k]}=${src[k][k]()};`)}};
  const trap=(a,w)=>{stats.trap[w]=(stats.trap[w]||0)+1;mustTrap=w;e(`TRAP(${hx(a)},"${w}");`)};
  // x87
  const st=i=>{const k=depth-1-i;if(-k>fin&&!(hasCall&&(b.b!==start||calledB)))fin=-k;let q=fc.get(k);if(!q){const t='v'+T();e(`const double ${t}=F[${k}];`);q={t,dirty:false};fc.set(k,q)}return q};
  const isY=t=>t[0]==='y';const wst=(i,x,y)=>{const t=(y?'y':'v')+T();e(`const ${y?'XF':'double'} ${t}=${x};`);fc.set(depth-1-i,{t,dirty:true});return t};
  const fpush=(x,y)=>{depth++;return wst(0,x,y)},fpop=()=>{fc.delete(depth-1);depth--};
  const fflush=()=>{for(const[k,q]of fc)if(q.dirty&&k<depth){e(`F[${k}]=${q.t};`);q.dirty=false}};
  const fmem=o=>({f32:`(XF)LDF32(${ea(o)})`,f64:`LDF64(${ea(o)})`,i32:`(double)(i32)LD32(${ea(o)})`,i16:`(XF)(i16)LD16(${ea(o)})`,i64:`(double)(i64)LD64(${ea(o)})`,f80:`LDF80(${ea(o)})`})[o.ft];
  const fop=(n,a,bb)=>({fadd:`FR(${a}+${bb})`,fmul:`FR(${a}*${bb})`,fsub:`FR(${a}-${bb})`,fsubr:`FR(${bb}-${a})`,fdiv:`FR(${a}/${bb})`,fdivr:`FR(${bb}/${a})`})[n];
  const fcmp=(a,bb)=>{lastcmp=[a,bb];usesSw=true;e(`sw=FCMP(${a},${bb});`)};
  const call=(x,ret)=>{calledB=true;if(anyF){fflush();fc.clear();e(`c->ft=F+${depth};`)}e(`{const u32 cs=R4;R4-=4;ST32(R4,${hx(ret)});${SPX(x)}CHK(cs,${hx(ret)})}`);if(anyF)e(`F=c->ft-(${depth});`);setAll(null);axsw=null;lastcmp=null};
  const dir=to=>starts.has(to)?{k:'c',to}:{k:'x',s:`rt_trap(c,${hx(to)},"no function");`};
  const tail=to=>{if(anyF){fflush();e(`c->ft=F+${depth};`)}e(SPX({...dir(to),tail:1}))};
  const go=to=>{if(!f.ins.has(to)||to!==start&&isS(to)){tail(to);return}const q=blocks.get(to);if(anyF&&q.d0!==null&&q.d0!==depth)e(`F+=${depth-q.d0};`);e(`goto L_${to.toString(16)};`)};
  {const s=SITE.get(b.b),q=ALT.get(b.b);
   if(s&&altOf!==b.b){const a=b.b,E=a+s.n,eb=blocks.get(E);const o0=F.buf[a-F.BASE];const same=o0===0xe8||o0===0xe9;const o1=b.v[0];if(o1.op==='jmp'&&(isS(o1.to)||!f.ins.has(o1.to)))e(`if(LD8(${hx(a)})==0xe9u&&LD32(${hx(a+1)})!=${hx(F.rd32(a+1))}){${anyF?`c->ft=F+${depth};`:''}${RA}${flush()}rt_head(c,${hx(a)});return;}`);e(`if(LD8(${hx(a)})!=${hx(o0)}${same?`||LD32(${hx(a+1)})!=${hx(F.rd32(a+1))}`:''}){`);
    const fin_=()=>{if(!eb||E!==start&&isS(E)){if(!isS(E)&&!eb){e(`TRAP(${hx(E)},"end of a hook");`);return}if(anyF)e(`c->ft=F+${depth};`);e(`${RA}${flush()}${dir(E)}return;`)}else{e(`goto L_${E.toString(16)};`)}};
    const dE=anyF&&eb&&eb.d0!==null&&eb.d0!==undefined?eb.d0:depth;const d0=depth;
    if(!(anyF&&dE!==d0)){e(`if(LD8(${hx(a)})==0x90u){`);fin_();e('}')}
    const fi=b.in|(eb?eb.in:0);if(anyF)e(`c->ft=F+${depth};`);if(fi){e('c->fl=0x202u'+[['cf',FC,0],['pf',FP,2],['zf',FZ,6],['sf',FS,7],['of',FO,11]].filter(x=>fi&x[1]).map(x=>`|((u32)(${x[0]}!=0)<<${x[2]})`).join('')+';')}
    e(`${flush()}rt_site(c,${hx(a)},${anyF?'(int)(c->ft-F0)':0});${s.j?`if(c->left==2){c->left=0;${reload()}switch(c->to){`+s.j.filter(y=>blocks.has(y)).map(y=>{const q=blocks.get(y);const dY=anyF&&q.d0!==null&&q.d0!==undefined?q.d0:depth;return`case ${hx(y)}:${anyF?`F=c->ft-(${dY});`:''}${[['cf',FC,0],['pf',FP,2],['zf',FZ,6],['sf',FS,7],['of',FO,11]].filter(x=>q.in&x[1]).map(x=>`${x[0]}=(c->fl>>${x[2]})&1;`).join('')}goto L_${y.toString(16)};`}).join('')+`default:rt_trap(c,c->to,"way back of a hook");}}`:''}if(c->left){c->left=0;return;}${reload()}`);if(anyF)e(`F=c->ft-(${dE});`);
    if(eb&&eb.in)for(const x of [['cf',FC,0],['pf',FP,2],['zf',FZ,6],['sf',FS,7],['of',FO,11]])if(eb.in&x[1])e(`${x[0]}=(c->fl>>${x[2]})&1;`);
    fin_();e('}')}
   if(q&&altOf!==b.b){if(anyF)e(`if(LD8(${hx(b.b+q.at)})==${hx(q.v)}){c->ft=F+${depth};${flush()}a_${b.b.toString(16)}(c);return;}`);else e(`if(LD8(${hx(b.b+q.at)})==${hx(q.v)}){${flush()}a_${b.b.toString(16)}(c);return;}`)}}
  const S2=(b.v);stats.insns+=b.v.length;let ended=false;
  for(let i=0;i<b.v.length;i++){const d=b.v[i],o=d.o,lv=live[i];const n=T();let z=o[0]?.sz;
   if((d.op==='mov'&&o[1].t==='r'||d.op==='lea'&&o[1].b===o[0].r&&!(o[1].x>=0)&&!o[1].d)&&o[0].t==='r'&&o[0].sz===4&&(d.op==='lea'||o[1].r===o[0].r&&o[1].sz===4))continue;// filling
   if(d.lock&&o[0]?.t==='m'&&z===4&&['add','sub','and','or','xor','inc','dec'].includes(d.op)){const v=o[1]?rd(o[1]):'1u';const add=['add','sub','inc','dec'].includes(d.op);const neg=d.op==='sub'||d.op==='dec';
     e(`const u32 ad${n}=${ea(o[0])},b${n}=${v};`);if(add)e(`const u32 a${n}=XADD32(ad${n},${neg?`0u-b${n}`:`b${n}`}),r${n}=a${n}${neg?'-':'+'}b${n};`);else e(`u32 a${n};do a${n}=LD32(ad${n});while(CMPXCHG32(ad${n},a${n},a${n}${{and:'&',or:'|',xor:'^'}[d.op]}b${n})!=a${n});const u32 r${n}=a${n}${{and:'&',or:'|',xor:'^'}[d.op]}b${n};`);
     const C=src.C;setAll(add?(neg?recSub('a'+n,'b'+n,'r'+n,4):recAdd('a'+n,'b'+n,'r'+n,4)):recLog('r'+n,4));if(d.op==='inc'||d.op==='dec')src.C=C;continue}
   if(d.lock&&!['xadd','cmpxchg','xchg'].includes(d.op))stats.lock=(stats.lock||0)+1;
   switch(d.op){
   case 'mov':e(wr(o[0],rd(o[1])));break;case 'movzx':e(wr(o[0],`(${U[z]})${rd(o[1])}`));break;case 'movsx':e(wr(o[0],`(${U[z]})(${S[z]})(${S[o[1].sz]})${rd(o[1])}`));break;
   case 'lea':e(wr(o[0],ea0({...o[1],seg:null})));break;
   case 'add':case 'sub':case 'and':case 'or':case 'xor':case 'cmp':case 'test':{
    if((d.op==='xor'||d.op==='sub')&&o[0].t==='r'&&o[1].t==='r'&&o[0].r===o[1].r){e(wr(o[0],'0'));setAll(recLog('0u',4));src.C.cc=null;break}
    if(z===4&&o[0].t==='r'&&o[1].t==='i'&&(d.op==='or'&&(o[1].v>>>0)===0xffffffff||d.op==='and'&&o[1].v===0)){const v=d.op==='or'?'0xffffffffu':'0u';e(wr(o[0],v));setAll({...recLog(v,4),cc:null});break}
    const need=lv&ALLF;const sym={add:'+',sub:'-',cmp:'-',and:'&',test:'&',or:'|',xor:'^'}[d.op];
    if(d.op==='test'&&axsw&&o[0].t==='r'&&o[0].sz===1&&o[0].r===4&&o[1].t==='i'){const[a,bb]=axsw,m=o[1].v;const K={0x41:{e:`${a}>${bb}`,np:`${a}<=${bb}`},0x05:{e:`${a}>=${bb}`,np:`${a}<${bb}`},0x44:{e:`(${a}<${bb}||${a}>${bb})`,np:`${a}==${bb}`},0x01:{e:`${a}>=${bb}`},0x40:{e:`(${a}<${bb}||${a}>${bb})`}}[m];
     if(K){e(`const u8 r${n}=${rd(o[0])}&${hx(m)};`);const r=recLog('r'+n,1);r.cc={e:K.e,ne:`!(${K.e})`};if(K.np){r.cc.np=K.np;r.cc.p=`!(${K.np})`}setAll(r);break}}
    if(!need){if(d.op==='cmp'||d.op==='test')break;e(wr(o[0],`(${U[z]})(${rd(o[0])}${sym}${rd(o[1])})`));break}
    if(d.op==='test'&&o[0].t==='r'&&o[1].t==='r'&&o[0].r===o[1].r&&o[0].sz===o[1].sz){e(`const ${U[z]} r${n}=${rd(o[0])};`);setAll(recLog('r'+n,z));break}
    e(`const ${U[z]} a${n}=${rd(o[0])},b${n}=${rd(o[1])},r${n}=(${U[z]})(a${n}${sym}b${n});`);if(d.op!=='cmp'&&d.op!=='test')e(wr(o[0],'r'+n));
    setAll(d.op==='add'?recAdd('a'+n,'b'+n,'r'+n,z):d.op==='sub'||d.op==='cmp'?recSub('a'+n,'b'+n,'r'+n,z):recLog('r'+n,z));break}
   case 'adc':case 'sbb':{const cin=fl('C');if(d.op==='sbb'&&o[0].t==='r'&&o[1].t==='r'&&o[0].r===o[1].r&&o[0].sz===o[1].sz){e(`const u32 k${n}=${cin};const ${U[z]} r${n}=(${U[z]})(0u-k${n});`);e(wr(o[0],'r'+n));setAll({...base('r'+n,z),C:()=>`k${n}`,O:()=>'0'});break}e(`const ${U[z]} a${n}=${rd(o[0])},b${n}=${rd(o[1])};const u32 k${n}=${cin};const u64 w${n}=(u64)a${n}${d.op==='adc'?'+':'-'}b${n}${d.op==='adc'?'+':'-'}k${n};const ${U[z]} r${n}=(${U[z]})w${n};`);e(wr(o[0],'r'+n));
    setAll({...base('r'+n,z),C:()=>`((u32)(w${n}>>${BITS[z]})&1)`,O:()=>d.op==='adc'?`(((~(a${n}^b${n})&(a${n}^r${n}))>>${BITS[z]-1})&1)`:`((((a${n}^b${n})&(a${n}^r${n}))>>${BITS[z]-1})&1)`});break}
   case 'inc':case 'dec':{const C=src.C;const s=d.op==='inc'?'+':'-';if(!(lv&(ALLF&~FC))){e(wr(o[0],`(${U[z]})(${rd(o[0])}${s}1u)`))}else{e(`const ${U[z]} r${n}=(${U[z]})(${rd(o[0])}${s}1u);`);e(wr(o[0],'r'+n))}
    const lim=d.op==='inc'?{1:'0x80u',2:'0x8000u',4:'0x80000000u'}[z]:{1:'0x7fu',2:'0x7fffu',4:'0x7fffffffu'}[z];const r={...base('r'+n,z),O:()=>`(r${n}==${lim})`};setAll(r);src.C=C;break}
   case 'neg':e(`const ${U[z]} b${n}=${rd(o[0])},r${n}=(${U[z]})(0u-b${n});`);e(wr(o[0],'r'+n));{const r=recSub('0u','b'+n,'r'+n,z);r.O=()=>`(b${n}==r${n}&&b${n}!=0)`;r.cc=null;r.Z=()=>`(b${n}==0)`;r.C=()=>`(b${n}!=0)`;setAll(r)}break;
   case 'not':e(wr(o[0],`(${U[z]})~${rd(o[0])}`));break;
   case 'shl':case 'shr':case 'sar':{const imm=o[1].t==='i';if(imm&&!(o[1].v&31))break;const cnt=imm?String(o[1].v&31):`n${n}`;if(!imm)e(`const u32 n${n}=${rd(o[1])}&31;`);
    e(`const ${U[z]} a${n}=${rd(o[0])};`);const sx=z<4&&!imm;const ex=d.op==='shl'?`(${U[z]})((u32)a${n}<<${cnt})`:d.op==='shr'?`(${U[z]})((u32)a${n}>>${cnt})`:`(${U[z]})((i32)(${S[z]})a${n}>>${cnt})`;
    if(!imm&&lv){mat(lv)}e(`const ${U[z]} r${n}=${ex};`);e(wr(o[0],'r'+n));
    const r={...base('r'+n,z),C:()=>d.op==='shl'?`(u32)(((u64)a${n}>>(${BITS[z]}-${cnt}))&1)`:d.op==='shr'?`(((u32)a${n}>>(${cnt}-1))&1)`:`((u32)((i32)(${S[z]})a${n}>>(${cnt}-1))&1)`,O:()=>d.op==='shl'?`(((a${n}^r${n})>>${BITS[z]-1})&1)`:d.op==='shr'?`((a${n}>>${BITS[z]-1})&1)`:'0'};
    if(imm)setAll(r);else if(lv){e(`if(n${n}){`);const s2={...src};setAll(r);mat(lv);e('}');setAll(null)}else setAll(null);break}
   case 'rol':case 'ror':case 'rcl':case 'rcr':{const imm=o[1].t==='i',thr=d.op[1]==='c',B=BITS[z],left=d.op.endsWith('l');if(imm&&!(o[1].v&31))break;const need=lv&(FC|FO);if(!imm&&need)mat(lv);const ci=thr?fl('C'):'0';
    e(`const u32 n${n}=${rd(o[1])}&31;const ${U[z]} a${n}=${rd(o[0])};`);if(thr)e(`const u64 w${n}=rt_rc${left?'l':'r'}(a${n},n${n},${ci},${B});const ${U[z]} r${n}=(${U[z]})w${n};`);else e(`const u32 m${n}=n${n}&${B-1};const ${U[z]} r${n}=m${n}?(${U[z]})(${left?`((u32)a${n}<<m${n})|((u32)a${n}>>(${B}-m${n}))`:`((u32)a${n}>>m${n})|((u32)a${n}<<(${B}-m${n}))`}):a${n};`);e(wr(o[0],'r'+n));
    if(need){const top=`((r${n}>>${B-1})&1)`,C=thr?`((u32)(w${n}>>${B})&1)`:left?`(r${n}&1)`:top,O=left?`(${top}^${C})`:`(${top}^((r${n}>>${B-2})&1))`;if(!imm){e(`if(n${n}){`)}const s2={...src};src.C={C:()=>C};src.O={O:()=>O};if(!imm){mat(lv);e('}');setAll(null)}}break}
   case 'shld':case 'shrd':{const cnt=o[2].t==='i'?String(o[2].v&31):`n${n}`;if(o[2].t!=='i')e(`const u32 n${n}=${rd(o[2])}&31;`);if(z!==4){trap(d.a,d.op);break}if(o[2].t!=='i'&&lv)mat(lv);e(`const u32 a${n}=${rd(o[0])},b${n}=${rd(o[1])};const u32 r${n}=${cnt}?(${d.op==='shld'?`(a${n}<<${cnt})|(b${n}>>(32-${cnt}))`:`(a${n}>>${cnt})|(b${n}<<(32-${cnt}))`}):a${n};`);e(wr(o[0],'r'+n));if(lv){const im=o[2].t==='i';if(im&&!(o[2].v&31))break;if(!im)e(`if(n${n}){`);setAll({...base('r'+n,4),C:()=>d.op==='shld'?`((a${n}>>(32-${cnt}))&1)`:`((a${n}>>(${cnt}-1))&1)`,O:()=>`(((a${n}^r${n})>>31)&1)`});if(!im){mat(lv);e('}');setAll(null)}}break}
   case 'imul3':e(`const i64 w${n}=(i64)(${S[z]})${rd(o[1])}*(${S[z]})${rd(o[2])};`);e(wr(o[0],`(${U[z]})w${n}`));setAll({...base(`(${U[z]})w${n}`,z),C:()=>`(w${n}!=(${S[z]})w${n})`,O:()=>`(w${n}!=(${S[z]})w${n})`});break;
   case 'mul':case 'imul1':{const sg=d.op==='imul1';if(z===4){e(`const ${sg?'i64':'u64'} w${n}=(${sg?'i64)(i32':'u64'})${ru(0)}*${sg?'(i32)':''}${rd(o[0])};`);e(`${rm(0)}=(u32)w${n};${rm(2)}=(u32)((u64)w${n}>>32);`)}else if(z===2){e(`const ${sg?'i32':'u32'} w${n}=(${sg?'i32)(i16':'u32)(u16'})${ru(0)}*${sg?'(i16)':''}${rd(o[0])};`);e(`${rm(0)}=(R0&0xffff0000u)|(u16)w${n};${rm(2)}=(R2&0xffff0000u)|((u32)w${n}>>16);`)}else{e(`const ${sg?'i32':'u32'} w${n}=(${sg?'i32)(i8':'u32)(u8'})${ru(0)}*${sg?'(i8)':''}${rd(o[0])};${rm(0)}=(R0&0xffff0000u)|(u16)w${n};`)}axsw=null;
     const hi=sg?`(w${n}!=(${S[z]})w${n})`:`((w${n}>>${BITS[z]})!=0)`;setAll({...base('0u',4),C:()=>hi,O:()=>hi});break}
   case 'div':case 'idiv':axsw=null;if(z===4){e(d.op==='div'?`DIV32(${rm(0)},${rm(2)},${rd(o[0])});`:`IDIV32(${rm(0)},${rm(2)},${rd(o[0])});`)}else if(z===2){e(`${d.op==='div'?'DIV16':'IDIV16'}(${rm(0)},${rm(2)},${rd(o[0])});`)}else e(`${d.op==='div'?'DIV8':'IDIV8'}(${rm(0)},${rd(o[0])});`);setAll(null);break;
   case 'push':e(`{const u32 q=${o[0].sz===2?`(u32)`:''}${rd(o[0])};R4-=4;ST32(R4,q);}`);if(o[0].sz===2)trap(d.a,'push16');break;
   case 'pop':if(o[0].sz===2){trap(d.a,'pop16');break}e(`{const u32 q=LD32(R4);R4+=4;${wr(o[0],'q')}}`);break;
   case 'pusha':for(let q=0;q<8;q++)ru(q);e('{const u32 q=R4;R4-=32;ST32(R4+28,R0);ST32(R4+24,R1);ST32(R4+20,R2);ST32(R4+16,R3);ST32(R4+12,q);ST32(R4+8,R5);ST32(R4+4,R6);ST32(R4,R7);}');break;
   case 'popa':axsw=null;for(const q of [0,1,2,3,5,6,7])rm(q);e('R7=LD32(R4);R6=LD32(R4+4);R5=LD32(R4+8);R3=LD32(R4+16);R2=LD32(R4+20);R1=LD32(R4+24);R0=LD32(R4+28);R4+=32;');break;
   case 'leave':e(`R4=${ru(5)};${rm(5)}=LD32(R4);R4+=4;`);break;
   case 'xchg':e(`{const ${U[z]} q=${rd(o[0])};${wr(o[0],rd(o[1]))}${wr(o[1],'q')}}`);if(o[0].t==='m'){out.pop();e(`{const u32 ad=${ea(o[0])};const ${U[z]} q=XCHG${BITS[z]}(ad,${rd(o[1])});${wr(o[1],'q')}}`)}break;
   case 'cmpxchg':if(z!==4){trap(d.a,'cmpxchg');break}e(`const u32 a${n}=${ru(0)},b${n}=CMPXCHG32(${o[0].t==='m'?ea(o[0]):'0'},a${n},${rd(o[1])}),r${n}=a${n}-b${n};if(b${n}!=a${n})${rm(0)}=b${n};`);if(o[0].t!=='m')trap(d.a,'cmpxchg r');setAll(recSub('a'+n,'b'+n,'r'+n,4));break;
   case 'xadd':if(z!==4||o[0].t!=='m'){trap(d.a,'xadd');break}e(`const u32 b${n}=${rd(o[1])},a${n}=XADD32(${ea(o[0])},b${n}),r${n}=a${n}+b${n};`);e(wr(o[1],'a'+n));setAll(recAdd('a'+n,'b'+n,'r'+n,4));break;
   case 'cdq':e(`${rm(2)}=(u32)((i32)${ru(0)}>>31);`);break;case 'cwde':axsw=null;e(`${rm(0)}=(u32)(i32)(i16)R0;`);break;case 'cbw':axsw=null;e(`${rm(0)}=(R0&0xffff0000u)|(u16)(i16)(i8)R0;`);break;case 'cwd':e(`${rm(2)}=(R2&0xffff0000u)|(u16)((i16)${ru(0)}>>15);`);break;
   case 'bswap':e(wr(o[0],`BSWAP(${rd(o[0])})`));break;
   case 'bt':case 'bts':case 'btr':case 'btc':{if(o[0].t==='m'&&o[1].t==='r'){trap(d.a,'bt mem');break}e(`const u32 a${n}=${rd(o[0])},n${n}=${rd(o[1])}&${BITS[z]-1};`);if(d.op!=='bt')e(wr(o[0],{bts:`(a${n}|(1u<<n${n}))`,btr:`(a${n}&~(1u<<n${n}))`,btc:`(a${n}^(1u<<n${n}))`}[d.op]));src.C={C:()=>`((a${n}>>n${n})&1)`};break}
   case 'bsf':case 'bsr':if(d.rep){e(`const u32 a${n}=${rd(o[1])},r${n}=a${n}?${d.op==='bsf'?`BSF(a${n})`:`31u-BSR(a${n})`}:32u;`);e(wr(o[0],'r'+n));setAll({...base('r'+n,4),C:()=>`(a${n}==0)`,O:()=>'0'});break}
   e(`const u32 a${n}=${rd(o[1])};if(a${n})${wr(o[0],`${d.op.toUpperCase()}(a${n})`)}`);setAll({...base('a'+n,4),C:()=>'0',O:()=>'0'});break;
   case 'setcc':e(wr(o[0],`(u8)(${cond(d.cc)})`));break;case 'cmov':e(`if(${cond(d.cc)})${wr(o[0],rd(o[1]))}`);break;
   case 'clc':src.C={C:()=>'0'};break;case 'stc':src.C={C:()=>'1'};break;case 'cmc':{const q=fl('C');e(`const u32 k${n}=!${q};`);src.C={C:()=>`k${n}`};break}
   case 'cld':df=true;e('df=0;');break;case 'std':df=true;e('df=1;');break;
   case 'sahf':e(`const u32 h${n}=${ru(0)}>>8;`);src.C={C:()=>`(h${n}&1)`};src.P={P:()=>`((h${n}>>2)&1)`};src.Z={Z:()=>`((h${n}>>6)&1)`};src.S={S:()=>`((h${n}>>7)&1)`};break;
   case 'lahf':e(`${wr({t:'r',r:4,sz:1},`(${fl('C')}|2|(${fl('P')}<<2)|(${fl('Z')}<<6)|(${fl('S')}<<7))`)}`);break;
   case 'pushf':e(`{const u32 q=(${fl('C')}|2|(${fl('P')}<<2)|(${fl('Z')}<<6)|(${fl('S')}<<7)|(${fl('O')}<<11)|0x200);R4-=4;ST32(R4,q);}`);break;
   case 'popf':e(`const u32 h${n}=LD32(R4);R4+=4;`);src.C={C:()=>`(h${n}&1)`};src.P={P:()=>`((h${n}>>2)&1)`};src.Z={Z:()=>`((h${n}>>6)&1)`};src.S={S:()=>`((h${n}>>7)&1)`};src.O={O:()=>`((h${n}>>11)&1)`};break;
   case 'movs':case 'stos':case 'lods':case 'cmps':case 'scas':{const bz=BITS[d.sz];const D='DFV';if(d.op==='movs'){rm(6);rm(7);e(d.rep?`REP_MOVS(${bz},${D});`:`MOVS(${bz},${D});`);if(d.rep)rm(1)}else if(d.op==='stos'){ru(0);rm(7);if(d.rep)rm(1);e(d.rep?`REP_STOS(${bz},${D});`:`STOS(${bz},${D});`)}else if(d.op==='lods'){rm(6);if(d.rep){trap(d.a,'rep lods');break}e(wr({t:'r',r:0,sz:d.sz},`LD${bz}(R6)`)+`R6+=${D}?-${d.sz}:${d.sz};`)}
     else{const sc=d.op==='scas';rm(7);if(!sc)rm(6);else ru(0);if(d.rep){rm(1);mat(lv);setAll(null);e(`${sc?'REP_SCAS':'REP_CMPS'}(${bz},${D},${d.rep===0xf3?1:0});`)}else{e(`const ${U[d.sz]} a${n}=${sc?rd({t:'r',r:0,sz:d.sz}):`LD${bz}(R6)`},b${n}=LD${bz}(R7),r${n}=(${U[d.sz]})(a${n}-b${n});R7+=${D}?-${d.sz}:${d.sz};${sc?'':`R6+=${D}?-${d.sz}:${d.sz};`}`);setAll(recSub('a'+n,'b'+n,'r'+n,d.sz))}}break}
   case 'nop':break;
   case 'cpuid':axsw=null;[0,1,2,3].forEach(rm);e('rt_cpuid(&R0,&R1,&R2,&R3);');break;case 'rdtsc':axsw=null;rm(0);rm(2);e('{const u64 q=rt_rdtsc();R0=(u32)q;R2=(u32)(q>>32);}');break;
   case 'int3':e(`TRAP(${hx(d.a)},"int3");`);ended=true;break;case 'bad':trap(d.a,'bad');ended=true;break;case 'mmx':stats.mmxf.add(start);trap(d.a,'mmx');break;
   // calls and jumps
   case 'call':if(d.to===SETJMP){stats.setjmp++;if(anyF){fflush();fc.clear();e(`c->ft=F+${depth};`)}rm(0);e(`{R4-=4;ST32(R4,${hx(d.a+d.n)});${SPX({k:'b',s:'SETJMP_CALL '})}}`);if(anyF)e(`F=c->ft-(${depth});`);setAll(null);axsw=null;lastcmp=null;break}call(CALLH.has(d.a)?{k:'b',s:`{void hook_${d.a.toString(16)}(CPU*);hook_${d.a.toString(16)}(c);}`}:dir(d.to),d.a+d.n);break;
   case 'icall':e(`const u32 q${n}=${rd(o[0])};`);call(CALLH.has(d.a)?{k:'b',s:`{void hook_${d.a.toString(16)}(CPU*);hook_${d.a.toString(16)}(c);}`}:{k:'i',q:'q'+n},d.a+d.n);break;
   case 'ret':if(anyF){fflush();e(`c->ft=F+${depth};`)}e(`RETCHK R4+=${4+d.pop};${SPX({k:'r'})}`);ended=true;break;
   case 'jmp':mat(b.out);if(anyF)fflush();go(d.to);ended=true;break;
   case 'ijmp':{const t=f.tables.get(d.a);mat(b.out);if(!t){e(`const u32 q${n}=${rd(o[0])};`);if(anyF){fflush();e(`c->ft=F+${depth};`)}e(SPX({k:'i',q:'q'+n,tail:1}));ended=true;break}if(anyF)fflush();
     const x=ru(o[0].x)+(o[0].b>=0?`+(${ru(o[0].b)}>>2)`:'');e(`switch((i32)(${x})){`);t.pos.forEach((v,k)=>{out.push(`case ${k}:`);go(v)});t.neg.forEach((v,k)=>{out.push(`case ${k-t.neg.length}:`);go(v)});e(`default:TRAP(${hx(d.a)},"switch");}`);ended=true;break}
   case 'jcc':{const k=cond(d.cc);e(`const int j${n}=(${k});`);mat(b.out);if(anyF)fflush();e(`if(j${n}){`);go(d.to);e('}');break}
   case 'jecxz':mat(b.out);if(anyF)fflush();e(`if(!${ru(1)}){`);go(d.to);e('}');break;case 'loop':mat(b.out);if(anyF)fflush();e(`if(--${rm(1)}){`);go(d.to);e('}');break;
   // x87
   case 'fld':fpush(fmem(o[0]),o[0].ft==='f32');break;case 'fild':if(o[0].ft==='i64'){e(`const i64 g${n}=(i64)LD64(${ea(o[0])});`);fpush(`(double)g${n}`);fc.get(depth-1).q='g'+n}else fpush(fmem(o[0]),o[0].ft==='i16');break;
   case 'fst':case 'fstp':{const q=st(0);const x={f32:`STF32(${ea(o[0])},(float)${q.t});`,f64:`STF64(${ea(o[0])},${q.t});`,f80:`STF80(${ea(o[0])},${q.t});`}[o[0].ft];e(x);if(d.op==='fstp')fpop();break}
   case 'fist':case 'fistp':case 'fisttp':{const q=st(0);const cw=d.op==='fisttp'?'0xc00':'c->fcw';e({i32:`ST32(${ea(o[0])},FIST32(${q.t},${cw}));`,i16:`ST16(${ea(o[0])},FIST16(${q.t},${cw}));`,i64:`ST64(${ea(o[0])},${q.q?q.q:`FIST64(${q.t},${cw})`});`}[o[0].ft]);if(d.op!=='fist')fpop();break}
   case 'fldst':{const q=st(d.i);depth++;fc.set(depth-1,{t:q.t,dirty:true,q:q.q});break}
   case 'fxch':{const a=st(0),b2=st(d.i);fc.set(depth-1,{t:b2.t,dirty:true,q:b2.q});fc.set(depth-1-d.i,{t:a.t,dirty:true,q:a.q});break}
   case 'fstst':{const a=st(0);fc.set(depth-1-d.i,{t:a.t,dirty:true,q:a.q});if(d.pop){if(d.i===0)fc.delete(depth-1);fc.delete(depth-1);depth--}break}
   case 'fm':{const m=fmem(o[0]),y=o[0].ft==='f32'||o[0].ft==='i16',M=(y?'y':'')+'m'+n;if(d.f==='fcom'||d.f==='fcomp'){const a=st(0).t;e(`const ${y?'XF':'double'} ${M}=${m};`);fcmp(a,M);if(d.f==='fcomp')fpop()}else{const a=st(0).t;e(`const ${y?'XF':'double'} ${M}=${m};`);wst(0,fop(d.f,a,M),1)}break}
   case 'fr':{const a=st(d.dst).t,b2=st(d.src).t;if(d.f==='fcom'||d.f==='fcomp'){fcmp(a,b2);if(d.f==='fcomp')fpop()}else{wst(d.dst,fop(d.f,a,b2),1);if(d.pop)fpop()}break}
   case 'fcompp':{const a=st(0).t,b2=st(1).t;fcmp(a,b2);fpop();fpop();break}
   case 'ftst':fcmp(st(0).t,'(XF)0');break;case 'fxam':usesSw=true;e(`sw=FXAM(${st(0).t});`);lastcmp=null;break;
   case 'fcomi':{const a=st(0).t,b2=st(d.i).t;const r={Z:()=>`(!(${a}<${b2}||${a}>${b2}))`,C:()=>`(!(${a}>=${b2}))`,P:()=>`(${a}!=${a}||${b2}!=${b2})`,S:()=>'0',O:()=>'0'};setAll(r);if(d.pop)fpop();break}
   case 'fcmov':{const a=st(0).t,b2=st(d.i).t;wst(0,`(${cond(d.cc)})?${b2}:${a}`,isY(a)&&isY(b2));break}
   case 'fnstswax':axsw=null;usesSw=true;e(`${rm(0)}=(R0&0xffff0000u)|sw;`);axsw=lastcmp;break;
   case 'fnstsw':usesSw=true;e(`ST16(${ea(o[0])},sw);`);break;
   case 'fnstcw':e(`ST16(${ea(o[0])},c->fcw);`);break;case 'fldcw':e(`c->fcw=LD16(${ea(o[0])});`);break;case 'fninit':e('c->fcw=0x37f;');break;
   case 'fld1':fpush('(XF)1',1);break;case 'fldz':fpush('(XF)0',1);break;case 'fldpi':fpush('3.14159265358979323846');break;case 'fldlg2':fpush('0.30102999566398119521');break;case 'fldln2':fpush('0.69314718055994530942');break;case 'fldl2e':fpush('1.44269504088896340736');break;case 'fldl2t':fpush('3.32192809488736234787');break;
   case 'fchs':{const q=st(0).t;wst(0,`-${q}`,isY(q));break}case 'fabs':{const q=st(0).t;wst(0,isY(q)?`FABY(${q})`:`fabs(${q})`,isY(q));break}case 'fsqrt':{const q=st(0).t;wst(0,isY(q)?`FSQY(${q})`:`FR(FSQRT(${q}))`,1);break}case 'fsin':usesSw=true;e('sw=0;');lastcmp=null;wst(0,`PRT(FSIN(${st(0).t}))`);break;case 'fcos':usesSw=true;e('sw=0;');lastcmp=null;wst(0,`PRT(FCOS(${st(0).t}))`);break;
   case 'fsincos':{const a=st(0).t;usesSw=true;e('sw=0;');lastcmp=null;wst(0,`PRT(FSIN(${a}))`);fpush(`PRT(FCOS(${a}))`);break}
   case 'fptan':{const a=st(0).t;usesSw=true;e('sw=0;');lastcmp=null;wst(0,`PRT(FTAN(${a}))`);fpush('(XF)1',1);break}
   case 'fpatan':{const a=st(0).t,b2=st(1).t;wst(1,`PRT(atan2(${b2},${a}))`);fpop();break}case 'fyl2x':{const a=st(0).t,b2=st(1).t;wst(1,`PRT(${b2}*log2(${a}))`);fpop();break}
   case 'f2xm1':wst(0,`(exp2(${st(0).t})-1.0)`);break;case 'fscale':wst(0,`FSCALE(${st(0).t},${st(1).t})`);break;case 'frndint':wst(0,`FRND(${st(0).t},c->fcw)`);break;
   case 'fprem':case 'fprem1':usesSw=true;e('sw=0;');lastcmp=null;wst(0,`${d.op==='fprem'?'fmod':'remainder'}(${st(0).t},${st(1).t})`);break;
   case 'ffree':break;
   // SSE
   case 'movups':case 'movss':case 'movlps':case 'movhps':case 'movlhps':case 'movhlps':{const a=o[0],b2=o[1];if(d.op==='movups')e(a.t==='x'?`${xw(a.r)}=${b2.t==='x'?xr(b2.r):`V_LD(${ea(b2)})`};`:`V_ST(${ea(a)},${xr(b2.r)});`);
     else if(d.op==='movss')e(a.t==='x'?(b2.t==='x'?`${xw(a.r)}=V_MOVSS(X${a.r},${xr(b2.r)});`:`${xw(a.r)}=V_LDSS(${ea(b2)});`):`V_STSS(${ea(a)},${xr(b2.r)});`);
     else if(d.op==='movlhps'||d.op==='movhlps')e(`${xw(a.r)}=V_${d.op.toUpperCase()}(X${a.r},${xr(b2.r)});`);else e(a.t==='x'?`${xw(a.r)}=V_LD${d.op[3].toUpperCase()}(X${a.r},${ea(b2)});`:`V_ST${d.op[3].toUpperCase()}(${ea(a)},${xr(b2.r)});`);break}
   case 'sse':{const s=o[1].t==='x'?xr(o[1].r):d.ss?`V_LDSS(${ea(o[1])})`:`V_LD(${ea(o[1])})`;if(d.f==='xor'&&o[1].t==='x'&&o[1].r===o[0].r)e(`${xw(o[0].r)}=V_ZERO();`);else e(`${xw(o[0].r)}=V_${d.f.toUpperCase()}${d.ss?'SS':''}(X${o[0].r},${s});`);break}
   case 'v2':{let S;if(o[1].t==='x')S=xr(o[1].r);else if(o[1].t==='r')S=rd(o[1]);else S=d.gm||d.m===undefined?'':'';
     const load=q=>d.f.includes('(int)(S)')?`LD32(${ea(q)})`:d.m===4?`V_LDSS(${ea(q)})`:d.m===8?`V_LDL(_mm_setzero_ps(),${ea(q)})`:`V_LD(${ea(q)})`;if(o[1].t==='m')S=load(o[1]);
     const T=(D)=>{const ff=o[1].t==='m'&&d.mf?d.mf:d.f;return ff.replace(/\b(D|S|IB)\b/g,m=>m==='D'?D:m==='S'?S:String(d.ib))};
     if(d.gr){e(wr(o[0],T('')));break}if(o[0].t==='r'){e(wr(o[0],T('')));break}
     if(o[0].t==='m'){if(/^\(u32\)_mm_cvtsi128_si32\(I\(S\)\)$/.test(d.f))e(`V_STSS(${ea(o[0])},${S});`);/* not movd: MSVC writes to address 0 when the 64 bit address is a constant */else if(d.f.startsWith('(u32)'))e(`ST32(${ea(o[0])},${T('')});`);else if(d.m===8)e(`{const V q=${d.f.startsWith('FP(_mm_move_sd')?S:T('')};V_STL(${ea(o[0])},q);}`);else e(`V_ST(${ea(o[0])},${T('')});`);break}
     if(o[1].t==='x'&&o[1].r===o[0].r&&/_xor_|_sub_epi|_andnot_/.test(d.f)){e(`${xw(o[0].r)}=V_ZERO();`);break}
     const useD=/\bD\b/.test(o[1].t==='m'&&d.mf?d.mf:d.f);if(useD)xr(o[0].r);e(`${xw(o[0].r)}=${T('X'+o[0].r)};`);break}
   case 'cmpps':{const s=o[1].t==='x'?xr(o[1].r):d.ss?`V_LDSS(${ea(o[1])})`:`V_LD(${ea(o[1])})`;e(`${xw(o[0].r)}=V_CMP${d.ss?'SS':''}(X${o[0].r},${s},${o[2].v&7});`);break}
   case 'shufps':e(`${xw(o[0].r)}=V_SHUF(X${o[0].r},${o[1].t==='x'?xr(o[1].r):`V_LD(${ea(o[1])})`},${o[2].v});`);break;
   case 'unpcklps':case 'unpckhps':e(`${xw(o[0].r)}=V_UNP${d.op[5].toUpperCase()}(X${o[0].r},${o[1].t==='x'?xr(o[1].r):`V_LD(${ea(o[1])})`});`);break;
   case 'comiss':{const s=d.dbl?(o[1].t==='x'?`_mm_cvtsd_f64(P(${xr(o[1].r)}))`:`LDF64(${ea(o[1])})`):o[1].t==='x'?`V_GET(${xr(o[1].r)})`:`LDF32(${ea(o[1])})`;if(d.dbl)e(`const double p${n}=_mm_cvtsd_f64(P(${xr(o[0].r)})),s${n}=${s};`);else e(`const float p${n}=V_GET(${xr(o[0].r)}),s${n}=${s};`);const a='p'+n,b2='s'+n;setAll({Z:()=>`(!(${a}<${b2}||${a}>${b2}))`,C:()=>`(!(${a}>=${b2}))`,P:()=>`(${a}!=${a}||${b2}!=${b2})`,S:()=>'0',O:()=>'0'});break}
   case 'cvtsi2ss':e(`${xw(o[0].r)}=V_CVTSI(X${o[0].r},${rd(o[1])});`);break;case 'cvttss2si':case 'cvtss2si':e(wr(o[0],`${d.op==='cvttss2si'?'CVTT':'CVTN'}(${o[1].t==='x'?`V_GET(${xr(o[1].r)})`:`LDF32(${ea(o[1])})`})`));break;
   case 'movmskps':e(wr(o[0],`V_MASK(${xr(o[1].r)})`));break;case 'ldmxcsr':e(`(void)LD32(${ea(o[0])});`);break;case 'stmxcsr':e(`ST32(${ea(o[0])},0x1f80u);`);break;
   default:trap(d.a,d.op)}
   cut(d);if(ended)break}
  if(!ended){if(b.l.op!=='jcc'&&b.l.op!=='jecxz'&&b.l.op!=='loop'){mat(b.out);if(anyF)fflush()}
   if(!f.ins.has(b.nx)&&!isS(b.nx)||MJ&&isS(b.nx)&&!FALLS(start,b))e(`TRAP(${hx(b.nx)},"end");`);/* DLL: a call that never returns lies directly before the next function */else{const nb=lead[lead.indexOf(b.b)+1];if(nb===b.nx&&!isS(nb)){const q=blocks.get(nb);if(anyF&&q.d0!==null&&q.d0!==depth)e(`F+=${depth-q.d0};`)}else go(b.nx)}}
  cut(null)}
 if(fin)fpin.push(start.toString(16)+' '+fin);if(mustTrap)stats.gaps++;else stats.ok++;
 // pieces with what they read (u), surely write (k), may write (m)
 const bl=[];const order=[...blocks.values()].sort((x,y)=>x.b-y.b);const ix=new Map(order.map((b,i)=>[b.b,i]));
 for(const b of order){const cs=[];for(const c of b.ch){if(!c.t&&!c.tm)continue;let u=0,k=0;const seen=new Set();const cond=/\b(if|while|switch|do)\b/.test(c.t);
   for(const m of c.t.matchAll(/\b([RX])([0-7])\b/g)){const bit=(m[1]==='R'?1:256)<<m[2];if(seen.has(bit))continue;seen.add(bit);const pre=c.t.slice(0,m.index),post=c.t.slice(m.index+2);let pure=false;if(!cond&&/(^|[;{}\n])$/.test(pre)&&/^=[^=]/.test(post)){const rhs=post.slice(1,post.indexOf(';'));if(!new RegExp('\\b'+m[0]+'\\b').test(rhs))pure=true}if(pure)k|=bit;else u|=bit}
   u|=(c.tu|c.tm)&~[...seen].reduce((a,x)=>a|x,0);const S=[...c.t.matchAll(/@(\d+)@/g)].map(m=>sp[+m[1]]);
   const o={t:c.t,u:u&~16,k:k&~16,m:c.tm&~16};if(S.length)o.s=S;const d=c.d;if(d){const pr=o=>o&&(o.t==='r'?1<<(o.sz===1?o.r&3:o.r):o.t==='x'?256<<o.r:o.t==='m'?(o.b>=0?1<<o.b:0)|(o.x>=0?1<<o.x:0):0);const a0=d.o[0],zs=(d.op==='xor'||d.op==='sub'||d.op==='sbb')&&a0.t==='r'&&d.o[1].t==='r'&&d.o[1].r===a0.r&&d.o[1].sz===a0.sz;if(a0&&(a0.t==='r'&&a0.sz<4&&(['mov','setcc','movzx','movsx'].includes(d.op)||zs)||a0.t==='x'&&(['movss','movlps','movhps','cvtsi2ss'].includes(d.op)||d.op==='sse'&&d.ss&&/sqrt|rcp/.test(d.f)))){const b0=pr(a0);if(zs||!(pr(d.o[1])&b0))o.pw=b0}
    if(d.op==='push'&&d.o[0].t==='r'&&d.o[0].sz===4&&CS>>d.o[0].r&1)o.pu=d.o[0].r;else if(d.op==='push')o.po=1;else if(d.op==='pop'&&d.o[0].t==='r'&&d.o[0].sz===4&&CS>>d.o[0].r&1)o.pp=d.o[0].r;else if(d.op==='leave')o.pp=5;o.d=d}cs.push(o)}
  // does the block end without a jump, does the next one follow
  bl.push({b:b.b,cs,su:b.succ.filter(q=>ix.has(q)).map(q=>ix.get(q))})}
 return{a:start,bl,anyF,usesSw,df,e:ix.get(start),trap:mustTrap,sp:sp.length}}
var CS=1<<3|1<<5|1<<6|1<<7;
let list=[...starts.keys()].sort((a,b)=>a-b);const idx=new Map(list.map((a,i)=>[a,i]));
if(A.only){const want=new Set(fs.readFileSync(A.only,'utf8').split(/\s+/).filter(Boolean).map(x=>parseInt(x,16)));list=list.filter(a=>want.has(a))}
const NF=+(A.files||120);let bytes=0;const trapped=[],fpin=[];const all=[...starts.keys()].sort((a,b)=>a-b);
WF(OUT+'/'+DH,[...list,...LATE].map(a=>`void ${nm(a)}(CPU*);u64 GCALL g_${a.toString(16)}(CPU*,u32,u32);`).join('\n')+'\n'+LV.alts.map(s=>`void a_${s.a.toString(16)}(CPU*);\n`).join(''));
// equal shares by size of the code, not by number
var SEHP=0x822754,SEHE=0x82278f;const t0=Date.now();const EX=A.exact==='1';const {buf,BASE}=F;
const POP=new Map(),dst={known:0,unknown:0,arg:0,open:0,bad:0};let P;const N=list.length;const taken=new Uint8Array(N),LI=new Uint32Array(N),CL=new Uint32Array(N),RL=new Uint32Array(N),NOSK=new Uint32Array(N);const ALL=0xffef,VOL=0xff07;let LIA=7,CLA=VOL,RI=5;
for(let round=0;;round++){Object.assign(stats,{ok:0,gaps:0,trap:{},insns:0,flagIn:0,setjmp:0});flagL.length=0;trapped.length=fpin.length=0;
 P=list.map(a=>{const r=gen(a);if(r.trap)trapped.push([a.toString(16),starts.get(a),r.trap]);return r});
 POP.clear();for(const k in dst)dst[k]=0;for(const p of P)slots(p);console.log('saved registers',JSON.stringify(dst));
 // a function that spoils ebx, ebp, esi or edi by itself and is never called directly is the middle of another one
 const called=new Set();for(const p of P)for(const b of p.bl)for(const c of b.cs)if(c.s)for(const q of c.s)if(q.k==='c'&&!q.tail)called.add(q.to);
 let nw=0;CL.fill(0);const root=[];for(let i=0;i<N;i++){const v=clob(i);if(v&CS){const a=P[i].a;if(MJ)continue;if(!called.has(a)&&!frag.has(a)){frag.set(a,Math.max(...[a-0x1000]));nw++}else if(called.has(a))root.push(a.toString(16)+':'+(v&CS).toString(16))}}
 console.log('round '+round+': '+nw+' new middles, spoiling although called: '+root.length+' '+root.slice(0,60).join(' '));if(!nw||round>6)break}CL.fill(0);
// whose address is taken: any 32 bit value in the data or in an instruction that is the start of a function
const TX=0x401000,TE=0x86f000;const at=v=>{const i=idx.get(v>>>0);if(i!==undefined)taken[i]=1};
for(let o=MJ?1e9:TE-BASE;o+4<=0x588000&&o+4<=buf.length;o++){const v=buf.readUInt32LE(o);if(v>=TX&&v<TE)at(v)}
if(MJ){for(const r of MJ.rel)at(buf.readUInt32LE((Array.isArray(r)?r[0]:r)-BASE));at(MJ.entry);for(const e of MJ.exp)at(e.a)}else for(const p of P)for(const b of p.bl)for(const c of b.cs)for(const m of c.t.matchAll(/0x([4-8][0-9a-f]{5})u/g)){if(!/@\d+@/.test(c.t)||!c.t.includes('ST32(R4,'+m[0]))at(parseInt(m[1],16))}
taken[idx.get(0x8223d6)]=1;for(const a of HOOKS)taken[idx.get(a)]=1;for(const a of frag.keys())taken[idx.get(a)]=0;
for(const p of P)p.hb=p.bl.some(b=>b.cs.some(c=>c.s&&c.s.some(q=>q.k==='b')));
var SEHP=0x822754,SEHE=0x82278f;function hooked(i){return HOOKS.has(P[i].a)}
// 0. Saved registers. A push is a save only if a pop of the same register takes the value from the same place of the stack;
// "push esi" may as well be an argument (0079dab0). The depth of the stack is found by equations between the points of a function:
// entry and every ret are 0, known instructions add their offset, calls with an unknown end leave a hole.
function popOf(a,dep=0){if(POP.has(a))return POP.get(a);POP.set(a,undefined);const i=idx.get(a);if(i===undefined||a===SEHP||a===SEHE||dep>6)return;let r;let bad=false;const p=P[i];
 for(const b of p.bl)for(const c of b.cs){const d=c.d;if(!d)continue;if(d.o[0]&&d.o[0].t==='r'&&d.o[0].r===4&&!(['add','sub','push'].includes(d.op)||d.op==='mov'&&d.o[1].t==='r'&&d.o[1].r===5||d.op==='lea'&&d.o[1].b===5||d.op==='lea'&&d.o[1].b===4||d.op==='and'||d.op==='cmp'||d.op==='test')||d.op==='xchg'&&d.o[1]&&d.o[1].r===4&&d.o[1].t==='r')bad=true;
  if(d.op==='ret'){const v=d.pop||0;if(r!==undefined&&r!==v)bad=true;r=v}}
 if(!bad&&r===undefined)for(const b of p.bl)for(const c of b.cs)if(c.s)for(const q of c.s)if(q.tail&&q.k==='c'&&r===undefined)r=popOf(q.to,dep+1);
 if(bad)r=undefined;POP.set(a,r);return r}

function slots(p){const st=[0];for(const b of p.bl)st.push(st[st.length-1]+b.cs.length+1);const base=x=>st[x];const tot=st[st.length-1]+3,Z=tot-3,FP=tot-2;const par=new Int32Array(tot).map((_,i)=>i),off=new Int32Array(tot);let bad=false;
 const find=x=>{let o=0,r=x;while(par[r]!==r){o+=off[r];r=par[r]}let y=x,oo=o;while(par[y]!==y){const n=par[y],k=off[y];par[y]=r;off[y]=oo;oo-=k;y=n}return[r,o]};// depth(x)=depth(root)+o
 const un=(a,b,d)=>{const[ra,oa]=find(a),[rb,ob]=find(b);if(ra===rb){if(ob-oa!==d)bad=true;return}par[rb]=ra;off[rb]=oa+d-ob};// depth(b)=depth(a)+d
 un(Z,base(p.e),0);let fps=0;for(const b of p.bl)for(const c of b.cs)if(c.d&&c.d.op==='mov'&&c.d.o[0].t==='r'&&c.d.o[0].r===5&&c.d.o[1].t==='r'&&c.d.o[1].r===4)fps++;
 p.bl.forEach((b,x)=>{b.cs.forEach((c,j)=>{const at=base(x)+j,d=c.d;let k=0;const calls=c.s&&c.s.filter(q=>q.k!=='r'&&q.k!=='x');
   if(d&&d.op==='ret')un(Z,at,0);
   if(d){const o=d.o,e0=o[0]&&o[0].t==='r'&&o[0].r===4&&o[0].sz===4;if(d.op==='push')k=-(o[0]&&o[0].sz===2?2:4);else if(d.op==='pop')k=o[0].t==='r'&&o[0].r===4?null:o[0].sz===2?2:4;else if(d.op==='pushf')k=-4;else if(d.op==='popf')k=4;else if(d.op==='pusha')k=-32;else if(d.op==='popa')k=32;
    else if(d.op==='leave'){if(fps===1)un(FP,at+1,4);k=null}
    else if(e0&&(d.op==='add'||d.op==='sub')&&o[1].t==='i')k=d.op==='add'?o[1].v|0:-(o[1].v|0);
    else if(e0&&d.op==='lea'&&o[1].b===4&&o[1].x<0)k=o[1].d|0;
    else if(e0&&(d.op==='mov'&&o[1].t==='r'&&o[1].r===5||d.op==='lea'&&o[1].b===5&&o[1].x<0)){if(fps===1)un(FP,at+1,d.op==='lea'?o[1].d|0:0);k=null}
    else if(e0&&!['cmp','test'].includes(d.op)||d.op==='xchg'&&o[1]&&o[1].t==='r'&&o[1].r===4)k=null;
    else if(d.op==='mov'&&o[0].t==='r'&&o[0].r===5&&o[1].t==='r'&&o[1].r===4&&fps===1)un(at,FP,0)}
   if(calls&&calls.length){const q=calls[0];if(q.tail)un(Z,at,0);else if(q.k==='c'){const v=popOf(q.to);k=v===undefined?null:v}else k=null}
   if(k!==null)un(at,at+1,k)});
  for(const y of b.su)un(base(x)+b.cs.length,base(y),0)});
 const [z0,zo]=find(Z);const dep=n=>{if(bad)return null;const[r,o]=find(n);return r===z0?o-zo:MJ?(r+1)*1048576+o:null};// DLL: after "and esp,-16" the depth counts from the frame, each such origin has its own range of numbers

 const push={},pop={};p.op=0;p.bl.forEach((b,x)=>b.cs.forEach((c,j)=>{c.dep=dep(base(x)+j);const r=c.pu??c.pp;if(r===undefined)return;const aft=dep(base(x)+j+1);const v=c.pu!==undefined?(c.dep===null?null:c.dep-4):c.d.op==='leave'?(aft===null?null:aft-4):c.dep;if(v===null)return;c.slot=v;const t=(c.pu!==undefined?push:pop);(t[r]??=new Set()).add(v)}));
 // DLL: "mov ebx,[ebp-4]" gives back a saved register as well
 if(MJ){const fd=dep(FP);for(const b of p.bl)for(const c of b.cs){const d=c.d;if(!d||d.op!=='mov'||d.o[0].t!=='r'||d.o[0].sz!==4||![3,6,7].includes(d.o[0].r)||d.o[1].t!=='m'||d.o[1].x>=0||d.o[1].b!==5&&d.o[1].b!==4||c.pp!==undefined)continue;const q=d.o[1].b===5?fps===1?fd:null:c.dep;if(q===null||q===undefined)continue;const r=d.o[0].r,v=q+(d.o[1].d|0);if(push[r]&&push[r].has(v)){c.pp=r;c.slot=v;c.mr=1;(pop[r]??=new Set()).add(v)}}
  p.fd=fps===1?fd:null}
 p.sl={};for(const r of [3,5,6,7]){const c=[...(push[r]||[])].filter(v=>pop[r]&&pop[r].has(v));if(c.length===1)p.sl[r]=c[0];else if(MJ&&c.length===2){/* the register that points to the arguments of an aligned frame is pushed twice: the first, outside the frame, saves it */const z=c.filter(v=>v<=0);if(z.length===1)p.sl[r]=z[0]}}
 // somebody else uses the place: an operand of the function itself, or the call that takes it as an argument
 if(MJ&&p.fd!==null)for(const b of p.bl)for(const c of b.cs){const d=c.d;if(d&&!c.mr)for(const o of d.o)if(o.t==='m'&&o.b===5&&o.x<0&&d.op!=='lea')for(const r in p.sl)if(p.fd+(o.d|0)<=p.sl[r]+3&&p.fd+(o.d|0)+(o.sz||4)>p.sl[r]){delete p.sl[r];dst.arg++}}
 for(const b of p.bl)for(const c of b.cs){if(c.dep===null||c.mr)continue;const d=c.d;if(d)for(const o of d.o)if(o.t==='m'&&o.b===4&&o.x<0&&d.op!=='lea')for(const r in p.sl)if(c.dep+o.d<=p.sl[r]+3&&c.dep+o.d+(o.sz||4)>p.sl[r]){delete p.sl[r];dst.arg++}
  if(c.s)for(const q of c.s)if(q.k!=='r'&&q.k!=='x'&&!q.tail){const n=q.k==='c'?popOf(q.to)||0:0;for(const r in p.sl)if(p.sl[r]>=c.dep&&p.sl[r]<c.dep+n){delete p.sl[r];dst.arg++}}}
 for(const b of p.bl)for(const c of b.cs){const r=c.pu??c.pp;if(r===undefined)continue;if(p.sl[r]===undefined||c.slot!==p.sl[r]){if(c.slot===undefined)dst.unknown++;delete c.pu;delete c.pp}else dst.known++}
 if(bad)dst.bad++}
// 1. CL: what a function changes for its caller
function clOf(q){return q.k==='c'?(hooked(idx.get(q.to))?VOL:CL[idx.get(q.to)]):q.k==='i'?CLA:q.k==='b'?VOL:0}
function clob(i){const p=P[i];let cl=0,vol=0;const n=p.bl.length;const inn=new Array(n).fill(-1);// 8 bit: changed, <<8: saved
 inn[p.e]=0;const w=[p.e];
 while(w.length){const x=w.pop();let st=inn[x];const b=p.bl[x];let prev=null;
  for(const c of b.cs){if(c.pu!==undefined&&!(st>>c.pu&1))st|=256<<c.pu;else if(c.pp!==undefined&&st>>(8+c.pp)&1)st&=~(1<<c.pp);else st|=c.m&CS;
   if(c.s)for(const q of c.s){if(q.k==='r'){cl|=st&CS;continue}const k=clOf(q);if(q.to===SEHE&&!q.tail)st&=~CS;else if(q.tail)cl|=(st|k)&CS;else st|=k&CS}prev=c}
  for(const y of b.su){const o=inn[y];const nw=o<0?st:((o|st)&255)|(o&st&0xff00);if(nw!==o){inn[y]=nw;w.push(y)}}}
 for(const b of p.bl)for(const c of b.cs){vol|=c.m;if(c.s)for(const q of c.s)vol|=clOf(q)}if(MJ&&!OLD.has(p.a))cl&=~CS;return cl|vol&VOL}
// DLL: what tells assembler (naked hooks) from compiled code. A compiler saves ebx, ebp, esi, edi only if it writes them, always gives them back
// and never reads them on entry. Assembler stays in the first form; for compiled functions the convention is used: in eax, ecx, edx, xmm0-2, kept ebx, ebp, esi, edi.
if(MJ){// functions that never return (abort, throw ...): what lies behind such a call is not its continuation. Used only to tell assembler from compiled code.
 const NR=new Set(MJ.fn.filter(x=>/^(_abort|_exit|__exit|_pthread_exit|__Unwind_Resume|___cxa_throw|___cxa_rethrow|___cxa_bad_cast|__ZSt9terminatev|__ZN10__cxxabiv111__terminateEPFvvE)$/.test(x[1])).map(x=>x[0]));const nr0=NR.size;
 const stops=c=>!!(c.s&&c.s.some(z=>z.k==='c'&&NR.has(z.to)));
 for(let again=true;again;){again=false;for(const p of P){if(NR.has(p.a))continue;const seen=new Set([p.e]),q=[p.e];let ret=false;while(q.length&&!ret){const b=p.bl[q.pop()];let st=false;for(const c of b.cs){if(stops(c)){st=true;break}if(c.s&&c.s.some(z=>z.k==='r'||z.tail)){ret=true;break}}if(st||ret)continue;if(!b.su.length)ret=true;for(const y of b.su)if(!seen.has(y)){seen.add(y);q.push(y)}}if(!ret){NR.add(p.a);again=true}}}
 console.log('never return: '+nr0+' by name, '+NR.size+' in all: '+[...NR].map(a=>(MJ.fn.find(x=>x[0]===a)||[,'?'])[1]).slice(nr0,nr0+60).join(' '));
 const why={given:OLD.size,idle:0,change:0,read:0},ex={idle:[],change:[],read:[]};for(const p of P){if(OLD.has(p.a))continue;let push=0,pop=0,wr=0;for(const b of p.bl)for(const c of b.cs){const d=c.d;if(d&&d.op==='push'&&d.o[0].t==='r')push|=1<<d.o[0].r&CS;else if(d&&(d.op==='pop'&&d.o[0].t==='r'||c.mr))pop|=1<<d.o[0].r&CS;else if(d&&d.op==='leave')pop|=32;else wr|=(c.m|c.k)&CS}
  const cal=p.bl.some(b=>b.cs.some(c=>c.s&&c.s.some(z=>z.k!=='r'&&z.k!=='x'&&!z.tail)));let w;/* a saved register that is never written may be an argument of a call; without sub esp the pushes lie directly before it */if(push&pop&~wr&~32&&cal&&!p.bl.some(b=>b.cs.some(c=>c.d&&c.d.op==='sub'&&c.d.o[0].t==='r'&&c.d.o[0].r===4)))w='idle';else{const n=p.bl.length,inn=new Array(n).fill(-1);inn[p.e]=0;const q=[p.e];let rd=0,cl=0;
   while(q.length){const x=q.pop();let st=inn[x],dead=false;for(const c of p.bl[x].cs){if(stops(c)){dead=true;break}const d=c.d;const save=d&&d.op==='push'&&d.o[0].t==='r'&&push&pop&1<<d.o[0].r;if(!save)rd|=(c.pw?c.u&~c.pw:c.u)&CS&~st;if(c.pp!==undefined||d&&(d.op==='pop'||d.op==='leave'))st&=~(((c.m|c.k)&CS)<<8);else st|=((c.m|c.k)&CS)*257;st|=(c.m|c.k)&CS;if(c.s)for(const z of c.s)if(z.k==='r')cl|=st>>8&CS}
    if(!dead)for(const y of p.bl[x].su){const nw=inn[y]<0?st:inn[y]&st&255|(inn[y]|st)&0xff00;if(nw!==inn[y]){inn[y]=nw;q.push(y)}}}
   if(rd)w='read';else if(cl)w='change'}
  if(w){why[w]++;ex[w].push(p.a.toString(16));OLD.add(p.a)}}
 console.log('ASSEMBLER '+JSON.stringify(why)+' '+Object.entries(ex).map(e=>e[0]+': '+e[1].slice(0,25).join(' ')).join(' | '))}
const isOld=P.map(p=>OLD.has(p.a));let pass=0;for(let ch=1;ch;pass++){ch=0;for(let i=0;i<N;i++){const v=(P[i].a===SEHE?VOL:clob(i))|(isOld[i]?VOL:0);if(v!==CL[i]){CL[i]|=v;ch++}}}
console.log('FLAGS ALIVE ON ENTRY (cut in the wrong place?): '+flagL.join(' '));const odd=[];for(let i=0;i<N;i++)if(CL[i]&CS)odd.push(P[i].a.toString(16)+(taken[i]?'*':''));
// 2. LI and RL
const liOf=q=>q.k==='c'?(hooked(idx.get(q.to))?7:MJ&&!isOld[idx.get(q.to)]?LI[idx.get(q.to)]&0x707:LI[idx.get(q.to)]):q.k==='i'?LIA:q.k==='b'?ALL<<16:0;
// kind of the pushes and pops: which save, which restore
function marks(i){const p=P[i];const n=p.bl.length;const inn=new Array(n).fill(null);inn[p.e]=0;const w=[p.e];
 const step=(b,st,f)=>{let prev=null;for(const c of b.cs){if(f)c.pg=c.pw&&!(st&c.pw<<16)?1:0;if(c.pu!==undefined&&!(st>>c.pu&1)){if(f)c.sv=1;st|=256<<c.pu}else if(c.pp!==undefined&&st>>(8+c.pp)&1){if(f)c.rs=1;st&=~(257<<c.pp)}else{st|=(c.m|c.k)&CS;if(!(c.pw&&!(st&c.pw<<16)))st|=(c.m|c.k)<<16}if(f&&c.s)for(const q of c.s)if(q.k==='r'||q.tail)p.op|=st>>8&CS;if(c.s)for(const q of c.s)if(q.to===SEHE)st&=~CS;else if(q.k!=='r'&&!q.tail)st=q.k==='b'?st|CS|0xffff0000|0:(st|clOf(q)&CS|5<<16)&~(0xff020000|0);prev=c}return st};
 while(w.length){const x=w.pop();const st=step(p.bl[x],inn[x]);for(const y of p.bl[x].su){const o=inn[y];const nw=o===null?st:((o|st)&0xffff00ff)|(o&st&0xff00);if(nw!==o){inn[y]=nw;w.push(y)}}}
 p.bl.forEach((b,x)=>{if(inn[x]!==null)step(b,inn[x],1)});NOSK[i]=EX?CS:CL[i]&CS|p.op;if(p.op)dst.open++}
console.log('may change ebx, ebp, esi, edi:',odd.length,'of them reachable from outside',odd.filter(x=>/\*/.test(x)).length);
for(let i=0;i<N;i++)marks(i);
function live(i,fin){const p=P[i];const rv=RL[i]&CL[i];const n=p.bl.length;const inn=p.inn||(p.inn=new Int32Array(n));let any=false;
 for(let ch=true;ch;){ch=false;for(let x=n-1;x>=0;x--){const b=p.bl[x];let l=0;for(const y of b.su)l|=inn[y];
  for(let z=b.cs.length-1;z>=0;z--){const c=b.cs[z];
   if(c.rs&&c.pp!==5&&!(NOSK[i]>>c.pp&1)){if((l|l>>>16)>>c.pp&1)NOSK[i]|=1<<c.pp;else continue}
   if(c.sv&&!(NOSK[i]>>c.pu&1))continue;
   let u=c.pg&&!EX?c.u&~c.pw:c.u;if(c.rs&&c.pp===5&&!(NOSK[i]>>5&1)&&(l|l>>>16)>>5&1)NOSK[i]|=32;
   if(c.s){for(const q of c.s){if(q.k==='r'){l|=rv;continue}
     if(q.tail){l|=liOf(q)|rv&~clOf(q);if(q.k==='c')addRL(idx.get(q.to),RL[i]);else if(q.k==='i')addRI(RL[i]);continue}
     if(fin)q.la=(l|l>>>16)&0xffff;if(q.k==='c')addRL(idx.get(q.to),l);else if(q.k==='i'){if(l&CLA&~5&&fin)riF.add(P[i].a.toString(16)+':'+(l&CLA&~5).toString(16));addRI(l)}{const k=clOf(q);l=l&~(k|k<<16)|liOf(q)}}}
   if(fin)c.la=l;{const k=c.pg&&!EX?c.k|c.pw:c.k;l=l&~(k|k<<16)|u}}
  if(l!==inn[x]){inn[x]=l;ch=true}}}
 return inn[p.e]}
const riX=[],riF=new Set();let chg=0;const addRL=(i,l)=>{const v=l&CL[i];if(v&~RL[i]){RL[i]|=v;chg++}},addRI=l=>{const v=l&CLA;if(v&~5){riX.push(v)}};
for(let i=0;i<N;i++){RL[i]=EX?ALL:1;if(isOld[i])LI[i]=7}let pl=0;
for(chg=1;chg;pl++){chg=0;for(let i=N-1;i>=0;i--){if(taken[i])RL[i]|=MJ?isOld[i]?CL[i]&ALL:CL[i]&7:RI;const k0=NOSK[i];const v=live(i)&(P[i].a===SEHP?7:ALL);if(v&~LI[i]){LI[i]|=v;chg++}if(NOSK[i]!==k0)chg++;}}
if(MJ){for(let i=0;i<N;i++)if(!isOld[i])LI[i]&=0x707;const x=list.filter((a,i)=>taken[i]&&!isOld[i]&&LI[i]&0xff00);console.log('called from outside and reading xmm: '+x.length+' '+x.slice(0,40).map(a=>a.toString(16)).join(' '))}
for(let i=0;i<N;i++)live(i,true);
for(const w of (process.env.WHY||'').split(' ').filter(Boolean)){let[a,r]=w.split(':');let i=idx.get(parseInt(a,16));const bit=1<<r;let line=w;for(let g=0;g<12&&i!==undefined;g++){const p=P[i];let nx;let txt='';o:for(let bi=0;bi<p.bl.length;bi++)for(const c of p.bl[bi].cs){if(c.sv&&!(NOSK[i]>>c.pu&1)||c.rs&&!(NOSK[i]>>c.pp&1))continue;const u=c.pg?c.u&~c.pw:c.u;if(u&bit){txt='block '+p.bl[bi].b.toString(16)+' '+c.t.slice(0,90).replace(/\n/g,' ')+' nosk '+NOSK[i].toString(16);break o}if(c.s)for(const q of c.s)if(q.k!=='r'&&q.k!=='x'&&liOf(q)&bit){nx=q.k==='c'?q.to:undefined;txt='via '+(nx?nx.toString(16):q.k)+(q.tail?' tail':'');break o}if((c.k|c.m)&bit)break o}line+=' | '+p.a.toString(16)+' '+txt;i=nx===undefined?undefined:idx.get(nx)}console.log(line)}
const bits=m=>{const r=[];for(let k=0;k<16;k++)if(m>>k&1)r.push(k);return r};
const FLU=m=>bits(m&~16).map(k=>k<8?`c->r[${k}]=R${k};`:`c->x[${k-8}]=X${k-8};`).join(''),REL=m=>bits(m&~16).map(k=>k<8?`R${k}=c->r[${k}];`:`X${k-8}=c->x[${k-8}];`).join('');
const cst={calls:0,fl:0,rl:0,icalls:0,ifl:0,irl:0,skipped:0};
function changed(i){const p=P[i];if(p.chm===undefined){p.chm=0;for(const b of p.bl)for(const c of b.cs)if(!(c.sv&&!(NOSK[i]>>c.pu&1))&&!(c.rs&&!(NOSK[i]>>c.pp&1)))p.chm|=(c.m|c.k)&CS}return p.chm}
function special(q,i){const rv=RL[i]&CL[i];const RV=CL[i]&1?'R0':'0';
 if(q.k==='r')return`${FLU(rv&~1)}return RETV(${RV},R4);`;
 if(q.k==='x')return q.s+(q.tail?'return 0;':'');
 if(q.k==='b')return`${FLU(ALL)}c->r[4]=R4;${q.s}R4=c->r[4];${REL(ALL)}`;
 const li=liOf(q),cl=clOf(q),x=q.k==='c'?`g_${q.to.toString(16)}(c,R4,${li&2?'R1':'0'})`:null;
 if(q.tail){// what this function gives back and the called one does not touch goes to c->r after the call: inside, the called one may use these places to hand registers over
  const ex=rv&~cl,f=FLU(li&~2),g=FLU(ex&~1);if(x)return f+(ex?`{const u64 z=${x};${g}return ${ex&1?'RETV(R0,(u32)z)':'z'};}`:`return ${x};`);return`${f}${MJ?FLU(changed(i)&~li&~rv):''}{u64 z;ICALLZ(${q.q})${g}return ${ex&1?'RETV(R0,(u32)z)':'z'};}`}
 const rl=cl&q.la;if(q.k==='c'){cst.calls++;cst.fl+=bits(li&~2).length;cst.rl+=bits(rl&~1).length}else{cst.icalls++;cst.ifl+=bits(li&~2).length;cst.irl+=bits(rl&~1).length}
 const own=MJ&&!x?changed(i)&~li:0;return`${FLU(li&~2|own)}{${x?`const u64 z=${x};`:`u64 z;ICALLZ(${q.q})`}R4=(u32)z;${rl&1?'R0=(u32)(z>>32);':''}}${REL(rl&~1)}`}
const oldg=a=>`u64 GCALL g_${a.toString(16)}(CPU*c,u32 R4,u32 R1){c->r[4]=R4;c->r[1]=R1;f_${a.toString(16)}(c);return RETV(c->r[0],c->r[4]);}\n`;
// Accesses to the stack from one fixed value per straight piece (Sn = R4 at its start), so that a row of pushes is a row of stores with distances
let SN=0;const TK=/R4-=(\d+)u?;|R4\+=(\d+)u?;|R4=\(u32\)\(R4([+-])0x([0-9a-f]+)u\);|(R4\s*(?:[-+*&|^]|<<|>>)?=(?!=))|AD\(\(?R4\)?,(-?\d+)\)|\b((?:LD|ST)F?(?:8|16|32|64|80)\()(?:R4|\(u32\)\(R4\))(?=[,)])/g;
function stackpass(t){let base=null,dl=0;const out=[];for(let l of t.split('\n')){const br=(l.match(/\{/g)||[]).length-(l.match(/\}/g)||[]).length;
  if(/^\s*(L_[0-9a-f]+:|case\b|default\b|#|\}|else\b)/.test(l)||br||/\b(if|while|for|do|switch|else)\b/.test(l)){base=null;out.push(l);continue}
  if(!/\bR4\b/.test(l)){out.push(l);continue}
  let pre='';let start=base,nb=null;// a new base only at the start of the line
  if(base===null){nb='S'+(++SN);base=nb;dl=0}let used=false,lost=false;
  const r=l.replace(TK,(m,sub,add,sg,k,w,ad,mem)=>{if(lost)return m;if(sub!==undefined){dl-=+sub;return m}if(add!==undefined){dl+=+add;return m}if(sg){const v=parseInt(k,16)|0;dl+=sg==='-'?-v:v;return m}if(w){lost=true;return m}
   const q=dl+(ad!==undefined?+ad:0);if(Math.abs(q)>=65536)return m;used=true;return ad!==undefined?'AD('+base+','+q+')':mem+'AD('+base+','+q+')'});
  if(nb){if(used)out.push('const u32 '+nb+'=R4;');else base=null}
  out.push(r);if(lost)base=null}return out.join('\n')}
function text(i){const p=P[i];if(isOld[i])return oldg(p.a);const all=[];const lab=new Set();for(const b of p.bl)for(const c of b.cs)for(const m of c.t.matchAll(/goto L_([0-9a-f]+)/g))lab.add(m[1]);const en=p.a.toString(16);if(p.e!==0)lab.add(en);
 for(const b of p.bl){const L=b.b.toString(16);all.push((lab.has(L)?`L_${L}:;`:'')+'{');for(const c of b.cs){let t=c.t;
   if(c.sv&&!(NOSK[i]>>c.pu&1)){t='R4-=4;';cst.skipped++}else if(c.rs&&!(NOSK[i]>>c.pp&1))t=c.mr?'':c.d5||c.pp===5&&/R4=R5/.test(t)?'R4=R5+4u;':'R4+=4;';
   if(c.s){let k=0;t=t.replace(/@(\d+)@/g,()=>special(c.s[k++],i))}all.push(t)}all.push('}')}
 let t=stackpass(all.join('\n'));const vars=['cf','zf','sf','of','pf'].filter(v=>/REP_(SCAS|CMPS)/.test(t)||new RegExp('\\b'+v+'\\b').test(t));
 const im=/REP_|MOVS\(|STOS\(/.test(t);const use=new Set([...t.matchAll(/\b([RX][0-7])\b/g)].map(m=>m[1]));if(im)for(const r of['R0','R1','R6','R7'])use.add(r);use.delete('R4');const li=LI[i];
 let h=`${/goto|for/.test('')?'':''}u64 GCALL g${HOOKS.has(p.a)?'o':''}_${en}(CPU*c,u32 R4,u32 ${li&2?'R1':'p1'}){ENTER(${hx(p.a)})${FALSE.has(p.a)?`rt_middle(c,${hx(p.a)});`:''}`;const rs=[...use].filter(r=>r[0]==='R'&&!(r==='R1'&&li&2)).sort();if(rs.length)h+=`u32 ${rs.map(r=>`${r}=${li>>r[1]&1?`c->r[${r[1]}]`:'0'}`).join(',')};`;const xs=[...use].filter(r=>r[0]==='X').sort();if(xs.length)h+=`V ${xs.map(r=>`${r}=${li>>(8+ +r[1])&1?`c->x[${r[1]}]`:'_mm_setzero_ps()'}`).join(',')};`;
 if(p.anyF)h+='double*F=c->ft;';if(p.usesSw)h+='u32 sw=0;';h+=p.df?'u32 df=0;\n#undef DFV\n#define DFV df\n':'';if(vars.length)h+=`u32 ${vars.map(v=>v+'=0').join(',')};`;
 if(p.e!==0)h+=`goto L_${en};`;t=h+'\n'+t+'\nreturn 0;}\n'+(p.df?'#undef DFV\n#define DFV 0\n':'');
 // Callers in the first form, hooks and mods read ebx, ebp, esi, edi from c->r after the call. Inside, c->r is used to hand registers over, so what this function does not hand back itself is put back here
 const kp=[0,1,2,3,5,6,7].filter(r=>!(CL[i]&RL[i]&1<<r)),K0=kp.length?'const u32 '+kp.map(r=>`k${r}=c->r[${r}]`).join(',')+';':'',K1=kp.map(r=>`c->r[${r}]=k${r};`).join('');
 if(HOOKS.has(p.a))t+=`void orig_${en}(CPU*c){${K0}WRAP(go_${en})${K1}}\nu64 GCALL g_${en}(CPU*c,u32 R4,u32 R1){c->r[4]=R4;c->r[1]=R1;f_${en}(c);return RETV(c->r[0],c->r[4]);}\n`;else{const kc=kp.filter(r=>r>2).length<4;t+=`void f_${en}(CPU*c){${K0}${kc?'KCHK0 ':''}WRAP(g_${en})${K1}${kc?`KCHK1(${hx(p.a)})`:''}}\n`}return t}
let k=0,cur='';const LIM=+(A.lim||1100000);const w=()=>{if(!cur)return;WF(`${OUT}/${MJ?'m':'g'}${String(k).padStart(3,'0')}.c`,`#include "rt.h"\n#include "${DH}"\n`+cur);bytes+=cur.length;cur='';k++};
const SH=+(A.shift||(MJ?16:15));let blk=-1;for(let i=0;i<N;i++){const b=P[i].a>>>SH;if(b!==blk){w();blk=b;k=MJ?b:b-(P[0].a>>>SH)}cur+=text(i)}w();if(!MJ)k=998;for(const a of LATE)cur+=oldg(a);w();
fs.writeFileSync(OUT+'/old.txt',[...OLD,...LATE].map(a=>a.toString(16)).join('\n')+'\n');console.log('functions in the first form',OLD.size,'late entries',LATE.length);
WF(OUT+(MJ?`/mtable_${MB}.c`:'/table.c'),`#include "rt.h"\n#include "${DH}"\nconst FENT ${MJ?'mod_entries_'+MB:'fn_entries'}[]={\n`+[...list,...LATE].sort((a,b)=>a-b).map(a=>`{${hx(a)},${nm(a)},g_${a.toString(16)}},`).join('\n')+'\n};const u32 '+(MJ?'mod_count_'+MB:'fn_count')+'='+(N+LATE.length)+';\n');
console.log(JSON.stringify({functions:N,withoutGap:stats.ok,withTrap:stats.gaps,insns:stats.insns,files:k,MB:+(bytes/1e6).toFixed(1),taken:taken.reduce((a,b)=>a+b),passes:[pass,pl],LIA:LIA.toString(16),CLA:CLA.toString(16),RI:RI.toString(16),...cst,sec:(Date.now()-t0)/1000}));
console.log('functions that change ebx/ebp/esi/edi for the caller ('+odd.length+', * = address taken): '+odd.slice(0,60).join(' '));
const hist={};for(const v of riX)hist[v.toString(16)]=(hist[v.toString(16)]||0)+1;console.log('readers of ecx/xmm after an indirect call '+riF.size+' '+[...riF].slice(0,40).join(' '));console.log('read after an indirect call',JSON.stringify(hist));for(const r of [3,5,6,7,8,9,10,11])console.log('taken functions reading register '+r+' on entry: '+list.filter((a,i)=>taken[i]&&LI[i]>>r&1).slice(0,40).map(a=>a.toString(16)).join(' '));const lo=[];for(let i=0;i<N;i++)if(LI[i]&CS)lo.push(P[i].a.toString(16)+(taken[i]?'*':''));console.log('functions that read them on entry ('+lo.length+'): '+lo.slice(0,60).join(' '));
if(EX&&!MJ)fs.writeFileSync('../out/trapped.json',JSON.stringify(trapped));if(EX&&!MJ)fs.writeFileSync('../out/fpin.txt',fpin.join('\n')+'\n');

require('child_process').execFileSync(process.execPath,['--max-old-space-size=5000','gen.js',OUT,'only='+OUT+'/old.txt','part=1',...process.argv.slice(3).filter(x=>/^(hooks|calls|live)=/.test(x))],{stdio:['ignore','inherit','inherit']});
// pieces of an earlier run that this one did not write
for(const l of fs.readFileSync(OUT+'/h.lst','utf8').split('\n'))WRITTEN.add(l);if(!MJ)for(const f of fs.readdirSync(OUT))if(/^[gh]\d{3}\.c$/.test(f)&&!WRITTEN.has(f))fs.unlinkSync(OUT+'/'+f);
