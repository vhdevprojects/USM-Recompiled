'use strict';
// node bakeEverything.js [2048|4096] : bakes ALL costumes anew (several processes) and makes all contact sheets again. Values in bakesettings.json
const {spawn}=require('child_process'),S=require('./suitlist.js'),N=Math.min(6,Math.max(1,require('os').cpus().length>>1)),q=S.map(s=>s.id),fs=require('fs');fs.mkdirSync(__dirname+'/tmp',{recursive:true});
const run=a=>new Promise((ok,no)=>spawn(process.execPath,a,{stdio:'inherit'}).on('exit',c=>c?no(Error(a.join(' '))):ok()));
(async()=>{const t=Date.now();await Promise.all(Array.from({length:N},(_,k)=>run([__dirname+'/bakeout.js',q.filter((_,i)=>i%N===k).join(','),process.argv[2]||'2048'])));for(const g of new Set(S.map(s=>s.suitgroup)))await run([__dirname+'/contactprint.js',String(g)]);console.log(S.length+' costumes in '+Math.round((Date.now()-t)/1000)+' s')})().catch(e=>{console.error(e);process.exit(1)});
