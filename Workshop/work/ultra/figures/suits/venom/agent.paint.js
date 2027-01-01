'use strict';
// Agent Venom (Flash Thompson), Venom 1 (2011): smooth black mask, white eye frame with a dark lens, broad angular spider, vest, shoulder pads with white edge, white thigh stripes.
const T=require('./symb_lib.js'),{hex,V,fr,sm,mix,INK}=T;
const K=[hex('#1b1c22'),hex('#0a0a0d'),hex('#5c667e'),.05],G=[hex('#454b58'),hex('#20232b'),hex('#8a94aa'),.25],G2=[hex('#6b7382'),hex('#353a45'),hex('#a8b2c6'),.35],W=[...hex('#eceff4'),.62],L=[...INK,.4];
const sp=o=>V.shape({sym:true,scale:.01,res:900,fillM:['M0 82L2.4 81L3.6 77L2.4 73.5L5 69L5.4 61L3 57L6.6 54L8.4 48L7.2 41.5L3.4 38L0 37Z'],
 stroke:[['M3 74L9.5 86L18 82L25 96',[3,4.6,4.2,1.6]],['M4 70L14 76L22 70L33 80',[3,4.6,4.2,1.6]],['M4.5 65L14 64L20 54L31 58',[3,4.6,4.2,1.6]],['M4 60L11 53L15.5 38L17 22',[3,4.4,4,1.2]]]});
const F=sp(),E=(q,w=.006)=>{const e=F(q.nz>-.05?q.s:q.sb,q.y);return e<0?W:e<w?L:null};
const box=(q,x,y,w,h)=>Math.max(Math.abs(q.s-x)-w,Math.abs(q.y-y)-h);
const D={id:'agent',claw:'#30343e',fine:.12,lines:.55,gleam:.6,
 base:q=>{if(q.head)return K;if(q.arm>=0)return q.arm<.27?G:q.arm>.60&&q.arm<.95?G:K;if(q.leg>=0)return q.leg>1.28&&q.leg<1.92?G:K;return q.ax>.20+.05*Math.sin(q.y*9)&&q.y>.70||q.nz<-.05&&q.y>.2&&q.y<.93||q.nz>-.05&&(q.s>.30&&q.y>.12&&q.y<.80)?G:K},
 draw:q=>{if(q.head)return null;
  if(q.arm>=0){const a=q.arm;if(a<.27){const e=.27-a;if(e<.010)return L;if(e<.040)return W;if(e<.050)return L;const s=fr((a+.02*Math.cos(q.ang))*11);return s<.07?L:null}
   if(a>.60&&a<.95){if(a<.612||a>.938)return L;const s=fr((a-.60)*8.6);if(s<.08)return L;return Math.abs(q.ang-1.57)<.45&&s>.2&&s<.88?[...G2[0],.35]:Math.abs(Math.abs(q.ang-1.57)-.45)<.05?L:null}return null}
  if(q.leg>=0){const l=q.leg,o=Math.abs(q.ang);const st=Math.abs(o-1.55-.12*Math.sin(l*3))-.17*(1-.5*l);if(l<.88&&st<.045){return st<0?W:L}
   if(l>.42&&l<.50){return l<.428||l>.492?L:[...G2[0],.35]}
   const kn=Math.hypot(q.ang/1.15,(l-1)/.17)-1;if(kn<0)return kn>-.09?L:kn>-.22?W:[...G2[0],.35];
   if(l>1.28&&l<1.92){if(l<1.292||l>1.908)return L;const s=fr((l-1.28)*4.7);if(s<.045)return L;return o<.5&&s>.12&&s<.92?[...G2[0],.35]:Math.abs(o-.5)<.05?L:null}return null}
  // belt with pouches
  const b=Math.abs(q.y-.045);if(b<.060){if(b>.052)return L;const c=fr(q.s*8.2);if(q.s<.045)return q.s>.037?L:[...G2[0],.4];return c<.07?L:c>.16&&c<.92&&b<.045?(q.y>.058&&q.y<.064?L:[...G2[0],.3]):null}
  const m=q.nz>-.05||q.s>.0?E(q):null;if(m)return m;
  if(q.nz>-.05&&q.s>.30&&q.y>.12&&q.y<.80){if(q.s<.308||q.y>.79)return L;const s=fr(q.y*12);return s<.09?L:null}
  if(q.nz<-.05&&q.y>.2&&q.y<.93){if(q.y>.92||q.y<.21)return L;const s=fr(q.y*9);return s<.06?L:null}
  if(q.y>.93&&q.y<1.02&&q.ax<.22){return q.y<.938?L:[...G[0],.3]}return null}};
const f=T.half(['M1.8 4.8L4.4 9.8L9.8 14.6L17.0 18.2L25.6 20.2L22.4 14.2L17.2 9.2L10.2 5.6Z']);
module.exports=(dir,size)=>T.run('venom',{...D,mouth:c=>c.map(v=>v*.10+8),eyes:(u,h)=>{const e=f(u,h);if(e<-.019)return[...mix(hex('#8d97a8'),hex('#23262e'),sm(.06,.15,h+u*.15)),.9];if(e<-.0155)return[...INK,.5];if(e<0)return[...hex('#f2f4f8'),1];return e<.006?[...INK,.5]:null}},dir,size);
