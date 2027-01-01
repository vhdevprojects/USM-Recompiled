'use strict'; // Before/after with all models
const fs=require('fs'),path=require('path'),{execFileSync,spawnSync}=require('child_process');const L=require('./lib'),I=require('./img'),W=require('./worker');
const man=require('../extracted/manifest.json').textures;
const N=(process.argv[2]||'US_BODY_HIGH,USEYE,VENOM_BODY,VENOM_MOUTH,VENOM_PROF2,MARY_JANE,FW1_GMU_HEAD,GMU_F_SHIRT_01,GMU_STUF_HEAD_1,BLG_WHS_03,BLG_BRK_SIDE_16,OH_FASTFOOD,STR_CROSSWLK,STR_SIDEWALK,NAT_SKY_DAY,NAT_CLOUDS_DAY,NAT_TREELEAVES,I_ZOOM_MAP_ICONS,I_BUTTON_ICONS,I_UPUPANDAWAY,DAMNNOISYKIDS,S01_DODGER02,VENOM_BLAM,FX_EXPLOSION,VCL_HUMMER_MERCS,TITLE_COVER_S01').split(',');
const tmp=path.join(L.ROOT,'tmp/samp');for(const d of['in','tc'])fs.mkdirSync(path.join(tmp,d),{recursive:true});fs.mkdirSync(L.ROOT+'/samples',{recursive:true});
const js=N.map(n=>man.find(t=>t.name.toUpperCase()===n.toUpperCase())).filter(Boolean);
fs.writeFileSync(tmp+'/j.json',JSON.stringify(js));spawnSync('node',[__dirname+'/worker.js','prep',tmp+'/j.json',tmp,'x'],{stdio:'inherit'});
const M=[['realesrgan-x4plus-anime','anime'],['realesr-animevideov3','video'],['realesrgan-x4plus','x4plus']];
for(const[m,s]of M){const o=path.join(tmp,s);fs.mkdirSync(o,{recursive:true});const t0=Date.now();
  execFileSync(L.TOOLS+'/realesrgan/bin/realesrgan-ncnn-vulkan.exe',['-i',tmp+'/in','-o',o,'-n',m,'-s','4','-f','png','-m',L.TOOLS+'/realesrgan/bin/models'],{stdio:'pipe'});console.log(s,(Date.now()-t0)/1000);}
const crops={};
for(const t of js){const ims=[L.decodePNG(fs.readFileSync(L.ROOT+'/extracted/png/'+t.id+'.png'))];
  {const o=ims[0],b={w:o.w*4,h:o.h*4,data:new Uint8Array(o.w*o.h*64)};for(let y=0;y<b.h;y++)for(let x=0;x<b.w;x++)for(let c=0;c<4;c++)b.data[(y*b.w+x)*4+c]=o.data[((y>>2)*o.w+(x>>2))*4+c];ims[0]=b;}
  for(const[,s]of M)ims.push(W.build(t,path.join(tmp,s)));
  const c=Math.min(480,ims[0].w),r=Math.min(480,ims[0].h),x0=(ims[0].w-c)>>1,y0=(ims[0].h-r)>>1,out={w:4*(c+6),h:r,data:new Uint8Array(4*(c+6)*r*4)};
  ims.forEach((b,i)=>{for(let y=0;y<r;y++)for(let x=0;x<c;x++){const q=((y+y0)*b.w+x+x0)*4,a=b.data[q+3]/255,k=(y*out.w+i*(c+6)+x)*4,bg=((x>>4)+(y>>4))&1?150:110;for(let z=0;z<3;z++)out.data[k+z]=b.data[q+z]*a+bg*(1-a);out.data[k+3]=255;}});
  fs.writeFileSync(L.ROOT+'/samples/'+t.name.toLowerCase()+'_comparison.png',L.encodePNG(out,3,6));}
