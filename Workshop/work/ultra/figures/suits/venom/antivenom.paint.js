'use strict';
// Anti-Venom (Eddie Brock), Amazing Spider-Man 569 (2008): white, spider with thick legs round shoulders, ribs and thighs, black arm bands, white hands and feet, glowing orange eyes in a black face.
const T=require('./symb_lib.js'),{hex,V,tip,sm,fb}=T;
const Wh=[hex('#d8e0ee'),hex('#7d8db2'),hex('#ffffff'),.48],K=[hex('#15151b'),hex('#09090c'),hex('#5c6478'),.05];
const spider=(up)=>V.shape({sym:true,scale:.01,res:900,fillM:['M0 86L2.6 85L4.4 80L3.4 76L6 72L6.6 65L4.6 60L7 53L7.4 44L5 32L2.4 22L0 '+(up?16:12)+'Z'],
 stroke:[['M3 74L8 82L16 87L24 89L26 97',[4.5,6,6.5,6.5,6.5]],['M4 71L14 77L24 87L34 91L46 90',[4.5,6,7,6,4]],['M5 66L16 66L27 62L38 65L48 63',[4.5,6,6.5,5.5,4]],['M4 61L12 54L19 42L24 26L27 8L28 -6',[4.5,6,7,7,7,6]]]});
const F=spider(0),B=spider(1);
const face=q=>!q.head?-1:Math.min(.265+.035*tip(q.u*30,8,2)-q.u,.196-.9*q.u*q.u+.035*tip(q.u*36,8,3)-q.hy);
const black=q=>{if(q.head)return face(q);if(q.arm>=0){const b=.085-Math.abs(q.arm-.30-.02*Math.sin(q.ang*3))+.035*tip(q.ang,9,1);return Math.max(b*.6,q.arm<.16?-(q.nz>-.05?F(q.s,q.y):B(q.sb,q.y)):-1)}
 if(q.leg>=0){const c=q.nz>0?.55:2.55,w=.42*(1-sm(.30,.78,q.leg+.06*Math.sin(q.ang*9)));return(w-.05-Math.abs(Math.abs(q.ang)-c))*.10}return Math.max(-(q.nz>-.05?F(q.s,q.y):B(q.sb,q.y)),-T.strap(q,.185,.032))};
const D={id:'antivenom',claw:'#cfd5df',edge:.002,lines:.6,fine:.16,base:q=>black(q)>0?K:Wh,border:q=>q.head?9:black(q)};
const f=T.half(['M4.6 6.2Q8.0 12.2 18.6 15.2Q17.4 8.6 10.6 5.8Q7.4 4.8 4.6 6.2Z']);
module.exports=(dir,size)=>T.run('venom',{...D,eyes:(u,h)=>{const e=f(u,h);return e<0?[...T.mix(hex('#ff5a1e'),hex('#ffd27a'),sm(-.004,-.026,e)),1]:e<.02?[...T.mix(hex('#8a1c0a'),[10,8,10],sm(0,.02,e)),.5]:null}},dir,size);
