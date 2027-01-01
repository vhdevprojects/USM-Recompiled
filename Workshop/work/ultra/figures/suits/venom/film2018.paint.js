'use strict';
// Venom (2018 film): black wet skin, dense net of fine pale teal veins on chest, shoulders, arms and back, long milky eyes with a curled point under a raised black lid.
const T=require('./symb_lib.js'),{hex,sm,mix,fb,net}=T;
const K=[hex('#1b1e23'),hex('#0a0b0d'),hex('#75848c'),.05],VE=hex('#9fb8b8');
const D={id:'film2018',claw:'#5a6068',fine:.45,gleam:.4,base:q=>K,
 draw:(q,c)=>{if(q.head)return null;const h=(q.arm>=0?.95-.55*sm(.55,.95,q.arm):q.leg>=0?.22*(1-sm(.5,1.2,q.leg)):.45+.55*sm(.25,.5,q.y))*(.55+.8*sm(-.25,.25,fb(q.x*3+2,q.y*3,q.z*3)));if(h<.08)return null;
  const a=net(q,9,3,.06),b=net(q,19,11,.06),k=Math.max(1-sm(.0016*h,.0016*h+.0024,a),.7*(1-sm(.0007*h,.0007*h+.0018,b))*sm(.35,.7,h))*Math.min(1,h*1.1);return k>.03?[...mix(c,VE,k*.85),.25]:null}};
const f=T.half(['M4.2 3.6Q5.0 7.0 9.4 10.6Q14.6 14.6 20.6 17.4Q24.6 19.4 27.2 23.4Q27.6 18.6 24.4 14.6Q19.4 9.6 12.6 7.2Q7.6 5.8 4.2 3.6Z']);
module.exports=(dir,size)=>T.run('venom',{...D,eyes:(u,h)=>{const e=f(u,h);return e<0?[...mix(hex('#e6ebea'),hex('#9fb0b4'),sm(-.012,-.001,e)),1]:e<.009?[8,8,10,.5]:e<.013?[...hex('#39424a'),.4]:null}},dir,size);
