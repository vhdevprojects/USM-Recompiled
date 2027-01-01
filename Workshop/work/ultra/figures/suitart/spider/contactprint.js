'use strict';
// node contactprint.js <suitgroup> : contactprint<group>.png from the finished_<id>.png, group 1 in one column, others in two. contactprint.ps1 writes the names
const fs=require('fs'),{execFileSync:x}=require('child_process'),{L}=require('../kernel/mesh.js'),g=+process.argv[2]||1,S=require('./suitlist.js').filter(s=>s.suitgroup===g),C=g===1?1:2;
let W,H,d,w,h,w0,B=64;const T=[];S.forEach((s,n)=>{const a=L.decodePNG(fs.readFileSync(__dirname+'/finished_'+s.id+'.png'));
 if(!d){w0=a.w;w=a.w>>1;h=a.h>>1;W=w*C+(C-1)*16;H=(h+B)*Math.ceil(S.length/C);d=new Uint8Array(W*H*4);for(let i=0;i<W*H;i++)d.set([32,32,40,255],i*4)}
 const ox=(n%C)*(w+16),oy=Math.floor(n/C)*(h+B);for(let y=0;y<h;y++)for(let i=0;i<w;i++)for(let c=0;c<4;c++)d[((oy+y)*W+ox+i)*4+c]=(a.data[(y*2*w0+i*2)*4+c]+a.data[(y*2*w0+i*2+1)*4+c]+a.data[((y*2+1)*w0+i*2)*4+c]+a.data[((y*2+1)*w0+i*2+1)*4+c]+2)>>2;T.push({t:s.name,u:s.origin,x:ox,y:oy+h})});
const p=__dirname+'/contactprint'+g+'.png',j=__dirname+'/tmp/namen'+g+'.json';fs.writeFileSync(p,L.encodePNG({w:W,h:H,data:d}));fs.writeFileSync(j,JSON.stringify(T));
x('powershell',['-NoProfile','-ExecutionPolicy','Bypass','-File',__dirname+'/contactprint.ps1','-Png',p,'-Json',j]);fs.unlinkSync(j);console.log(p);
