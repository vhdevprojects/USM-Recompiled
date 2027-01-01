// Shirt and jeans of the ESU suit in full resolution: seal larger and redrawn, warm grey-beige shirt, charcoal jeans. Used by esu.js. Shirt: 677.3 old pixels per metre, mirrored when seen from the front.
'use strict';
const G={E:['4 0 0 0 0 6 4 6','0 3 3 3'],M:['0 6 0 0 2 3 4 0 4 6'],P:['0 6 0 0 4 0 4 3 0 3'],I:['2 0 2 6'],R:['0 6 0 0 4 0 4 3 0 3','2 3 4 6'],S:['4 0 0 0 0 3 4 3 4 6 0 6'],T:['0 0 4 0','2 0 2 6'],A:['0 6 0 2 2 0 4 2 4 6','0 4 4 4'],U:['0 0 0 6 4 6 4 0'],N:['0 6 0 0 4 6 4 0'],V:['0 0 2 6 4 0'],Y:['0 0 2 3 4 0','2 3 2 6'],W:['0 0 1 6 2 2 3 6 4 0'],O:['0 0 4 0 4 6 0 6 0 0'],K:['0 0 0 6','4 0 0 3 4 6'],1:['1 1 2 0 2 6'],8:['0 0 4 0 4 6 0 6 0 0','0 3 4 3'],6:['4 0 0 0 0 6 4 6 4 3 0 3'],3:['0 0 4 0 4 6 0 6','1 3 4 3']};
const S0=(x,y,a,b,c,d)=>{const X=c-a,Y=d-b,t=Math.max(0,Math.min(1,((x-a)*X+(y-b)*Y)/(X*X+Y*Y||1)));return Math.hypot(x-a-t*X,y-b-t*Y)};
const L=[];const add=(ch,f)=>{for(const s of G[ch]||[]){const v=s.split(' ').map(Number);for(let i=2;i<v.length;i+=2)L.push([...f(v[i-2],v[i-1]),...f(v[i],v[i+1])])}};
// text on a circle (radius r, middle angle a0) and straight
const arc=(t,r,h,a0,dir)=>[...t].forEach((c,i)=>{const w=h/6,step=6.0*w/r,m=(i-(t.length-1)/2)*step;add(c,(x,y)=>{const a=a0-dir*(m+(x-2)*w/r),R=r+dir*(3-y)*w;return[Math.cos(a)*R,Math.sin(a)*R]})}),str=(t,x0,y0,h)=>[...t].forEach((c,i)=>add(c,(x,y)=>[x0+(i-(t.length-1)/2)*h+(x-2)*h/6,y0+(3-y)*h/6]));
arc('EMPIRE STATE',.0800,.0150,Math.PI/2,1);arc('UNIVERSITY',.0800,.0150,-Math.PI/2,-1);str('NEW',-.0475,.004,.0085);str('YORK',.0475,.004,.0085);str('1863',0,-.0445,.0095);
const box=(x,y,a,b,w,h)=>Math.max(Math.abs(x-a)-w,Math.abs(y-b)-h);
const seal=(x,y)=>{const r=Math.hypot(x,y);if(r>.102)return 9;let d=Math.min(Math.abs(r-.0985)-.0017,Math.abs(r-.0635)-.0009+(Math.abs(y)<.016?1:0));for(const l of L)d=Math.min(d,S0(x,y,...l)-.00125);
 // hall with four columns, roof and steps
 d=Math.min(d,Math.max(y-.0465+.52*Math.abs(x),.0285-y),box(x,y,0,.0255,.0275,.0016),box(x,y,0,-.0215,.0290,.0018),box(x,y,0,-.0275,.0330,.0020));for(const q of[-.0195,-.0065,.0065,.0195])d=Math.min(d,box(x,y,q,.0018,.0037,.0205));
 // laurel at both sides
 for(let k=-3;k<4;k++){const a=k*.115,X=Math.cos(a)*.0800,Y=Math.sin(a)*.0800,u=Math.abs(x);d=Math.min(d,Math.hypot((u-X+.0035)/1.8,y-Y-.0015)-.0021,Math.hypot((u-X-.0035)/1.8,y-Y-.0015)-.0021)}return d};
module.exports=(im)=>{const S=im.w/1024,W=im.w,D=im.data;const bl=(o,k,a)=>{for(let i=0;i<3;i++)D[o+i]+=(k[i]-D[o+i])*a};
 const y1=Math.round(667*S);for(let j=0;j<im.h;j++)for(let i=0;i<W;i++){const o=(j*W+i)*4;if(j<y1){const t=Math.max(0,Math.min(1,(D[o]-66)/(112-66)));D[o]=39+36*t;D[o+1]=39+37*t;D[o+2]=43+40*t}else{const g=Math.max(0,Math.min(1,(199-D[o])/(199-137)));if(D[o]>D[o+1]+18&&D[o]>D[o+2]+30){D[o]=176;D[o+1]=164;D[o+2]=151}else{D[o]=176-64*g;D[o+1]=164-64*g;D[o+2]=151-62*g}
  const x=-(i/S-219.3)/677.3,y=(1037.1-j/S)/677.3-.350;if(Math.abs(x)<.104&&Math.abs(y)<.104){if(Math.hypot(x,y)<.103)bl(o,[176,164,151],1);const a=Math.max(0,Math.min(1,.5-seal(x,y)*677.3*S));bl(o,[142,38,34],a*.94)}}}};
