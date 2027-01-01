// node addplaces.js CHANGED.txt LIST.json [KNOWN.json ..] : what the running program did not know (userdata\changed_places.txt) -> LIST.json, a list of places like live.json for one mod.
// LIST.json may exist, then the new places are added. KNOWN = lists of the other mods: places in them are left out. Last line: "new places N" or "REFUSED: ..".
const fs=require('fs');const[,,C,O,...K]=process.argv;const F=require('./func');const{flow,D,inT,buf,BASE}=F;const B=Buffer.from(buf),en=new Set();
for(const l of fs.readFileSync(C,'latin1').split(/\r?\n/)){let m;if(m=l.match(/^code ([0-9a-f]+) ([0-9a-f]+)$/))Buffer.from(m[2],'hex').copy(B,parseInt(m[1],16)-BASE);else if(m=l.match(/^entry ([0-9a-f]+)$/))en.add(parseInt(m[1],16))}
const J=JSON.parse(fs.readFileSync('../out/functions.json')),no=new Set((J.falseStarts||[]).map(x=>x[0])),S=new Set(J.starts.map(x=>x[0]).filter(a=>!no.has(a)));const st=new Map();for(const a of S)for(const x of flow(a,b=>S.has(b)).ins.keys())if(!st.has(x))st.set(x,a);
const known={sites:[],fields:[],heads:[],entries:[],alts:[]},load=(f,o)=>{if(fs.existsSync(f)){const q=JSON.parse(fs.readFileSync(f));for(const k in o)o[k].push(...q[k]||[])}};for(const f of K)load(f,known);const L={sites:[],fields:[],heads:[],entries:[],alts:[]};load(O,L);
const[LO,HI]=(process.env.DLLS||'01000000-10000000').split('-').map(x=>parseInt(x,16));// where the DLLs of mods lie
const key={sites:x=>x.a,fields:x=>x.at,heads:x=>x,entries:x=>x.a,alts:x=>x.a};let n=0;const put=(k,x)=>{if(![...L[k],...known[k]].some(y=>key[k](y)===key[k](x))){L[k].push(x);n++}};const entry=a=>{if(st.has(a)&&!S.has(a))put('entries',{a,f:st.get(a)})};
const R=require('./places').analyze(buf,B,LO,HI-LO),bad=[];
let alt=null;// changed instructions one behind the other are one place, NOPs behind them included
for(const p of R.sort((x,y)=>x.a-y.a)){if(!st.has(p.a))continue;const f=st.get(p.a);if(alt&&p.a<alt.a+alt.now.length/2)continue;if(alt&&(p.k==='nop'||p.k==='other')&&p.a===alt.a+alt.now.length/2&&alt.f===f){alt.now+=p.now;continue}if(p.k==='call'||p.k==='jump'||p.k==='nop'){put('sites',{a:p.a,n:p.n,f});if(p.k==='jump'){entry(p.a+p.n);entry(p.a+D(p.a).n);if(/^[0-9a-f]+$/.test(p.to||''))entry(parseInt(p.to,16))}}
 else if(p.k==='head'){put('heads',p.a);let x=p.a;while(x<p.a+16&&st.get(x)===p.a){x+=D(x).n;if(x>=p.a+5)entry(x)}}
 else if(p.k==='imm'||p.k==='disp')put('fields',{a:p.a,k:p.k,at:p.at,sz:p.sz});
 else if(p.k==='other'){alt={a:p.a,f,now:p.now};put('alts',alt)}}
for(const a of en)if(st.has(a))entry(a);else bad.push(a.toString(16));
for(const s of L.alts){const b=Buffer.from(s.now,'hex');let k=0;while(k<b.length-1&&buf[s.a-BASE+k]===b[k])k++;s.at=k;s.v=b[k];s.n=b.length;s.live=[];for(let i=0;i+4<=b.length;i++){const v=b.readUInt32LE(i),t=s.a+i+4+b.readInt32LE(i);if(b[i-1]===0xe8?t>=LO&&t<HI:v>=LO&&v<HI)s.live.push(s.a+i)}}
for(const s of L.sites){const j=[...L.entries,...known.entries].filter(e=>e.f===s.f).map(e=>e.a);if(j.length)s.j=[...new Set([...(s.j||[]),...j])]}
if(bad.length){console.log('REFUSED: This mod jumps into the middle of an instruction of the game ('+bad[0]+'), that cannot be translated.');process.exit(2)}
for(const k in L)L[k].sort((a,b)=>key[k](a)-key[k](b));fs.writeFileSync(O,JSON.stringify(L));console.log('new places',n,JSON.stringify(Object.fromEntries(Object.entries(L).map(([k,v])=>[k,v.length]))));
