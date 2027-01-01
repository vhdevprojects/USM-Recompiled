// Spider-Man 2099 white suit (2015 comic, game render 2018): white shell mask, slits under a red bar, red collar, red skull on the white stomach plate, cyan lights. Sources: refs/A.json
module.exports={tone:false,sheen:1,web:{kind:'flat'},sign:{raise:1.2},lens:{rim:.0010,depth:.0020,curve:.1,kind:'curved'},
paint:T=>{const{I,U,F,ink,ss,px,um,V,poly}=T,{kpf,LA,AA,ring,rep,face,vs,both,lens}=require('./_a.js')(T),K='#2a2b2fi',K2='#44474e',W='#e6e7e9w',WS='#b9bfcaw',WL='#7c8492',R='#cc241e',R2='#e6502c',RD='#6e0d10',C='#45e6d2w';
const kr=poly('M0 70L30 70L30 50.2L20 49.8L17.0 47.6L14.6 43.4L10.8 38.6L6.8 35.0L3.0 33.6L0 33.0'),wp=poly('M0 40L8 39L13.4 42.6L12.6 36L11.6 30L10.4 22.0L7.0 17.4L5.8 12L0 5.0');
const st=vs({stroke:[['M.7 33.4L3.6 40.4L2.4 44.0L3.6 50.4',[.8,.8,.7,.6]],['M2.4 34.4L8.6 39.2L12.6 45.0L18 49.0',[.9,1.0,.9,.7]]]});
const sk=vs({fillM:['M0 34.4L1.6 33.0L0 31.2'],stroke:[['M1.4 32.6L3.2 32.0L3.6 29.6L2.6 26.0L1.7 16.6',[1.1,1.4,1.2,1.0,.15]],['M2.0 33.4L4.2 34.6L8.2 31.4L6.6 28.4L5.9 24.4L4.6 18.6',[1.1,1.4,1.5,1.3,1.0,.15]]]});
const bk=poly('M0 70L30 70L30 49.6L15.6 48.0L10.0 44.4L6.6 38.4L6.2 33.0L10.4 28.4L9.0 25.6L3.6 29.4L1.4 34L1.2 38L0 38'),bw=poly('M0 38L6 33L13.0 35.4L12.0 27L10.0 18.4L5.8 14L4.6 9.6L0 6.6');
const mk=V.shape({sym:true,fill:['M.0130 .6420L.0480 .6700L.0900 .6960L.1000 .7340L.1240 .7520L.1290 .7360L.1120 .7240L.1060 .6860L.1130 .6650L.1060 .6460L.0960 .6500L.0980 .6700L.0860 .6790L.0520 .6560L.0400 .6440L.0380 .5880L.0290 .5560L.0260 .6000L.0250 .6340Z']});
const au=V.shape({sym:true,fill:[V.smooth('M.0410 .6440L.0530 .6550L.0860 .6770L.0960 .6690L.0930 .6490L.0780 .6360Z',[0,1,2,3,4,5])]});
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c,'#070708');c.sheen([.7,.35,.5],.91,K2);c.sheen([-.8,.1,.4],.93,'#3b3e45');
 const ln=(q,w=.0026,col='#08080a')=>c.line(q,w,col),sh=(d,col,k='#0a0a0c')=>{c.shape(d,col);c.line(d,.0040,k)},li=d=>{c.shape(d-.0050,'#0b3f3a');c.shape(d,C);c.shape(d+.0036,'#e6fffbw')};
 if(kpf(c)){c.fill(W);const u=c.z>0?Math.abs(c.fu):.2;if(c.z>.0&&!c.eye){ln(I(Math.abs(u-.052-.25*(y-.56)),I(.50-y,y-.585)),.0020,WL);ln(I(Math.abs(y-.565+.12*u),u-.050),.0018,WL);ln(I(Math.abs(y-.538),u-.040),.0016,WL)}if(c.z<0)ln(Math.abs(y-.655-.05*c.ax),.0024,WL);
  if(y<.505){c.shape(I(y-.500,-(c.z-.055)),R);if(c.z<.055)ln(Math.abs(y-.500),.0036)}
  if(face(c)){const e=au(c.fu,y),m=mk(c.fu,y);c.shape(m-.0020,RD);c.shape(m,R);c.shape(I(m+.0028,-(mk(c.fu,y+.003)+.0028)),R2);lens(c,e,e-.0016);c.shape(e-.0016,WL);c.shape(e,'#ffffffw');c.shape(I(e,-(au(c.fu,y+.007))),WS)}}
 if(z==='torso'){const q=f?c.cu:c.bu,v=Math.abs(q);if(f){sh(wp(px(c),y),W);if(wp(px(c),y)<0){for(const k of[.205,.262])ln(I(Math.abs(y-k-.35*v+.02),.35-k*0-v>0?-1:1),.0018,WL);ln(I(v,ring(y,.15,.05)),.0018,WL);for(const k of[.36,.335,.31,.285])ln(I(Math.abs(y-k-.5*(v-.10)),.092-v),.0034,'#33353b')}
   sh(kr(px(c),y),R);const k=kr(px(c),y);if(k<0){c.sheen([-.35,.6,.6],.90,'#e8452c');ln(I(Math.abs(y-.455+.2*v),k),.0022,RD)}
   const s=st(q,y);sh(s,W);const e=both(c,sk);c.shape(e-.0026,'#2a0506');c.shape(e,R);c.shape(e+.0050,R2)}
  else{sh(bw(px(c),y),W);ln(I(Math.abs(v-.020),I(.10-y,y-.27)),.0018,WL);sh(bk(px(c),y)-.0085,W);sh(bk(px(c),y),R);const s=I(v-.0085,.300-y);sh(s,W);for(const k of[.36,.41,.455])ln(I(Math.abs(y-k),s),.0026,WL);li(I(Math.abs(y-.168-.42*(v-.046))-.0065,Math.abs(v-.046)-.017))}
  const u=um(c);li(I(Math.abs(y-.105-.5*(u-.135))-.0062,Math.abs(u-.135)-.018))}
 if(z==='arm'){const a=c.arm*.045;sh(I(ax-.262+.6*Math.abs(a+.01),.165-ax),R);c.shape(I(ax-.245+.6*Math.abs(a+.01),I(.20-ax,Math.abs(a)-.010)),R2);
  li(I(ring(ax,.292,.0060),Math.abs(a-.012)-.017));li(I(ring(ax,.425,.0055),Math.abs(a-.052)-.013));
  const p=I(ring(ax,.585,.115),Math.abs(a)-.044+.25*Math.max(0,.52-ax)+.2*Math.max(0,ax-.68));sh(p,W);if(p<0){ln(I(Math.abs(Math.abs(a)-.024),p),.0018,WL);sh(I(Math.abs(a)-.0085,ring(ax,.585,.100)),R)}for(const q of[-.085,.090])ln(I(Math.abs(a-q),I(.30-ax,ax-.66)),.0022)}
 if(z==='leg'){const b=LA(c)*.066,B=b-.104;ln(I(Math.abs(B-.045),I(y+.03,-.48-y)),.0024);ln(I(Math.abs(B+.048),I(y+.03,-.48-y)),.0024);li(I(Math.abs(b-.050)-.0065,ring(y,-.440,.024)));
  // outer shin stripe, calf shell, white shoe
  const k=y+.60-.0;const back=I(Math.cos(LA(c)-1.57)+.12,1)*.066;sh(I(U(back,Math.abs(b)-.040),I(y+.655,-1.2-y)),W);ln(I(Math.abs(y+.83-.05*Math.cos(LA(c))),back),.0022,WL);const s=I(Math.abs(b-.052+.02*ss((-y-.80)/.2))-.0125,y+.585);sh(s,R);c.shape(I(s+.0085,y+.60),R2);sh(y+.985-.35*Math.max(0,c.z-.03),W);if(y<-1.0)ln(Math.abs(y+1.082),.0040,WL);if(c.z>.03)sh(I(Math.abs(b-.080)-.010,ring(y,-.96,.06)),R)}
 if(z[0]==='f'){c.sheen([.4,.6,.5],.88,K2)}}}};
