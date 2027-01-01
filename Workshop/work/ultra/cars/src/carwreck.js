'use strict';
// The crushed car that lies about in the streets (carwreck000): the new saloon, folded up at the front, on the size and wheels of the game's wreck.
const{Out}=require('../tools/geo.js'),K=require('../tools/kit.js');const B=require('./modcar.js')(0,1,{fold:.34});
const f=p=>[p[0]*1.16,p[1]*.95+.13,p[2]*1.16-.145],n=v=>[v[0]/1.16,v[1]/.95,v[2]/1.16];
const make=lod=>{const o=new Out();o.merge(B.make(lod,4).out,f,n);return{out:o}};
const W=[['wheel_f_r',-1.0,[2.04,-.485],.22,.06],['wheel_f_l',.90,[2.14,-.490],.05,-.16],['wheel_r_r',-1.07,[-1.609,-.485],0,.20],['wheel_r_l',.968,[-1.609,-.485],.02,.0]];
const wheelOf=(name,lod)=>{const w=W.find(q=>q[0]===name),a=w[3],b=w[4],o=new Out();const T=p=>{const x=p[0]*Math.cos(b)-p[1]*Math.sin(b),y=p[0]*Math.sin(b)+p[1]*Math.cos(b);return[x*Math.cos(a)+p[2]*Math.sin(a),y,-x*Math.sin(a)+p[2]*Math.cos(a)]};o.merge(K.wheel({r:.425,rr:.288,w:.27,kind:'steel',n:[26,18,12][lod],lod}),T,T);return o};
module.exports={name:'carwreck',cx:0,ground:-.91,make,wheels:W,wheel:l=>wheelOf('wheel_r_l',l),wheelOf,paintCol:[.72,.70,.72],mats:{paint:{c:[.34,.33,.35],k:0}},keepPaint:true};
