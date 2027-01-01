'use strict'; // HUD portrait: replace smeared eyes by skin colour (portrait.ps1 draws them anew); "x x tmp out" writes the DDS
const fs=require('fs'),L=require('./lib');process.chdir(L.ROOT);const rd=f=>L.decodePNG(fs.readFileSync(f)),H='9a34119e';
if(process.argv[2]==='x'){const t=JSON.parse(fs.readFileSync('extracted/manifest.json')).textures.find(t=>t.hash===H),b='mods-backup-faces/'+H+'.dds';
  if(!fs.existsSync(b))fs.copyFileSync('mods/textures/'+H+'.dds',b);fs.mkdirSync(process.argv[4]+'/tc',{recursive:true});require('./worker').dds(t,rd('eyes/portrait/'+H+'.png'));console.log('written');return;}
const cur=rd('eyes/new/'+H+'.png'),W=cur.w,o=Uint8Array.from(cur.data),lum=i=>.3*cur.data[i]+.59*cur.data[i+1]+.11*cur.data[i+2];
const inE=(x,y,k=1)=>y>147.5&&Math.min(Math.hypot((x-98)/(16*k),(y-157)/(10*k)),Math.hypot((x-142)/(8*k),(y-157)/(9*k)))<1;
for(let y=140;y<175;y++)for(let x=70;x<160;x++){if(!inE(x,y)||x<83)continue;let n=0,m=[0,0,0];
  for(let j=-14;j<=14;j++)for(let k=-14;k<=14;k++){const X=x+k,Y=y+j,i=(Y*W+X)*4;if(inE(X,Y,1.05)||lum(i)<85||cur.data[i+3]<250||(x<125)!==(X<131))continue;const g=Math.exp(-(j*j+k*k)/40);n+=g;for(let c=0;c<3;c++)m[c]+=g*cur.data[i+c];}
  if(n>1e-6)for(let c=0;c<3;c++)o[(y*W+x)*4+c]=m[c]/n;}
fs.mkdirSync('eyes/portrait',{recursive:true});fs.writeFileSync('eyes/portrait/base.png',L.encodePNG({w:W,h:W,data:o},4,1));
