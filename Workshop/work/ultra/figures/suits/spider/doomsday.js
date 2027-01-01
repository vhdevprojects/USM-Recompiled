// Doomsday Suit. Colour, surface, lens and front spider after refs/doomsday_from_user_4.jpg (neutral light) and doomsday_from_user.png; back, cuffs, hands and legs after _3.jpg (sheet), _2.jpg confirms the blue.
// Coloured metallic skin: patinated deep red, greyish navy with satin shine, very fine sparse engraved web, black raised lens frames, gunmetal spider. No cloth, no plates, no boots (only the soles are red).
module.exports={material:'metal',tone:false,area:false,oldEyes:false,web:{kind:'flat',loose:1,width:.0012,color:'#4a070d'},sign:{raise:1},lens:{scale:[1,1],move:[0,0],inset:.0008,frameTop:0,rim:.0008,depth:.0012,curve:.75,kind:'flat'},
paint:T=>{const{I,U,ss,V,px,poly}=T,{metall,scratchMarks,webnet,kpf,LA,rep,face,vs,both,lens}=require('./_a.js')(T),S=require('./_ross.js')(T);
const RED={mid:'#8a1019',dark:'#3a060c',edge:'#d23039',light:'#ec7f7c'},BLU={mid:'#0e1d2e',dark:'#050a11',edge:'#31536f',light:'#6d8ea8'};
const vf=poly('M0 70L30 70L30 43.0L19.4 39.8L16.6 38.2L14.6 36.4L12.8 33.4L9.8 27.6L5.8 21.6L0 14.0');
// front spider: separate head, long notched drop body, legs in pairs that do not touch it
const headPart=(u,y)=>Math.hypot(u/.93,y-.4420)-.0195,trunkBody=V.shape({sym:true,scale:.01,fill:['M0 40.1L1.5 39.8L2.5 39.1L2.95 38.0L2.95 36.6L2.72 34.4L2.28 32.0L1.78 29.9L1.35 28.4L.75 29.6L0 29.9']});
const legOne=vs({stroke:[['M1.5 39.9L8.0 42.7L6.7 48.2',[.24,1.10,.14]],['M1.0 40.7L5.5 44.0L4.5 49.1',[.24,1.0,.14]],['M2.9 39.4L8.6 35.7L7.7 31.6L5.0 24.6',[.24,1.15,1.0,.14]],['M3.9 37.4L6.1 34.8L5.5 31.2L3.3 23.6',[.24,1.05,.9,.14]]]});
const au=V.shape({sym:true,pad:.02,res:1600,fill:[V.smooth('M.0220 .6386L.0365 .6512L.0570 .6622L.0800 .6705L.0970 .6800L.1105 .6985L.1110 .6860L.1068 .6665L.0945 .6450L.0770 .6320L.0575 .6287L.0380 .6322Z',[0,5])]});
// frame: an outline of its own with true corners (a distance added to the glass would round them)
const fr=V.shape({sym:true,pad:.02,res:1600,fill:[V.smooth('M.0140 .6380L.0325 .6550L.0560 .6677L.0800 .6765L.0985 .6870L.1152 .7125L.1160 .6900L.1118 .6650L.0985 .6410L.0790 .6275L.0560 .6240L.0340 .6286Z',[0,5])]});
const nz=(x,y,z)=>{const s=(a,b)=>Math.sin(a+1.7*Math.sin(b));return .5+.25*s(x*21+z*9,y*17)+.17*s(y*37-x*13,z*31+x*19)+.08*s(x*71+y*53,z*67)};
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0,kp=kpf(c),n=nz(c.x,y,c.z);c.fill('#17304a');metall(c,BLU,.80);
 const U1=z==='head'?(f?c.fu:c.bu):z==='torso'?(f?c.cu:c.bu):z==='arm'?c.arm*.045:z==='leg'?LA(c)*.066:c.x,V1=z==='arm'?ax:z[0]==='f'?c.z:y;
 c.mix('#0a1521',.45*ss((n-.52)/.3));
 // red: brushed, patinated metal with dark clouds
 const rot=d=>{c.shape(d,'#b3151f');if(d<0){metall(c,RED,kp?(f?9:1.9):1);c.mix('#5c0810',.62*ss((n-.50)/.26));c.mix('#cf2b35',.30*ss((.36-n)/.2));scratchMarks(c,U1,V1,.030,'#d9565a',.22);scratchMarks(c,U1+.4,V1*1.1+.7,.030,'#4a060c',.36)}};
 let d=kp?-1:z==='torso'&&f?vf(px(c),y):S.red(c);if(d<.004)rot(d);
 const go=o=>()=>{c.drawWeb(d,{color:'#cf3c42',w:.0024,...o});c.drawWeb(d,{color:'#4a070d',w:.0012,...o})};
 if(kp)go({head:12,headRing:.070})();else if(z==='torso'||z==='arm'&&ax<.40)webnet(c,{n:16,ring:.080},go({}));
 if(z==='torso'||z==='arm'&&ax<.40){c.line(d,.0026,'#07080b');c.line(Math.abs(d+.0030),.0010,'#d9474c',d)}
 // cuff with long segments, dark edge and light rim so that it reads as raised
 const g=S.cuff(c);if(g<.008){c.shape(g-.0060,'#03050a');rot(g);if(g<0){const s=S.seg(c);c.line(I(s,g+.002),.0026,'#2a0406');c.line(I(Math.abs(s-.0030),g+.003),.0011,'#dd5558');c.line(I(Math.abs(ax-.5510),g),.0022,'#f08a86');c.line(I(Math.abs(ax-.6590),g),.0020,'#dd5558');c.line(I(Math.abs(ax-.5555),g),.0022,'#33050a')}}
 // palm and inner fingers red, red patch on the back of the hand
 if((z==='arm'||z[0]==='f')&&ax>.664){const e=U(S.hand(c),(c.ny+.10)*.03);if(e<.003){rot(e);c.line(e,.0022,'#05060c')}}
 if(z==='leg'&&y<-1.03)rot(U(I(y+1.066,.02),I(y+1.03,(c.ny+.70)*.05)));
 // small folds at the elbow
 if(z==='arm')for(const q of[.440,.455,.470,.484])c.line(I(Math.abs(ax-q-.006*Math.sin(c.arm*2+q*90)),Math.abs(Math.sin(c.arm*.8+q*60))*.06-.034),.0024,'#060d16');
 if(z==='torso'){const u=f?c.cu:c.bu;
  if(f){const b=trunkBody(u,y),k=headPart(u,y),l=legOne(u,y),e=U(b,k,l);both(c,()=>e,()=>e);c.shape(e-.0016,'#0a0607');c.shape(e,'#34383b');
   if(e<0){// gunmetal: light upper middle, dark sides, light edge at the top
    const m=b<k?ss((y-.340)/.045)*ss((.026-Math.abs(u+.004))/.018):0;if(b<0){c.mix('#1b1d1f',.75*ss((.352-y)/.04)+.35*ss((Math.abs(u)-.018)/.012));c.mix('#8f979b',.85*m)}
    if(k<0)c.mix('#1f2224',.6*ss((.446-y)/.015));if(l<0&&b>0)c.mix('#1c1e20',.5);
    c.mix('#50565a',.35*ss((n-.55)/.2));const o=U(trunkBody(u,y+.0016),headPart(u,y+.0016),legOne(u,y+.0016));c.shape(I(e+.0004,-(o+.0006)),'#a4abae')}}
  else{const e=S.back(u,y);both(c,()=>e,()=>e);c.shape(e-.0014,'#04060e');rot(e)}}
 if(face(c)&&kp){const u=Math.abs(c.fu),A=(p,q)=>au(u+p,y+q),e=A(0,0),r=fr(u,y);lens(c,e,r);
  // raised glossy black frame, lit only by a soft grey reflection on its upper side
  c.shape(r-.0009*ss((.700-y)/.012)*ss((u-.016)/.012),'#3a060b');c.shape(r,'#0c0d10');c.shape(I(r+.0010,-(fr(u,y+.0022)+.0010),-e+.0006),'#34393f');
  c.shape(e,'#07080b');
  // dark glass: soft grey reflection along the upper edge, a calm broad one below it, thin light at the lower edge
  const k=ss((u-.024)/.030)*ss((.112-u)/.030);c.shape(I(e+.0040,-(A(-.0015,.0105)+.0040)),'#22272c');c.shape(I(e+.0046,-(A(-.0015,.0062)+.0046),.0002-k*.003),'#444b52');
  c.shape(I(e+.0022,-(A(0,-.0060)+.0022)),'#1d2227')}}}};
