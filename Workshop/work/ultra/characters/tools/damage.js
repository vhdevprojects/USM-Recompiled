'use strict';const USM_ROOT=require('../../../../root.js');// node damage.js : battle damage of the costumes -> game\damage. The blocks of the pictures are taken over bit by bit, only the head becomes DX10. Sources are only read.
const fs=require('fs'),crypto=require('crypto'),W=USM_ROOT,S=W+'test-game/mods/suits/',N=W+'work/ultra/figures/new/',G=__dirname+'/../game/',{header}=require('./bc.js');
const SKIP=/^$/; // nothing is left out any more
const SLOTS=['hole1','hole2','hole3','grow','skin','top1','top2','top3','armor_a','armor_b','armor_when','area','parts_hole1','parts_hole2','parts_hole3','parts_grow','parts_skin','parts_top1','parts_top2','parts_top3','armor_a_parts','armor_b_parts','armor_when_parts'];
const ini=(t,k)=>{const m=t.match(new RegExp('^'+k+'=(.*)$','mi'));return m?m[1].trim():''},there=f=>fs.existsSync(f)?f:null;
const made=new Map();let saved=0,bytes=0;
function picture(slot,f){const b=fs.readFileSync(f),u=o=>b.readUInt32LE(o),cc=b.toString('latin1',84,88),h=u(12),w=u(16),mips=u(28)||1;let fmt,size=(w,h,k)=>Math.ceil(w/4)*Math.ceil(h/4)*k,k;
 if(cc==='DXT5')fmt='BC3',k=16;else if(cc==='DXT1')fmt='BC1',k=8;else if(cc==='ATI1'||cc==='BC4U')fmt='BC4',k=8;else if(!u(84)&&u(88)===32&&u(92)===0xff0000&&u(100)===0xff)fmt='BGRA8',size=(w,h)=>w*h*4;else throw Error('form of '+f+' '+cc);
 let need=0;for(let i=0;i<mips;i++)need+=size(Math.max(1,w>>i),Math.max(1,h>>i),k);if(b.length!==128+need)throw Error(f+' '+b.length+' instead of '+(128+need));
 const body=b.subarray(128),id='dmg_'+slot+'_'+crypto.createHash('sha1').update(fmt+w+'x'+h).update(body).digest('hex').slice(0,8);
 if(made.has(id))saved+=need;else{made.set(id,f);bytes+=need;const hd=Buffer.alloc(148);b.copy(hd,0,0,128);hd.writeUInt32LE(0x30315844,84);hd.writeUInt32LE(4,80);hd.fill(0,88,108);hd.writeUInt32LE({BC1:71,BC3:77,BC4:80,BGRA8:87}[fmt],128);hd.writeUInt32LE(3,132);hd.writeUInt32LE(1,140);fs.writeFileSync(G+'pictures/'+id+'.dds',Buffer.concat([hd,body]));
  const c=fs.readFileSync(G+'pictures/'+id+'.dds');if(!c.subarray(148).equals(body))throw Error('not the same '+id)}
 return id}
fs.mkdirSync(G+'damage',{recursive:true});for(const f of fs.readdirSync(G+'damage'))fs.unlinkSync(G+'damage/'+f);
for(const f of fs.readdirSync(G+'pictures'))if(f.startsWith('dmg_'))fs.unlinkSync(G+'pictures/'+f);
const texts=new Map(),suits=[],out=[];
const all=[['standard','cloth','','']];for(const id of[...new Set([...fs.readdirSync(S+'spider'),...fs.readdirSync(N)])].sort()){const f=there(N+id+'/suit.ini')||there(S+'spider/'+id+'/suit.ini');if(!f)continue;const t=fs.readFileSync(f,'utf8'),kind=ini(t,'Damage')||'none';all.push([id,kind,ini(t,'DamageSet')||(kind==='symbiote'?'symbiote_black':kind),ini(t,'DamageLine'),ini(t,'DamageFace')])}
all[0]=['standard','cloth','cloth','',''];
for(const w of['venom','carnage'])for(const id of fs.readdirSync(S+w)){const f=there(S+w+'/'+id+'/suit.ini');if(!f)continue;const t=fs.readFileSync(f,'utf8');all.push([w+'/'+id,ini(t,'Damage')||'none',ini(t,'DamageSet')||w,'',''])}
/* the figures without a costume (hero\originals.js) */all.push(['venom/standard','symbiote','venom','',''],['venom/spider','symbiote','venom','',''],['carnage/standard','symbiote','carnage','','']);
// colour of the living mass and of its highlights as battle_symbiote.cpp makes them: Mass= of the set, else the first of Tentacles=
const MASS={anti_venom:'F0F2F8','venom/agony':'5A1048','carnage/agony':'5A1048'};
function living(id,set,values){const f=there(N+id+'/suit.ini')||there(S+'spider/'+id+'/suit.ini')||there(S+id+'/suit.ini'),t=f?fs.readFileSync(f,'utf8'):'',c=set==='carnage',hex=h=>[0,2,4].map(i=>parseInt(h.substr(i,2),16)/255),to=v=>v.map(x=>Math.round(Math.min(1,x)*255).toString(16).padStart(2,'0')).join('');
 const m=hex(MASS[id]||values.Mass||(ini(t,'Tentacles').split(' ')[0])||(c?'C01820':'683896')),light=m[0]*.3+m[1]*.59+m[2]*.11>.72,k=light?1.12:c?.42:.66,e=hex(c?'FFBE78':'FFFFFF'),q=c?.38:.68;return' mass='+to(m.map(x=>x*k))+' gloss='+(values.Gloss&&!light?values.Gloss:light?'ffffff':to(m.map((x,i)=>(x*(1-q)+e[i]*q)*(c?1.2:1))))}
for(const[id,kind,set,line,face]of all){if(kind==='none'||SKIP.test(id)){out.push(id+(kind==='none'?' (none)':' (not final)'));continue}
 const dirs=[N+id+'/damage/',S+(id.includes('/')?'':'spider/')+id+'/damage/',...(set==='cloth'?[N+'_base/damage_cloth/']:[]),S+'_base/damage_'+set+'/',...(kind==='mixed'?[N+'_base/damage_cloth/',S+'_base/damage_cloth/']:[])];
 const find=n=>dirs.map(d=>there(d+n)).find(x=>x),L=['DAMAGE1','kind '+kind];let own=false;
 for(const s of SLOTS){const f=find(s+'.dds');if(f){L.push('picture '+s+' '+picture(s,f));if(f.startsWith(dirs[0])||f.startsWith(dirs[1]))own=true}}
 // as in the mod: the values of the set first, those of the suit's own folder on top
 const V={},inis=[...new Set([find('damage.ini'),...dirs.map(d=>there(d+'damage.ini'))])].filter(Boolean),base=inis.filter(f=>f.includes('/_base/'))[0],mine=inis.filter(f=>!f.includes('/_base/'))[0];for(const f of[base,mine])if(f)for(const l of fs.readFileSync(f,'utf8').split(/\r?\n/)){const m=l.match(/^(\w+)\s*=\s*(\S.*?)\s*$/);if(m)V[m[1]]=m[2]}
 if(set==='carnage'){if(V.HeadFrom)V.HeadFrom='0.48018';if(V.HeadSide)V.HeadSide='0.13294'}/* his own size at rest, the .ini has that of Venom's bones */for(const k in V)L.push('value '+k+' '+V[k]);
 for(const n of['points.bin',...(kind==='symbiote'?['strands.mesh']:[])]){const f=find(n);if(f){const b=fs.readFileSync(f),k=n.split('.')[0]+'_'+crypto.createHash('sha1').update(b).digest('hex').slice(0,8)+n.slice(n.indexOf('.'));if(!fs.existsSync(G+'damage/'+k))fs.writeFileSync(G+'damage/'+k,b);L.push('file '+n.split('.')[0]+' '+k)}}
 if(set!=='venom'&&set!=='carnage')L.push('face '+(set==='symbiote_black'?'face_symbiote_black':'face_cloth')); // figure whose head shows through the torn mask, see faces.js
 const t=L.join('\n')+'\n';if(!L.some(l=>/hole1/.test(l)))console.log('no holes:',id);if(!texts.has(t))texts.set(t,own?id.replace('/','-'):texts.size&&[...texts.values()].includes(set)?id.replace('/','-'):set);suits.push('suit '+id+' '+texts.get(t)+(line?' line='+line:'')+(face==='0'?' face=0':'')+(kind==='symbiote'?living(id,set,V):''))}
for(const[t,n]of texts)fs.writeFileSync(G+'damage/'+n+'.damage',t);fs.writeFileSync(G+'damage/suits.txt','DAMAGESUITS1\n'+suits.join('\n')+'\n');
console.log(suits.length,'suits,',texts.size,'damage texts,',made.size,'pictures',(bytes/1048576).toFixed(0),'MB, shared',(saved/1048576).toFixed(0),'MB; left out:',out.join(', '));
