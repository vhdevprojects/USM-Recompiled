'use strict';
// Toxin worn by Eddie Brock (2011 on, Marvel Legends figure): red head, chest and shoulders that run in long strands into black at waist and elbows; broad black patch round the eyes. Same painting for Venom and Carnage.
const T=require('./symb_lib.js'),{hex,ns,tip,sm,mix,rag}=T;
const R=[hex('#cc2529'),hex('#5e0d14'),hex('#ff7a66'),.27],K=[hex('#17181f'),hex('#08080b'),hex('#66728c'),.05];
const L=q=>q.head?1:q.leg>=0?-1:q.arm>=0?.50+.20*tip(q.ang,8,2,1.4)+.20*rag(q,2.2)-q.arm:q.y-(.50-.30*tip(q.ta*q.sx,15,3,1.5)-.22*rag(q,2.2));
const ey={venom:'M2.0 3.8L4.0 9.4L8.2 13.8L14.0 17.0L22.8 20.2L20.4 16.6L24.0 14.8L19.6 12.8L21.6 9.8L16.6 9.6L14.4 6.4L9.6 6.4L6.4 3.8Z',carnage:'M2.0 6.2L4.6 12.2L9.2 17.6L15.0 22.0L22.4 26.0L20.2 21.6L24.0 20.0L19.6 17.4L21.4 14.0L16.4 13.6L14.4 9.6L10.0 10.2L6.6 5.8Z'};
const D={claw:'#23252d',edge:.0001,fine:.55,base:q=>{const l=L(q),t=sm(-.05,.05,l);/* soft change, no hard border */return R.map((x,i)=>typeof x==='number'?K[i]+(x-K[i])*t:mix(K[i],x,t))}};
module.exports=(dir,size,fig='venom')=>{const f=T.half([ey[fig]]);return T.run(fig,{...D,id:'toxin',eyes:(u,h)=>{const e=f(u,h);return e<0?[...mix(hex('#f1ecd8'),hex('#b9b49c'),sm(.12,.27,h*.9+u*.25)),1]:e<.022+.014*tip(u*40+h*30,6,2)?[...hex('#101014'),.5]:null}},dir,size)};
