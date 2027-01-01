'use strict';
// Group 3
const {V,U,I,Z,F,RED,INK,WHITE,em,front,back,eyes,ink,classicRed,ss,px,join,um,hand,armz,lin,poly,mark}=require('./sharedparts.js');
const S=[],A=(id,name,origin,price,order,paint)=>S.push({id,name,origin,price,order,shade:'mask',paint});
const E2=(c,f,b,bx)=>c.z>0||c.y>.47&&c.z>-.02?f(bx?px(c):c.cu,c.y):b((bx?px(c):c.bu),c.y);
const FERN={torso:26,torsoRing:.040,leg:10,legRing:.055},W='#cfd4dds';
const facePart=(c,r=.108)=>c.z<.02?9:Math.hypot(c.fu/r,(c.y-.625)/.118)*.1-.1;// opening of a hood or a helmet
/* classic layout with values per costume */
const classicLook=o=>c=>{c.fill(o.blueTone);ink(c);const h=c.zone==='head',d=classicRed(c,{arm:o.arm||.043,glove:o.glove||.43,boot:o.boot||-.66});c.shape(d,o.rot);c.drawWeb(d,h?{w:o.webnet}:{w:o.webnet,...FERN});c.line(d,o.rimLine||.0045);if(o.extra)o.extra(c,d);
 if(c.zone==='torso'){mark(c,front(c,o.e1),o.badges||INK,o.rot,.010);const b=back(c,o.e2);if(o.atBack)mark(c,b,o.atBack);else c.shape(b,o.rot+'s',{line:.004})}eyes(c,o.eyeOne)};
const EYEONE_MCU={frame:.013,inset:.0145,col:WHITE,shade:'#a9b8c8w'};
const EYEONE={frame:.0065,inset:.007,col:WHITE,shade:'#a9b8c8w'};
A('final_swing','Final Swing Suit','Spider-Man: No Way Home (2021)',25,300,classicLook({blueTone:'#4468dci',rot:'#dc2b30',webnet:.0022,e1:em('lang',1.15,.385),e2:em('raimiBack',1.15,.35),glove:.45,boot:-.60,eyeOne:EYEONE_MCU}));
/* Black and Gold */
{const e1=em('gold',1.25,.385),e2=em('gold',1.75,.36),G='#e0b040',GG='#b98c34';
A('black_gold','Black and Gold Suit','Spider-Man: No Way Home (2021)',30,310,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#3b4052i');ink(c);let d=z==='head'?-1:9;
 if(z==='torso'){const p=poly1(px(c),y);d=c.z>0?p:.455-y}if(z==='arm')d=join(c,c.z>0?poly1(ax,y):.455-y,I(Math.abs(c.arm)*.05-.05,ax-.32),.05);
 c.drawWeb(d,z==='head'?{w:.0024,color:GG}:{w:.0027,color:GG,...FERN});if(z!=='head')c.line(d,.0045,G);
 let g=9;if(z==='torso')g=U(I(Math.abs(y-.085+.10*Math.max(0,.10-um(c)))-.008,um(c)-.16),9);
 if(z==='arm'){const a=Math.abs(c.arm);g=I(U(Math.abs(ax-.50)-.008,Math.abs(ax-.665)-.008,Math.abs(a*.045-.045)-.005,a*.045-.006),I(.49-ax,ax-.675))}
 if(z==='leg'){const a=F.legA(ax,y,c.z);g=U(Math.abs(y+.63+.05*Math.cos(a))-.008,Math.abs(y+.98+.05*Math.cos(a))-.008)}
 c.shape(g,G+'s',{line:.003});
 if(z[0]==='f')c.shape(-1,'#b8262a',{});
 if(z==='torso'){const e=E2(c,e1,e2);c.shape(e-.003,INK);c.shape(e,G+'w')}
 eyes(c,{frame:.0065,frameCol:'#15161c',inset:.007,col:WHITE,shade:'#a9b8c8w'})});
var poly1=poly('M0 70L30 70L30 46L17 45.4L13.4 40L10.8 32L9.0 22L7.0 14L3.2 8.4L0 7.4');}
/* Hybrid / Integrated */
{const e1=em('hybr',1.1,.385),e2=em('hybr',1.1,.385),G='#e2b144',R='#cf2b2f';
const pan=poly('M0 70L30 70L30 46L16.8 45.4L12.6 40L9.6 31L8.0 22L7.4 12L7.4 9L0 6.6');
A('hybrid','Hybrid Suit','Spider-Man: No Way Home (2021)',35,320,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#3a4259i');ink(c);let d=z==='head'?-1:9;
 if(z==='torso')d=c.z>0?pan(px(c),y):.445-y-.0;if(z==='arm')d=U(join(c,c.z>0?pan(ax,y):.445-y,I(Math.abs(c.arm)*.05-.06+(ax-.17)*.45,ax-.30),.05),I(Math.abs(Math.abs(c.arm)*.045-.05)-.008,I(.34-ax,ax-.66)));if(z[0]==='f')d=.040-F.near(ax,y,c.z)[1];
 if(z==='leg'){const a=F.legA(ax,y,c.z);d=y+.60-.07*Math.cos(a-1.2)}
 if(z==='torso')c.shape(d-.0075,G+'s',{line:.003});c.shape(d,R);c.drawWeb(d,{w:.0028,...FERN});c.line(d,.004);
 if(z==='torso'){c.shape(I(Math.abs(y-.105-.10*Math.min(.12,um(c)))-.0085,um(c)-.2),G+'s',{line:.003})}
 if(z==='leg')c.line(d-.012,.007,G+'s');
 if(z==='arm')c.shape(I(Math.abs(ax-.665)-.010,-9),G+'s',{line:.003});
 if(z==='torso'||z==='arm'){const e=z==='arm'?(ax>.21?9:e1(ax,y)):E2(c,e1,e2,1);c.shape(e-.0035,INK);c.shape(e,G+'w')}
 eyes(c,{...EYEONE,col:'#d3dff0w'})})}
/* New Blue: light blue and black without a web, round badge */
{const B='#3f86f6',e=em('rund',.34,.390);
A('new_blue','New Blue Suit',"Marvel's Spider-Man 2 (2023)",20,330,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#444b60i');ink(c);
 let d=z==='head'?-1:9;if(z==='torso'){d=c.z>0?nb(px(c),y):U(I(.393-um(c)-.16+.11*ss((.30-y)/.2),.09-y),.44-y);d=U(d,Math.abs(y-.088+.05*ss((.1-um(c))/.1))-.022)}
 if(z==='arm')d=U(join(c,c.z>0?nb(ax,y):.44-y,I(Math.abs(c.arm)*.05-.07+(ax-.17)*.6,ax-.29),.05),.50+.05*Math.cos(c.arm)-ax);if(z[0]==='f')d=-1;if(z==='leg')d=y+.64+.04*Math.cos(F.legA(ax,y,c.z)*2);
 c.shape(d,B,{line:.0045});if(z==='torso'){ink(c)}
 if(z==='leg'){const a=F.legA(ax,y,c.z);c.line(I(Math.abs(Math.abs(a-.2)*.066-.03),d*-1),.0032,'#aab4c8w')}
 if(z==='torso'&&c.z>0){const r=Math.hypot(c.cu,y-.385);c.shape(r-.040,INK);c.shape(r-.035,WHITE);c.shape(r-.028,INK);c.shape(e(c.cu,y),WHITE)}
 if(z==='arm'){const q=I(Math.abs(ax-.69)-.007,-9);c.shape(q,WHITE,{line:.003})}
 eyes(c,{frame:.0075,inset:.007,col:WHITE,shade:'#a9b8c8w'})});
var nb=poly('M0 70L30 70L30 45L17 44.4L12.6 38L8.4 28L7.0 18L7.6 11L7.6 6.8L3.0 1.6L0 -1.0');}
A('spider_verse_peter','Into the Spider-Verse Suit','Spider-Man: Into the Spider-Verse (2018)',20,340,classicLook({blueTone:'#5450f0i',rot:'#e22a30',webnet:.0023,e1:em('raimi',1.45,.385),e2:em('rund',1.25,.34),glove:.44,boot:-.62,eyeOne:{frame:.0095,inset:.004,col:WHITE,shade:'#a9b8c8w'}}));
/* Life Story: split at a slant, helmet, arm guards, belt and boots in silver */
{const N='#46598ei',R='#d02c34',G='#8d97a6',e=em('smallOne',1.35,.39);
const st=V.shape({scale:.01,res:900,fill:['M.6 60L11 60L15 47L12.6 38L11.4 24L11.4 10L12.8 -4L12.6 -20L9.6 -34L6.4 -38L5.4 -20L2.4 -5L.6 8L1.6 24Z']});
A('life_story','Life Story Suit','Spider-Man: Life Story (2019)',30,350,c=>{const z=c.zone,ax=c.ax,y=c.y,s=-c.x;c.fill(N);ink(c);const f=c.z>0;
 let d=9;if(z==='torso')d=st(s<0?s:px(c),y);if(z==='leg')d=s>0?I(st(ax,y),9*0-1):9;
 if(z==='arm')d=s<0?I(Math.abs(c.arm+.3)*.045-.022,ax-.60):I(Math.abs(c.arm)*.05-.03+(ax-.17)*.6,ax-.23);
 c.shape(d-.0035,'#c9d0dcs');c.shape(d,R);c.line(d,.0025);if(hand(c))c.shape(-1,R);if(z==='torso'&&f)c.shape(front(c,(u,v)=>e(c.x+.055,v)),INK);
 let g=9;if(z==='arm')g=I(.50-ax,ax-.705);if(z==='torso')g=Math.abs(y-.085)-.017;if(z==='leg')g=y+.62+.05*Math.abs(Math.sin(F.legA(ax,y,c.z)*.5));if(z==='head'&&y>.50)g=-1;
 c.shape(g,G,{line:.004});
 if(z==='arm'&&g<0){c.line(Math.abs(ax-.60)-.045,.004);c.line(Math.abs(c.arm)*.045-.03,.0035)}if(z==='torso'&&g<0){c.shape(I(Math.abs(c.pu)-.024,-g*0-1),'#dfe4ecs',{line:.0035});c.line(Math.abs(c.pu)-.075,.0035)}
 if(z==='leg'&&g<0){const a=F.legA(ax,y,c.z);for(const q of[-.70,-.86,-1.0])c.line(y-q-.03*Math.cos(a-1.57),.004);c.line(Math.abs(Math.abs(a-1.57)*.066-.05),.0032)}
 if(z==='head'){const m=facePart(c);c.shape(m-.012,'#cdd4dfs',{line:.004});c.shape(m,R);c.drawWeb(m,{w:.0032});c.line(m,.0045);if(m>.014)c.line(Math.abs(c.ax-.028),.0035,INK,Math.max(-c.z+.02,.70-y))}
 eyes(c,EYEONE)})}
/* Last Hunt: fur, leather, orange chest plate */
{const O='#dd8030',D='#6a4a38i',M='#94484a',P='#dccb94s',e=em('superior',.62,.36),zz=u=>.010*Math.abs(((u*46)%1+1)%1-.5)*2;
const pl=poly('M0 45L6 44L11.6 40L12.4 35L8.6 31.4L9.0 26L6.6 20L6.8 13L3 6L0 2.4'),in1=lin(['M11.4 36L5.0 32.6L3.4 25L6.4 21','M6.6 15L0 10'],[.9,.9,.8]);
A('last_hunt','Last Hunt Suit',"Marvel's Spider-Man 2 (2023)",35,360,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(D);const f=c.z>0,a=z==='leg'?F.legA(ax,y,c.z):0;
 if(z==='torso')c.shape(I(.13-um(c)+.03*ss((y-.2)/.2),y-.36),M,{line:.004});if(z==='leg')c.shape(-1,M);ink(c);
 if(z==='torso'){const d=f?pl(c.pu,y):I(Math.abs(c.bu)-.05+.03*ss((.3-y)/.2),y-.42);c.shape(d,O,{line:.0045});c.shape(I(f?in1(c.pu,y):9,d),D,{line:.002});c.shape(I(Math.abs(y-.065+.08*Math.max(0,.09-um(c)))-.012,.05-um(c)),D,{line:.0035});if(f)mark(c,e(c.cu,y),INK,O,.004)}
 if(z==='leg'){const k=I(Math.hypot((a-1.4)*.066/.7,(y+.50)/1.3)-.036,-9);c.shape(k,O,{line:.004});const b=y+.60;c.shape(b,D,{line:.0045});for(const q of[-.74,-.86,-.98])c.line(y-q-.03*Math.cos(a-1.5),.004,INK);c.shape(I(Math.abs(b+.018)-.020-zz(a*.2),-9),P,{line:.0035})}
 if(z==='arm'){c.shape(I(.52-ax,ax-.70),'#5a3a30i',{line:.004});c.shape(I(Math.abs(c.arm)*.045-.02,I(.55-ax,ax-.69)),O,{line:.004});c.shape(Math.abs(ax-.515)-.018-zz(c.arm*.2),P,{line:.0035})}
 let p=9;if(z==='torso'||z==='arm'){p=I((f?.415+.02*Math.cos(ax*30):.40)-y+.10*Math.max(0,ax-.10)-zz(ax*1.3),ax-.225-zz(c.y));if(z==='arm')p=I(p,-1)}c.shape(p,P,{line:.0045});
 if(p<0){const u=ax*60+y*22,v=Math.abs(((u%1)+1)%1-.5)/62;c.line(I(v,((y*17+ax*9)%1+1)%1*.03-.018),.0032,'#8a7440')}
 if(z==='head'){c.shape(-1,O);const h=I(Math.abs(c.fu)-.030-.05*ss((y-.70)/.07),.69-y),k=I(y-.572+.25*Math.abs(c.fu),-c.z);c.shape(U(h,k),D,{line:.004});c.shape(I(c.z-.03,.56-y),D,{line:.004})}
 eyes(c,{frame:.008,inset:.010,col:'#cbd06aw',shade:'#7f8a38w'})})}
/* Fresh Start (Brand New Day): long black symbol, bright cuffs with web shooters */
A('fresh_start','Fresh Start Suit','Spider-Man: Brand New Day (2026)',25,370,classicLook({blueTone:'#26408ei',rot:'#c62a30',webnet:.0034,e1:em('lang',1.5,.38),e2:em('langB',1.35,.355),glove:.42,boot:-.60,eyeOne:EYEONE_MCU,extra:c=>{if(c.zone!=='arm')return;const q=I(Math.abs(c.ax-.655)-.020,-9);c.shape(q,'#2a2f3ci',{line:.003});c.shape(I(Math.abs(c.ax-.655)-.028,Math.abs(Math.abs(c.arm)-1.2)*.04-.010),WHITE,{line:.003})}}));
/* Miles Upgraded */
{const R='#dc2f2f',e1=em('miles',1.55,.365),e2=em('miles',1.6,.39),K='#3c4257i';
const vee=poly('M0 80L40 80L40 45.6L16 45.2L12.4 40L8.6 32L4.4 23L0 15.4'),vin=poly('M0 80L10.4 80L10.4 50L13.4 45L11.0 40L7.2 32L3.0 23.6L0 18.4');
const vb=poly('M0 80L40 80L40 46L17 45L11.6 38L5 30L0 25'),vbi=poly('M0 80L10 80L10 50L12.4 45L9.8 38.6L3.8 32L0 28.6');
A('miles_upgraded','Miles Upgraded Suit',"Marvel's Spider-Man 2 (2023)",30,380,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(K);ink(c);const f=c.z>0;let o=9,i=z==='head'?-1:9;
 if(z==='torso'){o=(f?vee:vb)(px(c),y);i=(f?vin:vbi)(c.pu,y)}
 if(z==='arm'){const a=Math.abs(c.arm)*.045;o=join(c,(f?vee:vb)(ax,y),I(a-.030+.012*ss((ax-.3)/.3),ax-.70),.05)}if(z[0]==='f')o=F.near(ax,y,c.z)[1]>.03?-1:9;
 if(z==='leg'){const a=F.legA(ax,y,c.z);o=U(I(Math.abs(a+.3)*.066-.007,I(y+.60,-1.0-y)),y+1.106)}
 c.shape(o,R,{line:.004});if(z==='arm')c.shape(I(o+.011,.20-ax),K,{line:.003});c.shape(i,K,{line:.004});c.drawWeb(i,{w:.0032,color:R,...FERN});
 if(z==='torso')mark(c,E2(c,e1,e2),R+'s','#14151ci',.005);
 eyes(c,{frame:.004,inset:.011,ring:.009,ringCol:R,col:WHITE,shade:'#aab6c8w'})})}
/* Miles T.R.A.C.K. */
{const R='#cf2739',K='#434a60i',e1=em('track',1.05,.375),e2=em('vers2',1.05,.37);
const yo=poly('M0 70L30 70L30 42.8L17 42.4L10.4 45.4L6.0 42.4L2.0 40.4L0 39.6'),yb=poly('M0 70L30 70L30 42.6L17 42.4L9 45L3 42L0 41');
A('miles_track','Miles T.R.A.C.K. Suit',"Marvel's Spider-Man: Miles Morales (2020)",35,390,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(W);ink(c);const f=c.z>0;let k=z==='head'?-1:9;
 if(z==='torso')k=U((f?yo:yb)(px(c),y),I(Math.abs(um(c)-.205)-.020-.012*Math.cos((y-.1)*11),y-.36));
 if(z==='arm'){const a=c.arm*.045;k=join(c,(f?yo:yb)(ax,y),I(Math.abs(a)*1.1-.075+(ax-.17)*.45,ax-.34),.05);k=U(k,I((Math.PI-Math.abs(c.arm))*.045-.026,.20-ax))}
 if(z==='leg'){const a=F.legA(ax,y,c.z);k=U((Math.PI-Math.abs(a))*.066-.045+.018*Math.sin(y*8),I(Math.abs(a+.35)*.066-.013,-y-.40))}
 c.shape(k-.0065,R,{line:.003});c.shape(k,K,{line:.0025});if(z==='head'||y>.40&&!hand(c)){c.drawWeb(z==='arm'?I(k,ax-.33):k,{w:.0030,color:R,...FERN})}
 if(z==='arm'){const a=Math.abs(c.arm)*.045;c.shape(I(.52+.12*Math.abs(c.arm)/3.1-ax,-9),R,{line:.004});c.shape(I(.60+.10*a/.14-ax,a-.028),K,{line:.003})}if(z[0]==='f')c.shape(-1,+z[6]%2?K:R);
 if(z==='leg')c.shape(y+1.10,R,{line:.003});
 if(z==='torso'||z==='arm'&&ax<.21)mark(c,z==='arm'?(f?e1(ax,y):9):E2(c,e1,e2,1),R+'s');
 eyes(c,{frame:.0035,inset:.011,ring:.008,ringCol:R,col:WHITE,shade:'#aab6c8w'})})}
/* Miles Across the Spider-Verse */
{const R='#e23330',K='#3c4359i',e1=em('vers',1.2,.372),e2=em('vers2',1.15,.38);
A('miles_across','Miles Across the Spider-Verse Suit','Spider-Man: Across the Spider-Verse (2023)',30,400,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(K);ink(c);if(z==='head')c.drawWeb(-1,{w:.0020,color:'#6b7590'});let d=9;
 if(z==='arm')d=I((Math.PI-Math.abs(c.arm+.25))*.045-.004-.020*ss((ax-.2)/.25),.21-ax);if(z==='leg'){const a=F.legA(ax,y,c.z);d=U(Math.abs(a+.1)*.066-.004-.020*ss((-.1-y)/.5)*(1-.5*ss((-.7-y)/.3)),y+1.098)}
 if(z==='torso')d=I(Math.abs(um(c)-.196)-.004,I(y-.36,-9));if(z[0]==='f')d=.026-F.near(ax,y,c.z)[1];
 c.shape(d,R,{line:.0035});if(z==='torso')mark(c,E2(c,e1,e2),R+'s');
 eyes(c,{frame:.004,inset:.006,ring:.0075,ringCol:R,col:WHITE,shade:'#aab6c8w'})})}
/* Miles 2099: hood only painted on */
{const R='#e0302f',K='#353e64i',e1=em('m99',1.12,.38),e2=em('vers2',1.25,.39);
A('miles_2099','Miles Morales 2099 Suit',"Marvel's Spider-Man: Miles Morales (2020)",35,410,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(K);ink(c);const f=c.z>0;
 if(z==='head'){const m=facePart(c,.112);c.shape(m-.020,WHITE,{line:.003});c.shape(m-.014,R,{line:.003});c.shape(m,'#30364ai',{line:.004});c.drawWeb(m,{w:.0022,color:'#7d879e'})}
 let d=9;if(z==='arm'){const a=Math.abs(c.arm+.1)*.045;d=I(a-.026+.008*ss((ax-.3)/.3),I(.175-ax,ax-.64))}
 if(z==='leg'){const a=F.legA(ax,y,c.z);const b=I(y+.62+.10*Math.abs(Math.cos(a)),-1.02-y);d=U(I(Math.abs(Math.abs(a)-1.5)*.066-.012,b))}
 if(z==='torso')d=f?9:lb(c.pu,y);
 c.shape(d-.0085,WHITE,{line:.0035});c.shape(d,R,{line:.003});if(z==='arm')c.shape(d+.014,K,{line:.0025});
 if(z==='leg')c.shape(y+1.0-.05*Math.sin(F.legA(ax,y,c.z)),R,{line:.004});if(hand(c))c.shape(-1,R);if(z==='arm'){c.shape(Math.abs(ax-.665)-.022,'#c3cad6s',{line:.004});c.line(ax-.665,.003,INK,Math.abs(ax-.665)-.02)}
 if(z==='torso')mark(c,E2(c,e1,e2),R+'s');
 eyes(c,{frame:.003,inset:.009,col:'#e6f4ffw',shade:'#8fd0f4w'})});
var lb=lin(['M3 42L9 45L17 43.6','M10 44L13.5 36'],[1.4,1.5,1.0]);}
/* Crimson Cowl: hood only painted on */
{const R='#cc2a2c',K='#3e4458i',e1=em('haube',1.1,.365),e2=em('haube',1.0,.38);
const ar=V.shape({sym:true,scale:.01,res:900,fill:['M9.4 60L40 60L40 30L17.6 35L15.8 39.6L12.2 44.6L10.2 50Z']});
A('crimson_cowl','Crimson Cowl Suit',"Marvel's Spider-Man: Miles Morales (2020)",30,420,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(R);ink(c);let d=9;if(z==='torso')d=ar(px(c),y);if(armz(c))d=-1;if(z==='leg'){const a=F.legA(ax,y,c.z);d=U(I(Math.abs(a+.2)*.066-.010-.012*ss((-.5-y)/.4),-1),y+1.10)}
 if(z==='torso')d=U(d,Math.abs(y-.075)-.016);c.shape(d,K,{line:.004});
 if(z==='arm'){const a=Math.abs(c.arm)*.045;c.line(I(Math.abs(a-.024),I(.2-ax,ax-.66)),.0045,R);ink(c);c.shape(I(Math.abs(ax-.60)-.004,-9),R)}
 if(z==='torso'){if(Math.abs(y-.075)<.014)c.shape(Math.abs(c.pu)-.022,'#aab2c0s',{line:.0035});else c.shape(E2(c,e1,e2),INK)}
 if(z==='head'){const m=facePart(c,.112);c.shape(m-.014,INK);c.shape(m-.010,R);c.shape(m,K,{line:.004});c.drawWeb(m,{w:.0030,color:R})}
 eyes(c,{frame:.004,inset:.010,ring:.009,ringCol:R,col:WHITE,shade:'#aab6c8w'})})}
/* Dark Suit */
{const R='#e02c2c',e1=em('sand',1.4,.325),e2=em('sand',1.25,.34);
A('dark_suit','Dark Suit',"Marvel's Spider-Man (2018)",25,430,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill('#3a4053i');ink(c);
 if(z==='torso'){const e=E2(c,e1,e2);c.shape(e-.004,INK);c.shape(e,R+'s')}
 if(z==='arm')c.shape(I(Math.abs(ax-.655)-.006,-9),R,{line:.003});
 eyes(c,{frame:.004,frameCol:'#5a1216',inset:.009,col:'#f0342ew',shade:'#a01c1ew'})})}
/* Vintage Comic: thick ink, cream eyes */
A('vintage_comic','Vintage Comic Book Suit','Amazing Fantasy #15 (1962)',20,440,classicLook({blueTone:'#3f8fd0i',rot:'#e0261f',webnet:.0046,rimLine:.0075,arm:.047,glove:.40,boot:-.60,e1:em('smallOne',1.3,.385),e2:em('rund',1.3,.33),eyeOne:{frame:.0105,inset:.014,col:'#f3ecccw',shade:'#cfc492w'}}));
module.exports=S;
