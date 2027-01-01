'use strict';
// Scream (Donna Diego), Venom: Lethal Protector 4 (1993). Same painting for Venom and Carnage.
const T=require('./symb_lib.js'),{hex,fb,ns,sm,tip,fr,INK,rag,soft,mix}=T;
const Y=[hex('#f0ba22'),hex('#b98b22'),hex('#fde88a'),.27],B=[hex('#2b1614'),hex('#120808'),hex('#6a3a30'),.12],K=[hex('#15141a'),hex('#0a0a0d'),hex('#4a5064'),.05],R=[hex('#cc2a2c'),hex('#5e0e14'),hex('#f46a5c'),.2];
// black face with a ragged hair line; above 0 = face
const face=q=>!q.head?-1:Math.min(.250+.030*tip(q.u*30,9,1)-q.u,.205-.55*q.u*q.u+.03*tip(q.u*34,8,3)-q.hy);
// hair painted on the back: strands from the head down to the waist
const hair=q=>q.head||q.nz>-.05||q.arm>=0||q.leg>=0?-1:q.y-(.42-.50*tip(q.ta*q.sx,13,1,1.1))-Math.max(0,q.ax-.17)*2.6;
// irregular blots: waist, flanks, inner legs, forearms; few on the chest
const blot=q=>{if(q.head)return-1;const n=.62*rag(q)+fb(q.x*4.4+3,q.y*2.9,q.z*4.4+3)+.22*ns(q.x*17,q.y*13,q.z*17),w=q.arm>=0?.36-.30*sm(.38,.62,q.arm)*(1-sm(.80,.92,q.arm)):q.leg>=0?.44-.66*sm(.55,-.7,q.ang)*sm(-2.7,-2.2,q.ang)*(1-sm(1.6,1.95,q.leg)):.38-.52*sm(.56,.34,q.y)*sm(.04,.15,q.ax);const v=q.fig==='venom';if(v&&(q.arm>.60||q.leg>1.25))return(n+.35*rag(q,1.3)-(q.arm>.60?.30+.5*sm(.88,1.0,q.arm):.30+.25*sm(1.8,2.0,q.leg)))*.10;return(n-w-(q.arm>.9||q.leg>1.9?1:0))*.10};
// Venom: darker yellow step on forearms, hands, shins and feet
const Y2=[hex('#c08f1e'),hex('#7e5a14'),hex('#eec85a'),.24],step=q=>q.fig==='venom'&&(q.arm>.55||q.leg>1.2)&&.9*rag(q,1.2)+.6*fb(q.x*5+8,q.y*4,q.z*5)>.20;
const D={fine:.4,more:q=>q.fig==='venom'&&(q.arm>.55||q.leg>1.2)?.30:0,claw:'#f0cf5a',edge:.006,eyes:null,
 base:q=>face(q)>0?K:hair(q)>0?Y:blot(q)>0?B:step(q)?Y2:Y,border:q=>q.head?face(q):hair(q)>-.01?9:blot(q),
 draw:(q,c)=>{const ln=(t,w)=>1-sm(w-.05,w+.05,Math.abs(fr(t)-.5));
  if(q.head){if(face(q)>0)return null;const w=q.ax-.040*(1+.4*Math.sin(q.hz*40)),t=q.u*20+1.2*ns(q.hz*9,q.hy*9,2);let r=w<0?mix(R[0],R[1],ln(t*1.7,.10)*.8):mix(c,INK,ln(t,.09));return[...mix(r,INK,soft(w,.005)),w<0?.35:.4]}
  const h=hair(q);if(h>.004){const f=q.sf*sm(.004,.05,h),a=q.ta-3.1416,w=Math.abs(a+.10*Math.sin(q.y*11))-.17,t=q.ta*7+.5*Math.sin(q.y*9)+.3*ns(q.ta*9,q.y*3,1);let r=w<0?mix(R[0],R[1],ln(t*2.3,.13)*.8):mix(mix(c,Y[1],ln(t*2.7+.3,.10)*.7*f),INK,ln(t,.10*f)*f);return[...mix(r,INK,(1-sm(.012,.026,Math.abs(w)))*sm(0,.05,h)),.4]}return null}};
const EY={venom:'M1.8 3.2L3.2 9.0L7.2 14.2L12.6 17.6L20.4 19.6L18.6 17.0L23.2 15.6L19.4 13.6L22.4 11.0L17.8 10.6L18.6 7.4L13.8 8.0L12.8 5.0L9.8 6.2L8.2 3.2L5.8 4.6Z',carnage:'M1.8 5.6L4.0 12.4L8.0 18.0L13.6 22.6L20.6 26.4L19.0 22.0L23.6 21.0L19.4 17.8L22.0 14.4L16.8 13.8L16.6 10.0L12.0 11.0L9.6 6.8L6.8 8.4L4.6 4.6Z'};
module.exports=(dir,size,fig='venom')=>T.run(fig,{...D,id:'scream',eyes:T.eyes(EY[fig],{rim:.004})},dir,size);
