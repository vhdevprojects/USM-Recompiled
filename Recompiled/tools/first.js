// node first.js SOURCE EXE LIVE.json: what gen2.js finds only by repeating (middles of functions, bases of jump tables) -> SOURCE/tr/first.json.
// Only addresses. With it one pass is enough. Checked at the end: the same C as without. SOURCE needs tr/ with discover.js, gen.js, gen2.js
const fs=require('fs'),P=require('path'),cp=require('child_process');const[S,X,L]=process.argv.slice(2).map(x=>P.resolve(x)),T=P.join(__dirname,'t','first-'+process.pid);
fs.mkdirSync(T+'/tr',{recursive:true});fs.mkdirSync(T+'/out');for(const f of fs.readdirSync(S+'/tr'))if(/\.js$/.test(f))fs.copyFileSync(S+'/tr/'+f,T+'/tr/'+f);const patch=require('./gen2_patch.js');
const env={...process.env,EXE:X},run=(...a)=>cp.execFileSync('node',['--max-old-space-size=6000',...a],{cwd:T+'/tr',env,maxBuffer:1e9}).toString();
run('discover.js');const g=T+'/tr/gen2.js',f=T+'/tr/func.js';patch(g,f);
const own=fs.readFileSync(g,'utf8');fs.writeFileSync(T+'/tr/dump.js',`process.on('exit',()=>fs.writeFileSync('../out/first.json',JSON.stringify({middles:[...frag].filter(x=>!FALSE.has(x[0])),tables:[...require('./func').tabs]})));`+own);
let t0=Date.now();const args=['live='+L,...(fs.existsSync(S+'/gen.args')?fs.readFileSync(S+'/gen.args','utf8').trim().split(' '):[])];const rounds=s=>(s.match(/^round \d+/gm)||[]).length;console.log('without: rounds',rounds(run('dump.js','../a',...args)),Date.now()-t0,'ms');
fs.copyFileSync(T+'/out/first.json',T+'/tr/first.json');t0=Date.now();console.log('with: rounds',rounds(run('gen2.js','../b',...args)),Date.now()-t0,'ms');
let d=0,n=0;for(const x of new Set([...fs.readdirSync(T+'/a'),...fs.readdirSync(T+'/b')])){n++;const r=y=>{try{return fs.readFileSync(T+y+x,'latin1')}catch{return null}};if(r('/a/')!==r('/b/')){d++;if(d<5)console.log('different',x)}}
console.log(n,'files, different',d);if(!d)fs.copyFileSync(T+'/out/first.json',S+'/tr/first.json');else process.exit(1);
