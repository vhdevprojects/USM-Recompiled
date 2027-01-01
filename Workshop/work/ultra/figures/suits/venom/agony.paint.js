'use strict';
// Agony (Leslie Gesneria), Venom: Lethal Protector 4 (1993): black face; split of magenta and pink after the Marvel Legends figure. Same painting for Venom and Carnage.
const T=require('./symb_lib.js'),{hex,ns,tip,fr,INK,sm,mix}=T;
const MA=[hex('#8e1a66'),hex('#3c0a30'),hex('#dc62b4'),.27],PI=[hex('#ee7fa8'),hex('#a83c70'),hex('#ffc2d6'),.42],PD=[hex('#c65685'),hex('#7d2650'),hex('#f59abb'),.36],K=[hex('#16131a'),hex('#0a090c'),hex('#5a3e5c'),.05];
const face=q=>!q.head?-1:Math.min(.260+.028*tip(q.u*28,9,2)-q.u,.200-.5*q.u*q.u+.028*tip(q.u*33,8,4)-q.hy);
const hair=q=>q.head||q.nz>-.05||q.arm>=0||q.leg>=0?-1:q.y-(.30-.44*tip(q.ta*q.sx,13,2,1.1))-Math.max(0,q.ax-.17)*2.2;
// pink: front of the body, forearms with hands, shins with feet; borders run out in flames
const pink=q=>q.head?-1:q.leg>=0?Math.min(1,(q.leg-(1.42-.42*tip(q.ang,7,3,1.3)))*.5):q.arm>=0?(q.arm-(.62-.34*tip(q.ang,7,1,1.3)))*.5:Math.min(.205+.075*tip(q.y*11,6.5,2,1.2)-q.s-Math.max(0,.18-q.y)*.75,.99-.10*tip(q.s*30,7,5)-q.y);
// darker step on forearms, hands, shins and feet, runs with the strands
const limb=q=>!q.head&&(q.arm>=0||q.leg>=0)&&pink(q)>0,step=q=>(.95*T.rag(q,1.3)+.55*T.fb(q.x*5+2,q.y*4,q.z*5)+.75*sm(.20,.02,pink(q))-.24)*.10;
const D={fine:.3,more:q=>limb(q)?.42:0,claw:'#f7a8c4',edge:.0065,base:q=>q.head?(face(q)>0?K:MA):limb(q)&&step(q)>0?PD:pink(q)>0?PI:MA,border:q=>q.head?face(q):hair(q)>-.03&&hair(q)<.03?hair(q):pink(q),
 draw:(q,c)=>{const ln=(t,w)=>1-sm(w-.05,w+.05,Math.abs(fr(t)-.5));if(q.head){if(face(q)>0)return null;return[...mix(c,INK,/* front to back, so they do not meet in a star */ln(q.ax*46+.9*ns(q.hz*7,q.hy*7,2),.09)*sm(.30,.24,q.ax)),.4]}
  const h=hair(q);if(h>.004){const f=q.sf*sm(.004,.05,h),t=q.ta*7+.5*Math.sin(q.y*9)+.3*ns(q.ta*9,q.y*3,1);return[...mix(mix(c,hex('#d052a4'),ln(t*2.7+.3,.10)*.7*f),INK,ln(t,.10*f)*f),.4]}return null}};
const EY={venom:'M2.2 3.0L4.4 8.4L8.6 12.6L14.6 16.4L22.8 19.4L20.0 16.2L24.0 15.0L19.4 13.0L21.6 11.0L16.8 10.6L16.4 8.4L12.4 8.8L10.6 5.8L7.4 6.2Z',carnage:'M2.2 4.6L5.0 12.0L9.6 17.6L15.4 22.2L23.0 26.2L20.2 21.8L24.4 20.6L19.4 17.6L21.6 14.8L16.4 14.2L15.6 11.2L11.6 11.8L9.4 7.8L6.6 8.6Z'};
module.exports=(dir,size,fig='venom')=>T.run(fig,{...D,id:'agony',eyes:T.eyes(EY[fig],{rim:.004})},dir,size);
