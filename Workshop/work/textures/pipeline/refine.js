'use strict'; // Makes textures that lost detail again: first x4plus, bicubic if needed.
const fs=require('fs'),{execFileSync}=require('child_process');const L=require('./lib');
const run=s=>execFileSync(process.execPath,[__dirname+'/'+s],{stdio:'inherit'}),mf=L.ROOT+'/models.json';
const lost=th=>Object.entries(JSON.parse(fs.readFileSync(L.ROOT+'/quality.json'))).filter(([,v])=>v[0]<th||v[2]<th).map(x=>x[0]);
const models=fs.existsSync(mf)?JSON.parse(fs.readFileSync(mf)):{};
for(const[model,th]of[['realesrgan-x4plus',.73],['soft',.68]]){run('check.js');const l=lost(th).filter(h=>models[h]!=='soft'&&models[h]!==model);console.log(model,l.length);
  for(const h of l){models[h]=model;fs.unlinkSync(L.ROOT+'/mods/textures/'+h+'.dds');}
  fs.writeFileSync(mf,JSON.stringify(models,null,1));run('upscale.js');}
run('check.js');console.log('still below .68:',lost(.68).length);
