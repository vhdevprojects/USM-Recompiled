'use strict';const USM_ROOT=require('../../../../../root.js');
// node bakeout.js <id|everyone> : finished costumes into spider\mods\suits\spider\<id>, picture finished_<id>.png FROM THE BAKED FILES
const fs=require('fs'),path=require('path'),{load,L}=require('../kernel/mesh.js'),R=require('../kernel/render.js'),F=require('../kernel/basefigure_spider.js'),{bakeout,dds}=require('../kernel/bakeout.js'),S=require('./suitlist.js');
const W=JSON.parse(fs.readFileSync(__dirname+'/bakesettings.json'));
const m=load('ULTIMATE_SPIDERMAN','ULTIMATE_SPIDERMAN'),A=JSON.parse(fs.readFileSync((USM_ROOT+'work/suits/basemodels/spider/atlas.json'))),a=process.argv[2]||'everyone',size=+process.argv[3]||2048;
// take the corner UV of the atlas over to the mesh (same order of the places per section)
const key=(s,P)=>s+'|'+P.map(p=>p.map(v=>Math.round(+v.toFixed(5)*1e5)+0).join()).sort().join('|'),map=new Map();for(const t of A.triangles)map.set(key(t.section,t.p),t);
const cuv=new Float32Array(m.tris.length*6);let miss=0;m.tris.forEach((t,i)=>{const P=[0,1,2].map(k=>m.P.slice(t[k]*3,t[k]*3+3));if(/eye/.test(m.secs[t[3]].mat)){for(let k=0;k<3;k++)cuv.set([m.UV[t[k]*2],m.UV[t[k]*2+1]],i*6+k*2);return}
 const q=map.get(key(t[3],P));if(!q){miss++;return}for(let k=0;k<3;k++){let b=0,d=9;for(let j=0;j<3;j++){const e=Math.hypot(...[0,1,2].map(c=>q.p[j][c]-P[k][c]));if(e<d){d=e;b=j}}cuv.set(q.uv[b],i*6+k*2)}});if(miss)console.log('without an atlas (degenerate):',miss);
for(const s of S)if(a==='everyone'||a.split(',').includes(s.id)){const out=__dirname+'/mods/suits/spider/'+s.id;bakeout(s,{werte:W,F,mesh:m,atlas:A,eyeTex:'useye',eyeSide:1,out,size});
 const B=L.decodeDDS(fs.readFileSync(out+'/body.dds')),E=L.decodeDDS(fs.readFileSync(out+'/eye.dds'));for(let i=3;i<E.data.length;i+=4)E.data[i]=255;
 const o={cuv,tex:q=>/eye/.test(m.secs[q].mat)?E:B,shade:()=>'mask',pose:52,w:560,h:1000,ss:2};
 const f=[R.view(m,o),R.view(m,{...o,yaw:55}),R.view(m,{...o,yaw:180}),R.view(m,{...o,pose:0,yaw:18,w:760,cy:.63,zoom:2.35})];
 fs.writeFileSync(__dirname+'/finished_'+s.id+'.png',L.encodePNG(R.sheet([f])));
 dds(R.view(m,{...o,w:256,h:256,cy:.40,zoom:1.12,yaw:22,ss:4,line:4,bg:[58,64,92]}),out+'/icon.dds','BC1_UNORM');
 dds(R.view(m,{...o,pose:0,w:256,h:256,cy:.645,zoom:3.0,yaw:22,ss:4,line:4,alpha:true}),out+'/hud.dds','BC3_UNORM');
 console.log(s.id,fs.readdirSync(out).map(f=>f+' '+fs.statSync(out+'/'+f).size).join(', '))}
