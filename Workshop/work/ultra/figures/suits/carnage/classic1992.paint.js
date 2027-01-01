'use strict';
// Carnage, Amazing Spider-Man 361 (1992), Bagley: red with irregular black lines and blots, large white eyes that nearly meet, broad black patch that joins the mouth.
const T=require('../venom/symb_lib.js'),{hex,fb,ns,tip,sm,rag,net}=T;
const R=[hex('#cf2329'),hex('#5c0b13'),hex('#ff7c68'),.28],K=[hex('#141216'),hex('#08070a'),hex('#5c4650'),.05];
const face=q=>q.fz<0?-1:Math.min(.262+.03*tip(q.u*30,8,2)-q.u,.262-.5*q.u+.04*tip(q.u*30,8,3)-q.hy);
const black=q=>{if(q.head)return Math.max(face(q),.006-net(q,13,4));const n=1.05*rag(q,2.1)+.55*fb(q.x*5+4,q.y*3.4,q.z*5)+.25*ns(q.x*19,q.y*13,q.z*19),g=q.arm>.55?(q.arm-.55)*.5:q.leg>1.2?(q.leg-1.2)*.3:0;/* no blot on the lower back near the middle */const o=q.arm<0&&q.leg<.35&&q.z<.02?1.2*sm(.10,.04,q.ax)*sm(.45,.30,q.y):0;return(n-.24+g-o)*.10};
const D={id:'classic1992',claw:'#1a1418',edge:.003,fine:.35,base:q=>black(q)>0?K:R,border:black};
module.exports=(dir,size)=>T.run('carnage',{...D,eyes:T.eyes('M1.4 5.4L3.6 12.6L8.0 18.8L13.6 23.4L19.2 26.4L25.6 28.4L22.6 24.0L25.4 21.2L21.2 19.4L23.4 15.4L18.0 14.8L18.6 10.6L13.8 11.6L11.6 7.4L8.0 8.6L4.8 4.6Z',{rim:.006})},dir,size);
