// Negative Suit (Marvel's Spider-Man: Silver Lining, 2018): white frame, dark grey mesh lens; black shoulders and outer arms, white strap and inner arms. Source: refs/B.json
module.exports={oldEyes:false,material:'cloth',web:{kind:'slight',loose:1,width:.0027,color:'#86a9b8'},sign:{raise:1},lens:{rim:.0016,depth:.0016,curve:.25,kind:'mesh'},
paint:(T)=>{const{V,U,I,F,ink,front,back,px,join,um,ss,poly,em}=T,W='#cfd8e2s',K='#3b4252i',N='#86a9b8',B='#0c0d11';
 const fr=V.shape({sym:true,fill:[V.smooth('M.0110 .631L.024 .616L.046 .606L.072 .608L.096 .622L.112 .646L.1175 .676L.1190 .722L.092 .698L.062 .676L.034 .654Z',[0,7])]}),le=V.shape({sym:true,fill:[V.smooth('M.0240 .633L.038 .619L.058 .614L.078 .620L.095 .635L.104 .655L.1050 .678L.084 .669L.056 .655Z',[0,6])]});
 const zz=(d,s,y)=>V.shape({sym:true,scale:.01*s,at:[0,y],pad:.02,...d});
 const e1=zz({fillM:['M0 3.2L.9 2.8L1.0 1.7L1.7 1.0L1.6 -.4L1.0 -1.3L1.9 -3.4L1.9 -8.2L1.0 -11.4L0 -12.2'],stroke:[['M.9 1.4L5.6 4.4L10.6 3.6L13.6 1.4',[1.0,1.3,1.1,.15]],['M1.2 .7L6.4 2.0L11.0 .7L12.8 -1.6',[1.0,1.3,1.1,.15]],['M1.3 -.1L6.2 -1.6L9.9 -4.0L9.7 -11L6.6 -24',[1.0,1.3,1.3,1.1,.12]],['M1.2 -.8L4.4 -2.8L6.5 -5.4L6.3 -12L4.7 -20',[.9,1.15,1.15,1.0,.12]]]},1.0,.402),e2=em('advanced',1.4,.40);
 const pan=poly('M0 70L5.8 70L6.4 48.6L12.2 41.4L11.0 34L9.0 25L7.4 17L6.4 12L4.0 7.0L0 3.6'),yo=poly('M0 70L5.8 70L6.4 48.6L8.4 44L4 39.6L0 37'),sh=V.shape({sym:true,scale:.01,res:900,fill:['M7.6 70L8.2 49.2L14.2 41.8L17 40.6L40 39L40 70Z']}),shb=V.shape({sym:true,scale:.01,res:900,fill:['M7.6 70L8.2 49.2L10.6 44.6L14.4 41.8L17 40.8L40 39L40 70Z']});
 const side=V.shape({fill:['M-.050 .09L.050 .09L.044 -.06L.030 -.22L.012 -.42L.000 -.60L-.012 -.42L-.026 -.22L-.040 -.06Z']}),FERN={torso:32,torsoRing:.036,leg:10,legRing:.055};
 return c=>{const z=c.zone,ax=c.ax,y=c.y,h=z==='head';c.fill(W);if(!(z==='torso'&&c.z>0&&y>.43))ink(c);let d=h?-1:9;
  if(z==='torso'){const f=c.z>0,q=px(c);d=U((f?pan:yo)(q,y),(f?sh:shb)(q,y),Math.abs(y-.083-(f?.35*Math.min(0,um(c)-.10):0))-.014)}
  if(z==='leg'){const a=F.legA(ax,y,c.z);d=side(a*.066,y);const heel=U(I(y+1.035+.3*(c.z+.02),c.z-.02+.03*Math.cos(a*1)),y+1.104);c.shape(heel,K,{line:.0035})}
  if(z==='arm'){const a=Math.abs(c.arm)*.045;d=join(c,(c.z>0?sh:shb)(ax,y),a-.046-.105*ss((ax-.42)/.17),.045);if(ax>.60)d=-1}
  if(z[0]==='f')d=-1;
  c.shape(d,K);c.drawWeb(d,{w:.0026,color:N,...(h?{head:16,headRing:.046}:FERN)});c.line(d,.0045);
  if(z==='arm')c.line(Math.abs(ax-.675),.004,'#5d6b78');
  if(z==='torso'){if(c.z>0){const q=px(c),e=front(c,()=>e1(q,y));c.shape(e-.0042,'#33627d');c.shape(e,B)}else c.shape(back(c,e2),B)}
  if(h&&y>.56&&c.z>.0){const u=Math.abs(c.fu),r=fr(u,y),e=le(u,y);T.lensAt(c,e,r);c.shape(r-.0016,'#101218');c.shape(r,'#e4eef4w');c.shape(e-.0014,'#1b1c20');c.shape(e,'#8f8880');c.shape(I(e,-le(u+.001,y+.009)),'#5f5a55')}}}};
