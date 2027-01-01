'use strict';
// Riot (Trevor Cole), Venom: Lethal Protector 4 (1993): steel blue grey with heavy black shadows, black face, large ragged eyes. Same painting for Venom and Carnage.
const T=require('./symb_lib.js'),{hex,fb,ns,tip,sm,rag}=T;
const G=[hex('#737f92'),hex('#29303b'),hex('#c7d3e5'),.22],K=[hex('#14161c'),hex('#08090c'),hex('#5a6a88'),.05];
const dark=q=>{if(q.head)return q.fz<0?-1:Math.min(.262+.03*tip(q.u*30,8,2)-q.u,.205-.6*q.u*q.u+.03*tip(q.u*34,8,3)-q.hy);
 const n=.9*rag(q)+.7*fb(q.x*3.4+6,q.y*2.4,q.z*3.4),w=q.arm>=0?.34-.30*sm(-.3,-.95,Math.sin(q.ang))+(q.arm>.88?.5:0):q.leg>=0?.30-.55*sm(.5,-.8,q.ang)*sm(-2.8,-2.2,q.ang)+(q.leg>1.85?.5:0):.42-.62*sm(.07,.19,q.ax)*sm(.75,.45,q.y);return(n-w)*.10};
const D={claw:'#20232b',edge:.004,fine:.5,base:q=>dark(q)>0?K:G,border:dark};
const EY={venom:'M1.8 3.4L3.6 9.4L7.4 14.4L13.0 18.2L20.4 20.6L27.0 22.0L23.4 18.0L26.4 15.4L21.8 13.8L23.8 10.4L18.6 10.0L18.0 6.6L13.4 7.4L9.6 4.2Z',carnage:'M1.8 5.8L4.4 12.6L8.8 18.6L14.6 23.4L21.0 26.8L25.0 28.0L21.8 23.6L25.0 21.0L20.4 18.4L22.4 14.8L17.0 14.2L16.0 10.4L11.8 11.2L8.0 6.8Z'};
module.exports=(dir,size,fig='venom')=>T.run(fig,{...D,id:'riot',eyes:T.eyes(EY[fig],{rim:.005})},dir,size);
