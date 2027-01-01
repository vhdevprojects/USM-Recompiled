'use strict';
// Group 2
const {V,U,I,Z,F,RED,INK,WHITE,em,front,back,eyes,ink,classicRed,ss,px,join,um,hand,armz,lin,poly,mark,LENS_RAIMI}=require('./sharedparts.js');
const S=[],A=(id,name,origin,price,order,paint)=>S.push({id,name,origin,price,order,shade:'mask',paint});
const E2=(c,f,b,bx)=>c.z>0||c.y>.47&&c.z>-.02?f(bx?px(c):c.cu,c.y):b((bx?px(c):c.bu),c.y);
const FERN={torso:26,torsoRing:.040,leg:10,legRing:.055};
/* Advanced 2.0: red only as a chest area down to the waist, white edges, blue legs without a web */
{const e1=em('advanced',1.28,.372),e2=em('advanced',1.24,.362);
const pan=poly('M0 70L30 70L30 47L17 46.6L14.6 41L13.6 34L10.8 26L8.6 18L7.6 11.6L4.4 7.2L0 3.4');
A('advanced_2','Advanced Suit 2.0',"Marvel's Spider-Man 2 (2023)",30,160,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#5264f0i');ink(c);
 if(z==='leg'&&y<-.96){const toe=.118-c.z,heel=I(y+1.02+.3*(c.z+.03),c.z+.030),r=U(toe,heel);c.shape(r-.010,WHITE,{line:.0035});c.shape(r,RED,{line:.0035});c.shape(y+1.106,WHITE,{line:.0035});return}
 let d=z==='head'?-1:9;if(z==='torso'){d=c.z>0||y>.485?pan(px(c),y):9;if(c.z<=.005)d=U(d,.445-y+ax*.22,Math.abs(y-.083)-.013);else d=U(d,I(Math.abs(y-.083-(.10-Math.min(.1,um(c)))*-.35)-.013,.075-um(c)))}
 if(z==='leg'&&y>-.08&&c.z>0)d=U(d,9);
 if(armz(c)){const a=Math.abs(c.arm)*.045;d=z==='arm'?U(I(a-.052+.05*ss((ax-.2)/.2),-9),.60-ax):-1}
 if(z==='torso'||z==='arm')c.shape(d-.0085,WHITE,{line:.003});c.shape(d,RED);c.drawWeb(d,{w:.0032});c.line(d,.004);
 if(z==='arm'){const t=I(Math.abs(Math.abs(c.arm)-1.0)*.040-.005-.012*ss((ax-.52)/.2),.44-ax),h=I(.705-ax,Math.abs(c.arm)*.04-.050);c.shape(U(t,h),WHITE,{line:.0035})}
 if(z==='torso'||z==='arm'){const e=c.z>0||y>.47&&c.z>-.02?e1(c.cu,y):e2(c.bu,y);c.shape(e-.0026,INK);c.shape(e,WHITE)}
 eyes(c,{frame:.007,inset:.010,col:WHITE,shade:'#a9b8c8w'})})}
/* Classic: comic red and blue, small symbol at the front, thick round one at the back */
{const e1=em('smallOne',1.15,.385),e2=em('rund',1.25,.33);
A('classic','Classic Suit',"Marvel's Spider-Man (2018)",15,170,c=>{c.fill('#5064eei');ink(c);const d=classicRed(c,{arm:.043,glove:.42,boot:-.66});c.shape(d,RED);c.drawWeb(d,c.zone==='head'?{w:.0036}:{w:.0038,...FERN});c.line(d,.0048);
 if(c.zone==='torso'){mark(c,front(c,e1),INK,RED,.007);c.shape(back(c,e2),RED+'s',{line:.0045})}
 eyes(c,{frame:.0075,inset:.008,col:WHITE,shade:'#a9b8c8w'})})}
/* Webbed Black: like Webbed, all black, silver web, large bright spider at the back */
{const e1=em('raimi',1.30,.385),e2=em('raimiBack',1.45,.275);
A('webbed_black','Webbed Black Suit','Spider-Man 3 (2007)',20,180,c=>{c.fill('#3a4152i');ink(c);let d=classicRed(c,{arm:.043,glove:.43,boot:-.68});if(c.zone==='torso'&&c.z<0)d=U(d,.392-c.y);c.drawWeb(d,c.zone==='head'?{w:.0024,color:'#a3abb8'}:{w:.0025,color:'#969eac',...FERN});c.line(d,.0035,'#6c7380');
 if(c.zone==='torso'){const e=E2(c,e1,e2);c.shape(e-.0022,'#101116');c.shape(e,'#c3c9d2w')}
 eyes(c,{lens:LENS_RAIMI,frame:.006,frameCol:'#14151a',inset:.002,col:'#d6dce1w',shade:'#93a5b5w'})})}
/* Amazing (2012): narrow chest area without a belt, lines on arms and legs, amber eyes */
{const e1=em('lang',1.35,.385),e2=em('langB',1.05,.375);
const pan=poly('M0 70L30 70L30 46L16.6 45.4L12.6 38L8.2 31L6.6 22L5.8 12L3.0 2L0 -5.5'),yo=poly('M0 70L30 70L30 46.4L17 46L9 42.4L4 38L1.6 24L0 9');
const leg=V.shape({fill:['M-.020 .06L.018 .06L.012 -.20L.010 -.60L-.004 -.72L-.016 -.60L-.018 -.2Z']});
A('amazing','Amazing Suit','The Amazing Spider-Man (2012)',25,190,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#4458cci');ink(c);let d=z==='head'?-1:9;
 if(z==='torso'){d=c.z>0?pan(px(c),y):yo(px(c),y);const u=um(c)-.196;d=U(d,I(Math.abs(u-.018*Math.sin(y*14))-.007,I(y-.33,-y-.02)))}
 if(z==='leg'){d=U(y+.70+.10*Math.max(0,Math.cos(F.legA(ax,y,c.z)*2))*-1,leg(F.legA(ax,y,c.z)*.066,y));if(c.z>0&&y>-.1)d=U(d,pan(ax,y))}
 if(z==='arm'){const a=c.arm*.045;d=U(I(Math.abs(a)-.050+(ax-.17)*.34,ax-.34),I(Math.abs(a)-.007-.02*ss((ax-.46)/.18),.30-ax),.655-ax)}
 if(z[0]==='f'){const k=+z[6];d=k===0||k===3||k===4?-1:F.near(ax,y,c.z)[1]-.012}
 c.shape(d,'#cb2f36');c.drawWeb(d,{w:.0029,...FERN,torso:28});c.line(d,.0042);
 if(z==='torso'){const e=E2(c,e1,e2);if(c.z>0)mark(c,e,INK,'#cb2f36',.010);else mark(c,e,'#cb2f36s')}
 eyes(c,{frame:.0065,inset:.011,col:'#f0a92ew',shade:'#b86a1ew'})})}
/* Amazing 2 (2014): large white eyes, long thin symbol */
{const e1=em('lang',1.7,.375),e2=em('langB',1.25,.355);
A('amazing_2','Amazing Suit 2','The Amazing Spider-Man 2 (2014)',25,200,c=>{c.fill('#3d4fb8i');ink(c);const d=classicRed(c,{arm:.041,glove:.44,boot:-.62});c.shape(d,'#d0282f');c.drawWeb(d,c.zone==='head'?{w:.0030}:{w:.0030,...FERN,torso:28});c.line(d,.0045);
 if(c.zone==='torso'){mark(c,front(c,e1),'#14141a','#d0282f',.010);c.shape(back(c,e2),'#d0282fs',{line:.004})}
 eyes(c,{frame:.0058,inset:.0005,col:WHITE,shade:'#a9b8c8w'})})}
/* Superior: red top, a large black spider runs into the black costume */
{const e1=em('superior',1.12,.385),e2=em('superior',1.05,.37);
const cut=poly('M0 70L30 70L30 41L17.4 40.4L15 34L12 30.6L10.4 25.6L7.8 28.6L5.4 20.6L3 25L0 14');
A('superior','Superior Suit','Superior Spider-Man (2013)',25,210,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#414a63i');ink(c);let d=z==='head'?-1:9;
 if(z==='torso')d=cut(px(c),c.z>0?y:y-.02);if(z==='arm')d=U(join(c,cut(ax,y),I(Math.abs(c.arm)*.05-.066+(ax-.17)*.4,ax-.31),.05),.60-ax+.03*Math.cos(c.arm*3));if(z[0]==='f')d=-1;
 if(z==='leg')d=U(I(y+1.02,.095-c.z),y+1.106);
 c.shape(d,'#c82a30');c.drawWeb(d,{w:.0033,...FERN});c.line(d,.0045);
 if(z==='torso'||z==='arm'){const e=z==='arm'?(c.z>0?e1(ax,y):e2(ax,y)):E2(c,e1,e2,1);c.shape(I(e-.009,d),'#c82a30');c.shape(e,'#15161ci')}
 eyes(c,{frame:.0095,inset:.010,col:'#e2e6eaw',shade:'#8d99a8w'})})}
/* Future Foundation: white, black sides, the legs of the spider run into the sides, black eyes */
{const e1=em('ff',1.0,.385),e2=em('ff',1.0,.385),W='#cfd4dds',K='#343a4ci';
A('future_foundation','Future Foundation Suit','FF #1 (2011)',25,220,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(W);ink(c);let d=9;const u=um(c);
 if(z==='torso')d=I(.045+.02*ss((.30-y)/.2)*-1-Math.abs(.196-Math.abs(u))+.0,-9)*-1-.0;
 if(z==='torso')d=I(Math.abs(u-.205)-(.052+.018*Math.cos((y-.1)*12))*ss((y+.07)/.14)+.002,y-.40);
 if(z==='leg'){const a=F.legA(ax,y,c.z);d=I(Math.PI-Math.abs(a+.25)-(1.05+.25*Math.sin(y*7)),-9)*.066}
 if(z==='arm')d=I((Math.PI-Math.abs(c.arm)-1.15-.25*Math.sin(ax*16))*.045,.20-ax);
 c.shape(d,K,{line:.003});
 if(z==='leg'){for(const q of[-.20,-.42,-.66,-.88])c.line(y-q-.05*Math.cos(F.legA(ax,y,c.z)),.0085,W,d+.003)}
 if(z==='arm')for(const q of[.30,.43,.56,.68])c.line(ax-q+.02*Math.cos(c.arm),.0075,W,d+.003);
 if(z==='torso'){c.shape(E2(c,e1,e2),INK);for(const q of[.16,.25])c.line(y-q+.25*(u-.196),.0075,W,d+.003)}
 if(z[0]==='f')c.shape(.052-F.near(ax,y,c.z)[1],K,{line:.003});
 eyes(c,{frame:.001,inset:.0,col:'#12131a',shade:'#12131a'});if(c.eye||y>.56){const q=F.lens(Math.abs(c.fu)+.006,y+.013)+.016,e=F.lens(c.fu,y)+.013;c.shape(I(e,-q),'#8f9aabw')}})}
/* Secret War: black, red web on mask, shoulders, forearms; blue glowing stripes */
{const e1=em('warOne',1.15,.375),e2=em('warOneB',1.0,.365),B='#2f9bf0w';
const fr=lin(['M8.9 48.6L9.8 45.4L15.6 41.6','M19.6 27.5L13.6 26.4L10.4 23.8','M19.6 17.0L12.4 15.6L7.6 10.6L4.2 9.4'],[1.6,1.7,1.3]);
A('secret_war','Secret War Suit','Secret War #1 (2004)',30,230,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#3c4254i');ink(c);
 let n=z==='head'?-1:9;if(z==='torso')n=.462-y-(c.z>0?.10*Math.max(0,ax-.09):0);if(armz(c))n=U(I(Math.abs(c.arm)*.045-.045,-9),.46-ax);c.drawWeb(n,{w:.0026,color:'#a8302e',...FERN});if(n<8)c.line(n,.003,'#a8302e');
 let d=9;if(z==='torso')d=c.z>0?U(fr(y>.44?ax:c.pu,y),e1(c.cu,y)):U(e2(c.bu,y),I(Math.abs(y-.275)-.008,.150-Math.abs(c.bu)),I(Math.abs(y-.170)-.008,.150-Math.abs(c.bu)));
 if(z==='leg'){const a=F.legA(ax,y,c.z);d=I(Math.abs(a-.25)*.066-.011*(1-ss((-.05-y)/.55))+.001,-y-.60)}
 if(z==='arm')d=I(Math.abs(c.arm-2.2)*.045-.005,I(.22-ax,ax-.42));
 c.shape(d-.0045,'#0c1420');c.shape(d,B);c.shape(d+.0055,'#9fd4ffw');
 eyes(c,{frame:.007,inset:.008,col:WHITE,shade:'#a9b8c8w'})})}
/* Scarlet Spider II (Kaine) */
{const e1=em('kaine',1.35,.36),e2=em('kaine',1.15,.40),K='#3a4054i';
const fr=poly('M0 70L30 70L30 42.5L17 42.0L14.4 44.4L11.6 40.6L8.6 45.2L5.4 43.4L3.2 46.6L0 45.2'),bk=poly('M0 70L30 70L30 42.5L17 42L12.6 35L9.4 36.4L6.2 26.5L3.6 29L0 15');
A('scarlet_2','Scarlet Spider II Suit','Scarlet Spider #1 (2012)',25,240,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#c92b30');ink(c);let d=z==='head'?-1:9;
 if(z==='torso')d=c.z>0?fr(px(c),y):bk(px(c),y);if(z==='arm')d=U(join(c,(c.z>0?fr:bk)(ax,y),I(Math.abs(c.arm)*.05-.075+(ax-.17)*.45,ax-.33+.03*Math.cos(c.arm*4)),.05),I(.655-ax-.05*Math.cos(c.arm*2),-9));if(z[0]==='f')d=-1;if(z==='leg')d=y+.985+.05*Math.cos(F.legA(ax,y,c.z)*3);
 c.shape(d,K,{line:.0045});if(z==='torso'){if(c.z>0)c.shape(e1(c.cu,y),INK);else c.shape(e2(c.bu,y),'#c92b30')}
 eyes(c,{frame:-.002,inset:.004,ring:.005,ringCol:'#6d1418',col:'#ee3a32w',shade:'#a31d1fw'})})}
/* 2099 White (2015) */
{const W='#cfd4dds',R='#d32c2c',K='#3a4154i';
const top=poly('M0 70L30 70L30 44L17 43.4L13.8 38.4L12.8 31.6L8.4 28.2L5.2 24.4L0 21.4'),wb=poly('M0 26L8 29.4L14 33L15.6 24L11.6 15L7.8 6L3 -1L0 -5.5'),
 sp=V.shape({sym:true,scale:.01,res:900,fillM:['M0 40.6L1.5 39.6L1.2 37.4L2.4 35.6L1.7 31.6L0 27.4'],stroke:[['M1.2 38.6L4.6 40.8L5.2 44.6',[1.1,1.3,.6]],['M1.4 37.6L7.0 39.4L10.6 36.4L10.2 30.8',[1.2,1.5,1.4,.3]],['M1.6 36.2L5.6 35.6L7.6 31.8L6.2 27.4',[1.1,1.4,1.3,.3]],['M1.4 34.2L3.8 31.6L3.4 26',[1.0,1.2,.3]]]}),
 lines=lin(['M0 50L0 42','M4.4 52L8.6 44.6L17 41.6','M10.6 36.4L15.8 34.8'],[.7,.8,.7]),
 bk=lin(['M0 51L2.2 44L8.4 40.4L17 45','M2.2 44L2.4 35.6L7.4 29.4L19 25','M2.4 35.6L0 27'],[2.6,2.8,2.0]);
const mk=V.shape({sym:true,scale:.01,fill:['M1.2 62.6L3.2 65.6L7.6 68.4L11.2 71.4L13.4 76L13.6 70L13.9 64.8L12.0 60.4L10.4 57.4L10.8 61.0L8.4 59.4L6.8 53.6L6.0 59.8L3.6 61.0L2.2 57.2Z']});
A('2099_white','2099 White Suit','Spider-Man 2099 (2015)',30,250,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(z==='head'?W:K);ink(c);
 if(z==='torso'){const f=c.z>0;if(f){const w=wb(c.pu,y);c.shape(w,W,{line:.0045});for(const q of[.24,.17,.10])c.line(y-q-.28*c.pu,.0035,INK,w)}const t=f?top(px(c),y):.455-y;c.shape(t,R,{line:.0045});if(f){c.shape(lines(c.pu,y),WHITE,{line:.0025});const e=sp(c.cu,y);c.shape(e-.0065,INK);c.shape(e,'#f04a38s')}else{const b=bk(c.pu,y);c.shape(b-.009,W,{line:.004});c.shape(b,R,{line:.003})}}
 if(z==='arm'){const s=I(Math.abs(c.arm)*.05-.075+(ax-.17)*.5,ax-.30);c.shape(join(c,c.z>0?top(ax,y):.455-y,s,.04),R,{line:.0045});const u=((ax-.44)*8)%1,b=I(Math.abs(c.arm)*.045-.012-.016*Math.max(0,1-(u<0?u+1:u)*1.4),.44-ax);c.shape(b-.007,W,{line:.0035});c.shape(b,R,{line:.003})}
 if(z==='leg'){const a=F.legA(ax,y,c.z),b=y+.66+.16*Math.abs(Math.cos(a/2));c.shape(b,W,{line:.0045});c.shape(I(Math.abs(a)*.066-.012-.02*ss((-.8-y)/.2),y+.80),R,{line:.0035});c.shape(y+1.105,R,{line:.003})}
 if(z==='head'){if(c.z>0)c.shape(mk(c.fu,y),R,{line:.004})}
 eyes(c,{inset:.012,col:'#dfe3eaw',shade:R})})}
/* Symbiote (Marvel's Spider-Man 2) */
{const e1=em('symb',1.05,.345),e2=em('symb',1.0,.345);
const v=V.shape({res:900,stroke:[['M.02 -.08Q.06 -.2 .03 -.34Q.0 -.46 .05 -.6',[.004,.007,.002]],['M.09 -.04Q.05 -.2 .11 -.32Q.13 -.45 .09 -.52',[.003,.007,.002]],['M-.06 -.1Q-.02 -.26 -.08 -.4Q-.11 -.5 -.05 -.62',[.003,.007,.002]],['M.05 -.6Q.1 -.72 .06 -.86Q.03 -.95 .07 -1.02',[.003,.006,.002]],['M-.05 -.62Q-.09 -.75 -.04 -.9',[.003,.006,.002]]]});
A('symbiote','Symbiote Suit',"Marvel's Spider-Man 2 (2023)",35,260,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#393f52i');ink(c);const T='#59627ai';
 if(z==='leg')c.shape(v(F.legA(ax,y,c.z)*.066,y),T);if(z==='arm'){const w=Math.abs(c.arm*.045-.022*Math.sin(ax*19))-.0035*(1-ss((ax-.62)/.08)),w2=Math.abs(c.arm*.045+.035+.016*Math.sin(ax*23))-.003;c.shape(U(w,w2),T)}
 if(z==='torso'||z==='arm'){const e=z==='arm'?(ax>.20?9:(c.z>0?e1:e2)(ax,y)):E2(c,e1,e2,1);c.shape(e-.003,INK);c.shape(e,'#e6e9eew')}
 eyes(c,{inset:-.0015,col:'#e6e9eew',shade:'#a6b1c0w'});if(c.y>.56&&!c.eye){const d=F.lens(c.fu,c.y)}})}
/* Anti-Venom (Marvel's Spider-Man 2) */
{const e1=em('anti',1.12,.36),e2=em('anti',1.05,.36),W='#d2d7dfs';
const v=V.shape({res:900,stroke:[['M.10 .02Q.08 -.12 .11 -.26Q.09 -.36 .07 -.44',[.004,.013,.002]],['M-.08 .02Q-.10 -.14 -.05 -.28Q-.07 -.38 -.04 -.46',[.003,.012,.002]],['M.07 -.56Q.10 -.68 .06 -.80Q.08 -.9 .05 -.98',[.002,.011,.002]],['M-.06 -.58Q-.09 -.7 -.05 -.84',[.002,.010,.002]]]});
A('anti_venom','Anti-Venom Suit',"Marvel's Spider-Man 2 (2023)",35,270,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(W);ink(c);
 if(z==='leg'){c.shape(v(F.legA(ax,y,c.z)*.066,y),INK);c.shape(y+1.07+.03*Math.cos(F.legA(ax,y,c.z)*5),'#343a4ci',{line:.003})}
 if(z==='arm'){const w=Math.abs(c.arm*.045-.03-.014*Math.sin(ax*18))-.007*ss((ax-.24)/.1)*(1-ss((ax-.60)/.08)),w2=Math.abs(c.arm*.045+.035+.014*Math.sin(ax*21))-.006*ss((ax-.3)/.1)*(1-ss((ax-.62)/.08));c.shape(I(U(w,w2),I(.24-ax,ax-.68)),INK)}
 if(z[0]==='f')c.shape(.050-F.near(ax,y,c.z)[1],'#343a4ci',{line:.003});
 if(z==='torso'||z==='arm'){const e=z==='arm'?(ax>.21?9:(c.z>0?e1:e2)(ax,y)):E2(c,e1,e2,1);c.shape(e,INK)}
 eyes(c,{frame:.011,inset:.010,col:WHITE,shade:'#a9b8c8w'})})}
module.exports=S;
