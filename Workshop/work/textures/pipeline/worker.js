'use strict'; // node worker.js prep|post jobs.json tmpdir outdir
const fs=require('fs'),path=require('path'),{execFileSync}=require('child_process');const L=require('./lib'),I=require('./img');
const[,,mode,jf,tmp,out]=process.argv,jobs=require.main===module?JSON.parse(fs.readFileSync(jf)):[];
const src=t=>fs.readFileSync(path.join(L.ROOT,'extracted/dds',t.id+'.dds'));
const png=t=>L.decodePNG(fs.readFileSync(path.join(L.ROOT,'extracted/png',t.id+'.png')));
function prep(t){if(t.model==='soft')return;let im=png(t);if(t.alpha!=='none')im=I.bleed(im);
  const wx=I.wraps(im,0),wy=I.wraps(im,1),p=I.pad(im,wx,wy);
  fs.writeFileSync(path.join(tmp,'in',t.id+'.png'),L.encodePNG(p,3,1));
  if(t.alpha!=='none'){for(let i=0;i<p.data.length;i+=4)p.data[i]=p.data[i+1]=p.data[i+2]=p.data[i+3];fs.writeFileSync(path.join(tmp,'in',t.id+'_a.png'),L.encodePNG(p,3,1));}}
function build(t,up){let im=png(t);const orig=im;if(t.alpha!=='none')im=I.bleed(im);
  const F=4,q=I.P*F,W=t.w*F,H=t.h*F;
  // first match the colours on the padded area, then cut: the seam is kept
  const wx=I.wraps(im,0),wy=I.wraps(im,1),low=I.pad(im,wx,wy);
  const soft=t.model==='soft'?I.bicubic(low,F):null;let big=soft||L.decodePNG(fs.readFileSync(path.join(up,t.id+'.png')));
  if(big.w!==low.w*F||big.h!==low.h*F)throw Error('size');
  const sa=soft&&{w:big.w,h:big.h,data:Uint8Array.from(big.data)};if(sa)for(let i=0;i<sa.data.length;i+=4)sa.data[i+1]=sa.data[i+3];else I.matchColor(big,low,F,3);
  big=I.crop(big,q,q,W,H);const d=big.data;
  if(t.alpha!=='none'){const a=I.crop(sa||L.decodePNG(fs.readFileSync(path.join(up,t.id+'_a.png'))),q,q,W,H).data,o=orig.data;
    for(let y=0;y<t.h;y++)for(let x=0;x<t.w;x++){let mn=255,mx=0;
      for(let j=-1;j<2;j++)for(let i=-1;i<2;i++){const v=low.data[((y+j+I.P)*low.w+x+i+I.P)*4+3];if(v<mn)mn=v;if(v>mx)mx=v;}
      for(let j=0;j<F;j++)for(let i=0;i<F;i++){const k=((y*F+j)*W+x*F+i)*4;let v=a[k+1];v=v<mn?mn:v>mx?mx:v;if(v<5&&mn===0)v=0;if(v>250&&mx===255)v=255;d[k+3]=v;
        if(v===0){const s=(y*t.w+x)*4;if(o[s+3]===0){d[k]=o[s];d[k+1]=o[s+1];d[k+2]=o[s+2];}}}}
  }else for(let k=3;k<d.length;k+=4)d[k]=255;
  if(t.factor===2)big=I.half(big);
  return big;}
function dds(t,big){const fmt=t.alpha==='none'?'DXT1':'DXT5',mips=t.mips+Math.log2(big.w/t.w),td=path.join(tmp,'tc');
  const f=path.join(td,t.id+'.tga');fs.writeFileSync(f,I.tga(big));
  const a=['-nologo','-y','-nogpu','-singleproc','-dx9','-f',fmt==='DXT1'?'BC1_UNORM':'BC3_UNORM','-m',String(mips),'-o',td,'-sepalpha'];
  if(t.alpha==='cutout'&&t.fmt==='DXT1')a.push('-keepcoverage','0.5');
  execFileSync(path.join(L.TOOLS,'texconv/texconv.exe'),[...a,f],{stdio:'pipe'});
  const r=fs.readFileSync(path.join(td,t.id+'.dds')),ri=L.ddsInfo(r);
  if(ri.fmt!==fmt||ri.mips!==mips||ri.w!==big.w)throw Error('texconv '+ri.fmt+ri.mips);
  // take over the original header (reserved fields control flags in the game), only change size and format
  const h=Buffer.from(src(t).subarray(0,128));h.writeUInt32LE((h.readUInt32LE(8)&~8)|0x81007|(mips>1?0x20000:0),8);
  h.writeUInt32LE(big.h,12);h.writeUInt32LE(big.w,16);h.writeUInt32LE(big.w*big.h*(fmt==='DXT1'?.5:1),20);h.writeUInt32LE(mips,28);
  r.copy(h,76,76,108);h.writeUInt32LE(0x1000|(mips>1?0x400008:0),108);
  // original size, for the check when the game loads it
  h.writeUInt32LE(0x58545355,0x40);h.writeUInt32LE((t.h<<16)|t.w,0x44);
  const o=path.join(out,t.hash+'.dds');fs.writeFileSync(o+'.tmp',Buffer.concat([h,r.subarray(128)]));fs.renameSync(o+'.tmp',o);
  fs.unlinkSync(f);fs.unlinkSync(path.join(td,t.id+'.dds'));}
if(require.main===module){let bad=[];
  for(const t of jobs)try{if(mode==='prep')prep(t);else dds(t,build(t,path.join(tmp,'up')));}catch(e){bad.push(t.id+' '+t.name+': '+String(e.message).slice(0,200));}
  if(bad.length){fs.appendFileSync(path.join(L.ROOT,'upscale-errors.log'),bad.join('\n')+'\n');console.error(bad.join('\n'));}}
module.exports={build,prep,dds};
