'use strict';
// Dark Carnage, Absolute Carnage 1 (2019), Stegman: dark red under a dense black crackle, black face with small slanted spiked eyes and the white Knull spiral between them, bone spine on the back. The bone spider on the chest is kept from the earlier version (not clear in the references).
const T=require('../venom/symb_lib.js'),{hex,fb,tip,sm,net,V,INK,fr,mix}=T;
const R=[hex('#a81c25'),hex('#43090f'),hex('#f06252'),.26],K=[hex('#131014'),hex('#070608'),hex('#5a4048'),.05],B=[hex('#e6d8ae'),hex('#8f7c50'),hex('#fff6da'),.5];
const face=q=>q.fz<0?-1:Math.min(.255+.03*tip(q.u*30,8,2)-q.u,.300-.55*q.u+.03*tip(q.u*30,8,3)-q.hy);
const em=V.shape({sym:true,scale:.01,res:900,fillM:['M0 80L2 78L3.4 73L2.6 69L4.8 64L3.4 58L4.6 50L2.6 40L0 30Z'],stroke:[['M2 72L8 78L13 86L18 90',[2.2,2.8,2.2,.8]],['M3 68L11 71L19 78L27 78',[2.2,2.8,2.2,.8]],['M3 63L12 62L19 54L24 44',[2.2,2.8,2.2,.8]],['M3 58L9 53L13 42L14 28',[2.2,2.8,2.2,.8]]]});
const bone=q=>q.head||q.arm>=0||q.leg>=0?-1:q.nz>-.05?-em(q.s,q.y):Math.max(-1,Math.min(.024+.014*Math.abs(fr(q.y*11)-.5)*2-q.ax,.030-Math.abs(fr(q.y*11)-.5)*-.09-.034));
const black=q=>{if(q.head)return Math.max(face(q),.0065-net(q,13,4));const w=.0062+.0045*fb(q.x*6,q.y*5,q.z*6);return Math.max(w-net(q,11,2),w*.55-net(q,21,7))};
const D={id:'darkcarnage',claw:'#1a1216',edge:.0022,fine:.3,base:q=>bone(q)>0?B:bone(q)>-.010?K:black(q)>0?K:R,border:q=>bone(q)>-.012?9:black(q)};
const f=T.half(['M6.4 7.4L8.6 11.8L12.6 15.2L17.2 17.6L22.8 20.0L20.4 16.6L24.0 16.0L19.8 13.8L22.2 11.6L16.8 11.2L11.6 8.8Z']);
module.exports=(dir,size)=>T.run('carnage',{...D,eyes:(u,h,q)=>{const x=q.x,y=h-.205,r=Math.hypot(x,y),a=Math.atan2(y,x);if(r<.047)return Math.abs(fr(r/.0185-a/6.283)-.5)<.22?[...hex('#eee9dc'),1]:[...INK,.5];
 const e=f(u,h);return e<0?[...mix(hex('#f2ead2'),hex('#b3a684'),sm(.12,.25,h)),1]:e<.006?[...INK,.5]:null}},dir,size);
