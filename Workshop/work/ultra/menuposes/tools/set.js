// node set.js <file with module.exports={name:'{...}'}> : replaces or adds poses in poses.js
const fs=require('fs'),f=__dirname+'/poses.js';let s=fs.readFileSync(f,'utf8');const N=require(require('path').resolve(process.argv[2]));
for(const k in N){const v=N[k].trim();const a=s.indexOf('P.'+k+'={');if(a<0){const e=s.indexOf('// ---- Venom');s=s.slice(0,e)+'P.'+k+'='+v+';\n'+s.slice(e);continue}const b=s.indexOf(';\n',a);s=s.slice(0,a)+'P.'+k+'='+v+s.slice(b)}fs.writeFileSync(f,s);
