'use strict';
// node showing.js <id|everyone> [closeup]  -> finished_<id>.png (draft straight from the 3D painting)
const {load,L}=require('../kernel/mesh.js'),R=require('../kernel/render.js'),{Ctx}=require('../kernel/paint.js'),F=require('../kernel/basefigure_spider.js'),fs=require('fs'),S=require('./suitlist.js');
const m=load('ULTIMATE_SPIDERMAN','ULTIMATE_SPIDERMAN'),ctx=new Ctx(F),a=process.argv[2]||'everyone';
for(const s of S)if(a==='everyone'||a===s.id){const o={paint:c=>s.paint(c),ctx,shade:()=>'mask',pose:52,w:560,h:1000,ss:2};
 const b=[R.view(m,{...o,yaw:0}),R.view(m,{...o,yaw:55}),R.view(m,{...o,yaw:180}),R.view(m,{...o,pose:0,yaw:18,w:760,cy:.63,cx:0,zoom:2.35})];
 const rows=[b];if(process.argv[3])rows.push([R.view(m,{...o,pose:0,w:900,h:700,cy:.36,zoom:1.5}),R.view(m,{...o,pose:0,w:560,h:700,cy:.38,cx:-.68,zoom:1.9,pitch:60}),R.view(m,{...o,w:500,h:700,cy:-1.03,zoom:1.7,yaw:-50,pitch:20}),R.view(m,{...o,pose:0,w:480,h:700,cy:.63,zoom:2.4,yaw:90})]);
 fs.writeFileSync(__dirname+(process.argv[3]?'/tmp/closeup_':'/tmp/v_')+s.id+'.png',L.encodePNG(R.sheet(rows)))}
