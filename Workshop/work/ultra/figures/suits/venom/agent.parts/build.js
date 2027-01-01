'use strict';
// Agent Venom (Flash Thompson, 2011): smooth closed black mask, narrow white frame round a dark lens, seam from the temple to the jaw. References: refs/pics/C/venom_agent_1.jpg, _2.jpg, _3.jpg
const mask=require('../_mask.js'),{gs,ss}=mask,{V}=require('../../../../../suitart/kernel/paint.js');
const S=d=>V.shape({sym:true,scale:.01,res:1100,fill:[d]}),FR=S('M2.0 130.5C4.2 130.2 8.6 131.6 13.0 135.6C17.0 139.4 19.6 146.0 20.6 154.0C15.6 151.6 10.6 148.0 7.4 143.2C4.8 139.4 3.0 135.0 2.0 130.5Z'),LE=S('M4.6 132.8C7.8 133.0 10.6 134.4 13.0 137.2C16.0 140.6 17.6 145.0 18.4 149.6C14.6 147.6 11.2 144.8 8.8 141.6C6.8 138.8 5.4 136.0 4.6 132.8Z');
const line=(d,w)=>Math.abs(d)<w;
mask(__dirname,{relief:(x,y)=>.010*gs(x,.030)*gs(y-1.30,.075)-.010*gs(x-.095,.055)*gs(y-1.42,.055)+.006*gs(x,.05)*gs(y-1.13,.03),
 paint:({s,y,back})=>{/* cool blue black, low alpha = much ink: neutral grey turned brown in the warm sun of the game */const K=[19,24,39,84],INK=[6,7,11,40];if(back)return line(s,.0022)&&y>1.25?INK:K;
  const f=FR(s,y),e=LE(s,y);if(e<0)return y>1.44+.25*(s-.12)&&e<-.004?[92,102,120,230]:[38,42,52,200];if(e<.0025)return INK;if(f<0)return[240,242,247,250];if(f<.005)return INK;
  const seam=s-(.205-.02*ss(1.50,1.62,y)-.035*ss(1.40,1.20,y));if(line(seam,.0022*ss(1.585,1.55,y)*ss(1.13,1.17,y)))return INK;
  // broad drawn shine as on the smooth mask of the reference: forehead beside the middle, cheek
  const leaf=(u,v,w,l)=>Math.abs(v)<l&&Math.abs(u)<w*Math.sqrt(1-(v/l)*(v/l));if(leaf(s-.072-.18*(y-1.56),y-1.565,.013,.062)||leaf(s-.118-.45*(y-1.25),y-1.25,.010,.062))return[56,68,98,170];return K}});
