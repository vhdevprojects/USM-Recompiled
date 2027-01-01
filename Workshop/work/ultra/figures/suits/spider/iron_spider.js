// Iron Spider Armor (The Amazing Spider-Man #529, 2006): gold bands spreading from one point of the chest, long swept gold mirror lenses without frame, gold gauntlets and boots, red hands, no web. Source: refs/B.json
module.exports={oldEyes:false,web:{kind:'flat'},material:'metal',part:'metal',tone:false,lens:{rim:.0006,depth:-.0008,curve:.5,kind:'mirror'},
paint:(T)=>{const{V,U,I,F,ink,front,back,px,join,ss,um}=T,R='#a81c22i',G='#dd9a34',INK='#120608';
 const vs=o=>V.shape({sym:true,scale:.01,res:1100,...o});
 const fg=vs({fillM:['M0 45.0L1.3 42.2L5.4 35.6L5.0 29.5L2.6 21.0L0 13.0','M0 45.5L3.6 48.8L5.6 53L0 53'],fill:['M1.7 43.4L4.2 40.6L8.6 35.4L8.2 28.6L4.6 19.4L6.4 28.8L6.8 35.0L2.6 41.2Z','M2.1 44.1L7.0 41.4L13.2 37.2L12.8 30.6L10.0 24.4L10.9 30.8L10.6 36.0L5.6 40.4Z','M2.4 44.9L9.0 43.6L15.2 40.2L16.6 41.4L10.6 45.4Z','M1.8 45.7L10.6 46.6L17.2 43.6L24 44.6L24 60L12.4 60L11.4 52L9.6 48.8L5.2 47.8Z']});
 const bg=vs({fillM:['M0 44.2L1.2 41.6L4.4 35.8L3.8 29L0 17','M0 45.1L3.6 48.8L5.6 53L0 53'],fill:['M1.6 42.8L7.6 35.6L6.8 27.6L4.0 20.6L5.2 28L5.6 34.6Z','M2.0 43.5L12.6 37.2L12.0 30.0L9.8 25.0L10.2 30.6L10.0 35.8Z','M2.3 44.3L9.0 43.2L15.2 40.0L16.6 41.2L10.6 45.0Z','M1.8 45.2L10.6 46.2L17.2 43.4L24 44.4L24 60L12.4 60L11.4 52L9.6 48.8L5.2 47.8Z']});
 const le=V.shape({sym:true,fill:[V.smooth('M.0125 .627L.021 .648L.044 .667L.074 .689L.1000 .712L.1170 .738L.1200 .704L.114 .668L.098 .636L.074 .613L.048 .603L.026 .608Z',[0,5])]});
 const gold=(c,d,l=.0048)=>{c.shape(d,G);c.shape(d+.0075,'#eab04a');c.line(d,l,INK)};
 return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(R);ink(c,INK);
  if(z==='torso'){const d=(f?front(c,()=>fg(px(c),y)):back(c,()=>bg(px(c),y)));c.shape(d-.0050,INK);gold(c,d);c.line(I(Math.abs(y-.088-.30*Math.max(0,.10-um(c))*(f?-1:0)),-1),.0042,INK)}
  if(z==='arm'){const a=Math.abs(c.arm)*.045,s=f?fg(ax,y):bg(ax,y),kap=I(a-.066+.35*Math.max(0,ax-.235),ax-.315);const d=join(c,s,kap,.05);c.shape(d-.0045,INK);gold(c,d);
   const g=I(.475+.055*Math.cos(c.arm*1)-.02-ax,ax-.697);gold(c,g);c.line(Math.abs(ax-.672),.0036,INK,g);c.line(I(Math.abs(a-.030),I(.56-ax,ax-.672)),.0030,'#8a5a14');if(ax>.697)c.line(Math.abs(ax-.742-.25*a),.0034,INK)}
  if(z==='leg'){const a=F.legA(ax,y,c.z),w=Math.cos(a-1.55),b=y+.690-.060*w;gold(c,b,.0055);if(b<-.006){c.line(I(Math.abs(Math.abs(a-1.55)*.066-.030),I(b+.020,-1.0-y)),.0034,'#8a5a14');c.line(Math.abs(y+1.005-.25*Math.max(0,c.z-.02)),.0042,INK);c.line(y+1.092,.0040,INK)}
   c.line(I(Math.abs(y+.40+.035*w),-w),.0036,INK);c.line(I(Math.abs(y+.56-.035*w),-w),.0036,INK)}
  if((z==='head'||c.eye)&&y>.55&&f){const u=Math.abs(c.fu),e=le(u,y);T.lensAt(c,e,e-.0022);c.shape(e-.0030,INK);c.shape(e,'#e2a62cw');c.shape(I(e+.0035,-le(u-.004,y-.012)),'#a8701ew');c.shape(I(e+.0045,Math.abs(y-.655-.85*(u-.066))-.0085),'#ffe08aw');c.shape(I(e+.0060,Math.abs(y-.655-.85*(u-.066)+.002)-.0030),'#fff6d2w')}
 }}};
