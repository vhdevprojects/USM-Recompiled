'use strict'; // Measures lost detail: high-pass energy of the new picture made small again against the original.
// node check.js  -> writes ../quality.json {hash:[detail,mean error,alphaDetail]}
const fs=require('fs'),path=require('path');const L=require('./lib'),I=require('./img');
function hp(p,w,h){let e=0;for(let y=0;y<h;y++)for(let x=0;x<w;x++){let s=0,n=0;for(let j=-2;j<3;j++)for(let i=-2;i<3;i++){const X=x+i,Y=y+j;if(X<0||Y<0||X>=w||Y>=h)continue;s+=p[Y*w+X];n++;}const d=p[y*w+x]-s/n;e+=d*d;}return Math.sqrt(e/(w*h));}
const lum=im=>{const o=new Float32Array(im.w*im.h);for(let i=0;i<o.length;i++){const q=i*4;o[i]=(im.data[q]*.3+im.data[q+1]*.59+im.data[q+2]*.11)*im.data[q+3]/255;}return o;};
const alp=im=>{const o=new Float32Array(im.w*im.h);for(let i=0;i<o.length;i++)o[i]=im.data[i*4+3];return o;};
const mean=a=>a.reduce((x,y)=>x+y,0)/a.length;
function measure(o,b){while(b.w>o.w)b=I.half(b);const lo=lum(o),lb=lum(b),r=(hp(lb,o.w,o.h)+.5)/(hp(lo,o.w,o.h)+.5),a=(hp(alp(b),o.w,o.h)+.5)/(hp(alp(o),o.w,o.h)+.5);
  return[+r.toFixed(3),+Math.max(Math.abs(mean(lo)-mean(lb)),Math.abs(mean(alp(o))-mean(alp(b)))).toFixed(2),+a.toFixed(3)];}
if(require.main===module){const q={};for(const t of JSON.parse(fs.readFileSync(L.ROOT+'/extracted/manifest.json')).textures){const p=path.join(L.ROOT,'mods/textures',t.hash+'.dds');if(!fs.existsSync(p))continue;
  q[t.hash]=measure(L.decodePNG(fs.readFileSync(L.ROOT+'/extracted/png/'+t.id+'.png')),L.decodeDDS(fs.readFileSync(p)));}
  fs.writeFileSync(L.ROOT+'/quality.json',JSON.stringify(q));}
module.exports={measure};
