// Small x86-32 decoder for code of the MSVC 7.1 compiler: integer, x87, SSE; MMX/3DNow only by length.
const fs=require('fs');
const EXE=process.env.EXE||'USM.exe';
const MD=process.env.MODIMG,MJ=MD?JSON.parse(fs.readFileSync(MD+'/mod.json')):null;// a mod DLL instead of the exe, see modimg.js
const buf=fs.readFileSync(MD?MD+'/mod.img':EXE);const BASE=MJ?MJ.base:0x400000;   // file alignment = section alignment, so offset = va - base
const TEXT=MJ?MJ.text:[0x401000,0x86e023],DATA=MJ?[MJ.text[1],MJ.base+MJ.size]:[0x86f000,0x988000];
const rd32=a=>{const o=a-BASE;return o>=0&&o+4<=buf.length?buf.readUInt32LE(o):0};
const R32=0,ALU=['add','or','adc','sbb','and','sub','xor','cmp'],SH=['rol','ror','rcl','rcr','shl','shr','shl','sar'];
const CC=['o','no','b','ae','e','ne','be','a','s','ns','p','np','l','ge','le','g'];
const SSEN={0x51:'sqrt',0x52:'rsqrt',0x53:'rcp',0x54:'and',0x55:'andn',0x56:'or',0x57:'xor',0x58:'add',0x59:'mul',0x5c:'sub',0x5d:'min',0x5e:'div',0x5f:'max'};
function dec(a){let p=a-BASE,os=4,rep=0,seg=null,lock=0;const s=p;const u8=()=>buf[p++],i8=()=>buf.readInt8(p++),i32=()=>{const v=buf.readInt32LE(p);p+=4;return v},i16=()=>{const v=buf.readInt16LE(p);p+=2;return v};
 const done=(op,o=[],x={})=>({a,n:p-s,op,o,...x,...(lock?{lock}:{})});const bad=w=>({a,n:Math.max(1,p-s),op:'bad',o:[],why:w});
 let mod,reg,rm;const reg_=(r,sz)=>({t:'r',r,sz});
 function modrm(sz){const m=u8();mod=m>>6;reg=m>>3&7;rm=m&7;if(mod===3)return reg_(rm,sz);let b=-1,x=-1,sc=1,d=0;
  if(rm===4){const q=u8();b=q&7;x=q>>3&7;sc=1<<(q>>6);if(x===4)x=-1;if(b===5&&mod===0){b=-1;d=i32()}}
  else if(rm===5&&mod===0)d=i32();else b=rm;
  if(mod===1)d=i8();else if(mod===2)d=i32();return{t:'m',sz,b,x,sc,d:d>>>0,seg}}
 const imm=(v,sz)=>({t:'i',v:sz===4?v>>>0:sz===2?v&0xffff:v&0xff,sz});const iz=()=>os===2?i16():i32();
 for(;;){const b=buf[p];if(b===0x66){os=2;p++}else if(b===0xf2||b===0xf3){rep=b;p++}else if(b===0x64){seg='fs';p++}else if(b===0xf0){lock=1;p++}else if(b===0x2e||b===0x3e){p++}else if(b===0x65||b===0x26||b===0x36||b===0x67)return bad('prefix');else break;if(p-s>8)return bad('prefix')}
 const c=u8();
 if(c<0x40&&(c&7)<6){const op=ALU[c>>3],k=c&7;if(k===4)return done(op,[reg_(0,1),imm(u8(),1)]);if(k===5)return done(op,[reg_(0,os),imm(iz(),os)]);const z=k&1?os:1,e=modrm(z),g=reg_(reg,z);return done(op,k<2?[e,g]:[g,e])}
 if(c>=0x40&&c<0x50)return done(c<0x48?'inc':'dec',[reg_(c&7,os)]);
 if(c>=0x50&&c<0x60)return done(c<0x58?'push':'pop',[reg_(c&7,os)]);
 if(c===0x60&&os===4)return done('pusha');if(c===0x61&&os===4)return done('popa');
 if(c===0x68)return done('push',[imm(iz(),4)]);if(c===0x6a)return done('push',[imm(i8(),4)]);
 if(c===0x69||c===0x6b){const e=modrm(os),g=reg_(reg,os);return done('imul3',[g,e,imm(c===0x69?iz():i8(),os)])}
 if(c>=0x70&&c<0x80){const d=i8();return done('jcc',[],{cc:CC[c&15],to:a+(p-s)+d})}
 if(c>=0x80&&c<0x84&&c!==0x82){const z=c===0x80?1:os,e=modrm(z);const r=reg;return done(ALU[r],[e,imm(c===0x81?iz():i8(),z)])}
 if(c===0x84||c===0x85){const z=c&1?os:1,e=modrm(z);return done('test',[e,reg_(reg,z)])}
 if(c===0x86||c===0x87){const z=c&1?os:1,e=modrm(z);return done('xchg',[e,reg_(reg,z)])}
 if(c>=0x88&&c<0x8c){const z=c&1?os:1,e=modrm(z),g=reg_(reg,z);return done('mov',c<0x8a?[e,g]:[g,e])}
 if(c===0x8d){const e=modrm(os);if(e.t==='r')return bad('lea');return done('lea',[reg_(reg,os),e])}
 if(c===0x8f){const e=modrm(os);return reg?bad('8f'):done('pop',[e])}
 if(c===0x90)return done('nop');if(c>0x90&&c<0x98)return done('xchg',[reg_(0,os),reg_(c&7,os)]);
 if(c===0x98)return done(os===2?'cbw':'cwde');if(c===0x99)return done(os===2?'cwd':'cdq');if(c===0x9b)return done('nop');
 if(c===0x9c)return done('pushf');if(c===0x9d)return done('popf');if(c===0x9e)return done('sahf');if(c===0x9f)return done('lahf');
 if(c>=0xa0&&c<0xa4){const z=c&1?os:1,m={t:'m',sz:z,b:-1,x:-1,sc:1,d:i32()>>>0,seg},g=reg_(0,z);return done('mov',c<0xa2?[g,m]:[m,g])}
 if(c>=0xa4&&c<0xb0&&c!==0xa8&&c!==0xa9){const n={0xa4:'movs',0xa6:'cmps',0xaa:'stos',0xac:'lods',0xae:'scas'}[c&0xfe];return done(n,[],{sz:c&1?os:1,rep})}
 if(c===0xa8)return done('test',[reg_(0,1),imm(u8(),1)]);if(c===0xa9)return done('test',[reg_(0,os),imm(iz(),os)]);
 if(c>=0xb0&&c<0xb8)return done('mov',[reg_(c&7,1),imm(u8(),1)]);if(c>=0xb8&&c<0xc0)return done('mov',[reg_(c&7,os),imm(iz(),os)]);
 if(c===0xc0||c===0xc1){const z=c&1?os:1,e=modrm(z),r=reg;return done(SH[r],[e,imm(u8(),1)])}
 if(c===0xc2){const v=i16()&0xffff;return done('ret',[],{pop:v})}if(c===0xc3)return done('ret',[],{pop:0});
 if(c===0xc6||c===0xc7){const z=c&1?os:1,e=modrm(z);if(reg)return bad('c6');return done('mov',[e,imm(z===1?u8():iz(),z)])}
 if(c===0xc9)return done('leave');if(c===0xcc)return done('int3');
 if(c>=0xd0&&c<0xd4){const z=c&1?os:1,e=modrm(z),r=reg;return done(SH[r],[e,c<0xd2?imm(1,1):reg_(1,1)])}
 if(c>=0xd8&&c<0xe0)return fpu(c);
 if(c===0xe3){const d=i8();return done('jecxz',[],{to:a+(p-s)+d})}
 if(c===0xe2){const d=i8();return done('loop',[],{to:a+(p-s)+d})}
 if(c===0xe8){const d=i32();return done('call',[],{to:(a+(p-s)+d)>>>0})}if(c===0xe9){const d=i32();return done('jmp',[],{to:(a+(p-s)+d)>>>0})}if(c===0xeb){const d=i8();return done('jmp',[],{to:a+(p-s)+d})}
 if(c===0xf6||c===0xf7){const z=c&1?os:1,e=modrm(z);switch(reg){case 0:case 1:return done('test',[e,imm(z===1?u8():iz(),z)]);case 2:return done('not',[e]);case 3:return done('neg',[e]);case 4:return done('mul',[e]);case 5:return done('imul1',[e]);case 6:return done('div',[e]);case 7:return done('idiv',[e])}}
 if(c===0xf5)return done('cmc');if(c===0xf8)return done('clc');if(c===0xf9)return done('stc');if(c===0xfc)return done('cld');if(c===0xfd)return done('std');
 if(c===0xfe||c===0xff){const z=c&1?os:1,e=modrm(z);if(reg===0)return done('inc',[e]);if(reg===1)return done('dec',[e]);if(z===1)return bad('fe');if(reg===2)return done('icall',[e]);if(reg===4)return done('ijmp',[e]);if(reg===6)return done('push',[e]);return bad('ff')}
 if(c===0x0f){const d=u8();
  if(d>=0x80&&d<0x90){const q=i32();return done('jcc',[],{cc:CC[d&15],to:(a+(p-s)+q)>>>0})}
  if(d>=0x90&&d<0xa0){const e=modrm(1);return done('setcc',[e],{cc:CC[d&15]})}
  if(d>=0x40&&d<0x50){const e=modrm(os);return done('cmov',[reg_(reg,os),e],{cc:CC[d&15]})}
  if(d===0xaf){const e=modrm(os);return done('imul3',[reg_(reg,os),reg_(reg,os),e])}
  if(d===0xb6||d===0xb7||d===0xbe||d===0xbf){const e=modrm(d&1?2:1);return done(d<0xb8?'movzx':'movsx',[reg_(reg,os),e])}
  if(d===0xa2)return done('cpuid');if(d===0x31)return done('rdtsc');if(d===0x0b)return bad('ud2');
  if(d===0xa4||d===0xac){const e=modrm(os),g=reg_(reg,os);return done(d===0xa4?'shld':'shrd',[e,g,imm(u8(),1)])}
  if(d===0xa5||d===0xad){const e=modrm(os);return done(d===0xa5?'shld':'shrd',[e,reg_(reg,os),reg_(1,1)])}
  if(d===0xa3||d===0xab||d===0xb3||d===0xbb){const e=modrm(os);return done(['bt','bts','btr','btc'][(d>>3&7)-4],[e,reg_(reg,os)])}
  if(d===0xba){const e=modrm(os);if(reg<4)return bad('ba');return done(['bt','bts','btr','btc'][reg-4],[e,imm(u8(),1)])}
  if(d===0xbc||d===0xbd){const e=modrm(os);return done(d===0xbc?'bsf':'bsr',[reg_(reg,os),e],{rep:rep===0xf3?rep:0})}
  if(d===0xb0||d===0xb1){const z=d&1?os:1,e=modrm(z);return done('cmpxchg',[e,reg_(reg,z)])}
  if(d===0xc0||d===0xc1){const z=d&1?os:1,e=modrm(z);return done('xadd',[e,reg_(reg,z)])}
  if(d>=0xc8&&d<0xd0)return done('bswap',[reg_(d&7,4)]);
  if(d===0x18||d===0x0d||d===0x1f||d===0x1c){modrm(4);return done('nop')}
  if(d===0xae){const e=modrm(4);if(e.t==='r')return done('nop');if(reg===2)return done('ldmxcsr',[e]);if(reg===3)return done('stmxcsr',[e]);return bad('ae')}
  if(os===2&&!rep&&(d===0x2e||d===0x2f)){const e=modrm(8);if(e.t==='r')e.t='x';return done('comiss',[{t:'x',r:reg,sz:16},e],{dbl:1})}
  const Y=sse2(d);if(Y)return Y;
  const X=r=>({t:'x',r,sz:16});const xm=z=>{const e=modrm(z);if(e.t==='r'){e.t='x'}return e};
  if(os===4&&rep!==0xf2){const ss=rep===0xf3;
   if(d===0x10||d===0x11){const e=xm(ss?4:16),g=X(reg);return done(ss?'movss':'movups',d&1?[e,g]:[g,e])}
   if(!ss&&(d===0x12||d===0x13||d===0x16||d===0x17)){const e=xm(8),g=X(reg);const h=d>=0x16;return done(e.t==='x'?(h?'movlhps':'movhlps'):(h?'movhps':'movlps'),d&1?[e,g]:[g,e])}
   if(!ss&&(d===0x14||d===0x15)){const e=xm(16);return done(d&1?'unpckhps':'unpcklps',[X(reg),e])}
   if(!ss&&(d===0x28||d===0x29||d===0x2b)){const e=xm(16),g=X(reg);return done('movups',d===0x28?[g,e]:[e,g])}
   if(!ss&&(d===0x2e||d===0x2f)){const e=xm(4);return done('comiss',[X(reg),e])}
   if(ss&&d===0x2a){const e=modrm(4);return done('cvtsi2ss',[X(reg),e])}
   if(ss&&(d===0x2c||d===0x2d)){const e=xm(4);return done(d===0x2c?'cvttss2si':'cvtss2si',[reg_(reg,4),e])}
   if(SSEN[d]){const e=xm(ss?4:16);return done('sse',[X(reg),e],{f:SSEN[d],ss})}
   if(d===0xc2){const e=xm(ss?4:16);return done('cmpps',[X(reg),e,imm(u8(),1)],{ss})}
   if(!ss&&d===0xc6){const e=xm(16);return done('shufps',[X(reg),e,imm(u8(),1)])}
   if(!ss&&d===0x50){modrm(4);return done('movmskps',[reg_(reg,4),X(rm)])}}
  if(d===0x77||d===0x0e)return done('nop');
  if(d===0x0f){modrm(8);const k=u8();return done('mmx',[],{f:'3dnow'+k.toString(16)})}
  if((d>=0x60&&d<0x80)||(d>=0xd0&&d<=0xff)||d===0x2a||d===0x2c||d===0x2d||d===0x5b||d===0xc4||d===0xc5||d===0x6e||d===0x7e||d===0xe7){const e=modrm(8);const r=reg;if((d>=0x70&&d<=0x73)||d===0xc4||d===0xc5)e.ib=u8();if(e.t==='r')e.t='mm';return done('mmx',[{t:'mm',r},e],{f:d.toString(16),os,rep})}
  return bad('0f'+d.toString(16))}
 return bad(c.toString(16));
 // SSE2 as intrinsics: done('v2',[dst,src],{e:text}) with D = old target, S = source (register or loaded memory)
 function sse2(d){const X=r=>({t:'x',r,sz:16});const px=rep===0xf3?3:rep===0xf2?2:os===2?1:0;const T=SSE2[px+'.'+d.toString(16)];if(!T)return null;
  const e=modrm(T.gm?4:T.m||16);if(e.t==='r'&&!T.gm)e.t='x';const x={f:T.f,m:T.m||16,st:T.st,gr:T.gr,mf:T.mf};
  if(T.sh){const q=T.sh[reg];if(!q||e.t!=='x')return bad('shift');return done('v2',[X(rm),X(rm)],{...x,f:q,ib:u8()})}
  if(T.ib)x.ib=u8();if(T.cmp){const k=u8()&7;x.f=T.cmp[k];if(!x.f)return bad('cmp')}
  if(T.st)return done('v2',[e,X(reg)],x);return done('v2',[T.gr?reg_(reg,4):X(reg),e],x)}
 function fpu(c){const m=buf[p];const M=['fadd','fmul','fcom','fcomp','fsub','fsubr','fdiv','fdivr'];
  if(m<0xc0){const T={0xd8:'f32',0xdc:'f64',0xda:'i32',0xde:'i16'}[c];const e=modrm(4);const r=reg;if(T){e.ft=T;return done('fm',[e],{f:M[r]})}
   const t={0xd9:['fld:f32',0,'fst:f32','fstp:f32','fldenv','fldcw','fnstenv','fnstcw'],0xdb:['fild:i32','fisttp:i32','fist:i32','fistp:i32',0,'fld:f80',0,'fstp:f80'],0xdd:['fld:f64','fisttp:i64','fst:f64','fstp:f64','frstor',0,'fnsave','fnstsw'],0xdf:['fild:i16','fisttp:i16','fist:i16','fistp:i16','fbld','fild:i64','fbstp','fistp:i64']}[c][r];
   if(!t)return bad('fpu');const[n,f]=t.split(':');e.ft=f;if(n==='fnstcw'||n==='fldcw'||n==='fnstsw')e.sz=2;return done(n,[e])}
  u8();const i=m&7,k=m>>3&7;
  if(c===0xd8)return done('fr',[],{f:M[k],dst:0,src:i,pop:0});
  if(c===0xdc)return k===2||k===3?bad('dc'):done('fr',[],{f:M[k<4?k:k^1],dst:i,src:0,pop:0});
  if(c===0xde){if(k===3&&i===1)return done('fcompp');if(k===2||k===3)return bad('de');return done('fr',[],{f:M[k<4?k:k^1],dst:i,src:0,pop:1})}
  if(c===0xd9){if(k===0)return done('fldst',[],{i});if(k===1)return done('fxch',[],{i});if(m===0xd0)return done('nop');
   const n={0xe0:'fchs',0xe1:'fabs',0xe4:'ftst',0xe5:'fxam',0xe8:'fld1',0xe9:'fldl2t',0xea:'fldl2e',0xeb:'fldpi',0xec:'fldlg2',0xed:'fldln2',0xee:'fldz',0xf0:'f2xm1',0xf1:'fyl2x',0xf2:'fptan',0xf3:'fpatan',0xf5:'fprem1',0xf7:'fincstp',0xf6:'fdecstp',0xf8:'fprem',0xfa:'fsqrt',0xfb:'fsincos',0xfc:'frndint',0xfd:'fscale',0xfe:'fsin',0xff:'fcos'}[m];return n?done(n):bad('d9')}
  if(c===0xdd){if(k===0)return done('ffree',[],{i});if(k===2||k===3)return done('fstst',[],{i,pop:k-2});if(k===4||k===5)return done('fr',[],{f:k===4?'fcom':'fcomp',dst:0,src:i,pop:0});return bad('dd')}
  if(c===0xda){if(m===0xe9)return done('fcompp');if(k<4)return done('fcmov',[],{cc:['b','e','be','p'][k],i});return bad('da')}
  if(c===0xdb){if(m===0xe3)return done('fninit');if(m===0xe2)return done('nop');if(k<4)return done('fcmov',[],{cc:['ae','ne','a','np'][k],i});if(k===5||k===6)return done('fcomi',[],{i,pop:0});return bad('db')}
  if(c===0xdf){if(m===0xe0)return done('fnstswax');if(k===5||k===6)return done('fcomi',[],{i,pop:1});return bad('df')}
  return bad('fpu')}}
// f: D = target before, S = source as __m128, all values are kept as __m128 (I() = as integers, P() = as doubles, FI/FP back)
const SSE2={};{const s=(k,f,x={})=>SSE2[k]={f,...x};const pd=(k,n)=>s('1.'+k,'FP(_mm_'+n+'_pd(P(D),P(S)))'),sd=(k,n)=>s('2.'+k,'FP(_mm_'+n+'_sd(P(D),P(S)))',{m:8});
 for(const[k,n]of[['58','add'],['59','mul'],['5c','sub'],['5d','min'],['5e','div'],['5f','max']]){pd(k,n);sd(k,n)}s('1.51','FP(_mm_sqrt_pd(P(S)))');s('2.51','FP(_mm_sqrt_sd(P(D),P(S)))',{m:8});
 for(const[k,n]of[['54','and'],['55','andnot'],['56','or'],['57','xor']])s('1.'+k,'_mm_'+n+'_ps(D,S)');pd('14','unpacklo');pd('15','unpackhi');s('1.c6','FP(_mm_shuffle_pd(P(D),P(S),IB))',{ib:1});
 for(const k of['10','28'])s('1.'+k,'S');for(const k of['11','29','2b'])s('1.'+k,'S',{st:1});for(const k of['1.6f','3.6f'])s(k,'S');for(const k of['1.7f','3.7f','1.e7'])s(k,'S',{st:1});
 s('2.10','FP(_mm_move_sd(P(D),P(S)))',{m:8,mf:'S'});s('2.11','FP(_mm_move_sd(P(D),P(S)))',{m:8,st:1});s('3.7e','FI(_mm_move_epi64(I(S)))',{m:8});s('1.d6','FI(_mm_move_epi64(I(S)))',{m:8,st:1});
 s('1.12','FP(_mm_move_sd(P(D),P(S)))',{m:8});s('1.13','S',{m:8,st:1});s('1.16','FP(_mm_unpacklo_pd(P(D),P(S)))',{m:8});s('1.17','FP(_mm_unpackhi_pd(P(S),P(S)))',{m:8,st:1});
 s('1.6e','FI(_mm_cvtsi32_si128((int)(S)))',{gm:1});s('1.7e','(u32)_mm_cvtsi128_si32(I(S))',{gm:1,st:1});
 s('0.5a','FP(_mm_cvtps_pd(S))',{m:8});s('1.5a','_mm_cvtpd_ps(P(S))');s('3.5a','FP(_mm_cvtss_sd(P(D),S))',{m:4});s('2.5a','_mm_cvtsd_ss(D,P(S))',{m:8});
 s('0.5b','_mm_cvtepi32_ps(I(S))');s('1.5b','FI(_mm_cvtps_epi32(S))');s('3.5b','FI(_mm_cvttps_epi32(S))');s('3.e6','FP(_mm_cvtepi32_pd(I(S)))',{m:8});s('1.e6','FI(_mm_cvttpd_epi32(P(S)))');s('2.e6','FI(_mm_cvtpd_epi32(P(S)))');
 s('2.2a','FP(_mm_cvtsi32_sd(P(D),(int)(S)))',{gm:1});s('2.2c','(u32)_mm_cvttsd_si32(P(S))',{m:8,gr:1});s('2.2d','(u32)_mm_cvtsd_si32(P(S))',{m:8,gr:1});
 s('1.50','(u32)_mm_movemask_pd(P(S))',{gr:1});s('1.d7','(u32)_mm_movemask_epi8(I(S))',{gr:1});s('1.c5','(u32)(u16)_mm_extract_epi16(I(S),IB)',{gr:1,ib:1});s('1.c4','FI(_mm_insert_epi16(I(D),(int)(S),IB))',{gm:1,ib:1});
 const C=['cmpeq','cmplt','cmple','cmpunord','cmpneq','cmpnlt','cmpnle','cmpord'];s('1.c2','',{cmp:C.map(n=>'FP(_mm_'+n+'_pd(P(D),P(S)))')});s('2.c2','',{m:8,cmp:C.map(n=>'FP(_mm_'+n+'_sd(P(D),P(S)))')});
 const i=(k,n)=>s('1.'+k,'FI(_mm_'+n+'(I(D),I(S)))');for(const q of('60 unpacklo_epi8 61 unpacklo_epi16 62 unpacklo_epi32 63 packs_epi16 64 cmpgt_epi8 65 cmpgt_epi16 66 cmpgt_epi32 67 packus_epi16 68 unpackhi_epi8 69 unpackhi_epi16 6a unpackhi_epi32 6b packs_epi32 6c unpacklo_epi64 6d unpackhi_epi64 74 cmpeq_epi8 75 cmpeq_epi16 76 cmpeq_epi32 d1 srl_epi16 d2 srl_epi32 d3 srl_epi64 d4 add_epi64 d5 mullo_epi16 d8 subs_epu8 d9 subs_epu16 da min_epu8 db and_si128 dc adds_epu8 dd adds_epu16 de max_epu8 df andnot_si128 e0 avg_epu8 e1 sra_epi16 e2 sra_epi32 e3 avg_epu16 e4 mulhi_epu16 e5 mulhi_epi16 e8 subs_epi8 e9 subs_epi16 ea min_epi16 eb or_si128 ec adds_epi8 ed adds_epi16 ee max_epi16 ef xor_si128 f1 sll_epi16 f2 sll_epi32 f3 sll_epi64 f4 mul_epu32 f5 madd_epi16 f6 sad_epu8 f8 sub_epi8 f9 sub_epi16 fa sub_epi32 fb sub_epi64 fc add_epi8 fd add_epi16 fe add_epi32').match(/\w+ \w+/g)){const[k,n]=q.split(' ');i(k,n)}
 s('1.70','FI(_mm_shuffle_epi32(I(S),IB))',{ib:1});s('3.70','FI(_mm_shufflehi_epi16(I(S),IB))',{ib:1});s('2.70','FI(_mm_shufflelo_epi16(I(S),IB))',{ib:1});
 const h=(n)=>'FI(_mm_'+n+'(I(D),IB))';s('1.71','',{sh:{2:h('srli_epi16'),4:h('srai_epi16'),6:h('slli_epi16')}});s('1.72','',{sh:{2:h('srli_epi32'),4:h('srai_epi32'),6:h('slli_epi32')}});s('1.73','',{sh:{2:h('srli_epi64'),3:h('srli_si128'),6:h('slli_epi64'),7:h('slli_si128')}})}
module.exports={MJ,dec,buf,BASE,TEXT,DATA,rd32,CC};
if(require.main===module){// check of the lengths against objdump, only over functions known to objdump lines
 const L=fs.readFileSync('usm.dis','latin1').split('\n');let ok=0,badn=0,skip=0,ex={};const A=[];for(const l of L){const m=/^([0-9a-f]{6}):\t?\s*(.*)/.exec(l);if(m&&m[2])A.push([parseInt(m[1],16),m[2]])}
 for(let i=0;i<A.length-1;i++){const d=dec(A[i][0]);const n=A[i+1][0]-A[i][0];if(d.op==='bad'){skip++;const k=(A[i][1].split(/\s/)[0])+':'+d.why;ex[k]=(ex[k]||0)+1}else if(d.n===n)ok++;else{badn++;if(badn<25)console.log(A[i][0].toString(16),n,d.n,d.op,A[i][1])}}
 console.log({ok,badn,skip});console.log(Object.entries(ex).sort((a,b)=>b[1]-a[1]).slice(0,60).map(x=>x.join(' ')).join(', '))}
