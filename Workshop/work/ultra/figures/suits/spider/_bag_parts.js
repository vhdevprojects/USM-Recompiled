// Paper bag of the Bag-Man suit: crumpled brown paper, eyes drawn with a thin uneven pen line, ragged holes. Used by bag_man.js. Units: old pixels (1024 wide), middle of the front at 256.
'use strict';
const V=require('../../suitart/kernel/vec.js'),leaf=V.shape({res:900,pad:12,fill:[V.smooth('M72 -278L122 -296L178 -334L240 -402L206 -444L154 -464L106 -438L80 -376Z',[0,3])]});
const h=(i,j,k)=>{const v=Math.sin(i*127.1+j*311.7+k*74.7)*43758.5453;return v-Math.floor(v)},no=(x,y)=>{const i=Math.floor(x),j=Math.floor(y),f=x-i,g=y-j,a=f*f*(3-2*f),b=g*g*(3-2*g);return(h(i,j,1)*(1-a)+h(i+1,j,1)*a)*(1-b)+(h(i,j+1,1)*(1-a)+h(i+1,j+1,1)*a)*b};
// crumpled facets: every cell is a small tilted plane with its own tone; cells repeat after 1024
const cell=(x,y,s)=>{const X=x/s,Y=y/s,i=Math.floor(X),j=Math.floor(Y),n=Math.round(1024/s);let a=9,b=9,t=0;for(let p=-1;p<2;p++)for(let q=-1;q<2;q++){const u=((i+p)%n+n)%n,v=j+q,d=Math.hypot(i+p+h(u,v,2)-X,j+q+h(u,v,3)-Y);if(d<a){b=a;a=d;t=h(u,v,4)}else if(d<b)b=d}return[t,(b-a)*s]};
module.exports=im=>{const S=im.w/1024,W=im.w,P=im.data;for(let j=0;j<im.h;j++){const y=(j+.5)/S;for(let i=0;i<W;i++){const x=(i+.5)/S,o=(j*W+i)*4;let k=[172,142,92];const mix=(c,a)=>{a=Math.max(0,Math.min(1,a));for(let q=0;q<3;q++)k[q]+=(c[q]-k[q])*a},A=d=>.5-d*S;
  const[t,e]=cell(x+22*no(x/60,y/60),y+22*no(x/60+9,y/60),1024/9);mix(t<.33?[150,120,74]:t>.72?[190,161,110]:k,.8);mix([128,101,62],A(Math.abs(e)-1.2)*.75);mix([200,172,122],A(Math.abs(e-3.0)-.9)*.6);
  if(no(x/26,y/26)>.78)mix([146,116,70],.35);
  for(const q of[58,630])mix([104,80,48],A(Math.abs(y-q)-1.8));mix([104,80,48],A(Math.abs(x-767)-1.8));
  if(x<512&&y>240&&y<500){const u=256-Math.abs(x-256),d=leaf(u,-y),w=4.6+2.4*(no(x/22,y/22)-.3);mix([34,26,20],A(Math.abs(d)-w)*(no(x/3,y/3)>.12?1:.7));const a=Math.atan2(y-372,u-154),r=Math.hypot(u-154,(y-372)*.96)-33-8*(no(a*3.2+20,x>256?7:3)-.5)-5*(no(a*9+40,x>256?5:2)-.5);mix([206,178,128],A(r-4.5)*.9);mix([92,68,40],A(r-1.6));mix([13,11,10],A(r))}
  P[o]=k[0];P[o+1]=k[1];P[o+2]=k[2]}}};
