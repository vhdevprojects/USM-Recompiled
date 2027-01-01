// Spider Armor MK II (The Amazing Spider-Man #656, 2011): glossy black helmet, only two flame shaped yellow slits; diamond spider whose legs run on as lines. Source: refs/B.json
module.exports={oldEyes:false,material:'metal',web:{kind:'flat'},sign:{raise:1},lens:{rim:0,depth:0,curve:0,kind:'glow',glow:.35},
paint:(T)=>{const{V,U,I,F,ink,front,back,px,join,um,ss,lin,poly}=T,K='#1b1d23i',G='#e8b11cw',GH='#ffd447w',M='#5d6472',INK='#08090b';
 const zz=(d,s,y)=>V.shape({sym:true,scale:.01*s,at:[0,y],pad:.02,...d});
 const e1=zz({fillM:['M0 4.6L1.6 1.7L.8 .4L1.3 0L3.6 -2.5L0 -6.9']},1,.390),
  e2=zz({fillM:['M0 5.0L1.7 1.9L.8 .4L1.4 0L4.3 -3.6L0 -15.4']},1,.37);
 const li=V.shape({sym:true,scale:.01,res:1200,stroke:[['M1.0 38.2L5.6 40.8L3.4 46.0L4.2 52',[.45,.6,.6,.6]],['M1.2 37.9L9.8 39.0L11.4 43.8L14.6 48.6L18 50.6L23 50.6',[.45,.6,.6,.6,.6]],['M1.2 37.5L10.0 36.4L8.6 27.0L6.4 17.6L6.0 7.0L6.6 -6',[.45,.6,.6,.6,.6,.6]],['M1.2 37.1L6.3 35.0L4.6 22L3.4 13L3.0 4L1.6 -2.6L0 -4.4',[.45,.6,.6,.6,.6,.6,.6]]]}),
  lb=V.shape({sym:true,scale:.01,res:1200,stroke:[['M1.0 37.4L5.6 40.0L3.6 45.2L4.4 52',[.45,.6,.6,.6]],['M1.2 37.1L9.6 38.2L11.2 43.4L14.6 48.4L18 50.4L23 50.4',[.45,.6,.6,.6,.6]],['M1.2 36.7L9.4 35.6L8.2 26.4L6.6 16L6.4 7',[.45,.6,.6,.6,.5]]]});
 const ey=V.shape({sym:true,fill:[V.smooth('M.0190 .622L.022 .641L.040 .647L.066 .652L.090 .664L.106 .682L.1175 .702L.113 .674L.100 .650L.078 .633L.050 .626L.034 .627Z',[0,6])]});
 const hl=V.shape({sym:true,fill:[V.smooth('M.030 .738L.058 .729L.071 .709L.074 .694L.060 .700L.036 .716Z',[0,1,3,4]),V.smooth('M.1080 .640L.1130 .628L.106 .596L.090 .566L.068 .545L.050 .537L.072 .556L.090 .582L.102 .610Z',[0,5])]}),hs=V.shape({sym:true,fill:[V.smooth('M.036 .732L.055 .7255L.065 .710L.058 .711L.040 .721Z',[0,1,3,4])]});
 const mesh=(c,d,a,b)=>{c.shape(d,M,{line:.004});const p=.0125,w=v=>Math.abs((v/p%1+1)%1-.5)*p;if(d<0)c.line(I(U(w(a),w(b)),d),.0024,'#2a2e37')};
 return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.own=true;c.fill(K);ink(c,INK);let g=9;
  if(z==='torso'){const u=um(c);mesh(c,I(.128-u-.25*Math.max(0,y-.20),I(y-.265-.4*Math.max(0,u-.16),.112-y),u-.262),u,y);
   g=(f?li:lb)(px(c),y);const q=px(c),e=f?front(c,()=>e1(q,y)):back(c,()=>e2(q,y));c.shape(g-.0030,INK);c.shape(g,G);c.shape(e-.0030,INK);c.shape(e,G);c.shape(I(e+.006,c.pu-.03+.0*y),GH);return}
  if(z==='arm'){const a=c.arm*.045,m=I(.074-Math.abs(a)+.03*ss((ax-.34)/.08),I(.215-ax,ax-.435));mesh(c,m,a,ax);
   // the leg of the spider runs over the shoulder along the arm to the back of the hand
   g=join(c,(f?li:lb)(ax,y),I(Math.abs(a-.012)-.0030,ax-.74),.05);c.line(I(Math.abs(ax-.455-.12*Math.abs(a)),-1),.0042,'#4c5a72');c.line(Math.abs(ax-.700),.0036,'#4c5a72');g=I(g,ax-.74)}
  if(z==='leg'){const a=F.legA(ax,y,c.z),b=(a-1.62)*.066;const k=I(Math.hypot((((a+2.0)%6.283+6.283)%6.283>3.1416?((a+2.0)%6.283)-6.283:(a+2.0)%6.283)*.066/.6,(y+.48)/1.5)-.042,-9);mesh(c,k,a*.066,y);
   if(y>-.12&&ax<.055&&f)g=li(px(c),y);g=U(g,I(Math.abs(b+.004)-.0030,I(-.655-y,y+.02)));
   g=U(g,I(Math.abs(y+.655-.030*(1-Math.cos(a-1.62)))/1.05-.0030,I(a-1.62,-1.9-a)));c.line(I(Math.abs(y+.965-.02*Math.cos(a-1.5)),-1),.0036,'#4c5a72')}
  if(z==='head'){if(c.z>0&&y>.55){const h=hl(Math.abs(c.fu),y);c.shape(h-.0022,INK);c.shape(h,'#33587cw');c.shape(hs(Math.abs(c.fu),y),'#7fa9ccw')}if(y>.55&&c.z>0){const e=ey(Math.abs(c.fu),y);T.lensAt(c,e,e-.002);c.shape(e-.0022,'#7a3d08');c.shape(e,'#ffb02ew');c.shape(e+.0042,'#ffd860w')}}
  c.shape(g-.0030,INK);c.shape(g,G)}}};
