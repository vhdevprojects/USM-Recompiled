// The small part of Node that the scripts of the translator use, on top of the functions of host.c (__h).
(()=>{const h=__h;
class Buffer extends Uint8Array{
 readUInt8(o){return this[o]}readInt8(o){return this[o]<<24>>24}readUInt16LE(o){return this[o]|this[o+1]<<8}readInt16LE(o){return(this[o]|this[o+1]<<8)<<16>>16}
 readInt32LE(o){return this[o]|this[o+1]<<8|this[o+2]<<16|this[o+3]<<24}readUInt32LE(o){return(this[o]|this[o+1]<<8|this[o+2]<<16|this[o+3]<<24)>>>0}
 writeUInt8(v,o){this[o]=v;return o+1}writeUInt16LE(v,o){this[o]=v;this[o+1]=v>>8;return o+2}writeUInt32LE(v,o){this[o]=v;this[o+1]=v>>>8;this[o+2]=v>>>16;this[o+3]=v>>>24;return o+4}writeInt32LE(v,o){return this.writeUInt32LE(v,o)}
 copy(t,ts=0,s=0,e=this.length){t.set(this.subarray(s,e),ts);return e-s}
 equals(b){if(b.length!==this.length)return false;for(let i=0;i<b.length;i++)if(b[i]!==this[i])return false;return true}
 slice(a,b){return this.subarray(a,b)}
 toString(e,s,z){if(s!==undefined)return this.subarray(s,z).toString(e);return e==='hex'?Array.from(this,x=>x.toString(16).padStart(2,'0')).join(''):h.decode(this.buffer,this.byteOffset,this.length,e==='latin1'||e==='binary'||e==='ascii')}
 static from(v,e){if(typeof v!=='string')return new Buffer(v);if(e==='hex'){const r=new Buffer(v.length>>1);for(let i=0;i<r.length;i++)r[i]=parseInt(v.substr(i*2,2),16);return r}return new Buffer(h.encode(v,e==='latin1'))}
 static alloc(n){return new Buffer(n)}
 static concat(l){let n=0;for(const b of l)n+=b.length;const r=new Buffer(n);n=0;for(const b of l){r.set(b,n);n+=b.length}return r}}
globalThis.Buffer=Buffer;
const enc=e=>typeof e==='object'&&e?e.encoding:e;
const wrote=[],open=[];const fs={openSync:p=>open.push(fs.readFileSync(p))-1,closeSync(){},readSync(f,t,o,n,p){const s=open[f].subarray(p,p+n);t.set(s,o);return s.length},
 readFileSync(p,e){const b=h.read(p);e=enc(e);return e?h.decode(b,0,b.byteLength,e==='latin1'):new Buffer(b)},
 writeFileSync(p,d,e){wrote.push(p);if(typeof d==='string')h.write(p,h.encode(d,enc(e)==='latin1'),0,-1);else h.write(p,d.buffer,d.byteOffset,d.byteLength)},
 existsSync:p=>h.kind(p)!==0,mkdirSync(p){h.mkdir(p)},readdirSync:p=>h.list(p).sort(),unlinkSync(p){h.unlink(p)},
 statSync(p){const k=h.kind(p);if(!k)throw new Error('ENOENT: '+p);return{size:h.size(p),isDirectory:()=>k===2,isFile:()=>k===1}},copyFileSync(a,b){fs.writeFileSync(b,fs.readFileSync(a))}};
const path={join:(...a)=>norm(a.filter(Boolean).join('/')),basename(p,x){p=p.replace(/^.*[\\/]/,'');return x&&p.endsWith(x)?p.slice(0,-x.length):p},dirname:p=>p.replace(/[\\/][^\\/]*$/,'')};
const norm=p=>{const abs=/^[\\/]/.test(p),o=[];for(const s of p.split(/[\\/]+/)){if(s==='..'&&o.length&&o[o.length-1]!=='..')o.pop();else if(s&&s!=='.')o.push(s)}return(abs?'/':'')+o.join('/')};
const show=(v,d)=>{if(typeof v==='string')return d?`'${v}'`:v;if(v===null||typeof v!=='object')return String(v);if(Array.isArray(v))return v.length?'[ '+v.map(x=>show(x,1)).join(', ')+' ]':'[]';const k=Object.entries(v);return k.length?'{ '+k.map(([a,b])=>a+': '+show(b,1)).join(', ')+' }':'{}'};
const say=(...a)=>h.print(a.map(x=>show(x)).join(' ')+'\n');
globalThis.console={log:say,error:say,warn:say};
let mods=new Map();const std={fs,path};
const list=()=>{const w=h.env('WRITTEN');if(w)h.write(w,h.encode(wrote.join('\n')+'\n',false),0,-1)};
globalThis.process={argv:['node',...h.args],env:new Proxy({},{get:(t,k)=>typeof k==='string'?h.env(k):undefined}),exit(c=0){if(!c)list();h.exit(c)},stdout:{write(s){h.print(String(s))}},hrtime:{bigint:()=>BigInt(Math.round(h.now()*1e6))}};
globalThis.performance={now:h.now};
const load=(file,main)=>{file=norm(file);let m=mods.get(file);if(m)return m.exports;m={exports:{},id:file};mods.set(file,m);if(main)globalThis.__main=m;
 if(/\.json$/.test(file))return m.exports=JSON.parse(fs.readFileSync(file,'utf8'));
 const dir=path.dirname(file);const req=n=>{n=n.replace(/^node:/,'');if(std[n])return std[n];if(!/^[.\/]|^\w:/.test(n))throw new Error('no module '+n);let q=/^[\/]|^\w:/.test(n)?n:dir+'/'+n;if(h.kind(q)!==1)q+='.js';return load(q)};req.main=globalThis.__main;
 h.eval('(function(exports,require,module,__filename,__dirname){'+fs.readFileSync(file,'utf8')+'\n})',file)(m.exports,req,m,file,dir);return m.exports};
// A script starts another one: the same program again, with its own arguments and modules. Its files count as written by the first
process.execPath='node';std.child_process={execFileSync(p,a){if(p!=='node')throw new Error('cannot start '+p);a=a.filter(x=>!x.startsWith('--'));const m=mods,v=process.argv,g=globalThis.__main;
 mods=new Map();process.argv=['node',...a];try{load(h.kind(a[0])===1?a[0]:path.dirname(h.args[0])+'/'+a[0],true)}finally{mods=m;process.argv=v;globalThis.__main=g}}};
load(h.args[0],true);list()})();
