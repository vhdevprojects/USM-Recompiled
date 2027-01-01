'use strict';
// Red Goblin (Norman Osborn), Amazing Spider-Man 799 (2018): red goblin face, white brow areas over yellow slit eyes, black crest with red core, black chest, belly, forearms and shins with ragged borders.
const T=require('../venom/symb_lib.js'),{hex,ns,fb,tip,sm,mix,INK,rag}=T;
const R=[hex('#d3202a'),hex('#5c0a14'),hex('#ff7a62'),.26],K=[hex('#17151b'),hex('#09080b'),hex('#5c5a70'),.05];
const crest=q=>q.hz<-.12?-.2:Math.min((q.hy<.06?-.1:.016+.62*Math.max(0,q.hy-.10))-q.ax+.012*tip(q.hy*50,6,1),.3);
const black=q=>{if(q.head){const e=Math.max(.014-brow(q.u,q.hy),.026-yel(q.u,q.hy));return q.fz>0?Math.max(crest(q),e):crest(q)}
 const g=.16*rag(q,2.1);if(q.arm>=0)return(q.arm-(.60-.36*tip(q.ang,8,2,1.3)-g))*.5;
 if(q.leg>=0)return Math.max((q.leg-(1.34-.46*tip(q.ang,8,4,1.3)-g))*.5,q.leg<.9?(-.55-q.ang-.5*sm(.2,.9,q.leg)-(q.ang<-2.4?9:0)+.3*tip(q.leg*20,6,3))*.10:-1);
 return q.nz>-.05?.35*g+Math.min(Math.abs(q.y-.50-.05*Math.cos(q.s*14))-.010,(q.y>.52?.30:.15+.15*sm(.40,.52,q.y))+.05*tip(q.y*22,6.3,2)-q.s,.90+.13*tip(q.s*30,5,3)-q.y-.25*q.s-.25*g):-1};
const brow=T.half(['M8.4 17.6L11.4 20.8L15.8 23.8L22.8 26.8L20.4 23.2L25.2 22.4L20.8 19.8L23.8 17.2L18.8 17.0L13.6 17.0Z']),yel=T.half(['M3.4 6.4Q8.2 14.2 19.4 14.2Q17.4 6.2 10.4 4.4Q6.2 4.0 3.4 6.4Z']);
const D={id:'redgoblin',claw:'#1a181d',edge:.0055,base:q=>q.head&&crest(q)>.034&&q.hy>.17?R:black(q)>0?K:R,border:q=>q.head&&crest(q)>.02&&q.hy>.165?Math.min(crest(q)-.034,q.hy-.17):black(q),
 draw:q=>{if(!q.head||q.fz<0)return null;// folds beside the nose and on the cheeks
  const h=q.hy,u=q.u,g=(d,w)=>Math.abs(d)<w;if(h<.055&&h>-.02&&g(u-.030-.5*Math.max(0,.03-h),.0045))return[...INK,.4];for(const k of[0,1,2])if(u>.05+.015*k&&u<.23-.02*k&&g(h-(.028-.026*k)+.45*(u-.05)*(u-.05)*6-.10*(u-.05),.0042*(1-Math.abs(u-.14)*5)))return[...INK,.4];return null}};
module.exports=(dir,size)=>T.run('carnage',{...D,mouth:c=>c[0]>110?[c[0]*1.05,c[1]*.86,c[2]*.42]:c,eyes:(u,h)=>{const b=brow(u,h),y=yel(u,h);if(b<0)return[...mix(hex('#f6f7fa'),hex('#b4bccb'),sm(.20,.28,h)),1];
  if(y<0){const p=Math.abs(u-.112)-.0085*Math.sqrt(Math.max(0,1-Math.pow((h-.090)/.044,2)));return p<0?[...INK,.5]:[...mix(hex('#ffd21e'),hex('#e07a10'),sm(.03,.002,p)*.0+sm(-.014,-.002,y)),1]}return b<.006||y<.016?[...INK,.5]:null}},dir,size);
