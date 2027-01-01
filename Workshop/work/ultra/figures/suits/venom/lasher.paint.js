'use strict';
// Lasher (Ramon Hernandez), Venom: Lethal Protector 4 (1993): black green, mint on chest and shoulders broken by dark blots, eyes drawn down along the cheeks. Same painting for Venom and Carnage.
const T=require('./symb_lib.js'),{hex,fb,ns,tip,sm,rag}=T;
const DK=[hex('#173a2c'),hex('#081610'),hex('#4f9a78'),.12],MI=[hex('#58d69c'),hex('#1f7a58'),hex('#b8f8d8'),.36],B=[hex('#0f1613'),hex('#080b0a'),hex('#3c6a56'),.04];
const holes=q=>(.5*rag(q)+fb(q.x*5.4+1,q.y*4.6,q.z*5.4+1)+.45*ns(q.x*16,q.y*14,q.z*16)-.24)*.09;
const mint=q=>{if(q.head){const top=Math.min(q.u-(.055+.02*tip(q.hy*40,6,1)),.225-.03*tip(q.u*30,6,2)-q.hy,.34-q.u);return top}
 let d=q.leg>=0?-1:q.arm>=0?(true?.20+.16*tip(q.ang,6,2,1.2)-q.arm:-.2):q.nz>-.1||q.ax>.19&&q.y>.66?Math.min((q.y>.66?.62:.30)+.05*tip(q.y*20,6,2)-q.s,(q.y-.44+.12*tip(q.s*24,6,4))*.8):-1;return Math.min(d,-holes(q))};
const D={claw:'#13241c',edge:.0055,more:.05,base:q=>q.head&&q.ax<.055&&q.hy<.20&&q.hz>0?B:mint(q)>0?MI:DK,border:mint};
const EY={venom:'M2.2 1.0L4.0 9.8L8.0 15.0L14.0 18.4L22.0 19.8L26.4 17.0L28.6 10.6L28.2 3.4Q22.8 .6 16.4 2.6Q8.6 4.6 2.2 1.0Z',carnage:'M2.0 2.6L4.4 12.8L8.6 19.2L14.6 23.6L22.0 25.6L27.4 22.0L29.8 14.0L28.8 9.0Q23.0 5.4 16.0 6.4Q8.6 7.0 2.0 2.6Z'};
module.exports=(dir,size,fig='venom')=>T.run(fig,{...D,id:'lasher',eyes:T.eyes(EY[fig],{rim:.007})},dir,size);
