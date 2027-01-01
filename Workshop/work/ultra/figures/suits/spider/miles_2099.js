// Miles Morales 2099 Suit (Marvel's Spider-Man: Miles Morales, 2020): 2099 skull spider with white and blue side lines down to the hips, glowing lenses, low red shoes. Source: refs/B.json
module.exports={oldEyes:false,material:'cloth',tone:false,web:{kind:'slight',loose:1.2,width:.0022,color:'#8b93a2'},sign:{raise:1},lens:{rim:.0022,depth:.0012,curve:.3,kind:'glow',glow:.75},
paint:(T)=>{const{V,U,I,F,ink,front,back,px,join,ss,um,em,lin}=T,R='#e02c2e',K='#28304ei',W='#e8ebf1w',B='#3f7fd6',INK='#07080d';
 const vs=o=>V.shape({sym:true,scale:.01,res:1300,...o}),e2=em('vers2',1.25,.39),lb=lin(['M3 42L9 45L17 43.6','M10 44L13.5 36'],[1.4,1.5,1.0]);
 const sp=vs({fillM:['M0 44.4L2.3 44.0L4.2 42.0L4.9 39.6L4.4 37.2L4.2 35.2L3.0 33.4L1.7 32.6L1.4 31.0L.7 30.4L0 30.9'],cut:['M.75 35.0L1.7 36.0L3.3 37.5L3.2 35.4L2.3 34.2L1.3 33.8Z','M-.75 35.0L-1.7 36.0L-3.3 37.5L-3.2 35.4L-2.3 34.2L-1.3 33.8Z','M.15 33.4L.55 32.2L.15 32.1Z','M-.15 33.4L-.55 32.2L-.15 32.1Z'],
  stroke:[['M3.6 41.4L6.7 42.6L5.9 45.2L4.9 47.4',[1.5,1.6,1.4,.5]],['M4.3 39.6L10.4 39.0L10.7 41.6L8.6 45.4L7.9 47.6',[1.6,1.8,1.6,1.4,.4]],['M3.4 35.2L6.4 34.0L9.9 34.6L8.4 28L6.3 15L5.4 5.6',[1.5,1.7,1.8,1.6,1.5,1.4]],['M1.2 31.6L3.9 30.8L3.7 24L2.9 12',[1.3,1.5,1.3,.4]]]});
 const wl=vs({stroke:[['M9.4 47.4L12.2 41.8L11.9 38.4',[.8,1.0,.3]],['M11.4 34.4L9.9 28L7.8 15L7.0 7.4',[.3,.9,.9,.7]]]}),bl=vs({stroke:[['M10.6 47.8L13.3 42.0L13.0 37.4L5.6 37.2',[.7,.8,.9,.4]],['M5.2 32.8L12.6 33.6L11.0 28L8.9 15L8.2 8.4',[.4,.9,.8,.8,.6]]]});
 const hip=vs({stroke:[['M4.9 5.2L9.4 8.8L15.4 14.0',[1.4,1.4,1.3]]]}),hw=vs({stroke:[['M8.2 6.4L15.8 12.4',[.8,.9]]]});
 const le=V.shape({sym:true,fill:[V.smooth('M.0235 .632L.040 .651L.064 .671L.0960 .6880L.1015 .665L.097 .643L.083 .628L.060 .619L.038 .621Z',[0,3])]});
 const kw=V.shape({fill:['M.058 -.432L.004 -.462L.030 -.480L.050 -.530Z']});
 const open=(c,r)=>c.z<.02?9:Math.hypot(c.fu/r,(c.y-.625)/.118)*.1-.1;
 return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c,INK);
  if(z==='head'||c.eye){/* the hood is a real part (miles_2099.parts/build.js); below it the whole mask carries the web */c.shape(-1,'#22293fi');ink(c,INK);c.drawWeb(-1,{w:.0022,color:'#8b93a2'});
   if(!f){c.line(Math.abs(c.bu),.003,'#46527a')}
   if(f&&y>.55){const u=Math.abs(c.fu),e=le(u,y),r=e-.0062;T.lensAt(c,e,r);c.shape(I(r-.0095,-1),'#2b4a72');c.shape(I(r-.0040,-1),'#3f77a8');c.shape(r,'#0c1020');c.shape(e-.0010,'#7fd0ffw');c.shape(e+.0016,'#f4fcffw')}return}
  if(z==='torso'){const q=px(c);if(f){for(const[p,w]of[[-.060,.0028]])c.line(I(Math.abs(um(c)-.150-.05*Math.sin(y*9)),y-.36),w,'#46527a');c.shape(bl(q,y),B,{line:.0026});c.shape(wl(q,y),W,{line:.0026});c.shape(hw(q,y),W,{line:.0026});c.shape(hip(q,y),R,{line:.0026});const e=front(c,()=>sp(q,y));c.shape(e-.0030,INK);c.shape(e,R);c.shape(e+.0050,'#f0484a')}
   else{const d=lb(c.pu,y);c.shape(d-.0085,W,{line:.0032});c.shape(d,R,{line:.0028});const e=back(c,e2);c.shape(e-.0030,INK);c.shape(e,R)}return}
  if(z==='arm'){const a=c.arm*.045,s=I(.185-ax,ax-.64),br=ax>.33&&ax<.345?9:-9,k=.006*(ax<.33?1:0);c.shape(I(I(Math.abs(a+.004)-.030-k,s),br),B,{line:.0032});c.shape(I(I(Math.abs(a-.004)-.022-k,s),br),W,{line:.0028});c.shape(I(I(Math.abs(a-.015)-.011-k,s),br),R,{line:.0028});
   for(const q of[.50,.545])c.shape(I(Math.abs(a+.050+.35*(ax-q))-.012+.9*Math.max(0,ax-q),I(q-.018-ax,ax-q-.012)),'#39415a',{line:.0032});
   c.shape(.690-ax,R);c.shape(I(Math.abs(a+.012)-.007,.700-ax),B,{line:.0026});c.shape(Math.abs(ax-.662)-.024,'#b9bfc9s',{line:.0044});for(let i=-3;i<4;i++)c.line(I(Math.abs(a-i*.021),Math.abs(ax-.662)-.023),.0030,'#4a4f5a');c.line(I(Math.abs(Math.abs(ax-.662)-.017),-1),.0020,'#eef1f5');return}
  if(z[0]==='f'){c.shape(-1,R);c.line(Math.abs(F.near(ax,y,c.z)[1]-.012),.0028,INK);return}
  const a=F.legA(ax,y,c.z),b=a*.066,v=(a-1.5)*.066;// outer hip chevron, knee points, low shoes
  {const q=Math.abs(b+.004),t=y+.030+.9*q;for(const[o,col,w]of[[.024,B,.006],[.012,W,.006],[0,R,.0065]])c.shape(I(Math.abs(t+o-.004)-w,q-.052),col,{line:.0028})}
  c.line(I(Math.abs(Math.abs(v)-.036-.03*Math.sin((y+.1)*8)),I(y+.13,-.42-y)),.0028,'#46527a');c.line(I(Math.abs(y+.28-.5*Math.abs(v)),Math.abs(v)-.036),.0028,'#46527a');
  {const t=kw(v,y);c.shape(t-.004,W,{line:.0028});c.shape(t,R)}c.line(I(Math.abs(Math.abs(v)-.030),I(y+.56,-.94-y)),.0028,'#46527a');
  const s=y+1.000-.035*Math.max(0,Math.cos(a-1.5))-.16*Math.max(0,c.z-.03);c.shape(s,R,{line:.0044});if(s<0){c.shape(Math.abs(y+1.058+.10*(c.z-.05))-.0085,B,{line:.0026});c.shape(Math.abs(y+1.053+.10*(c.z-.05))-.0038,W)}c.shape(y+1.092,'#14161d',{line:.0036})}}};
