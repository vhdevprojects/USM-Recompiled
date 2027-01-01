// x86 -> C. node gen.js OUTDIR [files=120] [only=list.txt]
const[PI,PN]=(process.env.PART||'0/1').split('/').map(Number);
const fs=require('fs');const F=require('./func');const {flow,D}=F;
const WRITTEN=new Set();const WF=(f,t)=>{WRITTEN.add(f.split('/').pop());let o=null;try{o=fs.readFileSync(f,"utf8")}catch{}fs.writeFileSync(f,t)};// only files with other text are written again
const MJ=F.MJ;const COLD=/\.(cold|part\.0\.cold)(\.\d+)?$/;const J=MJ?{starts:MJ.fn.filter(x=>!COLD.test(x[1])).map(x=>[x[0],'sym'])}:JSON.parse(fs.readFileSync('../out/functions.json'));const starts=new Map(J.starts.map(s=>[s[0],s[1]]));const frag=new Map(J.falseStarts||[]);const isS=a=>starts.has(a)&&!frag.has(a);
if(MJ){// functions without a typed symbol: called ones, and addresses in the data that lie in no known function
const WF=(f,t)=>{let o=null;try{o=fs.readFileSync(f,"utf8")}catch{}fs.writeFileSync(f,t)};// only files with other text are written again
 const inT=v=>v>=MJ.text[0]&&v<MJ.text[1];const seen=new Set();let work=[...starts.keys()],added=0;const own=f=>{for(const[x,d]of f.ins)for(let i=0;i<d.n;i++)seen.add(x+i)};
 const run=()=>{while(work.length){const w=work;work=[];for(const a of w){const f=flow(a,isS);own(f);for(const[,d]of f.ins)if(d.op==='call'&&d.to&&inT(d.to)&&!starts.has(d.to)){starts.set(d.to,'called');work.push(d.to);added++}}}};
 run();for(const r of MJ.rel){const v=F.buf.readUInt32LE((Array.isArray(r)?r[0]:r)-F.BASE);if(inT(v)&&!starts.has(v)&&!seen.has(v)){starts.set(v,'pointer');work.push(v);added++;run()}}console.log('functions without a symbol',added)}
const A=Object.fromEntries(process.argv.slice(3).map(x=>x.split('=')));const OUT=process.argv[2];fs.mkdirSync(OUT,{recursive:true});
const HOOK=A.table==='1';
const NOOPT=new Set([]);
const HOOKS=new Set((A.hooks||'').split(',').filter(Boolean).map(x=>parseInt(x,16)));
const CALLH=new Set((A.calls||'').split(',').filter(Boolean).map(x=>parseInt(x,16)));
const MB=MJ?MJ.base.toString(16):'';const SETJMP=MJ?-1:0x8226fa;
// live=FILE: places that are read from the memory of the game while it runs, so that a mod can change them (see INTERFACE.md)
// several lists: live=A,B (union by address)
const LV={sites:[],fields:[],heads:[],entries:[],alts:[]};{const key={sites:x=>x.a,fields:x=>x.at,heads:x=>x,entries:x=>x.a,alts:x=>x.a};
 for(const f of (A.live||'').split(',').filter(Boolean)){const L=JSON.parse(fs.readFileSync(f));for(const k in LV)for(const x of L[k]||[]){const o=LV[k].find(y=>key[k](y)===key[k](x));if(!o)LV[k].push(x);else if(k==='alts'&&o.now!==x.now){console.log('CONFLICT: two mods change the code at '+x.a.toString(16)+' in different ways, '+f);process.exit(3)}else if(k==='sites'){if(x.n>o.n)o.n=x.n;if(x.j)o.j=[...new Set([...(o.j||[]),...x.j])]}}}for(const k in LV)LV[k].sort((a,b)=>key[k](a)-key[k](b))}
const SITE=new Map(LV.sites.map(s=>[s.a,s])),HEAD=new Set(LV.heads),ENTRY=new Map([...LV.entries.map(e=>[e.a,e.f])]),ALT=new Map(LV.alts.map(s=>[s.a,s]));
const fieldAt=(d,x)=>{if(x.k==='imm'){const i=d.o.map(o=>o.t).lastIndexOf('i');if(i<0)return false;const o=d.o[i];d.o[i]=['shl','shr','sar'].includes(d.op)?{t:'L',sz:1,at:x.at}:{...o,at:x.at,w:x.sz}}else{const i=d.o.findIndex(o=>o.t==='m');if(i<0)return false;d.o[i]={...d.o[i],at:x.at,w:x.sz}}return true};
for(const x of LV.fields)if(!fieldAt(D(x.a),x))console.log('field?',x);
for(const[t,a]of J.falseStarts||[])if(!ENTRY.has(t))ENTRY.set(t,a);// stay callable, the function around them is whole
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
function gen(start){const part=altOf!==null||ENTRY.has(start);const RA=part?'c->ra=LD32(R4);':'';const f=flow(start,part?a=>a!==start&&isS(a):isS,part?ownerOf.get(start):start);for(const a of f.ins.keys()){const s=SITE.get(a)||ALT.get(a);if(s&&!(altOf===a)){f.lead.add(a);if(s.n)f.lead.add(a+s.n)}if(SITE.get(a)?.j&&!altOf)for(const y of SITE.get(a).j)if(f.ins.has(y))f.lead.add(y)}const L=[];let uid=0,fin=0;const hasCall=f.calls.size||f.icalls;let calledB=false;const T=()=>++uid;
 const lead=[...f.lead].filter(a=>f.ins.has(a)).sort((x,y)=>x-y);const blocks=new Map();
 for(const b of lead){const v=[];let a=b;for(;;){const d=f.ins.get(a);if(!d)break;v.push(d);const nx=a+d.n;if(['ret','int3','jmp','ijmp','bad'].includes(d.op)||d.op==='jcc'||d.op==='jecxz'||d.op==='loop'){break}if(f.lead.has(nx)||isS(nx)||!f.ins.has(nx))break;a=nx}
  const l=v[v.length-1],nx=l.a+l.n,succ=[];if(l.op==='jmp'){if(!f.tails.has(l.to)||f.lead.has(l.to)&&!isS(l.to))succ.push(l.to)}else if(l.op==='ijmp'){const t=f.tables.get(l.a);if(t)succ.push(...t.pos,...t.neg)}else if(l.op!=='ret'&&l.op!=='int3'&&l.op!=='bad'){if(l.to!==undefined&&l.op!=='call'&&f.ins.has(l.to)&&(l.to===start||!isS(l.to)))succ.push(l.to);if(f.ins.has(nx)&&(nx===start||!isS(nx)))succ.push(nx)}
  blocks.set(b,{b,v,l,nx,succ,out:0,in:0,d0:null})}
 for(const b of blocks.values())for(let i=1;i<b.v.length;i++)if(isHook(b.v,i))b.v[i].hook=1;
 // flags alive
 for(let ch=true;ch;){ch=false;for(const b of [...blocks.values()].reverse()){let o=0;for(const s of b.succ)o|=blocks.get(s)?.in||0;b.out=o;let l=o;for(let i=b.v.length-1;i>=0;i--){const[u,de]=flagDU(b.v[i]);l=l&~de|u}if(l!==b.in){b.in=l;ch=true}}}
 if(blocks.get(start).in&&!frag.has(start)){stats.flagIn++;flagL.push(start.toString(16))}
 // x87 depth
 let anyF=false;for(const d of f.ins.values())if(isF(d)&&d.op!=='fnstsw')anyF=true;
 if(anyF){const w=[start];blocks.get(start).d0=0;while(w.length){const b=blocks.get(w.pop());let d=b.d0;for(const i of b.v)d+=fdelta(i);b.d1=d;for(const s of b.succ){const q=blocks.get(s);if(q.d0===null){q.d0=d;w.push(s)}}}}
 const used=new Set([4]),mod=new Set([4]),xu=new Set(),xm=new Set();let df=false,usesSw=false;const ru=r=>{used.add(r);return'R'+r},rm=r=>{used.add(r);mod.add(r);return'R'+r};
 const xr=r=>{xu.add(r);return'X'+r},xw=r=>{xu.add(r);xm.add(r);return'X'+r};
 const ea0=o=>{const p=[];if(o.b>=0)p.push(ru(o.b));if(o.x>=0)p.push(o.sc>1?ru(o.x)+'*'+o.sc+'u':ru(o.x));if(o.at)p.push(o.w===4?`LD32(${hx(o.at)})`:`(u32)(i32)(i8)LD8(${hx(o.at)})`);else if(o.d||!p.length)p.push(hx(o.d));if(o.seg==='fs')p.push('c->fsbase');return'(u32)('+p.join('+')+')'};
 // for memory: with a small distance the sum needs no cut to 32 bits, it could only wrap to places where the original faults too. So x64 can use base+distance
 const ea=o=>{const k=o.d|0;return !o.at/* a distance the mod may change: read at run time */&&k&&k>-65536&&k<65536&&(o.b>=0||o.x>=0)?`AD(${ea0({...o,d:0}).slice(5)},${k})`:ea0(o)};
 const rd=o=>{if(o.t==='r')return o.sz===4?ru(o.r):o.sz===2?`(u16)${ru(o.r)}`:o.r<4?`(u8)${ru(o.r)}`:`(u8)(${ru(o.r-4)}>>8)`;if(o.t==='L')return`LD8(${hx(o.at)})`;if(o.t==='i')return o.at?(o.w===4?`LD32(${hx(o.at)})`:o.w===2?`LD16(${hx(o.at)})`:`(${U[o.sz]})(i32)(i8)LD8(${hx(o.at)})`):hx(o.v);return`LD${BITS[o.sz]}(${ea(o)})`};
 const wr=(o,v)=>{if(o.t==='r'){if(axsw&&o.r%4===0&&(o.sz<4?(o.r===0||o.r===4):o.r===0))axsw=null;if(o.sz===4)return`${rm(o.r)}=${v};`;if(o.sz===2)return`${rm(o.r)}=(R${o.r}&0xffff0000u)|(u16)(${v});`;return o.r<4?`${rm(o.r)}=(R${o.r}&0xffffff00u)|(u8)(${v});`:`${rm(o.r-4)}=(R${o.r-4}&0xffff00ffu)|((u32)(u8)(${v})<<8);`}return`ST${BITS[o.sz]}(${ea(o)},${v});`};
 let axsw=null,out=null;const e=s=>out.push(s);let mustTrap=null;
 const body=[];
 const flush=()=>'@FL@',reload=()=>'@RL@';
 for(const b of [...blocks.values()].sort((x,y)=>x.b-y.b)){out=[];axsw=null;let lastcmp=null;let depth=b.d0||0;const fc=new Map();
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
  const call=(x,ret)=>{calledB=true;if(anyF){fflush();fc.clear();e(`c->ft=F+${depth};`)}e(`{const u32 cs=R4;R4-=4;ST32(R4,${hx(ret)});${flush()}${x}${reload()}CHK(cs,${hx(ret)})}`);if(anyF)e(`F=c->ft-(${depth});`);setAll(null);axsw=null;lastcmp=null};
  const dir=to=>to===SETJMP?`{stats}`:starts.has(to)||ENTRY.has(to)?(HOOK?`FT[${idx.get(to)}](c);`:`${nm(to)}(c);`):`rt_trap(c,${hx(to)},"no function");`;
  const tail=to=>{if(anyF){fflush();e(`c->ft=F+${depth};`)}e(`${RA}${flush()}${dir(to)}return;`)};
  const go=to=>{if(!f.ins.has(to)||to!==start&&isS(to)){tail(to);return}const q=blocks.get(to);if(anyF&&q.d0!==null&&q.d0!==depth)e(`F+=${depth-q.d0};`);e(`goto L_${to.toString(16)};`)};
  {const s=SITE.get(b.b),q=ALT.get(b.b);
   if(q&&altOf!==b.b){if(anyF)e(`if(LD8(${hx(b.b+q.at)})==${hx(q.v)}){c->ft=F+${depth};${flush()}a_${b.b.toString(16)}(c);return;}`);else e(`if(LD8(${hx(b.b+q.at)})==${hx(q.v)}){${flush()}a_${b.b.toString(16)}(c);return;}`)} /* before the site: with other settings the same place is a plain call */
   if(s&&altOf!==b.b){const a=b.b,E=a+s.n,eb=blocks.get(E);const o0=F.buf[a-F.BASE];const same=o0===0xe8||o0===0xe9;const o1=b.v[0];if(o1.op==='jmp'&&(isS(o1.to)||!f.ins.has(o1.to)))e(`if(LD8(${hx(a)})==0xe9u&&LD32(${hx(a+1)})!=${hx(F.rd32(a+1))}){${anyF?`c->ft=F+${depth};`:''}${RA}${flush()}rt_head(c,${hx(a)});return;}`);e(`if(LD8(${hx(a)})!=${hx(o0)}${same?`||LD32(${hx(a+1)})!=${hx(F.rd32(a+1))}`:''}){`);
    const fin_=()=>{if(!eb||E!==start&&isS(E)){if(!isS(E)&&!eb){e(`TRAP(${hx(E)},"end of a hook");`);return}if(anyF)e(`c->ft=F+${depth};`);e(`${RA}${flush()}${dir(E)}return;`)}else{e(`goto L_${E.toString(16)};`)}};
    const dE=anyF&&eb&&eb.d0!==null&&eb.d0!==undefined?eb.d0:depth;const d0=depth;
    if(!(anyF&&dE!==d0)){e(`if(LD8(${hx(a)})==0x90u){`);fin_();e('}')}
    const fi=b.in|(eb?eb.in:0);if(anyF)e(`c->ft=F+${depth};`);if(fi){e('c->fl=0x202u'+[['cf',FC,0],['pf',FP,2],['zf',FZ,6],['sf',FS,7],['of',FO,11]].filter(x=>fi&x[1]).map(x=>`|((u32)(${x[0]}!=0)<<${x[2]})`).join('')+';')}
    e(`${flush()}rt_site(c,${hx(a)},${anyF?'(int)(c->ft-F0)':0});${s.j?`if(c->left==2){c->left=0;${reload()}switch(c->to){`+s.j.filter(y=>blocks.has(y)).map(y=>{const q=blocks.get(y);const dY=anyF&&q.d0!==null&&q.d0!==undefined?q.d0:depth;return`case ${hx(y)}:${anyF?`F=c->ft-(${dY});`:''}${[['cf',FC,0],['pf',FP,2],['zf',FZ,6],['sf',FS,7],['of',FO,11]].filter(x=>q.in&x[1]).map(x=>`${x[0]}=(c->fl>>${x[2]})&1;`).join('')}goto L_${y.toString(16)};`}).join('')+`default:rt_trap(c,c->to,"way back of a hook");}}`:''}if(c->left){c->left=0;return;}${reload()}`);if(anyF)e(`F=c->ft-(${dE});`);
    if(eb&&eb.in)for(const x of [['cf',FC,0],['pf',FP,2],['zf',FZ,6],['sf',FS,7],['of',FO,11]])if(eb.in&x[1])e(`${x[0]}=(c->fl>>${x[2]})&1;`);
    fin_();e('}')}
}
  const S2=(b.v);stats.insns+=b.v.length;let ended=false;
  for(let i=0;i<b.v.length;i++){const d=b.v[i],o=d.o,lv=live[i];const n=T();let z=o[0]?.sz;
   if(d.lock&&o[0]?.t==='m'&&z===4&&['add','sub','and','or','xor','inc','dec'].includes(d.op)){const v=o[1]?rd(o[1]):'1u';const add=['add','sub','inc','dec'].includes(d.op);const neg=d.op==='sub'||d.op==='dec';
     e(`const u32 ad${n}=${ea(o[0])},b${n}=${v};`);if(add)e(`const u32 a${n}=XADD32(ad${n},${neg?`0u-b${n}`:`b${n}`}),r${n}=a${n}${neg?'-':'+'}b${n};`);else e(`u32 a${n};do a${n}=LD32(ad${n});while(CMPXCHG32(ad${n},a${n},a${n}${{and:'&',or:'|',xor:'^'}[d.op]}b${n})!=a${n});const u32 r${n}=a${n}${{and:'&',or:'|',xor:'^'}[d.op]}b${n};`);
     const C=src.C;setAll(add?(neg?recSub('a'+n,'b'+n,'r'+n,4):recAdd('a'+n,'b'+n,'r'+n,4)):recLog('r'+n,4));if(d.op==='inc'||d.op==='dec')src.C=C;continue}
   if(d.lock&&!['xadd','cmpxchg','xchg'].includes(d.op))stats.lock=(stats.lock||0)+1;
   switch(d.op){
   case 'mov':e(wr(o[0],rd(o[1])));break;case 'movzx':e(wr(o[0],`(${U[z]})${rd(o[1])}`));break;case 'movsx':e(wr(o[0],`(${U[z]})(${S[z]})(${S[o[1].sz]})${rd(o[1])}`));break;
   case 'lea':e(wr(o[0],ea0({...o[1],seg:null})));break;
   case 'add':case 'sub':case 'and':case 'or':case 'xor':case 'cmp':case 'test':{
    if((d.op==='xor'||d.op==='sub')&&o[0].t==='r'&&o[1].t==='r'&&o[0].r===o[1].r){e(wr(o[0],'0'));setAll(recLog('0u',4));src.C.cc=null;break}
    const need=lv&ALLF;const sym={add:'+',sub:'-',cmp:'-',and:'&',test:'&',or:'|',xor:'^'}[d.op];
    if(d.op==='test'&&axsw&&o[0].t==='r'&&o[0].sz===1&&o[0].r===4&&o[1].t==='i'){const[a,bb]=axsw,m=o[1].v;const K={0x41:{e:`${a}>${bb}`,np:`${a}<=${bb}`},0x05:{e:`${a}>=${bb}`,np:`${a}<${bb}`},0x44:{e:`(${a}<${bb}||${a}>${bb})`,np:`${a}==${bb}`},0x01:{e:`${a}>=${bb}`},0x40:{e:`(${a}<${bb}||${a}>${bb})`}}[m];
     if(K){e(`const u8 r${n}=${rd(o[0])}&${hx(m)};`);const r=recLog('r'+n,1);r.cc={e:K.e,ne:`!(${K.e})`};if(K.np){r.cc.np=K.np;r.cc.p=`!(${K.np})`}setAll(r);break}}
    if(!need){if(d.op==='cmp'||d.op==='test')break;e(wr(o[0],`(${U[z]})(${rd(o[0])}${sym}${rd(o[1])})`));break}
    if(d.op==='test'&&o[0].t==='r'&&o[1].t==='r'&&o[0].r===o[1].r&&o[0].sz===o[1].sz){e(`const ${U[z]} r${n}=${rd(o[0])};`);setAll(recLog('r'+n,z));break}
    e(`const ${U[z]} a${n}=${rd(o[0])},b${n}=${rd(o[1])},r${n}=(${U[z]})(a${n}${sym}b${n});`);if(d.op!=='cmp'&&d.op!=='test')e(wr(o[0],'r'+n));
    setAll(d.op==='add'?recAdd('a'+n,'b'+n,'r'+n,z):d.op==='sub'||d.op==='cmp'?recSub('a'+n,'b'+n,'r'+n,z):recLog('r'+n,z));break}
   case 'adc':case 'sbb':{const cin=fl('C');e(`const ${U[z]} a${n}=${rd(o[0])},b${n}=${rd(o[1])};const u32 k${n}=${cin};const u64 w${n}=(u64)a${n}${d.op==='adc'?'+':'-'}b${n}${d.op==='adc'?'+':'-'}k${n};const ${U[z]} r${n}=(${U[z]})w${n};`);e(wr(o[0],'r'+n));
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
   case 'call':if(d.live){call(`rt_head(c,${hx(d.a)});`,d.a+d.n);break}if(d.to===SETJMP){stats.setjmp++;if(anyF){fflush();fc.clear();e(`c->ft=F+${depth};`)}rm(0);e(`{R4-=4;ST32(R4,${hx(d.a+d.n)});${flush()}SETJMP_CALL ${reload()}}`);if(anyF)e(`F=c->ft-(${depth});`);setAll(null);axsw=null;lastcmp=null;break}call(CALLH.has(d.a)?`{void hook_${d.a.toString(16)}(CPU*);hook_${d.a.toString(16)}(c);}`:dir(d.to),d.a+d.n);break;
   case 'icall':e(`const u32 q${n}=${rd(o[0])};`);call(`ICALL(q${n})`,d.a+d.n);break;
   case 'ret':{const pp=b.v[i-1];if(MJ&&pp&&pp.op==='mov'&&pp.o[0].t==='m'&&pp.o[0].b===4&&pp.o[0].x===-1&&!pp.o[0].d&&pp.o[1].t==='i'&&pp.o[1].v>=0x401000&&pp.o[1].v<0x86f000)e(`c->left=3;c->to=${hx(pp.o[1].v)};`);// a called hook that changes its return address
   if(isHook(b.v,i)){if(anyF){fflush();e(`c->ft=F+${depth};`)}const fv=[['cf',FC,'C',0],['pf',FP,'P',2],['zf',FZ,'Z',6],['sf',FS,'S',7],['of',FO,'O',11]].map(x=>`|((u32)((${fl(x[2])})!=0)<<${x[3]})`).join('');e(`{const u32 to=LD32(R4);R4+=4;c->fl=0x202u${fv};${flush()}rt_goto(c,to);return;}`);ended=true;break}}
    if(anyF){fflush();e(`c->ft=F+${depth};`)}e(`${RA}RETCHK R4+=${4+d.pop};${flush()}return;`);ended=true;break;
   case 'jmp':mat(b.out);if(anyF)fflush();go(d.to);ended=true;break;
   case 'ijmp':{const t=f.tables.get(d.a);mat(b.out);if(!t){e(`const u32 q${n}=${rd(o[0])};`);if(anyF){fflush();e(`c->ft=F+${depth};`)}e(`${RA}${flush()}ICALL(q${n})return;`);ended=true;break}if(anyF)fflush();
     if(t.reg>=0){e(`switch(${ru(t.reg)}){`);const seen=new Set();t.pos.forEach(v=>{if(seen.has(v))return;seen.add(v);out.push(`case ${hx(v)}:`);go(v)});e(`default:TRAP(${hx(d.a)},"switch");}`);ended=true;break}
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
   if(ended)break}
  if(!ended){if(b.l.op!=='jcc'&&b.l.op!=='jecxz'&&b.l.op!=='loop'){mat(b.out);if(anyF)fflush()}
   if(!f.ins.has(b.nx)&&!isS(b.nx))e(`TRAP(${hx(b.nx)},"end");`);else{const nb=lead[lead.indexOf(b.b)+1];if(nb===b.nx&&!isS(nb)){const q=blocks.get(nb);if(anyF&&q.d0!==null&&q.d0!==depth)e(`F+=${depth-q.d0};`)}else go(b.nx)}}
  body.push(`L_${b.b.toString(16)}:;{`,...out,'}')}
 const us=[...used].sort(),ms=[...mod].sort();const RL='ESPL '+us.map(r=>`R${r}=c->r[${r}];`).join('')+[...xu].map(r=>`X${r}=c->x[${r}];`).join(''),FL=ms.map(r=>`c->r[${r}]=R${r};`).join('')+[...xm].map(r=>`c->x[${r}]=X${r};`).join('');
 const txt0=()=>body.join('');let h=`void ${altOf!==null?'a_'+start.toString(16):HOOKS.has(start)?'orig_'+start.toString(16):nm(start)}(CPU*c){ENTER(${hx(start)})${frag.has(start)&&altOf===null?`rt_middle(c,${hx(start)});`:''}${HEAD.has(start)&&!part?`if(LD8(${hx(start)})==0xe9u&&rt_head(c,${hx(start)}))return;`:''}u32 ${us.map(r=>`R${r}=c->r[${r}]`).join(',')};`;if(xu.size)h+=`V ${[...xu].map(r=>`X${r}=c->x[${r}]`).join(',')};`;if(anyF)h+='double*F=c->ft;'+(txt0().includes('-F0)')?'double*const F0=F;':'');if(usesSw)h+='u32 sw=0;';h+=df?'u32 df=0;\n#undef DFV\n#define DFV df\n':'';
 const txt=body.join('\n');const vars=['cf','zf','sf','of','pf'].filter(v=>/REP_(SCAS|CMPS)/.test(txt)||new RegExp('\\b'+v+'\\b').test(txt));{const I=part||MJ?blocks.get(start).in:0;const Q={cf:[FC,0],pf:[FP,2],zf:[FZ,6],sf:[FS,7],of:[FO,11]};for(const v in Q)if(I&Q[v][0]&&!vars.includes(v))vars.push(v);if(vars.length)h+=`u32 ${vars.map(v=>v+(I&Q[v][0]?`=(c->fl>>${Q[v][1]})&1`:'=0')).join(',')};`;}
 const labels=new Set([...txt.matchAll(/goto L_([0-9a-f]+)/g)].map(m=>m[1]));
 let t=txt.replace(/^L_([0-9a-f]+):;/gm,(m,a)=>labels.has(a)?m:'').replaceAll('@FL@',FL).replaceAll('@RL@',RL.slice(5));
if(NOOPT.has(start))h='#if defined(_MSC_VER)&&!defined(_WIN64)\n#pragma optimize("",off)\n#endif\n'+h;
 let s=h;const eblk=lead[0]!==start?`goto L_${start.toString(16)};`:'';if(eblk)t=txt.replace(/^L_([0-9a-f]+):;/gm,(m,a)=>labels.has(a)||a===start.toString(16)?m:'').replaceAll('@FL@',FL).replaceAll('@RL@',RL.slice(5));
 s+=eblk+'\n'+t+'\n}\n'+(df?'#undef DFV\n#define DFV 0\n':'');
if(NOOPT.has(start))s+='#if defined(_MSC_VER)&&!defined(_WIN64)\n#pragma optimize("",on)\n#endif\n';
 if(fin)fpin.push(start.toString(16)+' '+fin);if(mustTrap)stats.gaps++;else stats.ok++;return{s,trap:mustTrap}}
let list=[...new Set([...starts.keys(),...ENTRY.keys()])].sort((a,b)=>a-b);const idx=new Map(list.map((a,i)=>[a,i]));
if(A.only){const want=new Set(fs.readFileSync(A.only,'utf8').split(/\s+/).filter(Boolean).map(x=>parseInt(x,16)));list=list.filter(a=>want.has(a))}
const NF=+(A.files||120);let bytes=0;const trapped=[],fpin=[];const all=[...starts.keys()].sort((a,b)=>a-b);
if(!A.part)PI||WF(OUT+(MJ?`/mdecl_${MB}.h`:'/decl.h'),list.map(a=>`void ${nm(a)}(CPU*);`).join('\n')+'\n'+LV.alts.map(s=>`void a_${s.a.toString(16)}(CPU*);\n`).join(''));
// equal shares by size of the code, not by number
const total=list.length;let k=0,cur='',cnt=0;const LIM=+(A.lim||1100000);const w=()=>{if(!cur)return;WF(`${OUT}/${MJ?A.part?'mh':'m':A.part?'h':'g'}${String(MJ?k+(list[0]>>>SH):k).padStart(3,'0')}.c`,'#include "rt.h"\n#include "'+(MJ?`mdecl_${MB}.h`:'decl.h')+'"\n'+cur);bytes+=cur.length;cur=''};
// one file for each block of addresses, so that one more place changes only its own file
const SH=+(A.shift||(MJ?16:15));let blk=-1;
for(const a of list){if(a>>>SH!==blk){w();blk=a>>>SH;k=blk-(list[0]>>>SH)}if(k%PN!==PI)continue;const r=gen(a);if(r.trap)trapped.push([a.toString(16),starts.get(a),r.trap]);cur+=r.s}w();
k=999;if(!PI){for(const s of LV.alts){const i=list.findIndex(a=>a>s.a);for(const a of list.slice(Math.max(0,i-60),i+60))flow(a,isS)}/* jump tables of the neighbours, as in a run in one piece */// changed code: the rest of the function from the changed place on, decoded from the changed bytes
 for(const s of LV.alts){const o=s.a-F.BASE,nb=Buffer.from(s.now,'hex'),ob=Buffer.from(F.buf.subarray(o,o+nb.length));const saved=[];nb.copy(F.buf,o);for(let a=s.a;a<s.a+nb.length;){const d=F.dec(a);saved.push([a,D(a)]);F.setD(a,d);for(const x of s.live||[])if(x>=a&&x<a+d.n){const isC=d.op==='call'||d.op==='jmp';if(isC)d.live=x;else fieldAt(d,{a,k:'disp',at:x,sz:4})||fieldAt(d,{a,k:'imm',at:x,sz:4})}a+=d.n}
  ob.copy(F.buf,o);altOf=s.a;const r=gen(s.a);altOf=null;for(const[a,d]of saved)F.setD(a,d);if(r.trap)console.log('changed code with a gap',s.a.toString(16),r.trap);cur+=r.s}w();}
if(!MJ)PI||WF(OUT+'/live.c','#include "rt.h"\nconst LIVEP live_places[]={'+([...LV.sites.map(s=>[s.a,s.n,s.j?'j':'s',s.f]),...LV.fields.map(x=>[x.at,x.sz,'f']),...LV.heads.map(a=>[a,6,'h']),...LV.entries.map(e=>[e.a,0,'e',e.f]),...LV.alts.map(s=>[s.a,s.now.length/2,'a'])].sort((a,b)=>a[0]-b[0]).map(x=>`{${hx(x[0])},${x[1]},'${x[2]}',${hx(x[3]||0)}}`).join(',\n')||'{0}')+'};const u32 live_count='+(LV.sites.length+LV.fields.length+LV.heads.length+LV.entries.length+LV.alts.length)+';\n');
if(!A.part)PI||WF(OUT+(MJ?`/mtable_${MB}.c`:'/table.c'),'#include "rt.h"\n#include "'+(MJ?`mdecl_${MB}.h`:'decl.h')+'"\nconst FENT '+(MJ?'mod':'fn')+'_entries'+(MJ?'_'+MB:'')+'[]={\n'+list.map(a=>`{${hx(a)},${nm(a)}},`).join('\n')+'\n};const u32 '+(MJ?'mod':'fn')+'_count'+(MJ?'_'+MB:'')+'='+list.length+';\n');
const tr={};for(const t of trapped){const k=t[1]+':'+t[2];tr[k]=(tr[k]||0)+1}
console.log(JSON.stringify({functions:list.length,withoutGap:stats.ok,withTrap:stats.gaps,percent:+(100*stats.ok/list.length).toFixed(2),insns:stats.insns,files:k,MB:+(bytes/1e6).toFixed(1),flagsLiveAtEntry:stats.flagIn,setjmpCalls:stats.setjmp,traps:stats.trap}));console.log(tr);console.log('FLAGS ALIVE ON ENTRY (cut in the wrong place?): '+flagL.join(' '));
if(!A.part)PI||fs.writeFileSync('../out/trapped.json',JSON.stringify(trapped));
if(!A.only)PI||fs.writeFileSync('../out/fpin.txt',fpin.join('\n')+'\n');
// pieces of an earlier run that this one did not write
if(A.part)PI||fs.writeFileSync(OUT+'/h.lst',[...WRITTEN].join('\n'));else if(!A.only&&!MJ)for(const f of fs.readdirSync(OUT))if((/^[gh]\d{3}\.c$/).test(f)&&!WRITTEN.has(f))fs.unlinkSync(OUT+'/'+f);
