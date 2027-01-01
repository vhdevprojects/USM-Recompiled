'use strict';// node old.js <figure> ... : the figure as it is today -> data/<figure>_old.ufig, rest pose
require('./low.js')();
const S=require('./src.js'),W=require('./write.js'),fs=require('fs');
const tex=(g,s,cache={})=>{const n=g.name+'-'+s.tex+(s.tint||[]).map(x=>x.toFixed(2)).join('_')+'.raw',p=W.D+n;if(!fs.existsSync(p)){const im=S.texture(g.key,s.tex)||{w:4,h:4,data:new Uint8Array(64).fill(200)},d=new Uint8Array(im.data);if(s.tint)for(let i=0;i<d.length;i++)if(i%4<3)d[i]=Math.min(255,d[i]*s.tint[i%4]/.706);W.raw(p,{w:im.w,h:im.h,data:d})}return p};
const line=g=>s=>`${s.kind==='eye'?2:0} ${/noink/i.test(s.shade||'')||s.kind==='eye'?0:1} 0 0 ${tex(g,s)} - -`;
const rest=g=>{const nb=g.inv.length,o=Buffer.alloc(16+nb*48);o.writeUInt32LE(nb,0);o.writeUInt32LE(1,4);for(let k=0;k<nb;k++)for(let q=0;q<3;q++)o.writeFloatLE(1,16+k*48+q*20);fs.writeFileSync(W.D+g.name+'_rest.skin',o)};
module.exports={tex,line,rest};
if(require.main===module)for(const k of process.argv.slice(2)){const g=S.load(k);rest(g);console.log(k,W.write(k+'_old',g,line(g)))}
