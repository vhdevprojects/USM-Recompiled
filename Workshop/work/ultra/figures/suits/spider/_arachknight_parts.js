// Hood and cape of the arachknight: small clean scales, red mark at the edge of the hood. Used by arachknight.js. Units: old pixels (1024 wide), hood 357 per metre.
'use strict';
const poly=P=>(x,y)=>{let d=1e9,s=1;for(let i=0,j=P.length-1;i<P.length;j=i++){const a=P[i],b=P[j],X=b[0]-a[0],Y=b[1]-a[1],t=Math.max(0,Math.min(1,((x-a[0])*X+(y-a[1])*Y)/(X*X+Y*Y)));d=Math.min(d,Math.hypot(x-a[0]-X*t,y-a[1]-Y*t));if((a[1]>y)!==(b[1]>y)&&x<(b[0]-a[0])*(y-a[1])/(b[1]-a[1])+a[0])s=-s}return s*d};
const mark=poly([[53.5,738],[48.5,737],[42.5,717],[48.5,715.5]]);
module.exports=im=>{const S=im.w/1024,W=im.w,P=im.data,bl=(o,k,a)=>{if(a>0)for(let i=0;i<3;i++)P[o+i]+=(k[i]-P[o+i])*Math.min(1,a)},A=d=>.5-d*S;
 for(let j=0;j<im.h;j++){const y=(j+.5)/S;if(!(y>245&&y<315||y>705&&y<860.5))continue;for(let i=0;i<W;i++){const x=(i+.5)/S,o=(j*W+i)*4,w=4,h=3.4,r=Math.floor(y/h);let m=9;// overlapping round scales
  for(const k of[r-1,r]){const u=x/w-(k&1)*.5,c=(u-Math.round(u))*w,q=Math.hypot(c*.95,y-k*h)-3.5;if(q<=0||k===r)m=Math.min(m,Math.abs(q))}
  P[o]=206;P[o+1]=207;P[o+2]=214;bl(o,[146,150,162],Math.min(.8,A(m-.32)));if(y>705&&x<200){const d=mark(x,y);bl(o,[22,20,26],A(d-1.1));bl(o,[186,34,44],A(d))}}}};
