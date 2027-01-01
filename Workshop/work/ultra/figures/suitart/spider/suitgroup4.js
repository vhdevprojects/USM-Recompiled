'use strict';
// Groups 4 and 5: the other 20 costumes of round 1. References were only looked at, everything is drawn by ourselves
const {V,U,I,Z,F,RED,INK,WHITE,em,front,back,eyes,ink,classicRed,ss,px,join,um,hand,armz,lin,poly,mark}=require('./sharedparts.js');
const S=[];let G=4;const A=(id,name,origin,price,order,paint)=>S.push({id,name,origin,price,order,shade:'mask',paint,suitgroup:G});
const E2=(c,f,b,bx)=>c.z>0||c.y>.47&&c.z>-.02?f(bx?px(c):c.cu,c.y):b((bx?px(c):c.bu),c.y);
const FERN={torso:26,torsoRing:.040,leg:10,legRing:.055},W='#cfd4dds';
const zz=(d,s,y)=>(o=>V.shape(Object.assign({sym:true,scale:.01*s,at:[0,y],pad:.02},o)))(d);// symbol of its own
const kpf=c=>c.zone==='head',tor=(c,f,b)=>c.z>0?f(px(c),c.y):b(px(c),c.y),arA=(c,f,b,x,w)=>join(c,c.z>0?f(c.ax,c.y):b(c.ax,c.y),x,w||.05);
const LA=c=>F.legA(c.ax,c.y,c.z),AA=c=>Math.abs(c.arm)*.045,ring=(v,q,w)=>Math.abs(v-q)-w,EYEONE={frame:.0065,inset:.008,col:WHITE,shade:'#a9b8c8w'};
const sickleShape=(c,col,t=.010,ins=.004)=>{if(!(c.eye||c.y>.56)||c.z<.07&&c.ax<.05)return;const e=F.lens(c.fu,c.y)+ins,q=F.lens(Math.abs(c.fu)-.002,c.y-t)+ins+.002;c.shape(I(e,-q),col)};
const oben=k=>poly('M0 80L40 80L40 '+k+'L0 '+k);
/* ---------- Classic (damaged) ---------- */
{const e1=em('smallOne',1.15,.385),e2=em('rund',1.25,.33),H='#dca083s',R2='#7d1a1c';
const rv=V.shape({scale:.01,res:900,fill:['M-9.6 43.4L-6.4 41.6L-5.0 39.2L-2.0 38.8L-.6 36.0L2.4 34.6L4.2 31.6L8.8 28.6L4.4 29.6L2.6 32.2L.2 32.4L-1.6 35.4L-4.2 36.0L-5.6 38.4L-8.0 40.4Z','M3.0 24.6L6.0 23.0L9.6 19.4L8.6 18.8L6.8 20.6L4.0 21.6Z','M-13.0 26.0L-10.6 26.4L-9.6 24.6L-12.6 23.4L-14.6 24.0Z','M-9.2 17.2L-6.4 16.6L-5.4 14.4L-8.0 14.8Z','M10.2 40.6L12.8 38.2L13.0 36.4L10.6 38.2Z']});
const rh=V.shape({scale:.01,res:900,fill:['M-10.4 41L-6.8 38.4L-3.6 33.6L-1.8 31.4L-4.8 32.6L-7.6 35.8Z','M4.2 20.6L8.0 22.4L11.2 21.4L8.2 20.0Z','M3.0 44L7.6 42.0L9.0 39.4L6.0 40.8Z']});
const lk=V.shape({res:900,fill:['M-.030 -.20L.004 -.222L.026 -.262L-.006 -.248L-.022 -.232Z','M.074 -.452L.106 -.438L.118 -.466L.092 -.478Z','M.05 -.66L.078 -.70L.082 -.75L.062 -.72Z']}),ak=V.shape({res:900,fill:['M.24 .030L.29 .044L.335 .026L.30 .022Z','M.46 .010L.52 .030L.585 .022L.55 .004L.50 .000Z','M.40 -.05L.43 -.036L.47 -.044L.44 -.058Z']});
A('classic_damaged','Classic Suit (Damaged)',"Marvel's Spider-Man (2018)",15,450,c=>{const z=c.zone;c.fill('#5064eei');ink(c);const d=classicRed(c,{arm:.043,glove:.42,boot:-.66});c.shape(d,'#c6312f');c.drawWeb(d,z==='head'?{w:.0036}:{w:.0038,...FERN});c.line(d,.0048);
 if(z==='torso'){mark(c,front(c,e1),INK,'#c6312f',.007);c.shape(back(c,e2),'#c6312fs',{line:.0045})}
 let t=9;if(z==='torso')t=c.z>0?rv(c.cu,c.y):rh(c.bu,c.y);if(z==='leg'){const a=LA(c)*.066;t=c.x<0?lk(a,c.y):lk(a+.05,c.y+.07)}if(z==='arm')t=c.x<0?ak(c.ax,c.arm*.045):ak(c.ax+.05,-c.arm*.045);
 c.shape(t-.0035,R2);c.shape(t,H,{line:.0032});
 if(z==='head'){const k=V2(c.fu,c.y);c.shape(k,'#5a1214',{line:.002})}
 eyes(c,{frame:.0075,inset:.008,col:WHITE,shade:'#a9b8c8w'})});
var V2=V.shape({scale:.01,res:900,fill:['M-9.6 74.6L-7.4 72.6L-5.8 69.4L-7.6 71.6Z','M3.6 57.4L6.6 55.4L8.0 53.0L5.6 55.2Z']});}
/* ---------- Stark and Upgraded: same cut ---------- */
{const kl={fillM:['M0 2.6L.9 2.0L.7 1.2L1.6 .4L1.3 -1.4L.6 -3.4L0 -4.0'],stroke:[['M.6 1.7L1.9 2.9L1.9 5.2',[.5,.55,.3]],['M1.0 .8L3.0 1.7L3.2 4.2',[.5,.55,.3]],['M1.2 -.2L3.0 -.8L3.2 -4.4',[.5,.55,.3]],['M1.0 -1.4L1.9 -2.6L1.9 -5.8',[.5,.55,.3]]]};
const bl={fillM:['M0 4.4L1.8 4.2L2.2 2.4L1.6 1.6L3.0 .8L3.0 -3.2L1.8 -5.8L0 -6.6'],stroke:[['M1.4 2.8L4.6 4.6L4.6 8.2L2.6 9.2',[1.5,1.6,1.5,1.2]],['M2.0 1.0L7.0 2.2L7.6 6.0',[1.5,1.6,1.3]],['M2.2 -1.0L7.0 -1.6L7.6 -5.6',[1.5,1.6,1.3]],['M2.0 -3.2L4.8 -5.2L4.8 -9.4L3.0 -10.4',[1.5,1.6,1.5,1.2]]]};
const e1=zz(kl,1.15,.375),e2=zz(bl,1.12,.33),e3=zz(kl,1.2,.375),e4=zz(kl,2.1,.345);
const pan=poly('M0 70L30 70L30 43.0L17.6 41.6L14.4 37L12.4 29L10.2 20L10.0 11.4L0 11.4'),bk=poly('M0 70L30 70L30 43L17.6 42.4L12 44.8L6 43.0L0 40.6');
const cutLine=o=>c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(o.g);ink(c);let d=kpf(c)?-1:9;
 if(z==='torso')d=U(tor(c,pan,bk),Math.abs(y-.088)-.026);if(z==='leg'){d=y+.60+.05*Math.cos(LA(c)*2);if(y>-.09&&c.z>0)d=U(d,I(.062-y,9))}
 if(z==='arm'){const a=AA(c);d=arA(c,pan,bk,o.arm(a,ax,c),.06);d=U(d,.505+.10*a/.14-ax)}if(z[0]==='f')d=-1;
 c.shape(d,o.r);c.drawWeb(d,{w:.0021,...(kpf(c)?{}:FERN)});c.line(d,z==='torso'||z==='arm'?.0085:.005,'#15171d');
 if(z==='arm')o.band(c,ax,AA(c));
 if(z==='leg'){c.line(d-.014,.0035,o.n,LA(c)*0-1)}
 if(z==='torso'){if(c.z>0)o.atFront(c,o.v(c.cu,y));else o.hint(c,o.h(c.bu,y));if(Math.abs(y-.088)<.022)c.line(I(ring(um(c),.12,0),-1),.005)}
 eyes(c,{frame:.0085,inset:.013,col:WHITE,shade:'#a9b8c8w'})};
A('stark','Stark Suit','Spider-Man: Homecoming (2017)',25,460,cutLine({g:'#4f70dci',r:'#d32a34',n:'#2c3b80',v:e1,h:e2,arm:(a,ax,c)=>I(a-.080+.014*ss((ax-.3)/.2),ax-.70),
 band(c,ax,a){c.shape(I(ring(ax,.345+a*.25,.007),a-.075),'#23262fi');c.shape(I(ring(ax,.63,.010),.015-a),'#23262fi',{line:.003});c.shape(I(ring(ax,.63,.004),a-.045),'#aeb6c4s')},atFront(c,e){mark(c,e,'#15161a','#d32a34',.006)},hint(c,e){c.shape(e,'#d32a34s',{line:.005})}}));
A('upgraded','Upgraded Suit','Spider-Man: Far From Home (2019)',25,470,cutLine({g:'#414857i',r:'#d8262f',n:'#555d6e',v:e3,h:e4,arm:(a,ax)=>I(a-.05+(ax-.17)*.9,ax-.235),
 band(c,ax,a){for(const q of[.545,.58])c.shape(I(ring(ax,q+a*.20,.0065),a*0-1),'#2b303ci');c.shape(I(ring(ax,.655,.008),-1),'#2b303ci')},atFront(c,e){c.shape(e-.0032,'#dfe3ear'.slice(0,7)+'w');c.shape(e,'#121318')},hint(c,e){c.shape(e,WHITE)}}));}
/* ---------- Negative: cut of the Advanced in black and white ---------- */
{const e1=em('advanced',1.18,.372),e2=em('advanced',1.4,.40),K='#3b4252i',N='#93a6b4';
const pan=poly('M0 70L9.6 70L10.8 47.4L13.2 42L11.6 34L9.6 25L8.0 17L7.2 12.0L4.0 7.0L0 3.6'),yo=poly('M0 70L9.4 70L10.0 49L8.6 44L4 39.6L0 37');
const side=V.shape({fill:['M-.050 .09L.050 .09L.044 -.06L.030 -.22L.012 -.42L.000 -.60L-.012 -.42L-.026 -.22L-.040 -.06Z']});
A('negative','Negative Suit',"Marvel's Spider-Man: Silver Lining (2018)",30,480,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(W);ink(c);let d=kpf(c)?-1:9;
 if(z==='torso'){d=tor(c,pan,yo);d=U(d,Math.abs(y-.083-(c.z>0?.35*Math.min(.0,um(c)-.10):0))-.014)}
 if(z==='leg'){d=side(LA(c)*.066,y);}
 if(z==='arm'){const a=AA(c);d=I(a-.030-.05*ss((ax-.30)/.16),.205+a*.7-ax);d=U(d,.60-ax)}if(z[0]==='f')d=-1;
 c.shape(d,K);c.drawWeb(d,{w:.0026,color:N,...(kpf(c)?{}:FERN)});c.line(d,.0045);
 if(z==='torso'){if(c.z>0){c.shape(e1(c.cu,y)-.0045,N);c.shape(e1(c.cu,y),'#0e0f13')}else c.shape(e2(c.bu,y),INK)}
 eyes(c,{frame:.007,inset:.011,col:WHITE,shade:'#a9b8c8w'})})}
/* ---------- Anti-Ock ---------- */
{const oz={fillM:['M0 3.6L1.3 3.0L1.6 1.6L1.0 .8L2.0 -.2L1.8 -2.6L0 -6.0'],stroke:[['M1.2 2.2L4.4 5.0L8.6 6.4L14.2 8.4',[1.3,1.5,1.3,.2]],['M1.5 1.4L6.6 3.4L10.8 1.6L12.8 -4.6',[1.2,1.5,1.3,.2]],['M1.5 .4L5.8 .8L8.6 -3.4L8.8 -13.0L6.4 -22',[1.2,1.4,1.3,1.1,.2]],['M1.4 -.6L3.6 -2.4L5.0 -8.0L4.2 -16.0L1.8 -26',[1.2,1.3,1.2,1.0,.2]]]};
const e1=zz(oz,1.02,.385),e2=zz(oz,.98,.385),Y='#f7dc2aw',D='#5c4c0c';
const pl=lin(['M5.4 52L9.6 45L17 42','M15.6 36L12.6 25L11.6 13','M9.6 10L4.6 5L0 3'],[.45,.5,.45]);
A('anti_ock','Anti-Ock Suit',"Marvel's Spider-Man (2018)",35,490,c=>{const z=c.zone,ax=c.ax,y=c.y,P='#707a90';c.fill('#3d4353i');ink(c);
 if(kpf(c)){c.line(I(Math.abs(Math.abs(c.fu)-.034-.35*Math.max(0,y-.70)),I(.665-y,-c.z)),.004,P)}
 if(z==='torso')c.shape(pl(c.pu,y),P);
 let d=9;if(z==='torso')d=E2(c,e1,e2);
 if(z==='arm'){const a=c.arm*.045;for(const q of[.27,.38,.50,.60])c.line(I(ax-q-.35*Math.abs(a-.01),Math.abs(a)-.075)===9?9:Math.abs(ax-q-.35*Math.abs(a))+(Math.abs(a)>.07?9:0),.004,P);d=U(I(Math.abs(ax-.45-.4*Math.abs(a-.012))-.0045,Math.abs(a-.012)-.018),I(Math.abs(ax-.56-.4*Math.abs(a-.012))-.0045,Math.abs(a-.012)-.018))}
 if(z==='leg'){const a=LA(c)*.066;for(const q of[-.17,-.31,-.45,-.60,-.75,-.90])c.line(y-q+.030*Math.cos(a/.066),.0042,P);for(const q of[-.31,-.60,-.75])d=U(d,I(Math.abs(y-q+.030*Math.cos(a/.066))-.0055,Math.abs(a-.085)-.018))}
 c.shape(d-.0065,D);c.shape(d-.003,INK);c.shape(d,Y);
 eyes(c,{frame:.0065,frameCol:D,inset:.011,col:Y,shade:'#c79a12w'})})}
/* ---------- MK II ---------- */
{const G2='#e2ac1f',GH='#ffd84as',K='#3d4252i';
const sp={fillM:['M0 4.0L1.1 3.2L1.2 1.4L2.6 0L2.6 -1.6L0 -5.0'],stroke:[['M.8 2.4L3.4 6.4L4.8 10.6',[1.0,1.2,.2]],['M1.2 1.4L6.0 4.6L12.6 7.4',[1.1,1.3,.2]],['M2.0 -.4L6.4 -1.0L9.6 .4L12.2 -1.4',[1.1,1.3,1.1,.2]],['M1.8 -1.8L4.6 -4.2L8.6 -6.4',[1.1,1.3,.2]]]};
const e1=zz(sp,1.0,.385),e2=zz(sp,1.0,.37),ba=poly('M0 32.6L2.2 31.6L5.4 27.6L6.2 23L5.2 17L3.6 12.6L0 10.4'),bb=poly('M0 33L2.0 31L4.4 27L3.4 21L0 14');
const li=lin(['M10.8 50L12.0 45.6L9.4 40.6L10.2 33L8.8 24L9.4 14L8.4 6L10.6 -4'],[.55,.6,.6,.6,.6,.6,.6,.5]),lb=lin(['M7 50L10.8 43L8.4 34L9.8 24L6.4 14L5.4 9'],[.6,.6,.6,.6,.6,.5]);
A('mk2','Spider Armor MK II','The Amazing Spider-Man #656 (2011)',30,500,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(K);ink(c);const f=c.z>0;let g=9;
 if(z==='torso'){const b=f?ba(c.pu,y):bb(c.pu,y);c.shape(b,GH,{line:.004});if(f){for(const q of[.27,.225,.18])c.line(y-q-.25*c.pu,.004,INK,b)}c.line(c.pu,.0035,INK,b);g=U(f?li(c.pu,y):lb(c.pu,y),E2(c,e1,e2))}
 if(z==='arm'){const a=c.arm*.045;g=I(Math.abs(Math.abs(a)-.034-.012*Math.sin((ax-.2)*15))-.0028,I(.22-ax,ax-.69));g=U(g,I(Math.abs(ax-.40-.5*Math.abs(a))-.003,Math.abs(a)-.04))}
 if(z==='leg'){const a=LA(c);g=I(Math.abs(Math.abs(a-.2)*.066-.050-.014*Math.sin(y*11))-.0032,-1.03-y);g=U(g,I(Math.abs(y+.50+.05*Math.cos((a-1.5)))-.0032,Math.abs(a-1.5)*.066-.05),y+1.103)}
 if(kpf(c)){g=I(ring(y,.735-.3*Math.max(0,c.ax-.05),.0045),c.z-.03);}
 c.shape(g-.0028,INK);c.shape(g,G2+'w');
 eyes(c,{frame:.004,inset:.004,ring:.0075,ringCol:G2+'w',col:'#14151a'});sickleShape(c,'#ffe06aw',.014)})}
/* ---------- MK III ---------- */
{const R='#cf2a30',K='#3b414fi',S1='#727b8d',C='#8ff0ffw';
const sp={fillM:['M0 4.4L1.0 4.0L1.4 2.4L.9 1.4L1.9 .4L1.6 -2.0L2.2 -5.0L1.2 -12L0 -17'],stroke:[['M1.0 2.8L3.6 5.4L5.2 9.6',[1.0,1.2,.6]],['M1.2 1.8L5.4 3.8L8.4 8.4',[1.0,1.2,.6]],['M1.5 .2L5.0 .2L6.4 -5L5.8 -12.4',[1.0,1.2,1.0,.2]],['M1.5 -1.2L3.4 -3.0L4.0 -9L3.4 -18',[1.0,1.1,.9,.2]]]};
const e1=zz(sp,1.0,.40),pan=poly('M0 70L30 70L30 48L12.8 47.4L11.4 42L8.8 34L7.4 26L6.0 17L3.4 12.4L0 11.4'),kap=poly('M12.0 47.6L14.6 43.4L14.0 38.6L17.6 36L40 36L40 70L12 70'),bp=poly('M0 48L7.0 47L8.8 41L6.2 33L6.8 26L4.6 17L2.6 12L0 11.6');
A('mk3','Spider Armor MK III','The Amazing Spider-Man #682 (2012)',35,510,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);let r=kpf(c)?-1:9;
 if(z==='torso'){for(const q of[.15,.19,.23,.27,.31])c.line(y-q-.30*Math.max(0,.17-c.pu),.0035,'#667086');r=f?pan(c.pu,y):bp(c.pu,y);
  c.shape(r,R,{line:.0045});if(f)c.shape(e1(c.cu,y),INK);else{c.line(I(Math.abs(c.pu)-.016,-1),.006,INK,r);for(let i=0;i<8;i++)c.shape(I(Math.abs(y-.15-i*.034)-.009,Math.abs(c.bu)-.013),S1,{line:.003})}
  c.shape(I(ring(y,.076,.020),.070-um(c)),S1,{line:.004});if(f)c.shape(I(ring(y,.085-.75*Math.max(0,.10-um(c)),.013),um(c)-.112),R,{line:.004})}
 const k=z==='arm'||z==='torso'?kap(z==='arm'?ax:px(c),y):9;
 if(z==='arm'){const a=c.arm*.045;c.fill('#66708499'.slice(0,7)+'i');ink(c);const p=I(Math.abs(a)-.070+.05*ss((ax-.24)/.09),ax-.315);c.shape(join(c,k,p,.05)-.007,R,{line:.004});c.shape(join(c,k,p,.05),S1,{line:.004});
  const b=.475-.05*Math.cos(c.arm)-ax;c.shape(I(b,ax-.69),R,{line:.0045});c.shape(I(Math.abs(a)-.012,I(.52-ax,ax-.66)),K,{line:.0035});c.shape(.69-ax,K)}
 if(z==='torso'){c.shape(k-.007,R,{line:.004});c.shape(k,S1,{line:.004})}
 if(z[0]==='f'){c.shape(I(.036-F.near(ax,y,c.z)[1],F.near(ax,y,c.z)[1]-.055),R,{line:.003})}
 if(z==='leg'){const a=LA(c);c.shape(I(Math.abs(a+.1)*.066-.030-.012*Math.cos((y+.2)*11),I(y+.06,-.40-y)),R,{line:.0045});c.shape(I(Math.abs(a-1.5)*.066-.034,ring(y,-.49,.040)),R,{line:.0045});const b=y+.62+.05*Math.cos((a-1.5)*2);c.shape(b,R,{line:.0045});c.shape(I(Math.abs(Math.abs(a-1.5)-1.35)*.066-.012,I(y+.70,-1.0-y)),K,{line:.0035});c.line(y+1.02-.2*Math.max(0,c.z-.03),.004)}
 if(kpf(c)){c.shape(-1,R);c.line(I(Math.abs(Math.abs(c.fu)-.100+.2*Math.max(0,.60-y)),y-.72),.004);c.shape(I(ring(y,.575,.018),c.z+.02),S1,{line:.0035});c.line(I(c.ax-.0,-c.z+.04),.0035)}
 eyes(c,{frame:.004,inset:.017,col:C,shade:'#48b8dcw'})})}
/* ---------- MK IV ---------- */
{const R='#d02a30',sp={fillM:['M0 3.8L1.1 3.2L1.3 1.8L.8 1.0L2.0 0L1.8 -2.6L0 -6.4'],stroke:[['M.9 2.4L3.0 4.4L3.7 7.4',[.6,.7,.12]],['M1.2 1.4L5.8 4.4L11.8 5.4',[.6,.75,.12]],['M1.4 .2L6.2 .2L9.6 -5.8',[.6,.75,.12]],['M1.4 -1.2L3.6 -3.2L4.6 -11',[.6,.7,.12]]]};
const bs={fillM:['M0 4.4Q3.4 4.0 4.0 1.0Q4.0 -3.0 0 -4.6'],stroke:[['M2.4 2.4L6.4 5.8L10.4 5.2',[1.5,1.6,.8]],['M3.4 .8L8.4 2.6L12.0 .4',[1.5,1.6,.8]],['M3.4 -.8L8.0 -1.8L11.0 -5.0',[1.5,1.6,.8]],['M2.2 -2.8L5.0 -5.8L6.4 -9.6',[1.5,1.6,.8]]]};
const e1=zz(sp,1.25,.39),e2=zz(bs,1.02,.315),pan=poly('M0 70L30 70L30 43L17.4 42.4L14.6 38L11.6 31L8.6 23.4L8.8 16L9.6 11.6L6.2 6.4L0 1.6'),bk=poly('M0 70L30 70L30 44.6L16 45L8 43L0 41');
const pl=lin(['M0 31.4L4.2 29.4L9.6 31','M0 25L4 23.4L8.6 25.4','M0 19L4 17.4L8.4 19','M4.0 38L8.4 35L12 38.4'],[.35,.45,.35]);
A('mk4','Spider Armor MK IV','The Amazing Spider-Man #1 (2015)',30,520,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#3f7fd6i');ink(c);let d=kpf(c)?-1:9;
 if(z==='torso')d=U(tor(c,pan,bk),c.z>0?ring(y,.088-.0*ax,.018)+(um(c)<.1?9:0):ring(y,.088,.022));if(z==='leg'){const a=LA(c);d=y+.70+.06*Math.cos((a-1.5));}
 if(z==='arm'){const a=c.arm*.045;d=arA(c,pan,bk,Math.abs(a+.008)-.085+.02*ss((ax-.3)/.1),.06)}if(z[0]==='f')d=-1;
 c.shape(d,R);c.drawWeb(d,{w:.0021,...(kpf(c)?{}:FERN)});if(z==='torso'&&c.z>0)c.shape(I(pl(c.cu<0?-c.cu:c.cu,y),d+.004),INK);c.line(d,.0055);
 if(z==='arm'){c.line(ax-.50-.3*AA(c),.004);c.line(ax-.665,.004)}
 if(z==='torso'){if(c.z>0){const e=e1(c.cu,y);c.shape(e-.0075,INK);c.shape(e-.0048,'#cfe6cfw');c.shape(e,INK)}else c.shape(e2(c.bu,y),R+'s',{line:.005})}
 eyes(c,{frame:.0095,inset:.011,col:'#dcf3e2w',shade:'#9ccfb2w'})})}
/* ---------- Fear Itself ---------- */
{const T='#12868f',L='#b6f2ffw',K='#3b4358i',B='#8f8675',e1=em('smallOne',1.6,.385);
const pan=poly('M0 70L30 70L30 46.4L17 45.8L13.2 41L10.6 33L8.2 22L7.0 12L3 6L0 3.4'),yo=poly('M0 70L30 70L30 45.6L16 45.6L10 44L0 43');
A('fear_itself','Fear Itself Suit','Fear Itself: Spider-Man #1 (2011)',35,530,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(K);ink(c);let d=kpf(c)?-1:9;
 if(z==='torso'){const s=.022,u=um(c)/s,v=y/s*.7,h=Math.abs(((u+v)%1+1)%1-.5),k=Math.abs(((u-v)%1+1)%1-.5);c.line(U(.5-h,.5-k)*s*.8,.0022,'#66728c');d=U(tor(c,pan,yo),ring(y,.086,.022))}
 if(z==='leg'){const s=.024,u=LA(c)*.066/s,v=y/s*.7,h=Math.abs(((u+v)%1+1)%1-.5),k=Math.abs(((u-v)%1+1)%1-.5);c.line(U(.5-h,.5-k)*s*.8,.0022,'#66728c');d=y+.66+.04*Math.cos(LA(c)-1.5);const q=I(Math.abs(LA(c)*.066-.01)-.0030,d*-1);c.shape(q,L)}
 if(z==='arm')d=arA(c,pan,yo,AA(c)-.060-.09*ss((ax-.24)/.08),.05);if(z[0]==='f')d=-1;
 c.shape(d,T);c.drawWeb(d,{w:.0052,color:'#0a4a54',...(kpf(c)?{}:FERN)});c.drawWeb(d,{w:.0027,color:L,...(kpf(c)?{}:FERN)});c.shape(Math.abs(d)-.0055,'#0a4a54');c.line(d,.0045,L);
 if(z==='torso'){if(c.z>0)c.shape(e1(c.cu,y),INK);else{const r=Math.hypot(c.bu,y-.36);c.shape(r-.036,B,{line:.004});c.shape(r-.026,'#15161c',{line:.003});c.line(r-.018,.003,'#6b6f7c')}}
 if(z==='arm'){const g=I(.475-.03*Math.cos(c.arm*2)-ax,ax-.665-.02*Math.cos(c.arm*2));c.shape(g,B,{line:.005});for(const q of[.52,.62])c.line(ax-q-.02*Math.cos(c.arm*2),.0042,'#4d463c',g);c.line(AA(c)-.040,.004,'#4d463c',g);const r=Math.hypot(ax-.572,c.arm*.045)-.021;c.shape(r-.006,'#4d463c',{line:.003});c.shape(r,'#f2f6fbw')}
 eyes(c,{frame:.009,frameCol:'#0c2f42',inset:.009,col:'#e3e6eaw',shade:'#8fa3b4w'})})}
/* ---------- Velocity ---------- */
{const R='#b9272f',C='#6fe9dfw',D='#123f45',K='#3d4a6ai';
const sp={fillM:['M0 3.4L1.8 3.0L2.2 .8L1.8 -1.8L1.0 -3.8L0 -4.4'],stroke:[['M1.4 2.2L4.2 4.6L8.2 3.8L11.6 6.8',[.9,1.0,.9,.7]],['M1.8 1.0L6.0 1.8L10.4 -.6L11.6 -6.6',[.9,1.0,.9,.15]],['M1.8 -.6L4.8 -1.4L7.0 -5L6.6 -14',[.9,.9,.8,.15]],['M1.4 -2.4L2.8 -4.2L3.6 -9L3.0 -20',[.8,.9,.8,.15]]]},
 bs={fillM:['M0 13L2.6 12.4L2.0 8L1.6 5.4L3.2 3.6L3.4 .4L2.4 -4L1.4 -9L0 -13'],stroke:[['M2.0 4.8L6.0 7.4L10.4 5.4L13.2 7.6',[1.2,1.4,1.2,.8]],['M2.6 3.0L7.4 3.6L11.4 .4L12.0 -5.6',[1.2,1.4,1.2,.2]],['M2.8 1.0L6.4 .2L8.8 -4L8.2 -12',[1.2,1.4,1.1,.2]],['M2.4 -1.0L4.8 -3.4L5.6 -8.6L4.4 -17',[1.1,1.2,1.0,.2]]]};
const e1=zz(sp,1.1,.385),e2=zz(bs,.98,.36),pan=poly('M0 70L30 70L30 45.4L17 44.4L14 42.4L10.6 44.8L6.0 45.4L3.6 47.6L0 48.4'),ln=lin(['M12.6 43L14.4 36L11.8 27L11.0 17L12.6 8L11 -3','M9.8 40L10.6 32L8.6 24L7.6 14L4.6 7L0 4.0'],[1.0,1.15,1.15,1.1,1.0,.7]);
A('velocity','Velocity Suit',"Marvel's Spider-Man (2018)",35,540,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(K);ink(c);let r=kpf(c)?-1:9;
 if(z==='torso'){c.shape(ln(c.pu,y),R,{line:.0025});r=tor(c,pan,pan)}if(z==='arm'){const a=c.arm*.045;r=arA(c,pan,pan,I(Math.abs(a)-.066+.05*ss((ax-.30)/.12),ax-.44+Math.abs(a)),.05);r=U(r,I(Math.abs(a)-.024-.014*Math.sin((ax-.46)*16),I(.49-ax,ax-.72)))}
 if(z==='leg'){const a=LA(c);r=I(Math.abs(Math.abs(a+.05)*.066-.032-.010*Math.sin(y*12))-.0065,-1.02-y);r=U(r,I(ring(y,-.49-.03*Math.cos((a-1.5)*2),.0045),Math.abs(a-1.5)*.066-.045),y+1.09)}
 c.shape(r,R,{line:.0045});
 if(kpf(c)){c.line(I(Math.abs(Math.abs(c.fu)-.045-.4*Math.max(0,.60-y)),y-.585),.0038);c.line(I(Math.abs(Math.abs(c.fu)-.030-.25*Math.max(0,y-.70)),.69-y),.0035)}
 if(z==='arm'){c.line(I(ax-.30-.6*AA(c),-1),.0035);const w=I(ring(ax,.60+.3*AA(c),.004),AA(c)-.03);c.shape(w,C,{line:.003})}
 if(z==='torso'){const e=E2(c,e1,e2,0);c.shape(e-.0055,D);c.shape(e-.0025,INK);c.shape(e,C)}
 if(z==='leg')c.shape(I(Math.abs(LA(c)*.066+.003)-.0025,I(y+.62,-.86-y)),C,{line:.0025});
 eyes(c,{frame:.0065,inset:.018,col:'#c8fff6w',shade:'#6fcfc6w'})})}
G=5;
/* ---------- Resilient ---------- */
{const R='#cd2a31',B='#5b86dci',N='#e6b9b9',Wh='#dfe5ecw';
const sp={fillM:['M0 4.6L1.4 4.0L1.5 2.4L1.0 1.6L2.2 .6L1.8 -2.4L1.0 -7.6L0 -11.4'],stroke:[['M1.0 3.0L3.0 5.4L3.6 8.6',[1.0,1.1,.2]],['M1.4 2.2L4.6 3.6L6.4 6.0L10.2 6.8L15.4 6.2',[1.0,1.2,1.1,1.0,.5]],['M1.6 .6L5.2 .4L7.0 -4.8',[1.0,1.2,.2]],['M1.4 -1.0L3.4 -3.0L4.0 -9',[1.0,1.1,.2]]]};
const e1=zz(sp,1.05,.36),e2=zz(sp,1.25,.35),yo=poly('M0 70L30 70L30 43L17 42.4L13.6 40.6L10.6 44.2L5.8 43.6L2.2 36.4L0 36'),rahm=lin(['M17.6 40.6L13.6 38.8L10.2 42.2L7.0 41.8L4.4 36.6L6.6 33.4','M3.4 27L5.6 17L10.6 10'],[.55,.65,.65,.65,.6,.3]);
const fl=poly('M0 70L30 70L30 41.2L17 40.4L13.6 38.6L10.4 42.2L6.6 41.6L3.4 35.0L0 34.4');
A('resilient','Resilient Suit',"Marvel's Spider-Man: Silver Lining (2018)",35,550,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(B);ink(c);let d=kpf(c)?-1:9,w=9;
 if(z==='torso'){d=tor(c,yo,yo);w=tor(c,fl,fl)}if(z==='arm'){const a=AA(c);d=arA(c,yo,yo,I(a-.075+.04*ss((ax-.26)/.10),ax-.36+a*.8),.05);w=d-.012;const g=.475+.05*Math.cos(c.arm*2)-ax;d=U(d,g);w=U(w,g-.011)}if(z[0]==='f')d=w=-1;
 if(z==='leg'){const a=LA(c);d=y+.90+.10*Math.abs(Math.cos((a-1.5)/2));w=d-.012}
 c.shape(w,Wh,{line:.0045});c.shape(d,R);c.drawWeb(d,{w:.0025,color:N,...(kpf(c)?{}:FERN)});c.line(d,.0045);
 if(z==='torso'){c.shape(I(rahm(c.pu,y),-w+.004),Wh,{line:.003});const e=E2(c,e1,e2);c.shape(e-.0035,INK);c.shape(e,Wh)}
 if(z==='leg')c.shape(y+1.10,Wh,{line:.003});
 eyes(c,{frame:.012,inset:.013,col:WHITE,shade:'#a9b8c8w'})})}
/* ---------- Spider-UK ---------- */
{const R='#d02a34',Wh='#e4e7ebw',e2=em('rund',1.35,.36);
const yo=poly('M0 70L30 70L30 43.6L18.6 41.8L15.2 36.4L9.8 41.6L6.0 42.4L5.6 17L0 17'),bk=poly('M0 70L30 70L30 45L16.6 45.6L8.4 45.0L0 43.2');
A('spider_uk','Spider-UK Suit','Edge of Spider-Verse #2 (2014)',25,560,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#3f78c4i');ink(c);let d=kpf(c)?-1:9;
 if(z==='torso')d=tor(c,yo,bk);if(z==='arm'){const a=c.arm*.045;d=arA(c,yo,bk,I(Math.abs(a)-.060+(ax-.17)*.45,ax-.29),.05)}
 if(z==='arm'||z==='torso')c.shape(d-.0115,Wh,{line:.0042});
 if(z==='arm')d=U(d,.655-.06*Math.max(0,Math.cos(c.arm))-ax);if(z[0]==='f')d=-1;if(z==='leg')d=y+1.095;
 c.shape(d,R);c.drawWeb(d,{w:.0032,...(kpf(c)?{}:FERN)});c.line(d,.0045);if(z==='torso'&&c.z<0)c.shape(e2(c.bu,y),R+'s',{line:.0045});
 if(z==='arm'){c.shape(ring(ax,.640,.007),'#b8923cs',{line:.003});c.shape(Math.hypot(ax-.640,(c.arm-.5)*.045)-.011,'#e070e8w',{line:.0035})}
 eyes(c,{frame:.0075,inset:.010,col:WHITE,shade:'#a9b8c8w'})})}
/* ---------- Aaron Aikman ---------- */
{const R='#cf2a32',N='#454f7ci',Si='#c6ccd6s';
const sp={fillM:['M0 3.4L1.3 2.8L1.5 1.4L1.0 .8L2.4 -.4L2.6 -3.0L1.6 -6.4L0 -8.4'],stroke:[['M1.0 2.0L3.2 4.6L5.6 9.0',[1.1,1.3,.3]],['M1.3 1.4L6.0 3.8L11.6 5.0',[1.1,1.3,.3]],['M1.7 0L6.0 -.2L10.0 -3.6',[1.1,1.3,.3]],['M2.0 -1.6L4.8 -3.8L6.4 -9.6',[1.1,1.3,.2]]]};
const e1=zz(sp,.95,.385),pan=poly('M0 70L9 70L11.6 48.4L13.0 46L13.0 40L10.6 34L8.0 28.6L6.4 20L6.4 13L0 13'),kap=poly('M13.4 70L40 70L40 38L18 37.4L15.2 39.4L13.4 44'),yb=poly('M0 70L9 70L12.6 47L13.4 41L8.6 38.4L0 37.4');
A('aaron_aikman','Aaron Aikman Armor','Edge of Spider-Verse #3 (2014)',35,570,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(N);ink(c);let d=kpf(c)?-1:9,k=9;
 if(z==='torso'){d=f?pan(c.pu,y):yb(c.pu,y);d=U(d,ring(y,.090-(f?.35*Math.max(0,.10-um(c)):0),.022))}
 if(z==='torso'||z==='arm')k=kap(z==='arm'?ax:px(c),y);if(z==='arm'){const a=AA(c);k=join(c,k,I(a-.082+.05*ss((ax-.23)/.09),ax-.31),.05);d=I(.47-.05*Math.cos(c.arm)-ax,ax-.70)}
 if(z==='leg'){const a=LA(c);d=y+.60+.05*Math.cos((a-1.5)*2);d=U(d,I(Math.abs(a-1.5)*.066-.036,ring(y,-.49,.050)))}
 c.shape(d,R);if(kpf(c)||z==='torso'&&y>.33)c.drawWeb(d,{w:.0020});c.line(d,.0055);c.shape(k,R,{line:.006});if(k<0)c.drawWeb(k,{w:.0020});
 if(z==='torso'&&f){for(const q of[.29,.25,.21,.17,.135])c.line(y-q+.35*Math.abs(c.pu),.0048,INK,I(d,y-.30));const e=e1(c.cu,y);c.shape(e-.0045,Si,{line:.0032});c.shape(e,INK)}
 if(z==='torso'){c.shape(I(ring(y,.088,.012),Math.abs(um(c)-.13)-.010),Si,{line:.0035})}
 if(z==='arm'){for(const q of[.52,.60])c.line(ax-q-.4*AA(c),.0045,INK,d);if(ax>.70)c.shape(-1,'#383f52i')}if(z[0]==='f')c.shape(-1,'#383f52i');
 if(z==='leg'){const a=LA(c);for(const s of[-.74,-.88])c.line(y-s-.05*Math.cos(a-1.5),.0045);c.shape(Math.hypot((a+.0)*.066,y+.67)-.020,Si,{line:.004});c.shape(Math.hypot((a+.0)*.066,y+.67)-.011,'#383f52i',{line:.003});c.line(y+1.0-.4*Math.max(0,c.z-.03),.0045)}
 if(kpf(c))c.line(I(Math.abs(Math.abs(c.fu)-.105+.1*(y-.6)),-1),.004);
 eyes(c,{frame:.0075,inset:.014,col:WHITE,shade:'#a9b8c8w'})})}
/* ---------- Iron Spider Armor (comic, without the arms) ---------- */
{const R='#c2242b',O='#e9c04c',GL='#e9c04cs';
const fe=poly('M0 47.0L4.2 46.4L8.6 48.6L12.2 47.6L16.8 44.6L22 45.0L22 42L16.6 41.0L13.6 36.6L12.8 30.0L10.0 24.4L5.6 18.0L0 11.4');
const cut=lin(['M1.6 40.4L6.0 43.8L10.8 45.4L18 43.4','M1.8 38.6L7.4 39.6L13.4 40.6','M1.8 36.8L6.4 35.4L12.6 33.4','M1.4 34.8L4.6 31.0L9.8 26.4','M.8 33L2.4 28L5.6 20.4'],[1.1,1.35,1.2,1.1]),kernel=poly('M0 41.6L1.5 40.8L1.8 38.6L1.4 36.4L2.4 34.2L1.6 30L0 26');
const bb=poly('M0 45L5 45.6L10 47L14 44.6L10.6 40L8.6 33L4.6 25L0 19'),bc=lin(['M1.4 40L5.4 43.6L10 44.6','M1.6 37.6L6 38.2L9.8 37.4','M1.4 35L4.6 32.4L6.8 28.6'],[1.2,1.3,.4]);
A('iron_spider','Iron Spider Armor','The Amazing Spider-Man #529 (2006)',35,580,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(R);ink(c);let g=9;
 if(z==='torso'||z==='arm'&&ax<.225){const u=z==='arm'?ax:px(c);g=(f?fe:bb)(u,y);if(z==='arm')g=I(g,Math.abs(c.arm)*.045-.06);c.shape(g,GL,{line:.005});const k=U((f?cut:bc)(u,y),kernel(u,y+(f?0:-.005)));c.shape(I(k,g+.004),R,{line:.0032})}
 if(z==='torso'){c.line(I(ring(y,.090-.3*Math.max(0,.10-um(c)),0),-1),.005)}
 if(z==='arm'&&ax>=.225){const a=c.arm*.045;const p=I(Math.abs(a)-.030+.03*ss((ax-.60)/.09)*0-.012*Math.sin((ax-.44)*13),I(.45+Math.abs(a)*.9-ax,ax-.69));c.shape(p,GL,{line:.005});c.shape(I(Math.abs(a)-.007,I(.50-ax,ax-.655)),R,{line:.0035});c.line(ax-.32-.5*Math.abs(a),.004);c.line(ax-.42+.4*Math.abs(a),.004)}
 if(hand(c)){const n=z[0]==='f'?F.near(ax,y,c.z)[1]:-1;if(z[0]==='f')c.shape(.062-n,GL,{line:.0035})}
 if(z==='leg'){const a=LA(c);c.line(I(Math.abs(a+.1)*.066-.022,-.42-y),.0045);const k=I(Math.abs(a-1.5)*.066-.032,ring(y,-.485,.038));c.shape(k,GL,{line:.0045});const b=y+.66-.10*Math.max(0,Math.cos(a-1.5));const p=I(b,-1.02-y,Math.abs(a-1.5)*.066-.052);c.shape(I(p,Math.abs(Math.abs(a-1.5)*.066-.034)-.013),GL,{line:.0045});c.line(I(b,-9),.0045);c.shape(I(y+1.045,.09-c.z),GL,{line:.004})}
 if(kpf(c))c.line(I(Math.abs(Math.abs(c.fu)-.030-.35*Math.max(0,y-.70)),.695-y),.004);
 eyes(c,{frame:.0125,inset:.007,ring:.0085,ringCol:GL,col:'#fff0b0w',shade:'#e0b84cw'})})}
/* ---------- Kumo ---------- */
{const R='#c93a2c',Bl='#7f9fc4',Ba='#3c5590',P='#444c5ei';
const bib=poly('M0 45.4L4.6 45.0L7.0 41.6L8.4 34L10.6 26L11.8 17L11.8 12L0 12'),em1=em('smallOne',.95,.345),em2=em('rund',1.1,.36);
A('kumo','Kumo Suit',"Marvel's Spider-Man 2 (2023)",30,590,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(R);ink(c);
 if(z==='arm'){const a=c.arm*.045,u=ax*30,v=a*46;const p=.013-Math.abs(((u+.8*Math.sin(v*1.4))%1+1)%1-.5)/30-.004*Math.sin(v*2.2)-.0065;c.shape(I(p,I(.20-ax,ax-.46),.020-Math.abs(a)),INK);c.shape(ring(ax,.625,.022),Ba,{line:.004});c.line(I(Math.abs(ax-.625-.012*Math.sin(c.arm*6)),-1),.0035,'#d9dfeaw',ring(ax,.625,.02))}
 if(z==='torso'){if(f){c.shape(I(Math.abs(c.pu-.074-.10*(y-.45))-.009,.40-y),INK);const b=bib(c.pu,y);c.shape(b,Bl,{line:.005});for(const q of[.115,.085,.055,.025]){const r=Math.abs(c.cu)*1.05+Math.abs(y-.325)*.9-q;c.line(r,q===.055?.0055:.0032,'#33466e',b)}c.shape(em1(c.cu,y),INK)}else{c.shape(U(I(Math.abs(Math.abs(c.bu)-.055-.32*Math.abs(y-.36))-.008,-1)),INK);const r=Math.hypot(c.bu/.075,(y-.29)/.085);c.line((r-1)*.075,.004);c.shape(em2(c.bu,y-.03),INK)}}
 if(z==='leg'){c.shape(-1,P);ink(c);const a=LA(c);for(const q of[-.60,-.70,-.80,-.90]){c.line(I(Math.abs(y-q-.045*Math.sin(a*1)),-1),.0055,'#d9dfeaw')}c.shape(y+1.01,'#e2e5eas',{line:.0045});c.line(I(Math.abs(c.z-.11),y+1.05),.004)}
 {let s=9;if(z==='torso')s=y-.110-.35*Math.abs(c.x)*(c.x<0?-.3:.6);if(z==='leg')s=-.12+.9*c.x-y;if(z==='torso')s=I(s,-.12+.9*c.x-y)
 if(s<9){c.shape(s,'#c9cdd6s',{line:.005});if(s<-.004){for(const q of[.035,.075])c.line(s+q+.02*Math.sin(c.x*30),.0035,'#8a92a2');const q=.020,u=(z==='torso'?um(c):LA(c)*.066+.1)/q,v=y/q,i=Math.floor(u)+Math.floor(v),d=(Math.abs(((u%1)+1)%1-.5)+Math.abs(((v%1)+1)%1-.5))*q-.0062;c.shape(I(d,s+.005),'#5a6172')}}}
 if(kpf(c)){const m=Math.hypot(c.fu/.100,(y-.630)/.108)*.1-.1,mk=c.z<.02?9:m;c.shape(-1,'#d9dce2s');ink(c);for(const q of[.03,.055])c.line(I(Math.abs(mk-q),-1),.0032,'#8a92a2');c.shape(mk,R,{line:.005});const u=Math.abs(c.fu);c.shape(I(mk+.006,Math.abs(u-.030-.22*Math.max(0,y-.655))-.0065-.03*Math.max(0,y-.66),.668-y),'#cdd2dbs',{line:.003});if(c.z>.03){const m2=I(u-.044,ring(y,.560+.30*u,.0145));c.shape(I(m2,mk+.004),'#aeb5c2s',{line:.004});c.line(y-.557-.30*u,.004,INK,I(m2,mk));for(const q of[.012,.028])c.line(u-q,.003,INK,I(m2,mk));c.shape(I(mk+.006,Math.abs(u-.066)-.012,ring(y,.585,.006)),'#cdd2dbs',{line:.003})}}
 eyes(c,{frame:.0065,frameCol:INK,inset:.010,col:WHITE,shade:'#a9b8c8w'});if(c.eye||y>.56){const r=Math.hypot(Math.abs(c.fu)-.060,y-.640);c.shape(I(r-.0085,F.lens(c.fu,y)+.012),INK)}})}
/* ---------- Tactical ---------- */
{const R='#d2302f',D='#565e70i',Gr='#7d8698',C='#8fe9f6w',e1=em('ff',.72,.405);
const li=lin(['M4.4 52L6.4 46.4L10.0 42.6L10.6 35L8.4 27L8.0 17L10.4 8','M8.0 52L9.6 47.6L13.6 43.6L14.4 36L12.2 26L11.8 14'],[.7,.8,.9,.9,.8,.8,.6]),pl=poly('M0 29.4L3.0 29.4L5.4 26.4L5.0 21L5.8 15.4L3.6 11.4L0 11'),li2=lin(['M0 50L0 40','M5 51L8.4 44L6.8 35L8.2 24L6 11'],[1.1,1.2,1.2,1.1,.9]);
A('tactical','Tactical Suit',"Marvel's Spider-Man 2 (2023)",35,600,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill('#a9b1bfs');ink(c);
 if(z==='torso'){const q=I(.150-um(c),y-.40,.10-y);if(um(c)<.24)c.shape(I(Math.abs(um(c)-.185)-.032-.010*Math.sin(y*22),y-.38),D,{line:.004});c.shape((f?li:li2)(c.pu,y),R,{line:.0035});if(f){const p=pl(c.pu,y);c.shape(p,D,{line:.005});for(const q of[.262,.215,.168])c.shape(I(Math.abs(y-q)-.015,Math.abs(c.pu-.020)-.011),Gr,{line:.003});c.line(c.pu,.004,INK,p);const e=e1(c.cu,y);c.shape(e-.006,'#c9ced7s');c.shape(e,R)}else{for(let i=0;i<7;i++)c.shape(I(Math.abs(y-.16-i*.036)-.010,Math.abs(c.bu)-.016),D,{line:.003})}c.shape(ring(y,.082,.014),D,{line:.004})}
 if(z==='arm'){const a=c.arm*.045;c.shape(I(Math.abs(a+.004)-.052,I(.225-ax,ax-.42)),D,{line:.0045});c.shape(I(.028-Math.abs(a),I(.46-ax,ax-.66)),D,{line:.0045});c.shape(I(Math.abs(Math.abs(a)-.024)-.0045,I(.45-ax,ax-.64)),R,{line:.003});c.shape(.665-ax,D,{line:.0045});c.shape(ring(ax,.655,.008),Gr,{line:.003})}
 if(z[0]==='f')c.shape(-1,D);
 if(z==='leg'){const a=LA(c),b=a*.066;c.shape(I(Math.abs(a+1.75)*.066-.050,I(y+.04,-.42-y)),D,{line:.0045});c.shape(I(Math.abs(b-.035-.05*ss((-.1-y)/.4))-.0055,I(y-.05,-.42-y)),R,{line:.003});c.shape(I(Math.abs(b+.03)-.0055,I(y-.05,-.42-y)),R,{line:.003});c.shape(I(ring(y,-.49,.062),Math.abs(a-1.4)*.066-.075),D,{line:.0045});c.shape(I(Math.abs(a-1.5)*.066-.026,ring(y,-.485,.034)),Gr,{line:.004});c.shape(I(Math.abs(a+.0)*.066-.022,ring(y,-.70,.062)),R,{line:.004});c.shape(y+.93+.05*Math.cos(a-1.5),D,{line:.0045});c.shape(I(ring(y,-1.02,.012),.02-c.z),R,{line:.003})}
 if(kpf(c)){c.shape(I(y-.545,-c.z+.0),D,{line:.004});c.shape(I(Math.abs(c.fu)-.016-.30*Math.max(0,y-.70),.690-y,-c.z+.0),D,{line:.004});c.shape(I(Math.abs(Math.abs(c.fu)-.046-.30*Math.max(0,y-.70))-.0065,.70-y),R,{line:.003});c.shape(I(.085-Math.abs(c.fu),-c.z+.03,y-.60),D,{line:.004});c.line(I(Math.abs(c.fu)-.0,y-.595),.0035)}
 eyes(c,{frame:.0105,frameCol:R,inset:.0,ring:.003,ringCol:INK,col:C,shade:'#4fb4d4w'});
 if(c.eye||y>.56)c.line(F.lens(c.fu,y)-.0105,.0035)})}
/* ---------- Purple Reign (Miles) ---------- */
{const G3='#7ee03aw',D='#1c3a12',Q='#8b909es',P=[104,70,170,.25];
const sp={fillM:['M0 3.8L1.2 3.0L1.4 1.4L2.4 0L2.0 -2.8L0 -7.2'],stroke:[['M1.0 2.2L4.0 5.4L8.4 7.8L16.6 9.0',[1.2,1.7,2.0,.6]],['M1.5 1.0L6.6 2.6L10.6 1.0L15.2 5.4',[1.2,1.6,1.5,.4]],['M1.8 -.6L5.4 -1.6L8.0 -6.4',[1.2,1.5,.2]],['M1.6 -2.0L3.4 -4.4L4.2 -11.6',[1.1,1.4,.2]]]};
const e1=zz(sp,1.03,.375),e2=zz(sp,1.05,.375),middleOf=poly('M0 80L40 80L40 40L16.6 38.6L13.6 33L10.0 26L8.4 17L6.6 10.4L0 10.4');
A('purple_reign','Purple Reign Suit',"Marvel's Spider-Man: Miles Morales (2020)",35,610,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(P);ink(c);
 if(kpf(c))c.drawWeb(-1,{w:.0023,color:'#a58fd8'});
 if(z==='torso'){const m=middleOf(px(c),y);if(m>-.02){c.shape(-m,Q);for(let q=.06;q<.40;q+=.036)c.line(y-q+.45*(um(c)-.19),.0035,'#4c5263',-m);c.line(m,.0095,INK);c.line(m,.005,G3)}}
 if(z==='leg'){const a=LA(c),b=Math.abs(a+.05)*.066-.052*(1-ss((-.02-y)/.5))-.002;c.shape(-1,'#474e63i');ink(c);c.shape(b,Q);for(let q=0;q>-.44;q-=.036)c.line(y-q-.4*(a*.066),.0035,'#4c5263',b);if(y>-.50){c.line(I(Math.abs(b),-.44-y),.0095);c.line(I(Math.abs(b),-.44-y),.005,G3)}c.line(I(ring(y,-.52-.02*Math.cos(a*2),0),-1),.0045);for(const q of[-.66,-.80])c.line(y-q-.05*Math.cos(a-1.5),.0045,'#8791a6');c.shape(y+1.085,G3,{line:.0045})}
 if(z==='arm'){const a=c.arm*.045;c.shape(I(.46-ax,ax-.655),'#474e63i',{line:.0045});c.shape(I(Math.abs(a)-.024,I(.50-ax,ax-.63)),Q,{line:.004});c.shape(I(Math.abs(a)-.006,I(.52-ax,ax-.61)),G3,{line:.003});c.shape(ring(ax,.645,.010),'#aab0bcs',{line:.0035});c.line(I(Math.abs(Math.abs(a)-.045),I(.24-ax,ax-.45)),.0045,G3)}
 if(hand(c)&&ax>.66)c.shape(-1,'#474e63i');if(z[0]==='f')c.shape(.050-F.near(ax,y,c.z)[1],P,{line:.003});
 if(z==='torso'){const b=ring(y,.080,.021);c.shape(b,'#474e63i',{line:.0045});if(b<0){const u=um(c)/.040;c.line((((u%1)+1)%1-.5)*.040,.0045,'#8791a6')}if(c.z>0)c.shape(I(Math.abs(c.pu)-.014,b+.006),G3,{line:.0035})}
 if(z==='torso'||z==='arm'&&ax<.24){const u=z==='arm'?ax:px(c),e=(c.z>0?e1:e2)(u,y);c.shape(I(e-.0045,z==='arm'?AA(c)-.07:-1),D);c.shape(I(e,z==='arm'?AA(c)-.066:-1),G3)}
 eyes(c,{frame:.0055,frameCol:'#1a1426',inset:.011,col:'#b4ff62w',shade:'#6cc42cw'})})}
/* ---------- Uptown Pride (Miles) ---------- */
{const Y='#e8bd2c',K='#424959i',sp={fillM:['M0 3.2L1.3 2.6L1.4 1.4L2.4 0L2.2 -2.8L0 -5.4'],stroke:[['M1.0 2.0L3.4 3.6L4.0 7.0',[.8,1.0,.3]],['M1.4 1.0L5.0 1.6L6.0 4.8',[.8,1.0,.3]],['M1.8 -.4L5.0 -1.0L5.8 -5.4',[.8,1.0,.3]],['M1.6 -1.8L3.4 -3.4L3.2 -8.6',[.8,1.0,.3]]]};
const e1=zz(sp,1.05,.36),e2=zz(sp,1.45,.355),vee=poly('M0 80L40 80L40 45.8L16.4 45.6L13.0 40.6L9.4 32L5.4 23L0 13.6'),vin=poly('M0 80L10 80L10 50L11.8 45L10.6 40.6L7.2 32L3.6 24L0 18.4'),vb=poly('M0 80L40 80L40 46.6L17 46L12.6 44.4L6 43L0 41.6'),vbi=poly('M0 80L10 80L10 50L11 47.6L5 45.6L0 44.6');
A('uptown_pride','Uptown Pride Suit',"Marvel's Spider-Man: Miles Morales (2020)",30,620,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);let o=9,i=kpf(c)?-1:9;
 if(z==='torso'){o=tor(c,vee,vb);i=(f?vin:vbi)(c.pu,y)}if(z==='arm'){const a=AA(c);o=arA(c,vee,vb,I(a-.050+.05*ss((ax-.2)/.16),ax-.345),.05);i=I(o+.010,.235-ax);c.line(I(ring(ax,.50+.3*a,0),-1),.004,'#79839a')}if(z[0]==='f')o=.034-F.near(ax,y,c.z)[1];
 if(z==='leg'){c.line(y+.56+.05*Math.cos((LA(c)-1.5)*2),.004,'#79839a');c.line(y+.99,.004,'#79839a')}
 c.shape(o,Y,{line:.0045});c.shape(i,K,{line:.004});c.drawWeb(i,{w:.0028,color:Y,...(kpf(c)?{}:FERN)});
 if(z==='torso'){const e=E2(c,e1,e2);c.shape(e-.0055,'#16171c');c.shape(e,Y+'s')}
 eyes(c,{frame:.003,inset:.012,ring:.0105,ringCol:Y,col:WHITE,shade:'#aab6c8w'})})}
/* ---------- Programmable Matter (Miles): splinters ---------- */
{const h=(x,y,z)=>{const s=Math.sin(x*127.1+y*311.7+z*74.7)*43758.5453;return s-Math.floor(s)};
const zell=(X,y,Z,s)=>{const a=X/s,b=y/s/1.5,g=Z/s,i=Math.floor(a),j=Math.floor(b),k=Math.floor(g);let m=[9,0,0,0,0],P=[];for(let u=-1;u<2;u++)for(let v=-1;v<2;v++)for(let w=-1;w<2;w++){const p=i+u,q=j+v,r=k+w,x=p+h(p,q,r),yy=q+h(q,r,p+7),zq=r+h(r,p,q+3),d=(a-x)**2+(b-yy)**2+(g-zq)**2;P.push([d,x,yy,zq,h(p+5,q,r)]);if(d<m[0])m=P[P.length-1]}
 let e=9;for(const n of P)if(n!==m){const l=Math.hypot(n[1]-m[1],n[2]-m[2],n[3]-m[3]);e=Math.min(e,(n[0]-m[0])/(2*l))}return[e*s,m[4]]};
const R='#ff4a3cw',e1=em('miles',1.35,.385),e2=em('symb',.86,.40),D='#5a1014';
A('programmable_matter','Programmable Matter Suit',"Marvel's Spider-Man: Miles Morales (2020)",35,630,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#434a5ci');const t=zell(ax,y,c.z,kpf(c)?.075:.095);if(!kpf(c)){const q=t[1];c.fill(y>.425?'#434a5ci':q<.15?'#a3acbbs':q<.34?'#6d7789':q<.44?'#5668a0i':'#434a5ci')}ink(c);c.line(t[0],.0038,!kpf(c)&&(t[1]>=.34||y>.425)?'#77829a':'#14161c');
 let d=9;if(z==='arm')d=.60-.03*Math.cos(c.arm*3)-ax;if(z[0]==='f')d=-1;if(z==='leg')d=y+.985+.03*Math.cos(LA(c)*3);
 c.shape(d,'#8e2326');c.drawWeb(d,{w:.0060,color:D,legRing:.034});c.drawWeb(d,{w:.0036,color:R,legRing:.034});
 if(kpf(c)){c.drawWeb(-1,{w:.0026,color:'#c93a34'})}
 if(z==='torso'){const n=.435-y+.35*Math.abs(c.cu)*(c.z>0?1:.4);if(c.z>0)c.drawWeb(n,{w:.0030,color:'#d9403a',...FERN});const e=E2(c,e1,e2);c.shape(e-.006,D);c.shape(e,R)}
 eyes(c,{frame:.0035,frameCol:'#e33c34',inset:.012,ring:.010,ringCol:INK,col:WHITE,shade:'#aab6c8w'})})}
/* ---------- S.T.R.I.K.E. (Miles) ---------- */
{const R='#d63026',O='#f0962aw',K='#454b5bi';
const sp={fillM:['M0 5.0L1.6 4.4L2.0 2.6L1.4 1.6L3.0 0L3.0 -3.2L1.8 -8L0 -11'],stroke:[['M1.4 3.2L4.2 6.8L6.2 11.0',[1.4,1.8,1.4]],['M1.8 2.2L7.0 4.8L12.6 5.0L15.6 7.2',[1.4,1.9,1.8,.6]],['M2.2 .2L7.2 .2L11.0 -3.6L11.0 -11',[1.4,1.8,1.6,.2]],['M2.2 -2.2L5.2 -4.4L7.0 -9.4L5.4 -21',[1.4,1.6,1.4,.2]]]};
const e1=zz(sp,.96,.375),bk=poly('M0 45L6.4 44L12.4 46.4L15.4 43L10.4 36.4L7.4 28L6.4 16L0 13'),bc=lin(['M0 44L0 14','M1 38L6 35L10 38.6','M1 29L5 26.6L7.4 28'],[1.0,.8,.5]);
A('strike','S.T.R.I.K.E. Suit',"Marvel's Spider-Man: Miles Morales (2020)",35,640,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);
 if(kpf(c)){const h2=y<.555&&c.z<.12?-1:9;c.shape(-1,R);c.drawWeb(-1,{w:.0042});const g=I(y-.522+.0*c.fu,-1);c.shape(g,K,{line:.0045});c.line(I(Math.abs(g+.009),-1),.0055,O)}
 if(z==='torso'){const k=I(.452+.34*Math.max(0,ax-.05)-y,ax-.125);c.line(I(Math.abs(c.pu-.118-.05*Math.sin((y-.1)*8)),y-.42),.0045,'#79839a');
  if(f){const e=e1(px(c),y);c.shape(e-.0052,'#5a2a0a');c.shape(e-.0022,O);c.shape(e,R+'s',{line:.0022})}else{const b=bk(c.bu<0?-c.bu:c.bu,y);c.shape(b-.0042,O,{line:.003});c.shape(b,R,{line:.003});c.shape(I(bc(Math.abs(c.bu),y),b),INK)}
  c.shape(ring(y,.080,.013),'#2f3440i',{line:.0045})}
 if(z==='arm'){const a=c.arm*.045;c.shape(I(ring(ax,.375+.25*Math.abs(a),.011),-1),R,{line:.0042});c.line(I(Math.abs(Math.abs(a)-.046),I(.20-ax,ax-.34)),.0045,O);const g=I(.455-.06*Math.cos(c.arm)-ax,ax-.675);c.shape(g-.0045,O,{line:.003});c.shape(g,R,{line:.003});c.shape(I(Math.abs(Math.abs(a)-.022-.010*Math.sin((ax-.45)*20))-.0055,g+.008),K,{line:.003});c.shape(I(Math.abs(a)-.0035,g+.014),O)}
 if(z[0]==='f')c.shape(.034-F.near(ax,y,c.z)[1],R,{line:.003});
 if(z==='leg'){const a=LA(c);c.line(I(Math.abs(Math.abs(a-.2)*.066-.050),-.44-y),.0042,'#79839a');c.shape(I(Math.abs(a-1.5)*.066-.036,ring(y,-.485,.035)),R,{line:.0045});const b=y+.92+.09*Math.cos(a-1.5);c.shape(b-.0045,O,{line:.003});c.shape(b,R,{line:.003});c.shape(y+1.09,K,{line:.004})}
 eyes(c,{frame:.0075,inset:.011,ring:.010,ringCol:O,col:'#fff2d8w',shade:'#e8b070w'})})}
/* ---------- Alex Ross: drawn after three reference pictures (head, upper body, arms); back and legs derived ---------- */
{const oz={fillM:['M0 5.2L1.4 4.8L2.3 3.7L2.5 2.4L1.9 1.1L.9 .4L0 .2','M0 -1.0L1.9 -1.3L3.2 -2.5L3.6 -4.6L3.2 -7.6L2.2 -10.6L.9 -13.2L0 -13.9'],
 stroke:[['M2.9 -2.0L5.6 1.2L7.4 4.6L10.8 8.6',[.8,1.1,1.0,.35]],['M3.3 -3.0L7.2 -.6L10.0 .6L11.0 5.2',[.8,1.1,1.0,.35]],['M3.5 -4.8L7.6 -4.4L9.8 -7.4L10.4 -12.6',[.8,1.1,1.0,.35]],['M3.2 -6.6L6.0 -7.6L7.6 -11.4L7.4 -17.6',[.8,1.1,1.0,.35]]]};
const e1=zz(oz,1.12,.385),e2=zz(oz,.82,.37),R='#cd2630',B='#2c4a86',N='#4a0a10',K='#101116';
const vo=poly('M0 80L26 80L24.5 45L22.5 40.5L17 38L13.2 32L9.6 24L5.6 14L1.6 5.4L0 3.6'),hi=poly('M0 80L26 80L24.5 45L21 41.5L14 37L8.5 28L3.6 18L0 13');
A('alex_ross','Alex Ross Suit','Alex Ross concept for Spider-Man (2002)',35,650,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(B);ink(c);let d=9;
 if(kpf(c))d=-1;
 if(z==='torso')d=tor(c,vo,hi);
 if(z==='arm'){d=ax-.232+.10*Math.max(0,.0+AA(c)-.05);d=U(d,.50-ax)}
 if(z[0]==='f')d=(z[6]==='2'||z[6]==='3')?9:-1;
 if(z==='leg'){const a=LA(c);d=y+.66-.05*Math.cos(a)}
 c.shape(d,R);
 if(kpf(c))c.drawWeb(d,{w:.0021,color:N,head:12,headRing:.050});else if(z==='torso'||z==='arm'&&ax<.30)c.drawWeb(d,{w:.0024,color:N,torso:16,torsoRing:.062});
 if(z==='arm'&&ax>.45){const a=c.arm,n=6,q=Math.abs(((a/(2*Math.PI)*n)%1+1.5)%1-.5)*2*Math.PI/n*.032;c.line(I(q,I(.503-ax,ax-.69)),.0028,N);c.shape(ring(ax,.505,.004),N);c.shape(ring(ax,.692,.0035),N)}
 if(z==='leg'){const a=LA(c),q=Math.abs(((a/(2*Math.PI)*8)%1+1.5)%1-.5)*2*Math.PI/8*.055;c.line(I(q,I(d,-.98-y)),.0028,N)}
 if(z[0]!=='f')c.line(d,.0048);
 if(z==='torso'){if(c.z>0)c.shape(e1(c.cu,y),K);else c.shape(e2(c.bu,y),K)}
 eyes(c,{frame:.0035,frameCol:'#1b1c21',inset:.0115,ring:.0022,ringCol:'#6d7078',col:'#0c0e13'});
 if(kpf(c)&&c.z>.05){const e=F.lens(c.fu,y)+.017,f=Math.abs(c.fu);c.shape(I(e,I(ring(y,.668+(f-.07)*.5,.0065),.055-f)),'#8fa3bbw');c.shape(I(e,ring(y,.628+(f-.07)*.25,.0028)),'#43536aw')}})}
/* ---------- costumes with 3D parts (parts: suitparts/tools/suits3d.js). The body below them ---------- */
A('scarlet_1','Scarlet Spider Suit','Web of Spider-Man #118 (1994)',30,660,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#cf2a2ci');ink(c);
 if(z==='torso'){c.shape(ring(y,.075,.020),'#5b4a35');c.shape(I(ring(y,.075,.014),ax-.014),'#b9b4a4')}
 if(z==='leg'){for(const h of[-.735,-.80]){c.shape(ring(y,h,.024),'#9a968e',{line:.003});c.line(ring(y,h,0),.0022)}}
 eyes(c,{frame:.006,inset:.004,col:WHITE,shade:'#a9b8c8w'})});
A('noir','Noir Suit','Spider-Man: Into the Spider-Verse (2018)',40,670,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#3a3d46i');ink(c);
 if(z==='torso'){c.fill('#4a4d57');ink(c);for(let k=0;k<9;k++)c.line(I(ring(c.pu,k*.018,0),y-.47),.0016,'#25272e')}
 if(z==='arm'&&ax>.60||z[0]==='f')c.fill('#1d1f25i');
 if(z==='leg'){if(y<-.62){c.fill('#1d1f25i');c.line(ring(y,-.62,0),.006)}}
 if(kpf(c)){c.fill('#2b2e36i');c.line(I(ring(c.fu,0,0),-c.z),.0028,'#0d0e12');const f=Math.abs(c.fu)-.052,h=y-.652,d=Math.hypot(f,h)-.035;if(c.z>.03){c.shape(I(ring(y,.652,.012),-(Math.abs(c.fu)-.075)),'#15161b');c.shape(d,'#8b909ds',{line:.005});c.shape(d+.0085,'#14161b');c.shape(d+.0115,'#e4e8eew');c.shape(I(d+.0115,-(Math.hypot(f-.010,h-.012)-.026)),'#a9b4c4w')}}});
const PE=em('smallOne',1.25,.33);
A('punk','Spider-Punk Suit','Spider-Verse #2 (2015)',40,680,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#c9303ai');ink(c);
 if(z==='head')c.drawWeb(-1,{w:.0036});
 if(z==='torso'){c.shape(y-.075,'#3f5fa8i');if(c.z>0)c.shape(PE(c.cu,y),INK);c.shape(ring(y,.075,.017),'#26272ei',{line:.003});for(let k=-3;k<4;k++)c.shape(I(ring(y,.075,.006),ring(um(c),Math.abs(k)*.035,.006)),'#cfd5dfw')}
 if(z==='leg'){const a=LA(c)*.066;c.fill('#3f5fa8i');ink(c);const kn=Math.hypot(a*1.3,(y+.47)*.8)-.034;if(c.z>0)c.shape(kn+.006*Math.sin(a*260),'#c9303ai',{line:.003});if(y<-.70){c.fill('#c9303ai');c.line(ring(y,-.70,0),.006);for(const q of[-.74,-.78,-.82])if(c.z>0)c.line(I(ring(y,q,0),Math.abs(a)-.020),.0036,WHITE)}}
 if(z[0]==='f'){c.fill('#c9303ai');c.shape(y+.955,'#e4e6eaw',{line:.004})}
 if(z==='arm'){if(ax<.54){for(const q of[.545])c.line(ring(ax,q,0),.004)}else c.drawWeb(-1,{w:.0032});c.shape(ring(ax,.555,.014),'#26272ei',{line:.003});for(let k=0;k<8;k++)c.shape(I(ring(ax,.555,.005),Math.abs(c.arm*.045-(k-3.5)*.030)-.005),'#cfd5dfw')}
 eyes(c,{frame:.0085,inset:.009,col:WHITE,shade:'#a9b8c8w'})});
A('homemade','Homemade Suit','Spider-Man: Homecoming (2017)',15,690,c=>{const z=c.zone,ax=c.ax,y=c.y,R='#c02e30i',B='#3f5c9ei';c.fill(B);ink(c);
 if(kpf(c)){c.fill(R);ink(c)}
 if(z==='arm'){c.shape(.615-ax,'#33353dI'.replace('I','i'),{line:.004});if(ax>.69){c.fill(R)}}
 if(z==='leg'){if(y<-.68){c.fill(R);ink(c);c.line(ring(y,-.68,0),.006);c.line(I(ring(y,-.74,0),-c.z),.003)}}if(z[0]==='f'){c.fill(R);c.shape(y+.955,'#2b2c33i',{line:.003})}
 if(kpf(c))c.shape(I(ring(c.y,.668,.010),c.z-.12),'#23242ai');eyes(c,{frame:.017,inset:.016,col:'#dfe6eew',shade:'#a9b8c8w'})});
module.exports=S.filter(s=>s.id!=='kumo');// Kumo put off: headscarf, wide trousers, hip cloth and mask need 3D parts
