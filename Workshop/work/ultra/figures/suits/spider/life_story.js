// Life Story Suit, 2010s chapter (Spider-Man: Life Story #6, 2019): dark blue black space suit, web on every red area, silver helmet with forehead wedge and clear visor, black boots with silver knee rings. Source: refs/B.json
module.exports={oldEyes:false,material:'cloth',tone:false,
// helmet and pouches are real parts (life_story.parts/build.js): silver is metal, the dark bands are smooth
parts:(im,hard)=>{const d=im.data;for(let i=0;i<d.length;i+=4){const p=i>>2;if(d[i+3]>150)hard(p%im.w,p/im.w|0,'metal');else if(d[i+3]>=104)hard(p%im.w,p/im.w|0,'smooth')}},web:{kind:'flat',loose:1.25,width:.0026,color:'#15070a'},sign:{raise:.4},lens:{rim:.0010,depth:.0014,curve:.3,kind:'mesh'},
paint:(T)=>{const{V,U,I,F,ink,front,px,join,ss,um}=T,N='#3f4c68i',R='#d02a30',S='#99a0ab',SH='#ccd2dbs',SD='#7d8490',DK='#22242a',PI='#c3c8d2',INK='#08090c';
 const st=V.shape({scale:.01,res:1000,fill:['M.5 60L11 60L15.4 47.6L12.8 40L11.0 28L10.8 12L12.4 -2L13.4 -18L11.6 -32L9.6 -39L7.6 -32L5.0 -16L2.0 -5L.8 6L.5 24Z']});
 const sp=V.shape({scale:.01,at:[.078,.408],pad:.02,res:900,fill:['M0 1.9L.8 1.6L.9 .8L.6 .3L1.5 -.4L1.4 -2.0L.7 -3.4L0 -4.2L-.7 -3.4L-1.4 -2.0L-1.5 -.4L-.6 .3L-.9 .8L-.8 1.6Z'],stroke:[1,-1].flatMap(s=>[['M.6 .9L2.4 3.0L1.6 5.6',[.6,.7,.15]],['M.7 .6L3.8 1.8L4.0 4.4',[.6,.7,.15]],['M.8 .1L3.9 -.6L4.0 -3.4',[.6,.7,.15]],['M.8 -.4L2.6 -2.0L2.8 -5.6',[.6,.7,.15]]].map(([p,w])=>[p.replace(/([ML])(-?[\d.]+)/g,(_,a,b)=>a+s*b),w]))});
 const le=V.shape({sym:true,fill:[V.smooth('M.0205 .622L.030 .646L.050 .668L.0750 .681L.090 .668L.092 .644L.080 .620L.056 .609L.034 .610Z',[0,3])]}),fr=V.shape({sym:true,fill:[V.smooth('M.0100 .632L.026 .662L.048 .690L.0720 .712L.0920 .7130L.1010 .690L.105 .660L.098 .627L.080 .605L.054 .597L.028 .602Z',[0,4])]});
 const we=V.shape({sym:true,scale:.01,res:900,fillM:['M0 82L5.6 82L5.2 75.6L2.8 68.9L0 68.5']}),op=V.shape({sym:true,scale:.01,res:900,fillM:['M0 74.0L5.6 73.8L8.9 71.4L10.9 66.5L10.9 61.0L8.8 56.0L5.0 53.6L0 53.4']}),ch=V.shape({sym:true,scale:.01,res:900,fillM:['M0 55.9L2.7 55.7L3.7 53.6L3.2 50.6L0 50.4']});
 return c=>{const z=c.zone,ax=c.ax,y=c.y,s=-c.x,f=c.z>0;c.fill(N);ink(c,INK);
  if(z==='head'||c.eye){const u=Math.abs(c.fu);if(!c.eye&&y<.520+.034*ss((u-.05)/.05)){c.fill('#3a3a40i');ink(c,INK);c.line(I(Math.abs(y-.512),-1),.0032,SD);return}
   c.shape(-1,S);const o=f?op(u,y):9;
   // shell: seams, dark band beside the crown, light upper side
   c.sheen([0,1,.25],.72,SH,-o+.02);c.shape(I(Math.abs(ax-.056)-.0042,I(-o+.016,.64-y)),'#3a3d45',{line:.0026});if(!f){c.line(I(Math.abs(y-.625),ax-.056),.0034,'#3a3d45');c.shape(I(y-.560,-1),DK,{line:.0040})}
   {const p=Math.hypot(y-.625,c.z-.030)-.026;if(ax>.075&&o>.012){c.shape(p,SD,{line:.0036});c.shape(p+.011,S,{line:.0024})}}
   if(f){c.shape(o-.0175,DK,{line:.0036});c.shape(o-.0068,SH,{line:.0022});c.shape(o,R,{line:.0040});c.drawWeb(o,{w:.0028});
    if(y>.55){const r=fr(u,y),e=le(u,y);T.lensAt(c,e,r);c.shape(I(r,o),'#0d0e12');c.shape(e,'#e9e6eaw');c.shape(I(e,-le(u+.001,y+.0095)),'#b9bac6w')}
    // clear visor in front of the mask: two soft streaks of light
    const g=c.fu*.80+(y-.640)*.62;for(const[q,w,k]of[[-.030,.0075,.34],[-.0135,.0030,.28],[.062,.0050,.22]]){const d=I(Math.abs(g-q)-w,o+.004);if(d<c.px)c.mix('#ffffffw',Math.min(1,Math.max(0,.5-d/c.px))*k)}
    const w=we(u,y);c.shape(w-.0042,DK);c.shape(w,S,{line:.0028});c.shape(I(w+.006,.0135-u),SH);c.line(I(u,w),.0024,SD);c.line(I(Math.abs(u-.030),w+.002),.0024,SD);
    const h=ch(u,y);c.shape(h-.0040,DK);c.shape(h,S,{line:.0026});c.shape(I(h+.0045,.545-y),SH)}return}
  let d=9;if(z==='torso')d=st(s<0?-Math.abs(s)-.0:(f?px(c):px(c)),y);if(z==='leg')d=s>0?I(st(ax,y),c.z<-.02&&y<-.02?.0:-1):9;
  if(z==='torso'&&s<0)d=.005-s;
  if(z==='arm')d=s<0?I(Math.abs(c.arm+.2)*.045-.015,I(.20-ax,ax-.56)):I(Math.abs(c.arm)*.045-.020-.045*ss((.27-ax)/.09),ax-.56);
  c.shape(d-.0045,PI,{line:.0024});c.shape(d,R);c.drawWeb(d,{w:.0028,torso:22,torsoRing:.040,leg:10,legRing:.055});c.line(d,.0022);
  if(z==='torso'){if(f){const e=front(c,()=>{const k=ss((y-.36)/.1),u=(s<0?-1:1)*(Math.abs(c.cu)*(1-k)+ax*k);return sp(u,y)});c.shape(e,'#0c0c0f')}
   {const k=.478+.10*Math.max(0,ax-.055)-.0*y-y;c.shape(k,'#3a3a40i',{line:.0042});c.line(I(Math.abs(k+.0065),f?c.ax-.050:9),.0060,SH);c.line(k,.0036,INK)}
   const u=um(c),b=Math.abs(y-.085)-.017;c.shape(I(b,.080-u),DK,{line:.0040});c.shape(I(Math.abs(y-.085)-.022,Math.abs(u-.093)-.013),SH,{line:.0038});c.line(I(Math.abs(y-.085),Math.abs(u-.093)-.012),.0030,SD);
   c.shape(I(Math.abs(y-.082)-.030,Math.abs(u-.160)-.032),'#2f2c2c',{line:.0046});c.line(I(Math.abs(y-.092+.15*Math.abs(u-.160)),Math.abs(u-.160)-.031),.0032,'#5d5856');return}
  if(z==='arm'){const a=c.arm*.045,b=Math.abs(a),g=I(.505+.05*b-ax,ax-.668);c.shape(g,S,{line:.0046});c.shape(I(g+.006,b-.018),SH);c.shape(I(b-.030,Math.abs(ax-.600)-.034),DK,{line:.0034});c.shape(I(b-.021,Math.abs(ax-.604)-.024+.5*b),SD,{line:.0028});c.shape(.668-ax,DK,{line:.0044});if(ax>.70)c.shape(I(.030-b,.70-ax),R,{line:.0036});return}
  if(z[0]==='f'){c.shape(-1,R);c.shape(I(Math.abs(F.near(ax,y,c.z)[1]-.006)-.010,-1),DK,{line:.0034});return}
  const a=F.legA(ax,y,c.z),v=(a-1.5)*.066,w=Math.cos(a-1.5);c.shape(I(Math.abs(v)-.024,Math.abs(y+.470)-.036),'#3a3c43',{line:.0042});
  const b=y+.548-.028*w;c.shape(b,'#24262ci',{line:.0046});if(b<.004)ink(c,INK);
  for(const q of[.012,.046,.080]){const t=y+.548+q+.55*Math.max(0,.030-Math.abs(v))*1-.028*w*0;c.shape(I(Math.abs(t-.010)-.0085,-w-.15),q===.046?SD:S,{line:.0036})}
  c.line(I(Math.abs(Math.abs(v)-.034),I(y+.66,-.97-y)),.0030,'#4b4f59');c.line(Math.abs(y+.985-.02*w),.0046,SD);for(let i=0;i<4;i++)c.line(I(Math.abs(y+1.010+i*.016-.10*Math.abs(v)),I(Math.abs(v)-.020,.03-c.z)),.0032,'#6d727d');c.shape(y+1.094,'#4a4d55',{line:.0038})}}};
