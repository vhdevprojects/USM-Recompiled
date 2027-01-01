'use strict';
// OWN=1: also for the five models of their own (<name>@peter_parker ...)
// node make.js [pose,pose|all] : builds poses, writes poses/<name>.out (older tools) and fig/data/m_<name>.skin (figure renderer), prints joint angles
const fs=require('fs'),K=require('./poser.js'),P=require('./poses.js'),{S}=K;const want=process.argv[2]&&process.argv[2]!=='all'?process.argv[2].split(','):Object.keys(P);
for(const n of want){const b=K.solve(P[n]);K.skinFile(K.HERE+'fig/data/m_'+n+'.skin',[b]);K.outFile(K.HERE+'poses/'+n+'.out',b);if(process.env.OWN&&!P[n].fig)for(const o of S.OWN){const q=K.solve({...P[n],fig:o});K.skinFile(K.HERE+'fig/data/m_'+n+'@'+o+'.skin',[q]);K.outFile(K.HERE+'poses/'+n+'@'+o+'.out',q)}console.log(n.padEnd(11),b.rep.join(' | '))}
