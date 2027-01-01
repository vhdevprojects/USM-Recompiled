'use strict';const USM_ROOT=require('../../../../../../root.js');
// Reads a figure (LOD 0) with its bones from a pack. load('ULTIMATE_SPIDERMAN','ULTIMATE_SPIDERMAN')
// Result: {n, P,N (3 per point), UV (2, v downwards), sec[] per point, W: [[bone,weight]..], tris:[[a,b,c,sec]..], secs:[{mat,tex}], bones:[{name,pos,m}]}
const K=require((USM_ROOT+'work/carnage/tools/pk.js')),B=require((USM_ROOT+'work/carnage/tools/bones.js'));
function load(pack,name){
 const q=K.parse(pack),e=q.tl.meshfile.find(m=>K.nm(m.h).toUpperCase()===name.toUpperCase()),b=q.b.subarray(e.off,e.off+e.size);
 const u=k=>b.readUInt32LE(k),f=k=>b.readFloatLE(k),str=k=>b.subarray(k+4,k+32).toString('latin1').split('\0')[0];
 let m=0;for(let i=0;i<u(8);i++)if(u(0x20+i*12)>>>24===2){m=u(0x24+i*12);break;}
 let names=[];try{names=B.bones(pack,name);}catch(x){}
 const bones=[];for(let i=0;i<u(m+16);i++){const o=u(m+20)+i*64;bones.push({name:names[i]||('B'+i),pos:[f(o+48),f(o+52),f(o+56)],m:[...Array(16).keys()].map(k=>f(o+k*4))});}
 const P=[],N=[],UV=[],sec=[],W=[],tris=[],secs=[];
 for(let s=0;s<u(m+8);s++){const row=u(m+12)+s*8,so=u(row+4);const mo=u(so),mat=str(mo>0&&mo<b.length?mo:u(row));
  let mm=0;for(let j=0;j<u(8);j++)if(u(0x20+j*12)>>>24===1&&str(u(0x28+j*12))===mat)mm=u(0x24+j*12);
  secs.push({mat,tex:mm?str(u(mm+0x18)):''});
  const nb=u(so+8),bi=u(so+12),pal=[];for(let i=0;i<nb;i++)pal.push(b.readUInt16LE(bi+i*2));
  const st=u(so+0x48),vc=u(so+0x38),vo=u(so+0x3c),ic=u(so+0x2c),io=u(so+0x30),strip=u(so+0x28)===5,base=P.length/3;
  for(let v=0;v<vc;v++){const a=vo+v*st;P.push(f(a),f(a+4),f(a+8));let x=f(a+12),y=f(a+16),z=f(a+20);const l=Math.hypot(x,y,z)||1;N.push(x/l,y/l,z/l);UV.push(f(a+24),f(a+28));sec.push(s);
   const w=[];if(st>=64)for(let k=0;k<4;k++){const g=f(a+48+k*4);if(g>0.001)w.push([pal[Math.round(f(a+32+k*4))],g,f(a+32+k*4)]);}W.push(w);}
  const I=k=>b.readUInt16LE(io+k*2);
  if(strip)for(let k=0;k+2<ic;k++){const x=I(k),y=I(k+1),z=I(k+2);if(x!==y&&y!==z&&x!==z)tris.push(k&1?[y+base,x+base,z+base,s]:[x+base,y+base,z+base,s]);}
  else for(let k=0;k+2<ic;k+=3)tris.push([I(k)+base,I(k+1)+base,I(k+2)+base,s]);}
 return {n:P.length/3,P,N,UV,sec,W,tris,secs,bones};}
module.exports={load,K,L:K.L};
