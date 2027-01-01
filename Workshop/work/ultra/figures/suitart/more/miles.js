'use strict';
// Six suits of Miles Morales. References were only looked at, everything is drawn here
const {V,U,I,F,INK,WHITE,front,back,eyes,ink,ss,px,join,um,hand,armz,lin,poly,mark}=require('../spider/sharedparts.js');
const S=[],A=(id,name,origin,price,order,paint)=>S.push({id,name,origin,price,order,shade:'mask',paint});
const FERN={torso:26,torsoRing:.040,leg:10,legRing:.055};
const E2=(c,f,b,bx)=>c.z>0||c.y>.47&&c.z>-.02?f(bx?px(c):c.cu,c.y):b(bx?px(c):c.bu,c.y);
const kpf=c=>c.zone==='head',tor=(c,f,b)=>c.z>0?f(px(c),c.y):b(px(c),c.y),AA=c=>Math.abs(c.arm)*.045,LA=c=>F.legA(c.ax,c.y,c.z),ring=(v,q,w)=>Math.abs(v-q)-w;
const vs=(o,x)=>V.shape(Object.assign({sym:true,scale:.01,res:900},o,x)),closeup=c=>c.eye||c.y>.545&&c.z>.03;
const G2=(c,f,b,x=.02,w=.06)=>c.zone==='arm'?join(c,(c.z>0?f:b)(c.ax,c.y),9,w):tor(c,f,b);
const chev=(c,y0,k)=>c.y-y0-k*Math.min(.2,um(c));// V line across the belly
/* ---------- Into the Spider-Verse: sprayed sign in a circle, red shoulders, fine bright web ---------- */
{const R='#ea332c',K='#2c3b74i',N='#7482b4';
const e1=V.shape({scale:.01,at:[0,.372],res:1100,pad:.02,fill:['M-1.3 2.6L-.5 3.4L.6 3.3L1.4 2.5L2.6 1.6L2.9 .2L2.4 -1.2L1.5 -2.2L.9 -3.6L.3 -2.6L-.3 -4.2L-.8 -2.5L-1.7 -2.0L-2.5 -.9L-2.8 .5L-2.3 1.8Z'],
 stroke:[['M-3.4 5.9Q-6.6 3.6 -6.9 -.4Q-6.6 -4.6 -3.8 -6.4',[.9,1.3,1.5,1.1]],['M-3.6 -6.6Q0 -7.9 3.4 -6.5',[.5,.7,.6]],['M3.5 6.0Q6.9 3.4 7.0 -.4Q6.8 -4.4 3.9 -6.3',[.8,1.5,1.9,1.2]],['M-2.4 6.6Q.4 7.5 2.6 6.5',[.5,.9,.6]],
 ['M-1.2 2.4L-2.6 5.2L-1.9 8.6',[1.2,1.2,1.0]],['M-1.9 1.8L-4.8 4.6L-7.4 8.2',[1.3,1.3,1.0]],['M1.2 2.4L2.8 5.0L2.4 8.8',[1.2,1.2,1.1]],['M1.9 1.8L5.0 4.4L8.0 7.6',[1.3,1.4,1.0]],
 ['M-2.2 .2L-5.2 .5L-7.4 2.2',[1.2,1.1,.7]],['M2.3 .2L5.4 .4L7.2 1.6',[1.2,1.1,.8]],['M-1.9 -1.2L-4.2 -3.2L-4.4 -9.4',[1.3,1.3,1.1]],['M1.9 -1.2L4.2 -3.0L4.7 -10.2',[1.3,1.3,1.2]],['M-3.6 -6.4L-3.4 -8.2',[.8,.4]]]});
const e2=V.shape({scale:.01,at:[0,.395],res:900,fill:['M-1.0 3.4L1.0 3.4L2.2 2.0L2.4 -.6L1.5 -2.6L.8 -5.0L.2 -4.0L-.4 -5.8L-1.0 -3.0L-2.2 -1.0L-2.3 1.4Z'],stroke:[['M-1.4 2.2L-3.6 5.4L-4.6 8.4',[1.2,1.3,.9]],['M1.4 2.2L3.6 5.2L5.0 8.6',[1.2,1.3,.9]],['M-1.8 1.4L-6.2 3.6L-8.6 7.0',[1.2,1.3,.8]],['M1.8 1.4L6.0 3.8L9.0 6.6',[1.2,1.3,.8]],['M-1.8 -.4L-5.6 -.8L-7.0 -7.4',[1.2,1.3,.9]],['M1.8 -.4L5.6 -1.0L6.8 -8.2',[1.2,1.3,1.0]],['M-1.4 -1.8L-3.4 -4.2L-3.6 -11.6',[1.1,1.2,.8]],['M1.4 -1.8L3.4 -4.4L4.0 -12.6',[1.1,1.2,.9]]]});
const sf=vs({fill:['M40 60L15.4 60L14.2 49L11.6 44.6L7.6 33.0L10.2 34.8L12.6 36.8L14.8 38.4L17.4 37.4L40 34Z']}),sb=vs({fill:['M40 60L15.6 60L14.6 49L12.6 44.8L10.4 37.4L14.6 39L17.4 37.6L40 34Z']});
A('miles_spider_verse','Miles Into the Spider-Verse Suit','Spider-Man: Into the Spider-Verse (2018)',30,1000,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(K);ink(c);
 const rau=.0022*Math.sin(ax*210+y*130)*Math.sin(y*260-c.z*170)+.0016*Math.sin(ax*430-y*310+c.z*200);
 // halftone dots of the film along the edge of the figure
 if(!kpf(c)&&!hand(c)){let t=9,u,v;if(z==='torso'){u=um(c)-.196;v=y;t=Math.abs(u)-.034*ss((.44-y)/.1)}else if(z==='leg'){const a=LA(c);u=a*.066;v=y;t=Math.abs(u+.01)-.036}else if(z==='arm'){u=c.arm*.045;v=ax;t=I(Math.abs(u)-.026,.31-ax)}
  if(t<.004){const q=.0135,m=Math.round(v/q),h=(m&1)*.5,p=Math.round(u/q-h);const r=.0052*ss(-t/.028)+.0004;c.shape(Math.hypot(u-(p+h)*q,v-m*q)-r,'#6f8bf0')}}
 if(kpf(c)||z==='torso'&&y>.055||z==='arm'){const cl=z==='torso'?.055-y:z==='arm'?AA(c)*.6-.06:-1;c.drawWeb(cl,{w:kpf(c)?.0021:.0024,color:N,...(kpf(c)?{}:FERN)})}
 if(z==='torso'){c.line(chev(c,.060,.12),.0028,N);c.line(chev(c,.110,.12),.0028,N)}
 let d=9;if(z==='torso')d=tor(c,sf,sb);if(z==='arm'){const a=AA(c);d=join(c,(c.z>0?sf:sb)(ax,y),ax-.300+.03*Math.cos(c.arm*2+.4),.05);d=U(d,.705+.012*Math.sin(c.arm*5)-ax);}if(z[0]==='f')d=-1;
 if(z==='leg')d=y+1.092+.006*Math.sin(c.z*60);c.shape(d+rau,R,{line:.0026});
 if(z==='torso'||z==='arm'&&ax<.2){const e=(c.z>0||y>.47&&c.z>-.02?e1(-c.cu,y):e2(-c.bu,y));if(z==='torso'){c.shape(e+rau*.35-.0035,'#141a34');c.shape(e+rau*.35,R+'s')}}
 eyes(c,{frame:.0035,inset:.004,ring:.0095,ringCol:R,col:WHITE,shade:'#b9c4e4w'})})}
/* ---------- Advanced Tech: red armour with cut-in spider, chevron plates ---------- */
{const R='#d32b2b',K='#3a4056i',P='#4b546f',L='#98a2b8',N='#a8292b';
const sf=vs({fillM:['M0 38.6L2.4 40.0L4.2 38.4L5.6 41.4L4.6 47.2L8.0 43.6L8.8 40.8L12.4 42.6L15.8 44.2L16.4 42.0L15.6 39.4L13.0 36.0L9.6 32.8L8.6 28.6L7.4 32.4L5.2 32.0L4.6 28.4L3.0 25.4L1.4 21.6L0 19.0'],
 cutStroke:[['M.6 36.4L4.4 38.6L8.8 41.6L10.4 43.4',[1.0,.8,.8,.7]],['M-.6 36.4L-4.4 38.6L-8.8 41.6L-10.4 43.4',[1.0,.8,.8,.7]],['M.6 36.0L6.6 37.0L12.2 39.2L18.6 41.4',[1.0,.8,.7,.6]],['M-.6 36.0L-6.6 37.0L-12.2 39.2L-18.6 41.4',[1.0,.8,.7,.6]],['M.6 35.4L5.0 34.0L7.2 31.6L7.4 27',[1.0,.8,.8,.7]],['M-.6 35.4L-5.0 34.0L-7.2 31.6L-7.4 27',[1.0,.8,.8,.7]],['M.6 35.0L3.0 31.6L3.2 27.6L1.6 22.6',[1.0,.8,.8,.6]],['M-.6 35.0L-3.0 31.6L-3.2 27.6L-1.6 22.6',[1.0,.8,.8,.6]]]}),
 korp=vs({fillM:['M0 37.4L1.2 36.4L1.0 35.0L0 34.2']}),
 sb=vs({fill:['M0 43.6L1.6 42.0L2.6 39.4L1.8 37.4L.5 36.2L2.4 34.6L2.8 31.8L1.6 28.6L0 26.4Z'],stroke:[['M1.4 40.4L4.8 42.8L6.6 46.6L9.4 47.6',[1.1,1.3,1.3,.5]],['M1.8 38.6L6.6 39.8L10.0 43.6L15.0 42.8L18.8 44.4',[1.1,1.4,1.6,1.9,2.4]],['M1.8 35.6L6.4 34.8L9.2 30.6L9.8 23.6',[1.1,1.4,1.3,.3]],['M1.8 33.4L4.6 30.6L5.8 26.2L4.8 19.6',[1.1,1.3,1.2,.3]]]});
const joch=poly('M0 70L30 70L30 45.4L17 45.0L12.6 42.4L9 40.6L0 38.2');
A('miles_advanced_tech','Miles Advanced Tech Suit',"Marvel's Spider-Man: Miles Morales (2020)",35,1010,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);
 if(kpf(c)){c.drawWeb(-1,{w:.0030,color:N})}
 if(z==='torso'){const j=f?joch(px(c),y):.43-y;c.drawWeb(j,{w:.0030,color:N,...FERN});
  const u=um(c),v1=chev(c,.205,.55),v2=chev(c,.135,.55),v3=chev(c,.065,.55);if(u<.215||!f){const w=f?1:-1;const b1=I(v1,-v2),b2=I(v2,-v3);const uu=f?u:Math.abs(c.bu);const vv=(q)=>f?chev(c,q,.55):y-q-.10+.45*Math.abs(c.bu)*-1;
   const p1=I(vv(.205),-vv(.140)),p2=I(vv(.132),-vv(.070));c.shape(I(p1,uu-.150),P,{line:.004});c.shape(I(p2,uu-.135),P,{line:.004});c.line(I(vv(.217),uu-.17),.0032,L,-vv(.205));
   c.line(Math.abs(uu-.030),.0042,INK,U(p1,p2));c.shape(I(uu-.028,U(p1,p2)+.003),'#67718c')}
  const e=(f?sf:sb)(px(c),y);c.shape(I(e-.0052,-1),INK);c.shape(e-.0022,'#e8736a');c.shape(e,R);if(f)c.shape(korp(c.cu,y),'#7b8497',{line:.002})}
 if(z==='arm'){const a=AA(c),s=c.arm*.045,h=join(c,(f?sf:sb)(ax,y),9,.035);if(h<.02){c.shape(h-.005,INK);c.shape(h,R)}
  // clamp on the upper arm, front stripe, red bracer
  c.shape(I(Math.abs(ax-.262+.35*a)-.017,I(a-.085,.012-a)),R,{line:.004});c.shape(I(a-.013,ring(ax,.262,.020)),'#aeb6c6s',{line:.0035});
  for(const q of[.225,.236,.247])c.line(I(Math.abs(ax-q),a-.05),.002,'#6d7690');
  const t=I(Math.abs(Math.abs(c.arm)-1.05)*.045-.0062,I(.285-ax,ax-.62));c.shape(t-.0055,INK);c.shape(t,R);
  for(const q of[.345,.405,.475])c.line(I(Math.abs(ax-q-.012*Math.cos(c.arm*2)),-t+.002),.0038,'#717b94');
  c.shape(I(ring(ax,.440,.024),a-.020),'#9aa4b8s',{line:.004});
  const g=I(.545+.22*Math.abs(a-.05)-ax,ax-.675);c.shape(g,R,{line:.0045});c.shape(I(a-.020,I(.50-ax,ax-.655)),P,{line:.004});c.line(I(Math.abs(ax-.612),g),.0036);c.shape(I(ring(ax,.688,.010),-1),P,{line:.0035})}
 if(hand(c)){if(z[0]==='f'){const n=F.near(ax,y,c.z);c.shape(.022-n[1],R,{line:.0032})}else c.shape(I(.030-AA(c),.705-ax),R,{line:.0035})}
 if(z==='leg'){const a=LA(c),b=a*.066,w=Math.cos(a-1.57);
  c.line(I(Math.abs(Math.abs(b-.02)-.040+.02*ss((-.1-y)/.35)),I(y-.02,-.38-y)),.0040,'#717b94');
  for(const q of[-.405,-.445,-.485,-.525])c.line(I(Math.abs(y-q-.028*w),-w-.05),.0040,'#7b859e');
  c.line(I(Math.abs(y+.585+.05*w),-1),.0042,'#7b859e');c.line(I(Math.abs(y+.93-.045*w),-1),.0042,'#7b859e');
  c.shape(I(Math.abs(a+.55)*.066-.036*ss((y+.92)/.10)-.002,I(y+.60+.02*w,-.92-y)),R,{line:.0045});c.line(I(Math.abs(b+.036),I(y+.63,-.88-y)),.003,'#8c1c1e');
  c.shape(I(y+1.0+.35*(c.z+.02),c.z-.028),R,{line:.0042});c.shape(y+1.106,'#23262f')}
 eyes(c,{frame:.0085,frameCol:'#15171d',inset:.013,col:WHITE,shade:'#aab6c8w'});if(closeup(c)){const e=F.lens(c.fu,y);if(c.y>.655)c.line(I(e-.0085,-9),.0034,L,.655-y)}})}
/* ---------- Brooklyn 2099: dark armour with glowing red bands, cloth trousers ---------- */
{const R='#e0262es',K='#40494ei',H='#30343ei',P='#535e64i',L='#9fb0b4';
const bf=vs({fill:['M.5 41.8L1.7 41.0L2.5 38.4L1.4 36.6L.5 37.8Z','M.5 36.6L1.5 35.4L2.6 36.8L3.8 33.4L2.6 28.4L1.2 24.8L.5 26.8Z'],stroke:[['M3.0 41.0L6.6 42.6L11.6 45.0L17.8 45.2',[1.0,1.7,2.6,3.8]],['M3.6 38.4L8.6 39.6L12.4 38.2L16.2 32.6L18.8 30.6',[.9,1.7,1.9,1.9,1.5]],['M4.2 36.0L8.4 35.6L10.0 32.0L10.4 25.6L7.4 22.6L8.0 15.6L7.6 10.4',[.9,1.6,1.7,1.7,1.7,1.5,1.0]]]}),
 bb=vs({fill:['M.4 42.6L1.7 40.6L2.0 37.6L.4 36.0Z','M.4 34.6L2.0 33.2L2.4 29.4L1.2 24.8L.4 22.4Z'],stroke:[['M2.6 41.2L6.4 43.4L11.6 45.0L17.8 45.2',[1.0,1.6,2.4,3.6]],['M3.0 37.8L7.6 38.4L12.2 36.4L15.8 31.0L18.8 30.0',[1.0,1.6,1.8,1.7,1.4]],['M3.2 33.0L7.0 31.6L8.6 26.4L6.2 21.4L6.6 14.8',[1.0,1.5,1.5,1.4,.9]]]});
const seamLine=lin(['M0 49L0 43.4','M2.8 43.4L6.0 45.0L10 48.6','M4.4 24.2L5.6 20.8L4.8 13.6L3.4 9.2'],[.4,.45,.4]);
const kopfn=vs({stroke:[['M1.4 60.8L3.0 57.4L2.2 53.8L0 53.2',[.32,.32,.32]],['M3.0 57.4L8.6 58.4L12.8 61.6',[.32,.32,.32]],['M1.2 63.4L2.6 67.6L6.4 71.8L8.8 77.6',[.32,.4,.4,.3]],['M0 62.8L1.2 63.4',[.3,.3]],['M4.2 56.4L4.6 53.4L7.6 51.6',[.3,.3,.3]]]});
const slitCut=vs({fill:['M2.6 64.0L4.4 62.4L8.2 62.6L10.6 64.8L11.9 68.6L8.4 67.2L4.8 65.8Z','M9.6 69.2L12.0 70.4L12.6 72.0L10.0 70.8Z','M4.0 60.4L6.0 60.2L5.4 59.2L4.4 59.4Z']});
A('miles_brooklyn_2099','Miles Brooklyn 2099 Suit',"Marvel's Spider-Man 2 (2023)",40,1020,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(z==='leg'?H:K);ink(c);
 if(kpf(c)||c.eye){if(f&&!c.eye)c.shape(kopfn(c.fu,y),L);if(closeup(c)){const e=F.lens(c.fu,y);c.shape(e,'#14171a');c.line(e,.0032,L);const s=slitCut(c.fu,y);c.shape(s-.0045,INK);c.shape(s,'#ff3d44w');c.shape(I(s+.0042,.638-y),'#ff8a86w')}if(!c.eye&&!f)c.line(I(Math.abs(Math.abs(c.bu)-.05-.02*Math.sin(y*20)),.56-y),.003,L);return}
 if(z==='torso'){const u=um(c);
  if(f){const pl=u-.075-.28*Math.max(0,y-.14)*ss((.34-y)/.1);c.shape(I(pl,I(y-.27,.045-y)),P,{line:.0045});c.shape(seamLine(c.pu,y),L);for(const q of[.232,.196,.160,.124])c.line(I(Math.abs(chev(c,q,.45)),I(pl+.006,-1)),.0036,L)}else for(const q of[.10,.15,.20])c.line(I(Math.abs(y-q-.3*Math.abs(c.bu)),Math.abs(c.bu)-.10),.0036,'#76858a');
  const b=ring(y,.075,.020);if(!f||u>.045){c.shape(b,'#3b4150i',{line:.0045})}
  const e=(f?bf:bb)(px(c),y);c.shape(e-.0075,INK);c.shape(e-.0030,'#8e1b22');c.shape(e,R);c.shape(e+.0066,'#ff5552s')}
 if(z==='arm'){const a=AA(c),h=join(c,(f?bf:bb)(ax,y),I(Math.abs(ax-.232+.35*Math.max(0,a-.02))-.022,a-.075),.045);
  c.line(I(Math.abs(ax-.285),-1),.004,L,-.02+.0*ax);c.shape(h-.0075,INK);c.shape(h-.003,'#8e1b22');c.shape(h,R);c.shape(h+.0066,'#ff5552s');
  // forearm shell with a red slot
  const g=I(.445+.35*a-ax,ax-.640);c.shape(g,P,{line:.0045});c.shape(I(Math.abs(ax-.478-.55*a)-.012,I(a-.085,.010-a)),R,{line:.0055});c.line(I(Math.abs(a-.028-.010*Math.sin(ax*40)),I(g+.03,-1)),.0036,L);
  const m=ring(ax,.662,.022);c.shape(m,'#2b2e38i',{line:.0045});if(m<0){const k=Math.abs(((c.arm*3.2)%1+1)%1-.5);c.line(k*.014,.0034,'#6f7888')}c.shape(.686-ax,H,{line:.004});c.shape(I(Math.abs(Math.abs(c.arm*.045+.004)-.014)-.0038,.700-ax),R,{line:.0035})}
 if(z[0]==='f'){c.fill(H);ink(c);const k=+z[6],n=F.near(ax,y,c.z);c.line(Math.abs(n[1]-.014),.0036,'#6f7888');if(k===2||k===3)c.shape(I(.0035-c.ny*.008,n[1]-.040),R)}
 if(z==='leg'){const a=LA(c),b=a*.066,w=Math.cos(a-1.57);
  // folds of the trousers
  const fa=(q,k,p)=>I(Math.abs(y-q-k*Math.sin(a*1.6+p)),Math.abs(((a*1.1+p*2)/6.283%1+1)%1-.5)*.6-.12);
  for(const[q,k,p]of[[-.10,.05,.4],[-.24,.04,1.8],[-.44,.03,.2],[-.49,.035,2.2],[-.55,.03,1.0],[-.78,.03,.5],[-.84,.03,2.6],[-.88,.02,1.4]])c.line(fa(q,k,p),.0052,'#5f687c');
  const s=I(Math.abs(b+.004+.006*Math.sin(y*16))-.0052,I(y-.03,-.90-y));c.shape(s-.006,INK);c.shape(s,R);
  c.shape(y+.905,'#454b60i',{line:.0055});c.line(I(Math.abs(y+.918),-1),.003,'#7b859e');const so=y+1.052-.10*ss((c.z-.02)/.10)*-.1+.018*Math.sin(c.z*34);c.line(so,.0165,INK);c.line(so,.0092,R);c.shape(y+1.092,'#22252d',{line:.004})}
 })}
/* ---------- Family Business: smooth black suit, golden armour spider ---------- */
{const G='#dfa94as',GD='#8a5f22',GH='#ffe09aw',K='#434857i',D='#2c303ci',L='#8b93a4';
const sf=vs({fillM:['M0 42.4L1.5 42.6L1.9 40.6L1.4 38.4L2.6 36.6L2.0 34.2L3.0 32.0L2.6 27.4L1.5 23.6L.8 22.4L.7 25.6L0 26.6'],
 stroke:[['M1.6 39.6L5.0 41.4L8.8 42.2L10.4 47.4',[1.1,1.6,1.9,.3]],['M1.8 38.0L6.8 38.8L12.0 38.0L19 38.6',[.9,1.3,2.6,3.4]],['M2.2 36.4L6.6 36.0L10.4 33.2L11.0 28.6L10.0 22.6',[1.0,1.5,2.1,1.9,.3]],['M2.2 35.0L4.8 32.4L6.4 27.6L6.6 21.4L5.4 15.4',[.9,1.4,2.1,2.0,.5]]]}),
 in1=lin(['M.8 41L.7 38L1.2 35.6','M0 33.4L1.7 32.8L1.4 28','M6.4 30L6.8 26.6L6.4 20','M10.4 32L10.8 27','M7.4 41.6L9.2 43.4','M12 38.4L18.6 38.9'],[.24,.24]);
const sb=vs({fillM:['M0 44L1.3 43.4L1.8 40.6L1.2 38.2L2.4 36.2L2.2 32.0L1.2 27.0L0 24.0'],stroke:[['M1.4 40.8L4.8 43.0L7.4 46.8',[1.1,1.5,.4]],['M1.6 38.6L6.4 39.6L12 38.2L19 38.6',[.9,1.3,2.4,3.4]],['M2.0 35.8L6.4 34.8L9.2 30.6L9.2 24.0',[1.0,1.5,1.8,.4]],['M2.0 33.6L4.4 30.2L5.4 25.0L4.6 17.6',[.9,1.4,1.7,.4]]]});
const eyeOne=vs({fill:['M2.9 64.4L4.6 62.2L7.4 60.8L9.6 61.6L11.0 65.4L11.6 70.0L7.6 67.6L4.2 65.8Z']});
A('miles_family_business','Miles Family Business Suit',"Marvel's Spider-Man 2 (2023)",35,1030,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);
 const gold=(e,o={})=>{c.shape(e-.0060,INK);c.shape(e,GD);c.shape(e+.0022,G)};const ril=(d,n,w,cl)=>{for(let i=0;i<n;i++)c.line(I(Math.abs(d-i*w),cl===undefined?-1:cl),.0030,'#6f778a')};
 if(kpf(c)||c.eye){ink(c);if(closeup(c)){const e=F.lens(c.fu,y);c.shape(e+.001,'#0d0e12');c.line(e+.001,.0036,L);const s=eyeOne(c.fu,y);c.shape(s,'#e8782cw');c.shape(s+.0035,'#ffb35cw');c.shape(I(s+.008,y-.655),'#ffd9a0w')}if(!c.eye)c.line(I(Math.abs(y-.530-.12*Math.abs(c.fu)),-c.z+.02),.0036,L);return}
 if(z==='torso'){const u=um(c),s=u-.150-.018*Math.sin(y*13+1.2);const seit=I(s,y-.40);c.shape(I(-s,I(y-.44,-1)),D,{line:.0035});ink(c);ril(s,5,-.0072,I(y-.345,.0-y));
  if(f){c.line(I(Math.abs(chev(c,.150,.50)),u-.115),.0042,L);0}else{c.line(I(Math.abs(c.bu),y-.23),.004,L);c.line(I(Math.abs(y-.13+.4*Math.abs(c.bu)),Math.abs(c.bu)-.12),.0038,L)}
  gold((f?sf:sb)(px(c),y));if(f)c.shape(in1(c.pu,y),GD)}
 if(z==='arm'){const a=AA(c);ink(c);for(let i=0;i<5;i++)c.line(I(Math.abs(a-.040-i*.0075+.01*ss((ax-.4)/.1)),I(.262-ax,ax-.475)),.0030,'#6f778a');
  c.shape(I(ax-.205-.03*Math.cos(c.arm),a-.09),D,{line:.004});const h=U(I((f?sf:sb)(ax,y),ax-.245),I(Math.abs(ax-.248+.10*a)-.018,a-.125));gold(h);c.line(I(Math.abs(ax-.248+.10*a),h+.008),.0026,GD);
  // forearm plates
  const g=I(I(.480+.45*Math.max(0,a-.02)-ax,ax-.668),a-.080);gold(g);c.line(I(Math.abs(a-.026),g+.006),.0034,GD);c.line(I(Math.abs(ax-.565-.5*Math.abs(a-.026)),g+.006),.0034,GD);c.shape(I(Math.hypot((ax-.525),a)-.012,-1),'#2c303c',{line:.003});c.shape(I(Math.abs(a-.014)-.0025,I(.59-ax,ax-.655)),GH);
  c.line(Math.abs(ax-.690),.0038,L)}
 if(z[0]==='f'){ink(c);c.line(Math.abs(F.near(ax,y,c.z)[1]-.012),.0034,L)}
 if(z==='leg'){const a=LA(c),b=a*.066,w=Math.cos(a-1.57),in2=Math.abs(Math.abs(a)-2.6)*.066;c.shape(I(in2-.030,I(y-.0,-.44-y)),D,{line:.0035});c.shape(I(Math.abs(a-1.45)*.066-.034*ss((-.60-y)/.05)*ss((y+.96)/.12),I(y+.60,-.95-y)),D,{line:.0045,lineColor:L});ink(c);
  ril(in2-.030,4,-.0075,I(y-.0,-.44-y));c.line(I(Math.abs(y-.005-.05*w+.0),-1),.0038,L);
  c.line(I(Math.abs(y+.425-.030*w),-w-.1),.0042,L);c.line(I(Math.abs(y+.535+.030*w),-w-.1),.0042,L);c.shape(I(Math.hypot((a-1.5)*.066/.9,(y+.48)/1.0)-.026,-1),D,{line:.004});c.line(I(Math.abs(b+.030),I(y-.02,-.40-y)),.0036,L);
  c.line(I(Math.abs(y+.985-.05*w),-1),.0042,L);c.shape(y+1.106,'#1b1d24',{line:.004})}
 })}
/* ---------- Absolute Carnage: black symbiote with sprawling red strands ---------- */
{const R='#cc2026',RD='#6e1016',K='#343848i',N='#b3262b';
const sf=vs({fillM:['M0 39.6L1.0 40.4L1.4 38.4L1.1 37.0L2.0 34.8L1.6 31.4L.9 27.4L0 23.4'],stroke:[['M1.0 38.0L4.4 39.0L9.4 42.6L12.6 43.2L15.4 40.0L20 38',[1.4,1.9,2.2,2.4,2.4,1.6]],['M1.2 36.8L6.0 37.2L10.6 36.4L14.6 31.6L18.8 30.2',[1.1,1.3,1.3,1.2,.4]],['M1.2 36.0L4.6 33.0L6.0 29.4',[1.0,1.0,.15]],['M1.2 34.6L3.6 30.0L4.8 22.0L5.0 14.6',[1.0,1.1,1.1,.15]],['M1.4 33.2L6.4 28.6L12.0 22.4L19.6 14.4',[1.0,1.3,1.5,.4]],['M4.4 27.4L8.0 17.0L8.6 7.0L12 -2',[.9,1.2,1.2,1.4]],['M12.6 43.2L12.2 47L14 51',[1.3,.8,.1]],['M9.4 42.6L11.0 38.8L10.2 36.0',[1.0,.6,.1]]]}),
 sb=vs({fillM:['M0 43.6L1.2 42.6L1.6 40.0L1.1 38.2L2.2 36.0L2.0 32.0L1.0 26.4L0 21.6'],stroke:[['M1.2 40.4L4.0 43.6L6.0 48.0L8.4 50',[1.3,1.6,1.3,.2]],['M1.4 38.8L6.4 40.8L11.6 44.2L19 43',[1.3,1.7,1.8,1.7]],['M1.6 36.2L6.4 35.6L10.4 30.6L12.0 22.6',[1.2,1.6,1.4,.2]],['M1.6 33.8L4.6 29.8L6.4 23.4L5.4 15.4',[1.2,1.5,1.3,.2]],['M0 8.4L5.6 10.0L12 7.4L19.6 11.6',[1.3,2.0,1.6,1.8]],['M3 9.6L1.6 4.0L0 1',[1.2,.9,.4]]]});
const wel=(v,p,q)=>.6*Math.sin(v*p+q)+.4*Math.sin(v*p*2.3+q*1.7);
A('miles_absolute_carnage','Miles Absolute Carnage Suit',"Marvel's Spider-Man 2 (2023)",40,1040,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);
 const rot=(e)=>{c.shape(e-.0055,INK);c.shape(e-.0014,RD);c.shape(e+.0012,R);c.shape(e+.0088,'#f0423a')};
 if(kpf(c)||c.eye){const n=I(y-.520-.28*Math.max(0,.10-c.z),-1);if(!c.eye){c.drawWeb(n,{w:.0036,color:N});for(let i=0;i<5;i++)c.line(I(Math.abs(Math.abs(c.fu)-.018-i*.022-.004*Math.sin(y*60+i)),.695-y+.008*(i%2)),.0028,'#565d74')}
  if(closeup(c)||y>.5&&c.z>-.04){const e=F.lens(c.fu,y);// red flames around the eye, running down and outwards
   const q=Math.abs(c.fu),fl=I(I(Math.abs(q-.098-.12*(.60-y))-.030*ss((y-.515)/.06)-.004*Math.sin(y*150),y-.606),.505-y);if(!c.eye){rot(fl);c.shape(I(Math.abs(q-.082-.10*(.60-y))-.0045,I(y-.585,.525-y)),K)}
   c.shape(e-.0085,INK);c.shape(e-.0055,'#a81c20');c.shape(e,'#b8501cw');c.shape(e+.004,'#f79a26w');c.shape(I(e+.012,F.lens(q+.004,y-.012)+.012),'#ffc65aw')}return}
 if(z==='torso'){const u=um(c),n=f?I(U(.392+.25*u-y,u-.092+.0*y),.0-1):I(.42-y,-1);c.drawWeb(n,{w:.0046,color:RD,...FERN});c.drawWeb(n,{w:.0028,color:R,...FERN});
  if(!f)for(const q of[.05,.09,.13])c.line(I(Math.abs(Math.abs(c.bu)-q-.006*wel(y,30,q*40)),y-.36),.0032,'#565d74');else for(let i=0;i<5;i++)c.line(I(Math.abs(y-.29+.045*i+.8*(u-.12)-.004*Math.sin(u*90)),.105-u),.003,'#565d74');
  rot((f?sf:sb)(px(c),y))}
 if(z==='arm'||z[0]==='f'){const s=c.arm*.045;if(z==='arm'){const a=AA(c);c.drawWeb(ax-.255-.02*Math.cos(c.arm*3),{w:.0042,color:R,...FERN});const h=join(c,(f?sf:sb)(ax,y),9,.05);
   // two strands wind around the arm
   const P=(k,o,d,w,x0,x1)=>{let b=c.arm-(ax-x0)*k-o;b-=Math.round(b/6.2832)*6.2832;const t=(ax-x0)/(x1-x0);return I(Math.abs(b*.045-.007*wel(ax,34,o))-w*Math.max(0,Math.sin(Math.PI*Math.max(0,Math.min(1,t))))**.5*.5*d,I(x0-ax,ax-x1))};
   let d=U(h,P(9,-1.2,1,.026,.23,.46),P(-10,2.2,1,.028,.30,.60),P(8,-.4,1,.026,.44,.735),P(-7,.6,.7,.022,.52,.74));rot(d);
   for(const o of[.9,-2.0,2.9]){let b=c.arm-o-.4*Math.sin(ax*17+o);b-=Math.round(b/6.2832)*6.2832;c.line(I(Math.abs(b*.045),I(.27-ax,ax-.70)),.0032,'#565d74')}
  }else{const n=F.near(ax,y,c.z);const e=.034-n[1]+.006*Math.sin(c.z*300);c.shape(e-.003,INK);c.shape(e,'#a3181ei');c.line(I(Math.abs(c.ny-.75)*.02-.002,e),.003,'#f0423a')}}
 if(z==='leg'){const a=LA(c),w=Math.cos(a-1.57);const n=I(-.215-y-.03*w*-1,.55-w);c.drawWeb(f?n:9,{w:.0046,color:RD,...FERN});c.drawWeb(f?n:9,{w:.0028,color:R,...FERN});
  const P=(k,o,w,y0,y1)=>{let b=a-(y0-y)*k-o;b-=Math.round(b/6.2832)*6.2832;const t=(y0-y)/(y0-y1);return I(Math.abs(b*.066-.009*wel(y,22,o))-w*.5*Math.max(0,Math.sin(Math.PI*Math.max(.02,Math.min(1,t*.96+.04))))**.5,I(y-y0,y1-y))};
  for(const o of[.3,1.3,2.4,-1.0,-2.2]){let b=a-o-.35*Math.sin(y*11+o);b-=Math.round(b/6.2832)*6.2832;c.line(I(Math.abs(b*.066),I(y+.24,-.98-y)),.0034,'#565d74')}
  let d=U(P(5.5,.5,.030,.03,-.34),P(-6,2.6,.025,-.12,-.42),P(7,-.6,.026,-.36,-.70),P(-6.5,1.5,.024,-.46,-.86),P(5,2.2,.021,-.62,-1.0),P(-5,-1.4,.020,-.66,-1.02),P(-5,-1.6,.024,-.06,-.40));rot(d);
  const fu=y+.975+.035*Math.sin(a*4)+.02*Math.sin(a*7+1);c.shape(fu,'#7c1a20i',{line:.0035,lineColor:RD});if(fu<0&&c.z>.0)for(const q of[-.020,-.004,.012,.027])c.line(I(Math.abs(ax-.205-q*(1+c.z*2)),.05-c.z),.0042,INK)}
 })}
/* ---------- King in Black: glossy symbiote, V with web, dragon spider with a spiral tail ---------- */
{const R='#e0302as',K='#363a48i',W='#8d7f75',KN='#b9ab8c';
const sp=(k)=>{let s='M0 0';const n=26;for(let i=1;i<=n;i++){const t=i/n*k*6.2832,r=.0+3.5*i/n;s+='L'+(r*Math.cos(t+1.2)).toFixed(2)+' '+(r*Math.sin(t+1.2)).toFixed(2)}return s};
const spir=V.shape({scale:.01,at:[0,.735],res:700,stroke:[[sp(2.4),[.5,.62,.62,.62]]]});
const tailPart='M0 33L.6 30L1.4 27.0L1.2 24.6L-.2 22.4L-1.0 20.4L-.2 18.8L1.0 19.2L1.0 20.6L.1 20.4';
const e1=V.shape({scale:.01,res:1100,fill:['M-.6 42.4L-1.8 44L-1.4 42L-2.2 40.8L-3.0 38.2L-2.6 35.6L-1.6 33.2L-.4 30.6L.6 30.2L1.8 33.2L2.7 35.6L3.0 38.2L2.2 40.8L1.4 42L1.8 44L.6 42.4Z'],stroke:[[tailPart,[4.4,2.6,1.7,1.3,1.1,.9,.8,.6]],...[1,-1].flatMap(s=>[[`M${s*1.8} 40.4L${s*5.2} 41.8L${s*9.8} 45.6L${s*13} 46.8`,[1.5,1.6,1.7,1.5]],[`M${s*2.0} 39.2L${s*5.6} 40.0L${s*10.6} 43.4L${s*14.6} 44.6`,[1.3,1.4,1.5,1.4]],[`M${s*2.2} 37.9L${s*5.8} 38.0L${s*11.0} 41.0L${s*14.8} 42.0`,[1.2,1.3,1.4,1.3]],[`M${s*2.2} 36.7L${s*5.6} 36.0L${s*9.6} 38.0L${s*11.4} 38.4`,[1.1,1.2,1.2,.3]]])]});
const e2=vs({fillM:['M0 44.6L2.4 43.6L3.4 41.0L2.8 37.6L1.4 33.6L.7 28.6L0 23.6'],stroke:[['M2.2 42.4L6.0 43.6L10.4 47.4L15 48.4',[1.7,1.8,1.8,1.6]],['M2.4 41.0L6.6 41.4L12.0 44.6L17.4 44.8',[1.5,1.6,1.7,1.6]],['M2.4 39.4L6.6 38.8L12.0 41.4L17.4 40.8',[1.3,1.4,1.5,1.4]],['M2.2 37.8L5.8 36.0L10.6 36.6L13.6 34',[1.2,1.3,1.2,.2]]]});
const va=poly('M0 80L40 80L40 41L17 41L14.0 37.6L10.2 28.6L5.4 17.8L0 9.6'),vi=poly('M0 80L40 80L40 43.6L17 43.6L12.2 38.0L8.4 29.4L3.9 19.4L0 13.6');
A('miles_king_in_black','Miles King in Black Suit',"Marvel's Spider-Man 2 (2023)",45,1050,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);const GL='#7f8a9c';
 if(kpf(c)||c.eye){if(!c.eye){c.drawWeb(-1,{w:.0030,color:R});if(f){const s=spir(c.fu,y);const r=Math.hypot(c.fu,y-.735);c.shape(r-.040,'#1b1d26i');c.line(r-.040,.0045,R);c.shape(s,R)}}eyes(c,{frame:.003,inset:.004,ring:.0125,ringCol:R,col:'#e6eaeew',shade:'#a9b4c0w'});return}
 const sch=(u,v,cl)=>{// glossy veins of the symbiote
  for(const[o,k]of[[.0,.9],[1.7,1.1],[3.3,.8],[4.8,1.2]]){let b=u-o-.30*Math.sin(v*15*k+o*2)-.12*Math.sin(v*41+o);b-=Math.round(b/6.2832)*6.2832;c.line(I(Math.abs(b*.06)-.0035*Math.max(0,Math.sin(v*23*k+o*3)),cl),.0034,'#667085');if(Math.sin(v*23*k+o*3)>.55)c.line(I(Math.abs(b*.06),cl),.0032,'#aab4c4')}};
 if(z==='torso'){sch(um(c)*(c.x<0?16:-16),y,y-.42);if(f){const a=va(px(c),y),i=vi(px(c),y);c.shape(a,R,{line:.0045});c.shape(i,'#2d303ci',{line:.0036});c.drawWeb(i,{w:.0030,color:'#c22c2a',...FERN});const e=e1(-(y>.42?c.x*(px(c)/(ax||1)):c.cu),y);c.shape(e-.0050,'#16171e');c.shape(e,R)}
  else{const j=.395-y+.25*Math.abs(c.bu);c.drawWeb(j,{w:.0030,color:'#c22c2a',...FERN});const e=e2(px(c),y);c.shape(e-.0050,INK);c.shape(e,R);for(let q=.05;q<.24;q+=.032)c.shape(I(Math.abs(y-q)-.009,Math.abs(c.bu)-.012),'#4c5365i',{line:.0035})}}
 if(z==='arm'){const a=AA(c);c.shape(I(ax-.262-.012*Math.cos(c.arm*3),a-.095),KN);c.shape(I(ring(ax,.268,.006),-1),R);sch(c.arm,ax,I(.285-ax,ax-.46));
  const g=I(.468-ax,ax-.672);c.shape(g,W,{line:.0050});if(g<0){// wraps: slanted layers
   const u=(ax+.012*Math.cos(c.arm)+.004*Math.sin(c.arm*3+ax*60))/.0235,k=Math.abs((u%1)-.5);c.line(I(k*.0235,g),.0042,'#2e2724');c.line(I(Math.abs(((u+.3)%1)-.5)*.0235,I(g,Math.sin(c.arm*2+Math.floor(u)*1.9)*.02)),.0024,'#5d514a')}}
 if(z[0]==='f'){const n=F.near(ax,y,c.z);c.shape(.030-n[1]+.004*Math.sin(c.z*260),R,{line:.0034})}
 if(z==='leg'){const a=LA(c),w=Math.cos(a-1.57);sch(a,y,I(y+.0,-1.0-y));
  const kn=I(Math.abs(a-1.5)*.066-.045*(1-Math.abs(y+.475)/.13)-.010*Math.sin(y*70),ring(y,-.475,.12));c.shape(kn,KN,{line:.0045});c.line(I(Math.abs(Math.abs(a-1.5)*.066-.012-.006*Math.sin(y*40)),kn+.006),.0032,'#6e5c40');
  c.shape(y+1.086+.0*w,R,{line:.0045});c.shape(I(Math.abs(c.z+.005+(y+1.09)*-.45)-.0075,y+.985),R,{line:.0035})}
 })}
for(const s of S)if(s.id==='miles_king_in_black')s.webs='black';
module.exports=S;
