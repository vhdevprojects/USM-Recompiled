'use strict';
// Group 1 and the list of all costumes
const {V,U,I,Z,F,RED,BLUE,INK,WHITE,em,front,back,eyes,ink,classicRed,ss,px,join,LENS_RAIMI}=require('./sharedparts.js');
const S=[];
/* ---------- Advanced ---------- */
{const E1=em('advanced',1.14,.372),E2=em('advanced',1.08,.365);
const side=V.shape({fill:['M-.060 .064L.058 .064L.040 -.02L.022 -.14L-.002 -.32L-.022 -.14L-.044 -.02Z']});
S.push({id:'advanced',name:'Advanced Suit',origin:"Marvel's Spider-Man (2018)",price:25,order:100,shade:'mask',paint(c){const z=c.zone,ax=c.ax,y=c.y;c.fill('#5a62f0i');ink(c);
 if(z==='leg'&&y<-.98){// trainers instead of boots
  const heel=I(y+1.035+.35*(c.z+.03),c.z+.028),toe=I(.115-c.z,-9),sole=y+1.108;const r=U(heel,toe);c.shape(r-.009,WHITE,{line:.0035});c.shape(r,RED,{line:.0035});c.drawWeb(I(toe,.004),{w:.003});c.shape(sole,WHITE,{line:.004});return}
 let d=classicRed(c,{arm:.049,glove:.57,boot:-9});if(y<.12&&ax>.07&&z!=='arm'&&!z.startsWith('f'))d=U(d,side(F.legA(ax,y,c.z)*.066,y));
 if(z==='arm'||z.startsWith('f'))d=U(d,z.startsWith('f')?-1:9);
 c.shape(d,RED);c.drawWeb(d,{w:.0032});c.line(d,.0045);
 if(z==='arm'){// white arm guards: two stripes that run into the back of the hand
  const w=.004+.016*Math.max(0,Math.min(1,(ax-.46)/.24)),t=I(Math.abs(Math.abs(c.arm)-1.15)*.036-w,.46-ax);const hand=I(.712-ax,Math.abs(c.arm)*.04-.062);const q=U(t,hand);c.shape(q,WHITE,{line:.004});const tn=I(.700-ax,Math.abs(c.arm)*.04-.017*Math.max(0,1-(ax-.70)/.075));c.shape(tn,RED,{line:.003})}
 if(ax>.72&&(z==='arm'||z.startsWith('f')))c.line(F.near(ax,y,c.z)[1],.0045);
 const e=U(front(c,E1),back(c,E2));if(z==='torso'||z==='arm'){c.shape(e-.0028,INK);c.shape(e,WHITE)}
 eyes(c,{frame:.007,inset:.013,col:WHITE,shade:'#a9b8c8w'})}})}
/* ---------- Classic Black ---------- */
{const E1=em('black',1.1,.335),E2=em('black',1.06,.335);
S.push({id:'classic_black',name:'Classic Black Suit',origin:'The Amazing Spider-Man #252 (1984)',price:20,order:110,shade:'mask',paint(c){const z=c.zone;c.fill('#343b55i');
 ink(c);
 if(z==='torso'||z==='arm'){const e=z==='arm'&&c.ax>.2?9:U(front(c,E1),back(c,E2));c.shape(e,WHITE)}
 if(c.ax>.69){const q=I(I(.715-c.ax,c.ax-.782),Math.abs(c.arm+.1)*.04-.032);c.shape(q,WHITE)}
 eyes(c,{inset:-.001,col:WHITE,shade:'#aab6c8w'})}})}
/* ---------- Webbed 2002 ---------- */
{const E1=em('raimi',1.12,.385),E2=em('raimiBack',1.45,.275);
S.push({id:'webbed_2002',name:'Webbed Suit',origin:'Spider-Man (2002)',price:20,order:120,shade:'mask',paint(c){c.fill('#4d55d2i');ink(c);
 let d=classicRed(c,{arm:.040,glove:.43,boot:-.68});if(c.zone==='torso'&&c.z<0)d=U(d,.392-c.y);c.shape(d,'#c22a30');c.drawWeb(d,c.zone==='head'?{w:.0043,core:.0012,coreColor:'#aab0ba'}:{w:.0040,core:.0012,coreColor:'#8d929c',torso:24,torsoRing:.044,leg:10,legRing:.060,arm:10,armRing:.040});c.line(d,.0045);
 if(c.zone==='torso'){const f=front(c,E1);c.shape(f-.0012,'#16171b');c.shape(f,'#7b818c');const b=back(c,E2);c.shape(b,'#c22a30',{line:.0035})}
 eyes(c,{lens:LENS_RAIMI,frame:.0065,inset:.002,col:'#d6dce1w',shade:'#93a5b5w'})}})}
/* ---------- Big Time ---------- */
{const E=em('bigtime',1,.405),G='#34d45fw',D='#14502c';
const fr=V.shape({sym:true,scale:.01,stroke:[['M2.6 41.8L4.6 44.6L4.6 47.2L7.6 48.6',[1.5,1.5,1.5,1.5]],['M3.6 41.2L8.6 44.2L13.4 45.4L22 44.5',[1.7,1.7,1.9,1.9]],['M3.8 39.8L8.8 40.6L11.2 36.6L11.6 28.6',[1.6,1.7,1.5,1.3]],['M2.6 38.6L6.4 34.6L6.6 17.4L4.9 11.4L5.2 4.6L7.4 -6L7.6 -16.5',[1.6,1.7,1.7,1.6,1.7,1.8,1.7]]],res:1100});
const bk=V.shape({sym:true,scale:.01,stroke:[['M2.6 41.8L4.6 44.8L5.2 49.6',[1.5,1.5,1.5]],['M3.6 41.2L8.6 44.2L13.4 45.4L22 44.5',[1.7,1.7,1.9,1.9]],['M3.8 39.8L8.4 40.4L10.6 36.2L10.6 27.0',[1.6,1.7,1.6,1.5]],['M2.6 38.4L5.4 35.4L5.6 24.4',[1.6,1.7,1.5]]],res:900});
S.push({id:'big_time',name:'Big Time Suit',origin:'The Amazing Spider-Man #650 (2010)',price:30,order:130,shade:'mask',paint(c){const z=c.zone,ax=c.ax,y=c.y;c.fill('#424a60i');ink(c);
 let d=9;if(z==='torso'||z==='leg'&&y>-.4||z==='head'&&y<.54){const cz=z==='leg'||y<.12;if(c.z>0)d=U(fr(cz?ax:px(c),y),E(c.cu,y));else if(y>.2)d=U(bk(px(c),y),E(c.bu,y))}
 if(z==='arm'){const t=Math.max(0,Math.min(1,(ax-.165)/.11)),s=Math.abs(Math.abs(c.arm)-1.46+.80*t)*.045;d=U(join(c,(c.z>0?fr:bk)(ax,y),I(s-.0095,ax-.35+s*1.6)),I(Math.abs(Math.abs(c.arm)-1.5)*.034-.007,I(.52-ax,ax-.70)))}
 if(z==='leg'&&y<-1.02&&c.z>.05){d=U(d,I(Math.abs(ax-.205-(c.z-.05)*.05)-.012,I(.10-c.z,c.z-.20)))}
 c.shape(d-.0075,D);c.shape(d-.0035,INK);c.shape(d,G);c.shape(d+.0062,'#a6f7b8w');
 eyes(c,{frame:.004,frameCol:D,inset:.009,col:G,shade:'#1f9a44w'})}})}
/* ---------- 2099 ---------- */
{const E1=em('z2099',1.17,.375),R='#d4302f',kap=c=>I(.142-c.ax+Math.max(0,.475-c.y)*1.2,.452-c.y),em9=c=>E1(c.ax,c.y);
const mask=V.shape({sym:true,scale:.01,fill:['M.2 64.6L1.6 65.6L3.4 67.6L6.0 69.6L8.6 71.6L10.2 74.8L10.9 78.4L12.0 74.4L13.6 71.4L15.0 73.6L14.6 69.0L15.6 64.0L14.2 60.8L12.6 58.4L11.4 53.6L10.2 57.2L8.2 57.4L7.6 54.0L6.6 48.8L5.6 54.0L5.0 57.6L3.8 57.8L3.0 54.2L2.4 48.2L1.7 54.6L1.4 59.4L.6 61.4L-.6 61.4L-.2 64.6Z']});
const bk=V.shape({sym:true,scale:.01,fillM:['M0 46.5L1.6 45.4L1.2 41L2.0 36L1.0 30L0 22'],stroke:[['M1 43.4L5.4 45.4L9.4 44.6L17 47.5',[1.6,1.7,1.6,2.6]],['M1.4 40.4L5.6 41.4L9.6 38.4L12.4 32.4',[1.5,1.6,1.4,.1]],['M1.4 37.4L4.6 36.6L6.8 32.4L7.4 25',[1.4,1.5,1.3,.1]]]});
S.push({id:'2099_black',name:'2099 Black Suit',origin:'Spider-Man 2099 #1 (1992)',price:30,order:140,shade:'mask',paint(c){const z=c.zone,ax=c.ax,y=c.y;c.fill('#2f3873i');ink(c);
 let d=9;if(z==='torso')d=U(c.z>0||c.y>.47&&c.z>-.02?E1(px(c),y):9,c.z<0?bk(px(c),y):9,kap(c));
 if(z==='arm'){const a=Math.abs(c.arm)*.045;// shoulder cap, then a stripe with spikes down to the back of the hand
  const cap=I(a-.062+(ax-.18)*.25,ax-.27+a*.5),u=((ax-.30)*7)%1,w=.013+(ax>.30&&ax<.72?.015*Math.max(0,1-(u<0?u+1:u)*1.5):.004),st=I(a-w,ax-.80+a*2.2);d=U(join(c,U(kap(c),c.z>0?em9(c):bk(ax,y)),cap),st)}
 if(z==='head'&&y>.47&&c.z>.0)d=U(d,mask(c.fu,y));
 c.shape(d,R,{line:.0045});
 if(z==='leg'&&y<-.98){}
 eyes(c,{frame:.0035,inset:-.001,col:'#15161f'});if(c.eye||c.y>.56){const q=F.lens(Math.abs(c.fu)+.004,c.y+.016)+.012,e=F.lens(c.fu,c.y)+.010;c.shape(I(e,-q),'#5a6bb8')}}})}
/* ---------- Miles Classic ---------- */
{const E1=em('miles',1,.36),E2=em('miles',.95,.40),R='#d8322f';
const vee=V.shape({sym:true,scale:.01,fillM:['M0 80L40 80L40 46L16.8 45.5L12.6 39L8.4 31L4.0 22.6L0 15.5']}),vin=V.shape({sym:true,scale:.01,fillM:['M0 80L9.6 80L9.6 50L10.6 44L10.0 39L6.4 31.4L2.6 23.8L0 19']});
const vb=V.shape({sym:true,scale:.01,fillM:['M0 80L40 80L40 47L17 45.5L12.4 39.5L6.6 31.5L0 25.6']}),vbin=V.shape({sym:true,scale:.01,fillM:['M0 80L9.6 80L9.6 50L10.4 45L8.6 39L4.6 32.5L0 28.5']});
S.push({id:'miles_classic',name:'Miles Classic Suit',origin:'Ultimate Comics Spider-Man (2011)',price:25,order:150,shade:'mask',paint(c){const z=c.zone,ax=c.ax,y=c.y;c.fill('#424a65i');ink(c);
 const f=c.z>0;let o=9,i=9;if(z==='torso'){o=f?vee(c.pu,y):vb(c.pu,y);i=f?vin(c.pu,y):vbin(c.pu,y)}else if(z==='head')i=-1;
 if(z==='arm')o=I(Math.abs(c.arm)*.05-.075+(ax-.17)*.55,ax-.30);
 c.shape(o,R,{line:.004});c.shape(i,'#424a65i',{line:.004});c.drawWeb(i,{w:.0036,color:R});
 if(z==='torso'){const e=f?E1(c.cu,y):E2(c.bu,y);c.shape(e-.0045,'#1a1c24');c.shape(e,R)}
 if(z.startsWith('finger')){const n=F.near(ax,y,c.z);c.shape(.030-n[1],R,{line:.0035})}
 if(z==='leg'&&y<-1.09)c.shape(y+1.104,R,{line:.0035});
 eyes(c,{frame:.004,inset:.012,ring:.010,ringCol:R,col:WHITE,shade:'#aab6c8w'})}})}

S.forEach(s=>s.suitgroup=1);[2,3].forEach(n=>S.push(...require('./suitgroup'+n+'.js').map(s=>(s.suitgroup=n,s))));
S.push(...require('./suitgroup4.js'));// Groups 4 and 5
module.exports=S;
