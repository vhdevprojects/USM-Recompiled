// Shoulder and eye device of the cyborg suit: overlapping pointed steel plates, larger green lens in a steel ring. Used by cyborg.js. Units: old pixels (1024 wide), 736 per metre.
'use strict';
module.exports=(im,hard)=>{const S=im.w/1024,W=im.w,P=im.data,bl=(o,k,a)=>{if(a>0)for(let i=0;i<3;i++)P[o+i]+=(k[i]-P[o+i])*Math.min(1,a)},A=d=>.5-d*S;
 for(let j=0;j<im.h;j++){const y=(j+.5)/S;for(let i=0;i<W;i++){const x=(i+.5)/S,o=(j*W+i)*4,m=x%512;
  if(y<110.5){// plates run outwards (small x) and upwards, lower edge with a point
   const q=y-.21*(112-m)+9*Math.abs(((m/46)%1)-.5),t=((q/27)%1+1)%1,d=t*27;bl(o,t<.30?[196,204,216]:t>.72?[104,111,126]:[150,158,172],1);bl(o,[238,243,250],A(Math.abs(d-3.2)-1.1));bl(o,[16,17,22],A(Math.min(d,27-d)-1.0));if(hard)hard(i,j,'metal')}
  else if(y>533&&y<585&&x<60){const r=Math.hypot(x-31,y-559);bl(o,[128,136,150],A(r-21.5));bl(o,[20,22,27],A(Math.abs(r-21.5)-.9));bl(o,[22,26,28],A(r-18));bl(o,[30,150,78],A(r-16));bl(o,[86,240,140],A(r-12));bl(o,[226,255,236],A(Math.hypot(x-27,(y-555)*1.2)-4.6))}
  else if(y>111&&y<460){// black segments with bright grooves
   if(P[o]>104)bl(o,[150,158,172],.55);else{P[o]=44;P[o+1]=46;P[o+2]=54}}}}};
