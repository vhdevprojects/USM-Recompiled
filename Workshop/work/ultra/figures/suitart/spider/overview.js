'use strict';
// node overview.js id,id,...  -> tmp/ue.png : small pictures for checking (front, side, back, face, chest), two costumes per line
const {load,L}=require('../kernel/mesh.js'),R=require('../kernel/render.js'),{Ctx}=require('../kernel/paint.js'),F=require('../kernel/basefigure_spider.js'),fs=require('fs'),S=require('./suitlist.js');
const m=load('ULTIMATE_SPIDERMAN','ULTIMATE_SPIDERMAN'),ctx=new Ctx(F),ids=process.argv[2].split(','),rows=[];
for(let i=0;i<ids.length;i+=2)rows.push(ids.slice(i,i+2).flatMap(id=>{const s=S.find(s=>s.id===id);const o={paint:c=>s.paint(c),ctx,shade:()=>'mask',pose:52,w:230,h:430,ss:2};return[R.view(m,o),R.view(m,{...o,yaw:60}),R.view(m,{...o,yaw:180}),R.view(m,{...o,pose:0,yaw:18,w:300,cy:.60,zoom:2.2})]}));
fs.writeFileSync(__dirname+'/tmp/'+(process.argv[3]||'ue')+'.png',L.encodePNG(R.sheet(rows)));
