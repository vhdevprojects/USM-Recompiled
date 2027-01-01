// Miles' second film suit (Spider-Man: Across the Spider-Verse, 2023): no web, angular spider in a rough red ring, large flat pearl lenses with a thin red rim, red flanks and inner arms. Source: refs/B.json
module.exports={oldEyes:false,material:'cloth',tone:false,web:{kind:'flat'},sign:{raise:.3},lens:{rim:0,depth:0,curve:0,kind:'flat'},
paint:(T)=>{const{V,U,I,F,ink,front,back,um,ss,em}=T,R='#ea3238',K='#222b52i',INK='#07080e';
 const sp=V.shape({sym:true,scale:.01,at:[0,.382],pad:.03,res:1000,fillM:['M0 1.3L.5 2.5L1.0 1.6L1.6 .8L1.7 -.2L1.0 -1.4L.6 -2.4L0 -3.4'],stroke:[['M1.0 1.3L3.4 3.9L2.7 6.0L1.2 9.6',[.8,1.5,1.3,.12]],['M1.3 .7L6.0 2.5L5.6 5.6L3.4 9.0',[.8,1.6,1.4,.12]],['M1.3 -.1L6.4 -.6L6.8 -3.8L5.7 -10.4',[.8,1.6,1.3,.12]],['M.9 -.9L3.0 -2.7L3.5 -5.6L2.5 -12.4',[.8,1.4,1.2,.12]]]});
 const e1=(u,y)=>{const a=Math.atan2(y-.370,u),r=Math.hypot(u,y-.370)-.0835-.0012*Math.sin(a*7+1)-.0008*Math.sin(a*17);return U(sp(u,y),Math.abs(r)-.0021-.0006*Math.sin(a*5+2))},e2=em('vers2',1.15,.38);
 const fr=V.shape({sym:true,fill:[V.smooth('M.0085 .642L.022 .665L.046 .687L.080 .701L.1180 .7125L.1175 .674L.110 .633L.093 .604L.068 .588L.044 .594L.022 .615Z',[4])]}),le=V.shape({sym:true,fill:[V.smooth('M.0170 .642L.030 .662L.051 .681L.083 .694L.1105 .7030L.1100 .671L.102 .635L.087 .610L.067 .597L.047 .603L.028 .620Z',[4])]});
 return c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(K);ink(c,INK);let d=9;
  if(z==='arm')d=I((Math.PI-Math.abs(c.arm+.25))*.045-.010-.022*ss((ax-.2)/.22)+.018*ss((ax-.52)/.15),I(.19-ax,ax-.72));
  if(z==='leg'){const a=F.legA(ax,y,c.z);d=U(I(Math.abs(a+.1)*.066-.013*(1-ss((-.05-y)/.36)),-.40-y),y+1.092,I(y+1.05+.6*(c.z+.02),c.z+.045))}
  if(z==='torso')d=I(Math.abs(um(c)-.196)-.013-.010*Math.cos((y-.22)*9),y-.385);if(z[0]==='f')d=9;
  c.shape(d,R,{line:.0036});if(z==='arm'&&ax>.72)c.shape(I(Math.PI-Math.abs(c.arm)-.75,-1)*.045,R);
  if(z==='torso'){const f=c.z>0;const k=ss((y-.35)/.10),u=Math.abs(c.cu)*(1-k)+ax*k*.84;c.shape(f?front(c,()=>e1(u,y)):back(c,e2),R+'s');if(f){c.line(I(Math.abs(y-.150-.55*Math.min(.075,c.pu)),c.pu-.075),.0034,INK)}}
  if((z==='head'||c.eye)&&y>.55&&c.z>0){const u=Math.abs(c.fu),r=fr(u,y),e=le(u,y);T.lensAt(c,e,r);c.shape(r-.0016,INK);c.shape(r,'#f03c48w');c.shape(e-.0020,'#a8267cw');c.shape(e,'#f4f2f8w');const s=u-.066+.25*(y-.65);c.shape(I(e+.002,Math.abs(s+.018)-.007),'#e6e0fbw');c.shape(I(e+.002,Math.abs(s-.020)-.006),'#fbe8eew');c.shape(I(e+.002,Math.abs(s-.036)-.004),'#def0f6w')}}}};
