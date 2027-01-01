'use strict'; // Enlarges cones of light, halos and pictures that are blurred on purpose softly (bicubic) instead of with hard edges
const fs=require('fs');const L=require('./lib');const RX=/^(DF_)?LTC_LIGHT|^SGN_NEN_WHITE$|^FX_LIGHTS$|GLOW|^FX_HALO(_0[2367])?$|FX_SCORCHED|RETICLE_GRAD|BLUR|DCL_CAUSTICS|TUBESPARK|FX_GG_AURA|SPOTLIGHT$/;
const mf=L.ROOT+'/models.json',mo=JSON.parse(fs.readFileSync(mf));let n=0;
for(const t of JSON.parse(fs.readFileSync(L.ROOT+'/extracted/manifest.json')).textures){const f=L.ROOT+'/mods/textures/'+t.hash+'.dds';if(!RX.test(t.name)||mo[t.hash]==='soft'||!fs.existsSync(f))continue;mo[t.hash]='soft';fs.unlinkSync(f);n++;console.log(t.name);}
fs.writeFileSync(mf,JSON.stringify(mo,null,1));console.log(n);
