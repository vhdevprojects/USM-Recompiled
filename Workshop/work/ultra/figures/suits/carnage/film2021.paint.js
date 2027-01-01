'use strict';
// Carnage, Let There Be Carnage (2021 film): raw red fibres with deep black gaps, black middle of the face and jaw, long ragged cream eyes in torn skin, amber teeth.
const T=require('../venom/symb_lib.js'),{hex,fb,ns,tip,sm,mix,rag,INK}=T;
const R=[hex('#a8221f'),hex('#3c080a'),hex('#f0785a'),.24],K=[hex('#140c0d'),hex('#080506'),hex('#5e3a34'),.05];
const face=q=>q.fz<0?-1:Math.min(.225-.35*q.hy+.05*tip(q.hy*40,8,2)-q.u,.215-.9*q.u+.05*tip(q.u*30,8,3)-q.hy);
const gap=q=>q.head?face(q):(1.25*rag(q,3.0)+.45*fb(q.x*5+9,q.y*3,q.z*5)-.20-(q.arm<0&&q.leg<.35?1.4*sm(.14,.06,q.ax)*sm(.62,.46,q.y):0))*.09; // no round gap on belly and lower back
const D={id:'film2021',claw:'#7a1a18',edge:.002,fine:.45,lines:1,gleam:.9,base:q=>gap(q)>0?K:R,border:gap};
const f=T.half(['M4.4 7.0L6.6 12.2L10.8 17.0L16.4 21.4L22.0 25.0L26.0 28.4L24.8 23.4L26.6 20.4L22.8 18.4L24.0 14.6L18.8 14.8L17.6 11.4L12.6 11.6L8.6 7.8Z']);
module.exports=(dir,size)=>T.run('carnage',{...D,mouth:c=>c[0]>110?[c[0]*1.0,c[1]*.80,c[2]*.45]:c,eyes:(u,h)=>{const e=f(u,h);return e<0?[...mix(hex('#efe3c4'),hex('#a08a66'),sm(-.014,-.001,e)),1]:e<.010+.007*tip(u*50+h*40,6,1)?[...INK,.5]:e<.017?[...hex('#5e1614'),.4]:null}},dir,size);
