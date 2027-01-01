'use strict';
// Decides for every texture: skip or enlarge (model, factor).
const LOOKUP=/SPHE?RE?MAP|_(NO)?INK_?\d*B?$|_INK\d+$|_NOINKB?$|SPECFUNC|COLORMAP|COLORVOL|^US_[A-Z]+_LIGHT(_WINDOW)?$|_LIGHTSHIFT$|^GENERIC_WHITE$|^C_ALPHA$|OCEAN_MASK|RAMP|_NORMAL_?MAP|_STATIC$/i;
const DIR=/^GRAD_|_GRAD(\d+[A-Z]?)?$|GRADIENT|GRADIANT$|_GRAD\d/i; // soft gradients: a bilinear filter is enough
function detail(im){ // share of pixels with a visible edge, range of the colours
  const{w,h,data:d}=im;let e=0,mn=[255,255,255,255],mx=[0,0,0,0];
  for(let y=0;y<h;y++)for(let x=0;x<w;x++){const q=(y*w+x)*4,r=(y*w+Math.min(w-1,x+1))*4,b=(Math.min(h-1,y+1)*w+x)*4;let g=0;
    for(let c=0;c<4;c++){const v=d[q+c];if(v<mn[c])mn[c]=v;if(v>mx[c])mx[c]=v;g=Math.max(g,Math.abs(v-d[r+c]),Math.abs(v-d[b+c]));}
    if(g>14)e++;}
  return{edge:e/(w*h),range:Math.max(...mx.map((v,i)=>v-mn[i]))};
}
function classify(t,im){
  if(LOOKUP.test(t.name))return{skip:'lookup'};
  if(Math.min(t.w,t.h)<8||Math.max(t.w,t.h)<=16)return{skip:'tiny'};
  const s=detail(im);
  if(s.range<24)return{skip:'flat'};
  if(s.edge<0.004)return{skip:'smooth'};
  if(DIR.test(t.name)&&s.edge<0.05)return{skip:'gradient'};
  const f=Math.max(t.w,t.h)>=1024?2:4;
  return{factor:f,edge:s.edge};
}
module.exports={classify,detail};
