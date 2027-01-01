const USM_ROOT=require('../../../../../root.js');// recolour(id, (rgb,x,y,w,h)=>[r,g,b]) : own colours for the 3D parts of a costume, written to baked/spider/<id>/parts.dds.
// Used from the settings files with partTone.on=false (colour by area is not possible with partTone). Also used by other costumes of group B.
const fs=require('fs'),os=require('os'),P=require('path'),R=P.resolve(__dirname,'../..')+'/',{L}=require(R+'suitart/kernel/mesh.js');
module.exports=(id,fn)=>{const p=L.decodeDDS(fs.readFileSync((USM_ROOT+'test-game/mods/suits/spider/')+id+'/parts.dds')),D=p.data;
 for(let i=0;i<D.length;i+=4){const n=i/4,q=fn([D[i],D[i+1],D[i+2]],n%p.w,n/p.w|0,p.w,p.h);for(let k=0;k<3;k++)D[i+k]=Math.max(0,Math.min(255,q[k]+.5))}
 const d=fs.mkdtempSync(P.join(os.tmpdir(),'suit-')),o=R+'baked/spider/'+id+'/';fs.mkdirSync(o,{recursive:true});fs.writeFileSync(P.join(d,'b.png'),L.encodePNG(p));
 require('child_process').execFileSync((USM_ROOT+'tools/texconv/texconv.exe'),['-nologo','-y','-m','0','-sepalpha','-f','BC3_UNORM','-o',d,P.join(d,'b.png')],{stdio:'ignore'});fs.copyFileSync(P.join(d,'b.dds'),o+'parts.dds');fs.rmSync(d,{recursive:true})};
