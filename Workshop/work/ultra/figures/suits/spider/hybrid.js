// Integrated / Hybrid Suit (Spider-Man: No Way Home, 2021): angular gold plate whose legs run over the shoulders and down the ribs to gold belt corners, near black navy, broad raised black eye frame. Source: refs/B.json
module.exports={oldEyes:false,material:'cloth',/* shoulder plates: smooth like the emblem; as metal their few faces gave smudges */parts:(im,hard)=>{for(let i=0;i<im.w*im.h;i++)hard(i%im.w,i/im.w|0,'smooth')},tone:false,web:{kind:'slight',loose:1,width:.0022,color:'#3d0b0f'},sign:{raise:1},lens:{rim:.0026,depth:.0028,curve:.3,kind:'mesh'},
paint:(T)=>{const{V,U,I,F,ink,front,back,px,join,ss,um,em}=T,R='#cc2429',N='#262d42i',G='#d8942c',GH='#f0bd55',DK='#15161b',INK='#08080b';
 const vs=o=>V.shape({sym:true,scale:.01,res:1200,...o}),e2=em('hybr',1.1,.385);
 const pl=vs({fillM:['M0 41.4L1.6 41.9L3.4 41.2L4.0 38.4L3.0 33.4L0 31.4'],stroke:[['M2.8 40.6L5.4 42.0L5.9 45.6L8.0 49.0L10.0 58',[1.7,1.7,1.6,1.4,1.4]],['M3.2 40.0L9.4 40.4L14.8 43.8L21 43.6L31 43.2',[1.7,1.9,2.2,2.2,2.2]],['M3.4 39.0L8.3 37.4L7.9 30.0L6.0 21.5L5.4 13.4',[1.7,2.0,2.1,2.0,2.0]],['M3.2 38.0L5.4 35.4L4.7 29.6L3.7 25.6',[1.5,1.6,1.2,.1]]],fill:['M4.4 13.6L13.0 13.0L13.0 10.0L4.4 9.8Z']});
 // red: upper chest with neck and shoulders, middle panel to the belt
 const pan=vs({fillM:['M0 70L30 70L30 46.4L16.4 44.6L10.2 41.4L7.0 38.4L6.6 30L5.0 21.5L4.6 9.6L0 7.4']}),li=vs({stroke:[['M8.8 36.6L12.2 38.4L15.4 40.6',[.8,.8,.8]],['M8.8 36.6L8.6 30L7.0 21.8L6.6 14.6',[.75,.75,.75,.75]],['M7.2 22.6L10.2 20.0L15.8 23.0',[.75,.75,.75]],['M16.2 23.4L18.4 27',[.7,.3]]]});
 const le=V.shape({sym:true,fill:[V.smooth('M.0265 .637L.045 .656L.067 .671L.0885 .6800L.094 .660L.087 .641L.070 .630L.046 .627Z',[0,3])]}),fr=V.shape({sym:true,fill:[V.smooth('M.0125 .637L.030 .661L.054 .682L.080 .698L.1070 .7260L.1155 .690L.112 .655L.100 .630L.078 .615L.054 .611L.031 .618Z',[0,4])]});
 const FE={torso:24,torsoRing:.044,leg:8,legRing:.062};
 return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0,H=z==='head'||c.eye;c.fill(N);ink(c,INK);
  if(H){c.shape(-1,R);c.drawWeb(-1,{w:.0024,head:12,headRing:.052});if(f&&y>.55){const u=Math.abs(c.fu),r=fr(u,y),e=le(u,y);T.lensAt(c,e,r);c.shape(r,'#0b0b0e');c.line(r+.0042,.0016,'#4b4d55',I(.648-y+.2*(u-.06),r+.002));c.shape(e-.0014,'#000000');c.shape(e,'#eceef1w');c.shape(I(e,-le(u+.001,y+.0085)),'#aeb6c2w')}return}
  if(z==='torso'){const q=px(c);let d=f?pan(q,y):.445-y;if(f)c.shape(li(q,y),R,{line:.0028});c.shape(d,R);c.drawWeb(d,{w:.0024,...FE});c.line(d,.0040);
   if(!f){c.shape(I(Math.abs(y-.112)-.013,.070-Math.abs(c.bu)),G,{line:.0040});const b=back(c,e2);c.shape(b-.0050,DK);c.shape(b,G);c.shape(b+.0050,GH);return}
   const e=front(c,()=>pl(q,y));c.shape(e-.0062,DK);c.shape(e,G);c.shape(e+.0048,GH);c.line(e,.0022,INK);c.line(I(Math.abs(c.pu-.088),e+.002),.0026,INK);c.line(I(Math.abs(y-.1185),I(e+.003,.047-c.pu)),.0024,INK);return}
  if(z==='arm'){const a=c.arm*.045,b=Math.abs(a);let d=join(c,f?pan(ax,y):.445-y,I(b-.058+(ax-.17)*.7,ax-.262),.05);d=U(d,I(Math.abs(b-.040)-.0042,I(.26-ax,ax-.43)),I(Math.abs(ax-.445-.9*Math.abs(b-.052))-.0075,b-.10),I(Math.abs(b-.088)-.013,I(.45-ax,ax-.70)));
   c.shape(d,R,{line:.0040});if(ax<.27)c.drawWeb(I(d,ax-.262),{w:.0024});
   // shoulder plate: black with gold upper half
   const kap=I(b-.052,I(.205-ax,ax-.312+.5*b)),g=join(c,f?pl(ax,y):9,U(I(Math.abs(a-.010)-.020,I(.19-ax,ax-.285)),I(Math.abs(a-.042+.5*(ax-.19))-.0105,I(.15-ax,ax-.27))),.045);c.shape(kap,DK,{line:.0042});c.shape(g-.0050,DK);c.shape(g,G);c.shape(g+.0055,GH);
   for(const q of[.50,.54,.58,.62])c.line(I(Math.abs(ax-q-.35*b),b-.060),.0028,'#46506a');c.line(Math.abs(ax-.700),.0042,INK);if(ax>.70){c.shape(-1,'#1c202ci');ink(c,INK)}return}
  if(z[0]==='f'){const n=F.near(ax,y,c.z)[1];c.shape(-1,'#1c202ci');c.shape(.016-n,R,{line:.0036});return}
  const a=F.legA(ax,y,c.z),v=(a-1.5)*.066,w=Math.cos(a-1.5);for(const q of[-.030,.030])c.line(I(Math.abs(v-q+.10*(y+.20)*(q>0?1:-1)),I(y+.05,-.33-y)),.0028,'#46506a');
  const k=I(Math.abs(v)-.050,Math.abs(y+.482)-.108);c.shape(k,'#1a1b20i',{line:.0044});for(const q of[-.410,-.545,-.562,-.579])c.line(I(Math.abs(y-q-.45*Math.max(0,Math.abs(v)-.018)),k+.002),.0040,'#595d68');const kp=Math.hypot(v/.75,(y+.478)*.95)-.036;c.shape(kp,'#33353ci',{line:.0040});c.line(I(Math.abs(kp-.0075),-.45-y),.0034,R);
  const b=y+.610-.040*w;c.shape(b,R);c.drawWeb(b,{w:.0024,...FE});c.line(b,.0085,'#1a1b20');c.shape(I(y+1.055-.0*w,.128-c.z),'#17181d',{line:.0038});c.shape(y+1.096,'#17181d',{line:.0034})}}};
