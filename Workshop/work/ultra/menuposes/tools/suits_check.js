'use strict';
// node suits_check.js [ids] : all costumes with extra parts (coat, cape, hat, back arms, armour) in all poses, on the unrefined mesh with the new weights.
// cut = edges of hands, forearms, shins, feet, head through extra parts of other body parts; stretch = share of the extra parts' edges pulled to more than double length (coats, capes). Baseline: worst of the three poses of today.
require('../fig/tools/low.js')();const fs=require('fs'),K=require('./poser.js'),P=require('./poses.js'),C=require('./check.js'),E=require('../fig/tools/export.js'),spine=require('../fig/tools/spine.js'),S=K.S;
const SP=S.U+'work/suits/pose/d/',TD={spider:[['usmCrchIdl',0],['usmSwingExitNorm1',12],['usmJmp2Lnd',4]],venom:[['VenBigJmpLnd',12],['VenClaw_1',4],['VenShock',4]],carnage:[['CNG_JmpAttkLeap',12],['CNG_Attack2Lt_1',12],['CNG_JmpLnd',8]]};
let ids=process.argv[2]?process.argv[2].split(','):['doomsday',...fs.readdirSync(S.SU+'spider'),...['agent','space_knight'].map(x=>'venom/'+x)];const out={};
for(const id of ids){const[f,i]=id.includes('/')?id.split('/'):['spider',id];let g;try{g=S.figure(f,i,0,true)}catch(e){console.log(id,'no figure',e.message);continue}if(!g.secs.some(s=>s.kind==='part'))continue;if(f==='spider')g=spine(g);
 const m={V:g.V.map(v=>[...v.p,v.w]),T:g.T.filter(t=>!t[4]).map(t=>[t[0],t[1],t[2],{plain:0,body:1,eye:2,mouth:3,part:4,face:5}[g.secs[t[3]].kind]])};
 const ed=[];for(const t of m.T)if(t[3]===4)for(let k=0;k<3;k++){const a=t[k],b=t[(k+1)%3],l=Math.hypot(...[0,1,2].map(c=>m.V[a][c]-m.V[b][c]));if(l>.004)ed.push([a,b,l])}
 const one=(sk,fr)=>{const Q=C.posed(m,sk,fr),r=C.parts(m,Q,f);let n=0,mx=0;for(const[a,b,l]of ed){const q=Math.hypot(...[0,1,2].map(c=>Q[a][c]-Q[b][c]))/l;if(q>2)n++;mx=Math.max(mx,q)}return{cut:r.h+r.f+r.s+r.o+r.H,h:r.h+r.f,l:r.s+r.o,H:r.H,t:r.t,st:n/ed.length*100}};
 const base=TD[f].map(([a,fr])=>{const file=f==='carnage'?'CARNAGE_'+a:fs.existsSync(SP+a+'.out')?a:'ULTIMATE_SPIDERMAN_'+a;E.pose(f,SP+file+'.out','../../fig/data/'+f+'_'+a);return one(C.D+f+'_'+a+'.skin',fr)});
 const w={h:Math.max(...base.map(x=>x.h)),l:Math.max(...base.map(x=>x.l)),H:Math.max(...base.map(x=>x.H)),st:Math.max(...base.map(x=>x.st))},row={};for(const n in P)if((P[n].fig||'spider')===f){const r=one(C.D+'m_'+n+'.skin',0);row[n]=r;r.ok=r.h<=w.h+8&&r.l<=w.l*1.15+6&&r.H<=w.H+4&&r.st<=w.st*1.25+1.5}out[id]={today:base,poses:row};
 console.log(id.padEnd(22),'today '+base.map(x=>x.cut+'/'+x.st.toFixed(0)).join(' '),'|',Object.entries(row).map(([n,r])=>(r.ok?'':'!')+n+' '+r.cut+(r.cut?`(h${r.h} l${r.l} H${r.H})`:'')+'/'+r.st.toFixed(0)).join(' '))}
const F=K.HERE+'poses/suits_check.json';const old=fs.existsSync(F)?JSON.parse(fs.readFileSync(F)):{};fs.writeFileSync(F,JSON.stringify({...old,...out}));
