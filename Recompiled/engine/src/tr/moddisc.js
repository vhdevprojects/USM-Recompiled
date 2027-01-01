// Two calls with modimg.js between them (N = any free base, 01000000 will do; nothing but fs is used):
//   node moddisc.js DLL OUT                                   looks at the file -> OUT/seed.json, or refuses it
//   node modimg.js DLL OUT/seed.json 01000000 OUT/seed        (mkdir OUT/seed is done by modimg.js)
//   MODIMG=OUT/seed node moddisc.js DLL OUT [API_VERSION]     -> OUT/funcs.json: the list of the functions of a DLL nobody gave a list for, as mkfuncs.js writes it from symbols
// End 0 = fine, 2 = refused; then the last line is "REFUSED: " and one sentence for the user. Packed and protected files are only recognised and refused, never unpacked.
const fs=require('fs');const[,,A,O,API='']=process.argv;const no=t=>{console.log('REFUSED: '+t);process.exit(2)};
if(!process.env.MODIMG){fs.mkdirSync(O,{recursive:true});const b=fs.readFileSync(A),pe=b.length>64?b.readUInt32LE(60):0;if(b.length<1024||b.readUInt16LE(0)!==0x5A4D||pe+248>b.length||b.readUInt32LE(pe)!==0x4550)no('This is not a Windows DLL.');
 if(b.readUInt16LE(pe+4)!==0x14c||b.readUInt16LE(pe+24)!==0x10b)no('This DLL is not built for 32 bit Windows.');if(!(b.readUInt16LE(pe+22)&0x2000))no('This file is a program, not a DLL.');
 const ns=b.readUInt16LE(pe+6),oh=b.readUInt16LE(pe+20),dir=i=>[b.readUInt32LE(pe+120+8*i),b.readUInt32LE(pe+124+8*i)],S=[];for(let i=0;i<ns;i++){const o=pe+24+oh+i*40;S.push({name:b.toString('latin1',o,o+8).replace(/\0+$/,''),vs:b.readUInt32LE(o+8),va:b.readUInt32LE(o+12),rs:b.readUInt32LE(o+16),ro:b.readUInt32LE(o+20),fl:b.readUInt32LE(o+36)})}
 if(dir(14)[1])no('This DLL is a .NET program, that is not supported.');const pack='This DLL is packed or protected. Such a DLL is not unpacked and cannot be used here.';const tx=S.find(s=>s.name==='.text');
 if(S.some(s=>/^(UPX|\.vmp|\.themida|\.winlice|\.aspack|\.adata|\.petite|\.MPRESS|\.enigma|\.sforce|\.nsp)/i.test(s.name)))no(pack);
 if(!tx||S.some(s=>s!==tx&&s.fl&0x20000000&&s.rs))no(tx&&!S.some(s=>s.fl&0x20000000&&s.fl&0x80000000)?'This DLL has code in more than one place, that is not supported.':pack);if(tx.fl&0x80000000)no(pack);
 {const n=new Array(256).fill(0),k=Math.min(tx.rs,tx.vs);for(let i=0;i<k;i++)n[b[tx.ro+i]]++;let h=0;for(const x of n)if(x)h-=x/k*Math.log2(x/k);if(k>4096&&h>7.2)no(pack);console.log('density of the code',h.toFixed(2))}
 if(!dir(5)[1]||b.readUInt16LE(pe+22)&1)no('This DLL has no list of addresses to move it (relocation table). It must be built again without fixed address.');if(!dir(1)[1])no(pack);if(b.readUInt32LE(pe+80)>0x1000000)no('This DLL is larger than 16 MB, that is not supported.');
 fs.writeFileSync(O+'/seed.json',JSON.stringify({text:[tx.va,tx.vs],fn:[],other:[],pseudo:null}));process.exit(0)}
const F=require('./func'),{flow,D,rd32,inT,buf,BASE}=F,MJ=F.MJ;const REL=new Set(MJ.rel),name=new Map(),kind={};const is=a=>name.has(a),seen=new Set();
const inD=a=>a>=BASE&&a+4<=BASE+buf.length;const add=(a,n,k)=>{if(!is(a)){name.set(a,n);kind[k]=(kind[k]||0)+1;work.push(a)}};let work=[];
// jump tables first: their entries are places inside functions, not functions. jmp [table+reg*4], or mov reg,[table+reg*4] with a jmp reg close behind
const T=MJ.text,tab=new Map(),entry=new Set();
for(let a=T[0];a<T[1]-7;a++){const o=a-BASE;let t=0;if(buf[o]===0xFF&&buf[o+1]===0x24&&(buf[o+2]&0xC7)===0x85&&REL.has(a+3))t=rd32(a+3);
 else if(buf[o]===0x8B&&(buf[o+1]&0xC7)===4&&(buf[o+2]&0xC7)===0x85&&REL.has(a+3)){const r=buf[o+1]>>3&7;for(let i=7;i<26;i++){if(buf[o+i]===0xFF&&buf[o+i+1]===0xE0+r){t=rd32(a+3);break}if(buf[o+i]===0xFF&&buf[o+i+1]===0xD0+r||buf[o+i]===0xE8)break}}
 if(t&&REL.has(t))tab.set(t,a)}
for(const t of tab.keys())for(let a=t;REL.has(a)&&(a===t||!tab.has(a));a+=4){const v=rd32(a);if(!inT(v))break;entry.add(a)}
const own=f=>{for(const[x,d]of f.ins)for(let i=0;i<d.n;i++)seen.add(x+i)};const odd=[];
const run=()=>{while(work.length){const w=work;work=[];for(const a of w){const f=flow(a,is);own(f);for(const x of f.bad)odd.push([a,...x]);for(const t of f.calls)if(inT(t))add(t,'called','called')}}};
add(MJ.entry,'_DllMainCRTStartup','start');for(const e of MJ.exp)if(inT(e.a))add(e.a,e.name,'exported');if(MJ.tls[1]){let c=rd32(MJ.tls[0]+BASE+12);for(;c&&inD(c)&&rd32(c);c+=4)add(rd32(c),'tls','exported')}run();
// addresses in data and code: a function if it lies in nothing that is known. First those that look like a start (behind a filler, a return or a jump)
const start=v=>{const p=buf[v-BASE-1];return(v&15)===0||p===0xCC||p===0x90||p===0xC3||p===0||buf[v-BASE-3]===0xC2};
for(const sure of[1,0]){for(const r of MJ.rel){if(entry.has(r))continue;const v=rd32(r);if(!inT(v)||is(v)||sure&&!start(v)||seen.has(v)&&inT(r)&&!start(v))continue;/* a function may already be known as the end of another one that jumps to it: with an address in the data, or behind a filler, it is one of its own */if(REL.has(v)||tab.has(v))continue;const d=D(v);if(d.op==='bad'||d.op==='int3')continue;add(v,'pointer',sure?'pointer':'pointer, unusual place');run()}}
// a call written into the game with the distance folded by the compiler: mov dword [PLACE], FUNCTION-PLACE-4. The value has a relocation but names nothing in the DLL
for(const r of MJ.rel){const o=r-BASE;if(o<6||buf[o-6]!==0xC7||buf[o-5]!==5||REL.has(r-4))continue;const p=rd32(r-4)>>>0,v=(rd32(r)+p+4)>>>0;if(p<0x400000||p>=0x1000000||!inT(v)||is(v))continue;const d=D(v);if(d.op==='bad'||d.op==='int3')continue;add(v,'folded','folded');run()}
// a function known only through a jump table is not needed; what stays unknown says so when it is reached
let gap=0,g0=0;for(let a=T[0];a<T[1];a++){const c=buf[a-BASE];if(seen.has(a)||c===0xCC||c===0x90){if(g0>=64)gap+=g0;g0=0}else g0++}
// list of MinGW for variables of other DLLs: 0,0,1 and then entries that name a place of the import table
let pseudo=null;{const iat=new Set(MJ.imp.map(i=>i.iat-BASE));for(const s of MJ.sec)if(s.name==='.rdata'||s.name==='.data')for(let a=s.a;a+24<=s.a+s.n;a+=4)if(!rd32(a)&&!rd32(a+4)&&rd32(a+8)===1&&iat.has(rd32(a+12))){let e=a+12;while(e+12<=s.a+s.n&&iat.has(rd32(e))&&rd32(e+4)&&[8,16,32].includes(rd32(e+8)&255))e+=12;pseudo=[a-BASE,e-BASE];break}}
if(API){const e=MJ.exp.find(e=>e.name==='usm_mod_api_version');const i=e&&D(e.a);if(!e||!MJ.exp.some(e=>e.name==='usm_mod_init'))no('This DLL is not a mod for this game: usm_mod_api_version and usm_mod_init are missing.');
 if(i&&buf[e.a-BASE]===0xB8){const v=rd32(e.a+1),w=+API;if(v>>>16!==w>>>16||(v&65535)>(w&65535))no(`This mod is built for version ${v>>>16}.${v&65535} of the interface for mods, this program has version ${w>>>16}.${w&65535}.`)}}
fs.writeFileSync(O+'/funcs.json',JSON.stringify({text:[T[0]-BASE,T[1]-T[0]],fn:[...name].sort((x,y)=>x[0]-y[0]).map(x=>[x[0]-BASE,x[1]]),other:[],pseudo}));
console.log('functions',name.size,JSON.stringify(kind),'jump tables',tab.size,'code nobody points to',gap,'bytes, places that are no code',odd.length,pseudo?'auto imports '+(pseudo[1]-pseudo[0]-12)/12:'');
