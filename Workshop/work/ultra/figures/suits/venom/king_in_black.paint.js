'use strict';
// King in Black, armoured form (Venom 2021 to 2023): broad red classic spider, black ribbed sleeves, shoulder plates and high collar; masked with the long ragged eyes.
const T=require('./symb_lib.js'),{hex,INK,sm,mix,soft,fr}=T;
const K=[hex('#17181f'),hex('#08080b'),hex('#6b7690'),.06],R=[hex('#c81f2b'),hex('#64101a'),hex('#ff6a5e'),.3];
const m=q=>-T.classic()(q);
const D={id:'king_in_black',claw:'#c9ccd4',edge:.005,fine:.16,gleam:.5,base:q=>m(q)>0?R:K,border:m,
 draw:(q,c)=>{if(q.head||m(q)>-.008)return null;const hi=K[2];
  if(q.arm>=0){const a=q.arm,p=a-.21-.05*Math.cos(q.ang*2);if(p<0){const k=soft(p+.012,.004);return k>0?[...mix(c,hi,k*.7),.3]:null}
   if(p<.012)return[...INK,.3];if(a<.88){const t=fr(a*17+.25*Math.cos(q.ang)),k=1-sm(.10,.20,t),l=sm(.24,.32,t)*(1-sm(.40,.52,t));return[...mix(mix(c,hi,l*.42),INK,k),.2]}}
  else if(q.leg<0){const y=q.y-.90+.10*Math.min(1,q.ax*4),k=soft(y,.006),l=soft(y-.013,.004);if(k>0||l>0)return[...mix(mix(c,hi,l*.6),INK,k),.3]}
  return null}};
module.exports=(dir,size)=>T.run('venom',{...D,eyes:T.eyes('M1.8 3.8L4.4 9.6L8.6 14.2L14.6 17.8L21.6 20.6L26.4 22.8L23.4 17.6L25.0 14.6L20.6 12.8L20.8 9.4L15.6 9.2L12.4 5.6L7.0 5.0Z',{rim:.005})},dir,size);
