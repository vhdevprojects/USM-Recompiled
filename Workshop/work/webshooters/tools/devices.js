'use strict';// node devices.js <costumes>: each arm without and with the narrow Amazing model, enlarged, for painted wrist devices -> pictures/devices.png
const V=require('./armview.js'),{R,L,MD}=V,fs=require('fs'),rows=[],t=[];
process.argv.slice(2).forEach((id,i)=>{const x=V.costume(id),r=[];for(const w of[V.wear(x,V.fitted(x,MD.amazing)),V.wear(x,V.fitted(x,MD.raimi))])for(const[s,a]of[[1,165],[1,345],[-1,165],[-1,345]])r.push(V.draw(w,V.posed(w,V.POSES[1]),s,a,{w:230,h:120,zoom:4.2,cx:-.05,line:4}));rows.push(r);t.push([6,4+i*126,id])});
fs.writeFileSync(__dirname+'/../pictures/devices.png',L.encodePNG(R.sheet(rows)));fs.writeFileSync(__dirname+'/../pictures/devices.txt',t.map(a=>a.join('|')).join('\n'));
