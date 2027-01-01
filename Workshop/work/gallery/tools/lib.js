'use strict';
const fs=require('fs'),path=require('path');
const L=require('../../textures/pipeline/lib.js'),I=require('../../textures/pipeline/img.js');
const T=path.resolve(__dirname,'../../textures'),G=path.resolve(__dirname,'..'),MODS=path.resolve(__dirname,'../../../test-game/mods/textures');
const man=JSON.parse(fs.readFileSync(T+'/extracted/manifest.json')).textures;
const byName=new Map(man.map(t=>[t.name.toUpperCase(),t]));
const orig=t=>L.decodeDDS(fs.readFileSync(T+'/extracted/dds/'+t.id+'.dds'));
const cur=t=>L.decodeDDS(fs.readFileSync(MODS+'/'+t.hash+'.dds'));
// area average down / bicubic up to w x h
function resize(im,W,H){
  const ax=(s,sw,sh,dw,ch=4)=>{const o=new Float32Array(dw*sh*ch),r=sw/dw,rad=Math.max(1,r)*2,k=x=>{x=Math.abs(x)/Math.max(1,r);return x<1?1.5*x*x*x-2.5*x*x+1:x<2?-.5*x*x*x+2.5*x*x-4*x+2:0;};
    for(let x=0;x<dw;x++){const u=(x+.5)*r-.5,a=Math.ceil(u-rad),b=Math.floor(u+rad);let W=0;const ws=[];for(let i=a;i<=b;i++){const v=k(u-i);W+=v;ws.push([Math.min(sw-1,Math.max(0,i)),v]);}
      for(const[i,v]of ws)if(v)for(let y=0;y<sh;y++)for(let c=0;c<ch;c++)o[(y*dw+x)*ch+c]+=v/W*s[(y*sw+i)*ch+c];}return o;};
  const tr=(s,w,h)=>{const o=new Float32Array(w*h*4);for(let y=0;y<h;y++)for(let x=0;x<w;x++)for(let c=0;c<4;c++)o[(x*h+y)*4+c]=s[(y*w+x)*4+c];return o;};
  let a=ax(im.data,im.w,im.h,W);a=tr(a,W,im.h);a=ax(a,im.h,W,H);a=tr(a,H,W);const o=new Uint8Array(W*H*4);for(let i=0;i<o.length;i++)o[i]=a[i]<0?0:a[i]>255?255:a[i]+.5;return{w:W,h:H,data:o};}
function bilinear(im,W,H){const o=new Uint8Array(W*H*4);for(let y=0;y<H;y++){const v=Math.max(0,(y+.5)*im.h/H-.5),y0=v|0,y1=Math.min(im.h-1,y0+1),fy=v-y0;for(let x=0;x<W;x++){const u=Math.max(0,(x+.5)*im.w/W-.5),x0=u|0,x1=Math.min(im.w-1,x0+1),fx=u-x0;
  for(let c=0;c<4;c++)o[(y*W+x)*4+c]=(im.data[(y0*im.w+x0)*4+c]*(1-fx)+im.data[(y0*im.w+x1)*4+c]*fx)*(1-fy)+(im.data[(y1*im.w+x0)*4+c]*(1-fx)+im.data[(y1*im.w+x1)*4+c]*fx)*fy+.5;}}return{w:W,h:H,data:o};}
// grid of cells
function grid(cells,cols,gap=6,bg=40){const w=Math.max(...cells.map(c=>c.w)),h=Math.max(...cells.map(c=>c.h)),R=Math.ceil(cells.length/cols),W=cols*(w+gap)+gap,H=R*(h+gap)+gap,o=new Uint8Array(W*H*4).fill(255);for(let i=0;i<W*H;i++)o[i*4]=o[i*4+1]=o[i*4+2]=bg;
  cells.forEach((c,n)=>{if(!c)return;const X=gap+(n%cols)*(w+gap),Y=gap+((n/cols)|0)*(h+gap);for(let y=0;y<c.h;y++)o.set(c.data.subarray(y*c.w*4,(y+1)*c.w*4),((Y+y)*W+X)*4);});return{w:W,h:H,data:o};}
const save=(f,im,ch=3)=>fs.writeFileSync(f,L.encodePNG(im,ch,4));
module.exports={L,I,T,G,MODS,man,byName,orig,cur,resize,bilinear,grid,save,crop:I.crop,fs,path};
