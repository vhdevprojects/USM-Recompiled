'use strict';
// Venom: Space Knight 1 (2015), Flash Thompson: dark blue armour, broad smooth white bands, forearm guards with chevrons, white palms, closed helmet with visor plates.
const T=require('./symb_lib.js'),{hex,V,sm,mix,INK}=T;
const N=[hex('#1d2444'),hex('#0b0e1c'),hex('#6474b0'),.06],W=[...hex('#eaedf3'),.62],L=[...INK,.4];
const S=V.shape({sym:true,scale:.01,res:900,fillM:['M0 86L2.4 85L4.6 80L3.6 76L5.6 71L5.4 65L3.4 61L8.6 56L10.4 47L8.8 34L5.2 24L4.6 20L1.6 26L0 26Z'],
 stroke:[['M3 77Q7 85 14 88Q21 89 24 91L26 98',[4,5.5,6.5,6.5]],['M4 73Q14 80 22 88Q32 94 46 93',[4,5.5,7,7]],['M5 67Q18 68 28 63Q38 59 50 62',[4,5.5,6.5,6.5]],['M4 61Q13 55 18 42Q23 26 25 6L26 -8',[4,5.5,6.5,7]]]});
const band=d=>d<0?W:d<.007?L:null;
const D={id:'space_knight',claw:'#e2e6ee',fine:.12,lines:.45,gleam:.7,base:q=>N,
 draw:q=>{if(q.head)return null;
  if(q.arm>=0){const a=q.arm,v=Math.abs(q.ang-1.57),r=band(Math.max(Math.abs(a-.14-.035*Math.cos(q.ang*2))-.026,-1));if(r)return r;
   // emblem on the upper arm
   const e=band(Math.max(Math.abs(a-.30)-.05,v*.12-.05*(1-Math.abs(a-.30)/.06)));if(a>.22&&a<.38&&e)return e;
   if(a>.55&&a<.94){const g=Math.min(a-.565-.05*Math.max(0,1-v),.93-a);if(g<0||q.ny>.35)return g>-.008&&g<0?L:null;const c=Math.abs((a-.62+v*.05)%.095-.0475);if(v<1.0)return c<.016?[...N[0],.2]:c<.021?L:W;return W}
   if(a>.96&&q.ny<-.25)return q.ny<-.33?W:L;return null}
  if(q.leg>=0){const l=q.leg,o=Math.abs(q.ang);if(l<.62){const w=.36*(1-sm(.15,.60,l)),d=(Math.abs(o-(q.nz>0?.55:2.55))-w)*.10;if(w>.02){const r=band(d);if(r)return r}}
   const kn=(Math.hypot(q.ang/1.05,(l-1)/.19)-1)*.12,kq=(Math.hypot(q.ang/.70,(l-1)/.125)-1)*.12,r=kq<0?(kq>-.007?L:null):band(kn);if(r)return r;const kr=(Math.hypot(q.ang/.62,(l-1)/.11)-1)*.12;const sh=band(Math.max(.10-Math.abs(Math.abs(o-2.0)-0)*.0-Math.min(1,1),Math.abs(o-2.15-.5*(l-1.75))-.16,1.62-l)*.3);return sh}
  return band(Math.min(T.strap(q,.186,.033),S(q.nz>-.05?q.s:q.sb,q.y)))}};
const f=T.half(['M1.8 5.4L5.0 10.6L10.6 15.2L18.0 18.6L26.0 20.0L23.6 14.6L18.6 10.2L11.6 6.8Z','M16.4 6.6L20.4 8.8L25.0 12.4L26.6 4.0L25.8 -1.6L23.6 -.6L19.6 2.4Z']);
module.exports=(dir,size)=>T.run('venom',{...D,mouth:c=>c.map((v,k)=>v*.10+[10,12,22][k]),eyes:(u,h)=>{const e=f(u,h);return e<0?[...hex('#f0f3f8'),1]:e<.006?[...INK,.5]:null}},dir,size);
