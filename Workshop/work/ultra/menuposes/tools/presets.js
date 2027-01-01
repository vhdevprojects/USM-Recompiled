'use strict';
// node presets.js <out.png> <spider|venom|carnage> [suit] <preset,...> : hand presets seen on the palm, from the thumb side, on the back and at three quarters (right hand, arm up)
const K=require('./poser.js'),P=require('./poses.js'),C=require('./pics.js');const[,,out,f,l,su]=process.argv,B={spider:'loud',venom:'v_roar',carnage:'c_stalk'}[f],L=[];
for(const n of l.split(',')){const p=JSON.parse(JSON.stringify(P[B]));p.pelvis=p.neck=p.head=[0,0,0];p.spine=[[0,0,0],[0,0,0],[0,0,0]];p.ground=[];p.R={upper:[.9,.4,.1],fore:[.05,1,0],hand:[0,1,0],palm:[0,0,1],fingers:n};P['_'+n]=p;K.skinFile(C.D+'m__'+n+'.skin',[K.solve(p)]);for(const y of[0,-90,180,40])L.push(['_'+n,su||'',y,0,'Rhand'].join(':'))}
C.run(out,320,340,8,L,{size:16})
