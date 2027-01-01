// Last Hunt Suit (Marvel's Spider-Man 2, 2023): leather mask with V cap and seams, narrow olive glass under a dark brow, open fur collar, two part spider plate, riveted straps. Source: refs/B.json
module.exports={oldEyes:false,area:false,material:'leather',tone:false,web:{kind:'slight',color:'#4e260f',width:.0022,grid:{head:12,headRing:.066}},sign:{raise:1},lens:{rim:.0030,depth:.0026,curve:.35,kind:'glass'},
paint:(T)=>{const{V,U,I,F,ink,front,back,px,join,ss,um}=T,O='#a3581b',OL='#c1762c',BR='#4a3527i',M='#8c4238',MD='#652c2a',Y='#e8b32c',FU='#b08f5fs',FD='#5f4e20',DK='#2c2325',INK='#0d0907';
 const vs=o=>V.shape({sym:true,scale:.01,res:1100,...o}),zz=(u,p,h)=>h*Math.abs(((u/p)%1+1)%1-.5)*2;
 const cap=vs({fillM:['M0 71.6L5.4 76.8L9.2 75.2L12.0 70.6L12.8 62.5L12.0 56L10.6 49L40 49L40 90L0 90']}),jaw=vs({stroke:[['M11.6 60.4L9.8 56.0L6.4 52.6L3.8 51.6',[1.0,1.7,1.5,.3]],['M7.0 53.4L5.9 56.6',[1.1,.1]],['M4.6 52.2L3.5 54.9',[1.0,.1]],['M9.4 55.6L8.9 58.9',[1.1,.1]]]});
 const le=V.shape({sym:true,fill:[V.smooth('M.0310 .6275L.059 .645L.086 .661L.1085 .6790L.110 .652L.100 .633L.077 .621L.052 .6195Z',[0,3])]}),fr=V.shape({sym:true,fill:[V.smooth('M.0120 .6245L.040 .652L.076 .678L.1040 .702L.1225 .735L.1240 .690L.120 .650L.107 .623L.078 .610L.044 .612Z',[0,4])]});
 const sp=vs({fillM:['M0 41.2L.9 41.6L1.1 43.0L1.8 41.4L2.5 40.4L2.7 38.6L1.7 36.6L0 35.6'],stroke:[['M1.9 40.2L4.6 40.4L6.4 42.0L10.0 41.4',[.9,1.0,1.0,.3]],['M2.2 39.0L5.2 38.8L7.8 38.4L10.6 36.2',[.9,1.0,1.0,.3]]]}),
  ab=vs({fillM:['M0 33.6L.8 33.8L2.0 31.8L1.9 28.6L0 25.0'],stroke:[['M2.4 34.0L4.6 31.0L4.4 26.4L2.6 23.4',[.7,1.1,1.0,.5]],['M7.4 32.2L7.9 27.4L6.4 21.6',[.9,1.0,.6]]]}),
  pla=vs({fillM:['M0 34.6L2.4 35.4L7.8 32.6L9.2 30.6L8.4 24.4L6.8 20.6L3.4 21.2L0 18.6']}),gur=vs({fill:['M3.0 36.8L6.8 34.2L13.6 35.8L13.2 37.6L7.2 36.4L4.2 38.2Z']}),pl2=vs({fillM:['M0 17.4L3.6 20.0L7.4 19.2L6.6 14.8L0 9.6']}),pl3=vs({fillM:['M0 8.4L5.4 12.4L9.6 12.2L9.4 9.2L0 2.6']}),
  sl=vs({stroke:[['M2.0 22.4L4.6 22.8',[.8,.8]],['M1.6 11.0L3.8 12.2',[.7,.7]]]});
 const pelt=vs({fill:['M5.2 60L5.4 48.6L6.6 43.4L8.0 38.4L10.4 37.2L13.0 39.4L16.0 43.2L19.4 45.4L19.0 60Z']}),pelB=vs({fillM:['M0 42.6L4 41.6L10 42.0L15.4 43.0L19.4 45.4L19.0 60L0 60']});
 // the fur itself is a real part (last_hunt.parts/build.js); here only its dark ground
 const furry=(c,d,a,b)=>{const e=d-zz(a+b*.6,.017,.008)+.006;c.shape(e-.0050,INK);c.shape(e,'#33241a')};
 const nt=(c,d,w=.0034)=>c.line(d,w,INK);
 return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0,H=z==='head'||c.eye;
  if(H){c.fill(O);const u=Math.abs(c.fu);if(y<(f?.512+.40*Math.max(0,Math.min(.10,u-.035)):.548)){c.shape(I(u-.034+.5*Math.max(0,.512-y),-c.z),MD,{line:.0035});if(f?u>.036:true)c.line(Math.abs(((c.y+.35*u)/.0125%1+1)%1-.5)*.0125,.0024,'#7d4110');return}
   ink(c,'#2b1408');if(f){c.shape(I(u-.030-.8*Math.max(0,y-.68),y-.75),'#bb6b24');c.drawWeb(-1,{w:.0022,color:'#4e260f'})}
   const k=f?cap(u,y):-1;c.shape(k,'#35292b',{line:.0040});if(f){c.shape(jaw(u,y),DK,{line:.0026})}
   if(f){const r=fr(u,y),e=le(u,y);T.lensAt(c,e,r);c.shape(I(r-.0085,k+.004),OL,{line:.0028});c.shape(r-.0014,INK);c.shape(r,DK);c.line(I(Math.abs(e-.0085),.655-.0+.3*(.06-u)-y),.0018,'#6b5a5e',r+.003);c.shape(e-.0015,'#120d06');c.shape(e,'#9a8b1a');c.shape(I(e,-le(u+.001,y+.0105)),'#5e5210');c.shape(I(e+.003,Math.abs(y-.640-1.1*(u-.074))-.0030),'#e4d864w')}return}
  c.fill(BR);
  if(z==='torso'){const q=px(c),u=um(c);
   if(f){// upper chest leather
    const up=I(U(u-.112-.05*ss((y-.40)/.06),9),.342+.10*Math.max(0,.06-u)-y);ink(c,INK);
    for(const[a,b]of[[.318,.0125],[.287,.0125],[.256,.0125]]){const s=I(Math.abs(y-a+.12*(u-.12))-b,I(.078-u,u-.215));c.shape(s,M,{line:.0036});c.shape(Math.hypot(u-.112,y-a)-.0036,'#d8ccd0s')}
    {const s=I(Math.abs(y-.135+.1*(u-.12))-.018,I(.098-u,u-.205));c.shape(s,M,{line:.0036});c.shape(Math.hypot(u-.112,y-.137)-.0036,'#d8ccd0s')}
    c.shape(up,O,{line:.0042});c.line(I(Math.abs(y-.455+.35*u),u-.10),.0028,'#5a2d10');c.shape(I(c.pu-.026+.55*(.505-y),.462-y),MD,{line:.0036});for(let i=0;i<4;i++)c.line(I(Math.abs(c.pu-.034-i*.0125-.55*Math.max(0,.0)-.18*(.52-y)),.462-y),.0022,'#7d4110');
    c.shape(gur(q,y)-.0065,INK);const p=pla(q,y);c.shape(p-.0060,INK);c.shape(p,O);c.shape(p+.0085,OL);c.shape(ab(q,y),INK);c.shape(gur(q,y),Y);c.line(I(Math.abs((((q*1.0+y*.3)/.026)%1+1)%1-.5)*.026,gur(q,y)),.0022,'#8a5d10');
    for(const P2 of[pl2,pl3]){const e=P2(q,y);c.shape(e-.0060,INK);c.shape(e,O);c.shape(e+.0070,OL)}c.shape(sl(q,y),INK);c.line(I(c.pu,.33-y),.0022,'#6b3a12');c.shape(front(c,sp),INK);
    c.shape(I(y-.052-.42*Math.max(0,Math.min(.14,u)-.02)+.0,-1),M);c.line(y-.052-.42*Math.max(0,Math.min(.14,u)-.02),.0090,O);c.line(y-.046-.42*Math.max(0,Math.min(.14,u)-.02),.0036,INK)}
   else{ink(c,INK);const b=Math.abs(c.bu);c.shape(I(b-.050+.03*ss((.3-y)/.2),y-.44),O,{line:.0045});c.shape(y-.105,M);c.line(y-.105,.0090,O);c.line(y-.111,.0036,INK)}
   furry(c,(f?pelt:pelB)(q,y)+(f?.022:.008),q,y);return}
  if(z==='arm'){const a=c.arm*.045,b=Math.abs(a);ink(c,INK);
   const kap=I(Math.abs(a-.004)-.050+.10*Math.max(0,ax-.25),I(.196-ax,ax-.318+.25*b));c.shape(kap,O,{line:.0046});c.shape(kap+.010,OL,{line:.0024});for(const q of[-.018,.018])c.shape(I(Math.abs(a-.004-q)-.0055,I(.228-ax,ax-.268)),INK);
   c.shape(I(b-.030,I(.350-ax,ax-.405)),M,{line:.0036});for(const q of[.362,.392])c.shape(Math.hypot(ax-q,b-.018)-.0034,'#d8ccd0s');
   const g=.500-ax;c.shape(g,O);if(g<0){c.line(Math.abs(((a/.0135)%1+1)%1-.5)*.0135,.0024,'#7d4110')}
   c.shape(I(.628-ax,ax-.690),DK,{line:.0045});c.line(Math.abs(ax-.659)-.012,.0024,'#6b5a5e',I(.628-ax,ax-.690));for(const q of[-.02,.02])c.shape(Math.hypot(ax-.659,a-q)-.0045,'#b9aeb0s');c.shape(.690-ax,MD,{line:.0045});c.shape(I(b-.022,.705-ax),O,{line:.0034});
   furry(c,I(Math.abs(ax-.487-.03*Math.cos(c.arm+2.6))-.020,-1),a,ax);const e=(f?pelt:pelB)(ax,y);if(ax<.215)furry(c,I(e,ax-.205),ax,y);return}
  if(z[0]==='f'){c.fill('#3b2b28i');c.line(I(F.near(ax,y,c.z)[1]-.012,-1),.003,INK);return}
  // legs: maroon leather trousers, orange edge above the knee, ribbed orange, laced boots
  const a=F.legA(ax,y,c.z),w=Math.cos(a-1.5),v=(a-1.5)*.066,t=y+.355-.030*w;c.shape(-1,M);ink(c,INK);for(const q of[-.17,-.215,-.26])nt(c,I(Math.abs(y-q-.55*Math.abs(v-.03)),I(-w,t*0-1)),.0030);
  c.shape(t,BR);c.line(t,.0085,O);c.line(t+.007,.0032,INK);c.shape(y+.565,O);if(y<-.56&&y>-.69)c.line(Math.abs(((a*.066/.0135)%1+1)%1-.5)*.0135,.0024,'#7d4110');
  const k=I(Math.abs(v)-.034-.10*(y+.50)*(y<-.50?1:-.3),Math.abs(y+.490)-.058);c.shape(k,O,{line:.0046});c.shape(k+.010,OL,{line:.0024});for(const q of[-.46,-.49,-.52])c.shape(I(Math.abs(y-q-.5*Math.abs(v))-.0042,Math.abs(v)-.017),INK);
  const b=y+.675-.02*w;c.shape(b,'#33251fi');ink(c,INK);if(b<0){c.line(b,.0080,O);c.line(b+.0065,.0032,INK);c.line(I(Math.abs(Math.abs(v)-.022),I(y+.70,-1.02-y)),.0040,O);for(let i=0;i<8;i++)c.line(I(Math.abs(y+.725+i*.036-.35*Math.abs(v)),Math.abs(v)-.019),.0034,'#8b8078');for(const q of[-.80,-.90])c.shape(I(Math.abs(y-q)-.009,.022-Math.abs(v)),DK,{line:.0030});c.shape(I(y+1.03+.0*w,.105-c.z),DK,{line:.0036});c.shape(y+1.094,INK)}
  if(y<-.60&&y>-.90)furry(c,I(Math.abs(Math.abs(a-1.5)-3.1416)*.066-.030,I(y+.625,-.86-y)),v,y);}}};
