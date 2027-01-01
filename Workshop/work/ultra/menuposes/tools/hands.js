'use strict';
// node hands.js <out.png> <pose[:suit],...> [cell 340] [cols 8] : both hands of every pose close up, menu camera; with "before" as 5th argument also the hands of before/skin beside them
const K=require('./poser.js'),P=require('./poses.js'),C=require('./pics.js'),fs=require('fs');const[,,out,l,c=340,n=8,b]=process.argv,L=[],lab=[];
for(const a of l==='all'?Object.keys(P):l.split(',')){const[p,s='']=a.split(':');for(const h of['Rhand','Lhand']){if(b){fs.copyFileSync(K.HERE+'before/skin/m_'+p+'.skin',C.D+'m_0'+p+'.skin');P['0'+p]={...P[p],...require('../before/poses.js')[p]};L.push(['0'+p,s,'','',h].join(':'));lab.push(p+' '+(h[0]==='R'?'right':'left')+', before')}L.push([p,s,'','',h].join(':'));lab.push(p+(s?' '+s:'')+' '+(h[0]==='R'?'right':'left')+(b?', after':''))}}
C.run(out,+c,+c,+n,L,{size:16,label:(a,i)=>lab[i]});if(b)for(const f of fs.readdirSync(C.D))if(f.startsWith('m_0'))fs.unlinkSync(C.D+f)
