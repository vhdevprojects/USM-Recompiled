'use strict';const USM_ROOT=require('../../../root.js');
// node cardpictures.js <spider|venom|carnage|gamecostumes> [id,id,...] : large view in a pose of the game, cut out, preview.dds for each costume
// Mesh, skin and frame come from the data of the game (bones: pose\run.sh), the colours of the costume from the finished DDS of the game folder.
// original -> _base\preview_<figure>.dds + icon_<figure>.dds, costumes of the game -> _base\preview_<name>.dds + icon_<name>.dds
const fs=require('fs'),path=require('path'),Q=require('./pose.js'),{R,L}=Q,{dds}=require('../../suitart/kernel/bakeout.js');
const MESH=require('../../suitart/kernel/mesh.js');
const IN=(USM_ROOT+'test-game/mods/suits/'),OUT=(USM_ROOT+'work/suits/cardpictures/'),S=1024,TINT=.706;
// [animation, frame, turn, tilt]; the poses take turns in the order of the cards
const SPIDER=[['usmCrchIdl',0,15,-14],['usmSwingExitNorm1',12,-25,-10],['usmJmp2Lnd',4,32,-10]],VENOM=[['VenBigJmpLnd',12,15,-12],['VenClaw_1',4,35,-10],['VenShock',4,15,-12]],POSE={venom:VENOM,venom_spider:VENOM,carnage:[['CNG_JmpAttkLeap',12,15,-12],['CNG_Attack2Lt_1',12,35,-10],['CNG_JmpLnd',8,32,-8]]};
const COSTUMEGAME={usm_blacksuit:1,usm_wrestling:2,arachno_man:0,peter_hooded:2,peter_parker:0,venom_spider:0};
let SP;const SK={spider:'ULTIMATE_SPIDERMAN'};
function shot(m,o,file,nr,icon){const[a,f,yaw,pitch]=(POSE[m.f]||SPIDER)[nr%3],q=Q.posed(m,(SK[m.f]||m.f.toUpperCase())+'_'+a,f),c=Q.fit(m,q,yaw,pitch,S,S,.012);const im=R.view(m,{...o,posed:q,yaw,pitch,w:S,h:S,ss:2,line:1.3,alpha:true,...c});
 for(let i=0;i<S*S;i++)if(!im.data[i*4+3])im.data[i*4]=im.data[i*4+1]=im.data[i*4+2]=8;
 if(!process.env.NURICON){fs.mkdirSync(path.dirname(file),{recursive:true});fs.writeFileSync(file.replace(/dds$/,'png'),L.encodePNG(im));dds(im,file,'BC3_UNORM')}
 if(icon){// Cut as on the cards of the costumes
  const ve=/^venom/.test(m.f),h=m.bones[{venom:7,venom_spider:7,carnage:6}[m.f]||0],k=ve||m.f==='carnage'?{yaw:28.6,pose:0,zoom:ve?1.45:2.99,cx:h[2]*Math.sin(.5),cy:h[1]+(ve?-.02:.06),line:2,bg:[232,228,220]}:{yaw:22,zoom:1.12,cy:.40,line:4,bg:[58,64,92]};
  const mb=ve||m.f==='carnage'?m:{...m,bones:(()=>{const N=SP=SP||MESH.load(...Q.FG.FIG.spider).bones;return m.bones.map(p=>{const b=N.reduce((a,b)=>Math.hypot(...b.pos.map((x,k)=>x-p[k]))<Math.hypot(...a.pos.map((x,k)=>x-p[k]))?b:a);return{name:b.name,pos:p}})})()};const ic=R.view(mb,{...o,pose:52,w:256,h:256,ss:4,...k});fs.writeFileSync(icon.replace(/dds$/,'png'),L.encodePNG(ic));dds(ic,icon,'BC1_UNORM');if(!ve&&m.f!=='carnage')dds(R.view(mb,{...o,pose:0,w:256,h:256,cy:.645,zoom:3,yaw:22,ss:4,line:4,alpha:true}),icon.replace(/icon(_?)/,'hud$1'),'BC3_UNORM')}
 console.log(path.relative(OUT,file))}
const dd=f=>L.decodeDDS(fs.readFileSync(f)),solid=t=>{for(let i=3;i<t.data.length;i+=4)t.data[i]=255;return t},ini=(d,k)=>((fs.readFileSync(d+'suit.ini','latin1').match(new RegExp('^'+k+'=\\s*(\\w*)','m'))||[])[1])||'';
function atlas(m,src=m.f){const A=JSON.parse(fs.readFileSync(Q.VO+src+'/atlas.json')),key=(s,P)=>s+'|'+P.map(p=>p.map(v=>Math.round(+v.toFixed(5)*1e5)+0).join()).sort().join('|'),map=new Map(),has=new Set();for(const t of A.triangles){map.set(key(t.section,t.p),t);has.add(t.section)}
 const cuv=new Float32Array(m.tris.length*6);let miss=0;m.tris.forEach((t,i)=>{const P=[0,1,2].map(k=>[...m.P.slice(t[k]*3,t[k]*3+3)]);const q=has.has(t[3])&&map.get(key(t[3],P));if(!q){if(has.has(t[3]))miss++;for(let k=0;k<3;k++)cuv.set([m.UV[t[k]*2],m.UV[t[k]*2+1]],i*6+k*2);return}for(let k=0;k<3;k++){let b=0,d=9;for(let j=0;j<3;j++){const e=Math.hypot(...[0,1,2].map(c=>q.p[j][c]-P[k][c]));if(e<d){d=e;b=j}}cuv.set(q.uv[b],i*6+k*2)}});console.log(m.f,'without an atlas',miss);return{cuv,has}}
function dress(m,A,fig,id){const d=IN+fig+'/'+id+'/',B=dd(d+'body.dds'),E=fs.existsSync(d+'eye.dds')?dd(d+'eye.dds'):null,M=fs.existsSync(d+'mouth.dds')?dd(d+'mouth.dds'):null,sh=ini(d,'Shade')||'ink';
 if(E&&fig!=='venom')solid(E);if(E&&fig==='carnage')for(let i=0;i<E.data.length;i++)if(i%4<3)E.data[i]=Math.min(235,E.data[i]/TINT);if(M)solid(M);
 const kind=i=>A.has.has(i)?'b':/eye/i.test(m.secs[i].mat)?'e':'m';return{cuv:A.cuv,tex:i=>({b:B,e:E,m:M})[kind(i)],cut:i=>fig==='venom'&&kind(i)==='e',shade:s=>kind(m.secs.indexOf(s))==='b'?sh:'soft'}}
if(require.main===module){const fig=process.argv[2],pick=process.argv[3]&&process.argv[3].split(',');
if(fig==='gamecostumes'){for(const f in COSTUMEGAME)if(!pick||pick.includes(f)){const m=Q.load(f);const v=f==='venom_spider';shot(m,Q.original(m),OUT+(v?'_base/preview_'+f:'spider/'+f+'/preview')+'.dds',COSTUMEGAME[f],OUT+(v?'_base/icon_'+f:'spider/'+f+'/icon')+'.dds')}}
else{const m=Q.load(fig),A=atlas(m),all=fs.readdirSync(IN+fig).sort((a,b)=>(+ini(IN+fig+'/'+a+'/','Order')||999)-(+ini(IN+fig+'/'+b+'/','Order')||999));for(const id of pick||['original',...all]){if(id==='original'){const o=Q.original(m);if(fig==='carnage'){const s=o.shade;o.shade=x=>s(x)==='ink'?'soft':s(x)}shot(m,o,OUT+'_base/preview_'+fig+'.dds',0,OUT+'_base/icon_'+fig+'.dds');continue}
 shot(m,dress(m,A,fig,id),OUT+fig+'/'+id+'/preview.dds',1+all.indexOf(id))}}}
module.exports={atlas,dress,POSE,shot};
