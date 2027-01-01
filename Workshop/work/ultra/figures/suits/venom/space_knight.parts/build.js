'use strict';
// Venom: Space Knight (2015): helmet with a heavy brow, white cheek band with a hook below the eye, yellow eye slit, ribbed face plate with a raised middle ridge. References: refs/pics/C/venom_space_knight_1.jpg, _2.jpg, _4.jpg
const mask=require('../_mask.js'),{gs,ss}=mask,{V}=require('../../../../../suitart/kernel/paint.js');
const S=d=>V.shape({sym:true,scale:.01,res:1100,fill:[d]}),
 BAND=S('M22.6 149.6L18.6 148.0L17.4 142.0L12.6 140.2L10.8 142.8L6.6 143.6L7.6 138.6L12.6 135.2L16.6 135.8L15.8 129.0L12.6 121.6L7.8 114.6L12.6 118.0L17.8 124.6L20.6 131.4L22.6 139.6Z'),
 EYE=S('M6.2 145.4L16.6 147.6L14.4 143.8L11.4 142.9L8.0 144.2Z');
const line=(d,w)=>Math.abs(d)<w,brow=x=>1.482-.35*x*x-.012*gs(x,.03);
mask(__dirname,{relief:(x,y)=>{const b=brow(x),up=ss(b-.004,b+.006,y)*(1-ss(b+.050,b+.130,y));return .024*up+.012*gs(x,.022)*ss(1.10,1.16,y)*(1-ss(1.40,1.45,y))+.007*ss(.14,.17,x)*(1-ss(1.42,1.47,y))},
 paint:({s,y,back})=>{const N=[36,43,82,150],INK=[7,8,12,110],W=[236,239,245,250];if(back){const q=((y-1.2)/.062)%1;return y<1.48&&Math.abs(q)<.06?INK:N}
  const b=brow(s);if(Math.abs(y-b)<.004)return INK;if(y>b){const t=y-b-.060;return line(t,.0022)?INK:line(s-.13-.3*(y-b),.002)&&y<b+.06?INK:N}
  const w=BAND(s,y),e=EYE(s,y);if(e<0)return[240,214,60,250];if(e<.004)return INK;if(w<0)return W;if(w<.005)return INK;
  if(s<.020&&y<1.40&&y>1.10)return s<.017?[74,92,124,190]:INK;
  if(y<1.38&&s<.15&&y>1.12){const q=(y+.10*s)/.032;return q-Math.floor(q)<.11?INK:[25,30,58,140]}return N}});
