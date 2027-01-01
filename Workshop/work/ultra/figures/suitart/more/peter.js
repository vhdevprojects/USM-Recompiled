'use strict';
// Suits of Peter Parker, group 1. References were only looked at, everything is drawn here
const {V,U,I,F,INK,WHITE,em:em0,front,back,eyes,ink,classicRed,ss,px,join,um,hand,armz,lin,poly,mark}=require('../spider/sharedparts.js');
const EM={},em=(n,s,y)=>EM[n+s+y]=EM[n+s+y]||em0(n,s,y);// drawn once
const S=[],A=(id,name,origin,price,order,paint)=>S.push({id,name,origin,price,order,shade:'mask',paint});
const FERN={torso:26,torsoRing:.040,leg:10,legRing:.055};
const kpf=c=>c.zone==='head',tor=(c,f,b)=>c.z>0?f(px(c),c.y):b(px(c),c.y),AA=c=>Math.abs(c.arm)*.045,LA=c=>F.legA(c.ax,c.y,c.z),ring=(v,q,w)=>Math.abs(v-q)-w;
const vs=(o,x)=>V.shape(Object.assign({sym:true,scale:.01,res:900},o,x)),as=(o,x)=>V.shape(Object.assign({scale:.01,res:900},o,x)),closeup=c=>c.eye||c.y>.545&&c.z>.03;
const chev=(c,y0,k)=>c.y-y0-k*Math.min(.2,um(c)),SPS="Marvel's Spider-Man (2018)",SP2="Marvel's Spider-Man 2 (2023)";
const mir=l=>[...l,...l.map(([p,w])=>[p.replace(/([ML])(-?[\d.]+)/g,(_,a,b)=>a+(-b)),w])];// both halves of a sign without a seam in the middle
// red cloth with folds: long strokes across the limb
const foldLines=(c,l,col,w=.0045)=>{const u=c.zone==='leg'?LA(c):c.arm,v=c.zone==='leg'?c.y:c.ax;for(const[q,k,p]of l)c.line(I(Math.abs(v-q-k*Math.sin(u*1.6+p)),Math.abs(((u*1.1+p*2)/6.283%1+1)%1-.5)*.6-.12),w,col)};
/* ---------- Bombastic Bag-Man: suit of the Fantastic Four; the paper bag is a 3D part ---------- */
{const B='#3f78ea',D='#2b55b4',K='#393d48i',L='#8d95a5';
const vier=as({fill:['M1.4 43.0L-1.0 43.0L-3.4 38.8L-3.4 37.2L.5 37.2L.5 35.0L2.3 35.0L2.3 37.2L3.4 37.2L3.4 38.9L2.3 38.9L2.3 43.0Z'],cut:['M.5 38.9L.5 41.2L-1.0 38.9Z']});
A('bag_man','Bombastic Bag-Man Suit','Amazing Spider-Man #258 (1984)',30,700,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(B);
 if(kpf(c)||c.eye){c.fill('#8f7a56');if(c.eye)c.shape(-1,'#0d0c0b');c.shape(y-.545,K);return}
 if(z==='torso'){const u=um(c),s=I(Math.abs(u-.205)-.050-.10*Math.max(0,y-.26)+.03*Math.max(0,.2-y),y-.40);c.shape(s,D,{line:.0035});if(s<-.003)c.line(Math.abs((y*42)%1-.5)*.0238,.0024,'#1d3a86');ink(c);
  if(f)c.line(I(Math.abs(u-.155-.10*Math.max(0,y-.26)),I(y-.40,.11-y)),.003,'#8fb2f6');
  if(!f){c.line(I(Math.abs(c.bu),y-.46),.0036,'#1d3a86')}
  c.shape(.478-y-.10*Math.max(0,.06-Math.abs(f?c.cu:9)),K,{line:.0045});
  if(f){const r=Math.hypot(c.cu,y-.390);c.shape(r-.0555,INK);c.shape(r-.0495,WHITE.slice(0,7)+'s');c.shape(vier(-c.cu,y),'#3f7ae8s')}
  const b=ring(y,.078,.030);c.shape(b,K,{line:.0050});c.line(I(Math.abs(b+.007),-1),.0026,L);if(b<-.01)c.shape(I(Math.abs(u-.09-.3*(y-.078))-.012,-1),'#aab2c0')}
 if(z==='arm'){const a=AA(c),s=I(Math.abs(Math.abs(c.arm)-2.75)*.045-.030-.20*Math.max(0,.30-ax),ax-.40);c.shape(s,D,{line:.0035});if(s<-.003)c.line(Math.abs((ax*42)%1-.5)*.0238,.0024,'#1d3a86');ink(c);
  c.line(I(Math.abs(Math.abs(c.arm)-1.2)*.045,I(.24-ax,ax-.5)),.0032,'#1d3a86');
  const g=.500+.030*Math.cos(c.arm)-ax;c.shape(g,K,{line:.0055});c.line(I(Math.abs(g+.020),-1),.0034,L);c.line(I(Math.abs(Math.abs(c.arm-.5)*.045-.012),I(.56-ax,ax-.70)),.0052,'#6c7484')}
 if(z[0]==='f'){c.fill(K);ink(c);c.line(Math.abs(F.near(ax,y,c.z)[1]-.014),.0032,'#6c7484')}
 if(z==='leg'){const a=LA(c),w=Math.cos(a-1.57),b=a*.066;const h=I(Math.abs(b-.02)-.052+.13*Math.max(0,-.12-y),I(y-.03,-.40-y));c.shape(h,D,{line:.0035});if(h<-.003)c.line(Math.abs((y*42)%1-.5)*.0238,.0024,'#1d3a86');
  c.line(I(Math.abs(y+.33+.10*Math.cos(a-2.6)),-w+.1),.0034,'#1d3a86');ink(c);
  const g=y+.595+.022*w;c.shape(g,K,{line:.0055});c.line(Math.abs(g+.045),.0036,L);c.line(I(Math.abs(b-.045-.01*Math.sin(y*9)),I(y+.68,-.96-y)),.0062,'#6c7484');c.line(Math.abs(y+1.082),.0036,'#6c7484')}})}
/* ---------- Scarlet Spider III: red and blue, faceted sign, silver belt; the hood is a 3D part ---------- */
{const R='#d92a2c',B='#2f56dc',RD='#8d1a20',BD='#1b3288',G='#aab0ba';
const sf=vs({fillM:['M0 47.2L1.5 45.0L0 42.6','M0 40.6L2.7 36.2L1.5 31.6L0 28.8'],fill:['M.9 44.0L1.4 42.6L2.6 41.6L1.2 41.4L.2 42.2Z'],stroke:[['M1.4 42.6L5.6 43.4L7.4 47.6L5.4 50.0',[.9,1.4,1.2,.3]],['M2.0 42.0L9.4 41.9L12.4 45.4L11.0 48.8',[.9,1.5,1.4,.3]],['M2.2 40.8L6.4 39.2L8.0 33.4L5.6 25.2',[.9,1.4,1.6,.3]],['M2.4 41.4L10.2 40.0L12.8 34.8L11.6 28.0L8.8 22.6',[.9,1.4,1.7,1.4,.3]]]});
const sb=vs({fillM:['M0 40L1.9 37.4L1.2 34.0L0 32.4'],stroke:[['M1.2 38.4L4.6 41.4L9.8 42.2L14 46',[1.0,1.5,1.5,.4]],['M1.5 37.2L6.4 37.4L9.2 33.0L8.4 25.4',[1.0,1.5,1.5,.3]]]});
const mit=vs({fillM:['M0 60L40 60L40 44.6L17.6 44.6L14.6 39.8L12.6 36.2L9.8 24L7.8 12L7.6 4.6L0 -.6']}),edgy=lin(['M0 40.6L0 28.8','M0 36.2L2.7 36.2'],[.3,.3]);
A('scarlet_3','Scarlet Spider III Suit','Ben Reilly: Scarlet Spider #1 (2017)',35,705,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(R);
 if(kpf(c)||c.eye){if(!c.eye){c.line(I(Math.abs(y-.572-.25*Math.abs(c.fu)),c.z<.1?9:-1),.0030,RD);c.line(I(Math.abs(c.fu),.70-y),.0030,RD)}if(closeup(c)){const e=F.lens(c.fu,y);const q=Math.abs(c.fu),k=Math.max(e+.002,Math.abs((q-.075)*.86+(y-.652)*.5)-.043,-((q-.075)*-.5+(y-.652)*.86)-.034,((q-.075)*-.5+(y-.652)*.86)-.034);c.shape(e-.004,INK);c.shape(k+.004,WHITE);c.shape(I(k+.004,y-.632),'#a9b4c4w')}return}
 const dr=l=>{for(const[d,w]of l)c.line(d,w||.0034,RD)};
 if(z==='torso'){const u=um(c);if(f){dr([[Math.abs(u-.150-.05*Math.sin(y*9))],[I(Math.abs(y-.255+.5*(u-.13)),.12-u)],[I(Math.abs(y-.175+.5*(u-.13)),.10-u)]]);const m=mit(px(c),y);c.shape(m-.006,'#e9585a');c.shape(m,B,{line:.0045});}else{const m=I(.330-y+.9*Math.abs(c.bu)*.4,-1),n=U(m,I(Math.abs(c.bu)-.040-.10*Math.max(0,y-.1),.02-y));dr([[Math.abs(u-.27)]]);c.shape(n-.006,'#e9585a');c.shape(n,B,{line:.0045})}
  ink(c);const e=tor(c,sf,sb);c.shape(e-.0060,'#101a46');c.shape(e,'#e5333as');if(f)c.shape(I(edgy(c.pu,y),e+.002),'#8d1a20');else c.line(I(Math.abs(c.bu),y-.32),.003,BD);
  // belt
  const b=ring(y,.080,.021);c.shape(b-.004,INK);c.shape(b,G+'s');for(let q=0;q<9;q++)c.line(I(Math.abs(u-.062-q*.042),b),.0036,'#4a505c');c.line(I(Math.abs(b+.008),-1),.0026,'#6b7280')}
 if(z==='arm'){const a=AA(c),d=join(c,f?mit(ax,y):.330-y,ax-.300-.05*Math.cos(c.arm),.04);const u=.455+.10*Math.abs(Math.abs(c.arm)-.0)*.33-ax;const bl=U(d,u);c.shape(bl-.006,'#e9585a');c.shape(bl,B,{line:.0045});ink(c);
  for(const q of[.385,.405,.425])c.line(I(Math.abs(ax-q-.03*Math.abs(c.arm)*.33*2),bl*-1+.004),.0034,RD);c.shape(join(c,(f?sf:sb)(ax,y),9,.03),'#e5333as');
  c.shape(I(ring(ax,.665,.012),a-.05),'#2b2f3c',{line:.0035});c.shape(I(ring(ax,.665,.005),a-.034),G+'s')}
 if(hand(c)){const n=F.near(ax,y,c.z),q=z[0]==='f'?1:0;c.fill(q&&c.ny<.55?R:B);ink(c);if(q)c.line(Math.abs(n[1]-.014),.0034,BD)}
 if(z==='leg'){const a=LA(c),w=Math.cos(a-1.57),b=(a-1.5)*.066;ink(c);dr([[I(Math.abs(Math.abs(a-.1)*.066-.012-.04*ss((-.1-y)/.3)),I(y-.02,-.36-y))],[I(Math.abs(b+.045+.01*Math.sin(y*8)),I(y+.62,-1.0-y))],[I(Math.abs(y+.985-.04*w))]]);
  const k=Math.abs(b)*.95+Math.abs(y+.485)*.62;c.line(I(Math.abs(k-.082),-.485-.02-y*1),.0034,RD);c.shape(k-.068,B,{line:.0045});c.shape(k-.054,'#2c3040');c.shape(k-.036,R);c.line(I(Math.abs(k-.045),-.48-y),.0042,G);
  c.shape(y+1.078+.1*Math.max(0,-c.z-.03),'#2a2d36i',{line:.005})}
 // blue half of the legs' sign ends below the belt
 if(z==='torso'&&f&&y<.06||z==='leg'&&f&&y>-.06&&ax<.1){const m=mit(c.pu,y);c.shape(m-.006,'#e9585a');c.shape(m,B,{line:.0045})}})}
/* ---------- Black Suit (2023): glossy plates with veins, big white spider ---------- */
{const K='#343842i',G='#6d7686',H='#c9d2de',W='#e6e9ees';
const legPair=[['M1.4 40.6L5.4 42.2L10.4 46.2L15.6 48.6',[1.5,1.5,1.4,.3]],['M1.8 39.4L7.0 40.4L12.4 43.4L16.0 39.6L17.6 31',[1.5,1.4,1.5,1.4,.3]],['M2.0 38.0L7.6 38.2L12.6 40.2L15.6 34.6L16.6 23.4',[1.4,1.35,1.4,1.3,.2]],['M2.0 36.6L7.6 36.0L11.8 37.4L14.6 30.8L15.4 16.6',[1.3,1.3,1.3,1.2,.2]]];
const sf=vs({fillM:['M0 42.4L.7 42.4L1.2 43.6L2.6 45.4L3.0 43.4L2.4 42.0L3.2 40.0L2.8 36.8L2.0 34.0L2.4 29.0L1.7 21.8L.9 20.6L0 21.4'],stroke:legPair}),
 sb=vs({fillM:['M0 44.6L1.4 44.0L2.6 41.0L2.0 36.4L2.2 31.0L1.2 22.0L0 14.6'],stroke:legPair});
// bark like skin on the flanks: short bright flecks
const haut=(c,u,v,cl)=>{const q=.0135,m=Math.round(v/q),n=Math.round(u/(q*1.5)-(m&1)*.5),r=Math.abs(Math.sin(m*127.1+n*311.7)*43758.5)%1,s=Math.abs(Math.sin(m*61.3+n*17.9)*9631.7)%1,du=u-(n+(m&1)*.5+r*.5-.25)*q*1.5,dv=v-(m+s*.5-.25)*q;c.shape(I(Math.abs(du*(.6+r*.5))+Math.abs(dv*(1.4+s)+du*.6*(r-.5))-.0062*(.35+s),cl),r>.72?H:G)};
A('black_suit','Black Suit',SP2,40,710,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);const pl=(d,o)=>{c.line(d,.0068,INK);c.line(d-.0054,.0030,G)};
 if(kpf(c)||c.eye){if(!c.eye){haut(c,c.fu*1.0,y,I(Math.abs(y-.77-.0*c.fu)-.03,Math.abs(c.fu+.03)-.03));haut(c,Math.atan2(c.x,c.z-.1)*.1,y,.565-y>0?.0-1:9)}eyes(c,{frame:.0030,inset:.0015,col:'#eef1f4w',shade:'#b4bfccw'});return}
 if(z==='torso'){const u=um(c);const fl=I(.155+.02*Math.sin(y*20)-u,I(y-.40,u-.27));haut(c,u,y,U(fl,.485-y));c.shape(I(-fl,9),K);
  if(f){const q=Math.abs(c.pu);pl(I(Math.abs(y-.318-.55*Math.abs(q-.045)+3.2*Math.max(0,q-.085)**1.2),q-.145));pl(I(Math.abs(q-.088+.10*(y-.2)),I(y-.29,.10-y)));for(const[v,k]of[[.255,.35],[.205,.45],[.155,.5],[.085,.55]])pl(I(Math.abs(y-v-k*q+(q>.05?(q-.05)*1.2:0)),q-.086));
   haut(c,c.pu,y,I(Math.hypot((c.pu-.05)*1.1,(y-.405)*1.8)-.028,-1));haut(c,c.pu,y,I(Math.hypot((q-.04)*1.3,(y-.14)*1.6)-.022,-1))}
  else{const q=Math.abs(c.bu);pl(I(Math.abs(q-.085+.12*(y-.2)),I(y-.30,.06-y)));for(const v of[.24,.19,.14,.09])pl(I(Math.abs(y-v-.4*q),q-.080));pl(I(Math.abs(q),y-.15))}
  const e=tor(c,sf,sb);c.shape(e-.0062,INK);c.shape(e,W)}
 if(z==='arm'){const a=AA(c),s=c.arm*.045;const e=join(c,(f?sf:sb)(ax,y),9,.03);haut(c,s,ax,I(Math.abs(ax-.33)-.060+.02*Math.sin(c.arm*3),.0-a+.02));haut(c,s,ax,I(Math.abs(s-.03)-.016,I(.47-ax,ax-.62)));
  pl(I(Math.abs(ax-.255-.03*Math.cos(c.arm*2)),-1));pl(I(Math.abs(ax-.400-.035*Math.cos(c.arm*2+1)),-1));pl(I(Math.abs(Math.abs(s)-.034-.012*Math.sin(ax*18)),I(.44-ax,ax-.66)));
  c.shape(I(Math.hypot((ax-.645)*.8,s-.008)-.024+.006*Math.sin(ax*160),-1),W,{line:.005});c.shape(e,W)}
 if(z[0]==='f'){c.line(Math.abs(F.near(ax,y,c.z)[1]-.014),.0042,G)}
 if(z==='leg'){const a=LA(c),b=a*.066,w=Math.cos(a-1.57);const s1=I(Math.abs(b+.005)-.028-.012*Math.sin(y*17),I(y-.03,-.55-y));haut(c,b,y,s1);haut(c,b,y,I(Math.abs(Math.abs(a)-2.7)*.066-.030,I(y+.40,-.60-y)));haut(c,b,y,I(Math.abs(Math.abs(a-1.5)-1.35)*.066-.022,I(y+.64,-.95-y)));
  pl(I(Math.abs(b-.040-.012*Math.sin(y*12)),I(y-.02,-.42-y)));pl(I(Math.abs(y+.44+.10*Math.abs(a-1.5)*.4),.1-w));pl(I(Math.abs(y+.60-.12*Math.abs(a-1.5)*.4),.1-w));pl(I(Math.abs(b-.062+.03*ss((-.7-y)/.3)),I(y+.62,-.98-y)));pl(I(Math.abs(y+.985-.05*w),-1));c.line(I(Math.abs(y+1.065-.2*Math.max(0,c.z)*.2),-1),.0036,G);haut(c,ax*1.2,c.z,I(y+1.0,.02-c.z))}
 if(z!=='torso'||f)ink(c);const e=z==='torso'&&f?sf(px(c),y):9;c.shape(e,W)})}
/* ---------- Stealth Suit: black S.H.I.E.L.D. gear with goggles ---------- */
{const K='#43464ei',P='#4c515c',D='#353941',L='#8b919e',G='#b9bfca';
A('night_monkey','Stealth Suit (Night Monkey)','Spider-Man: Far From Home (2019)',35,715,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);
 const pad=(d,col=P)=>c.shape(d,col,{line:.0048}),nt=(d,w=.003)=>c.line(d,w,L);
 if(kpf(c)||c.eye){if(!c.eye){ink(c);const q=Math.abs(f?c.fu:c.bu);if(f){pad(I(q-.0165,.690-y),D);nt(I(Math.abs(q-.0105),.70-y),.0024);pad(I(q-.022,ring(y,.688,.012)),P);nt(I(Math.abs(y-.565-.3*q),q-.09))}else{nt(Math.abs(q-.0));pad(I(ring(y,.665+.3*Math.max(0,.05-q)*0,.014),-1),D)}}
  if(closeup(c)){const e=F.lens(c.fu,y);c.shape(e-.006,'#25272d');const q=Math.abs(c.fu);const k=Math.max(e+.0155,-(y-.640-.10*(q-.06)));c.shape(k-.004,INK);c.shape(k,'#eef1f4w');c.shape(I(k,y-.655-.1*(q-.06)),'#b6c0ccw')}return}
 if(z==='torso'){const u=um(c),q=Math.abs(c.pu);
  if(f){pad(I(u-.150-.02*Math.sin(y*12),I(y-.445-.0*q,.105-y)),P);ink(c);
   nt(I(Math.abs(y-.330-.35*Math.max(0,.05-Math.abs(q-.06))),I(.018-q,q-.12)));pad(I(Math.abs(q-.062)-.044,Math.abs(y-.272)-.026-.12*Math.max(0,.09-q)*.3),P);
   for(const v of[.238,.150]){pad(I(ring(y,v,.0125),I(.022-q,-1)),D);pad(I(Math.abs(u-.115)-.020,ring(y,v,.017)),P)}
   c.line(I(q,.110-y),.0125,INK);c.line(I(q,.110-y),.0072,G);c.line(I(q,.110-y,Math.abs((y*110)%1-.5)*.009-.0022),.0072,'#5b616d');c.shape(Math.hypot((c.pu+.07)*1.0,(y-.425)*1.2)-.0125,D,{line:.0032,lineColor:L})}
  else{const b=Math.abs(c.bu);pad(I(b-.115,I(y-.46,.24-y)),P);pad(I(b-.060,I(y-.43,.27-y)),D);ink(c);for(const v of[.215,.150])pad(ring(y,v,.013),D);nt(I(b,y-.45))}
  pad(I(Math.abs(q-.088)-.013,.418-y),D);
  const b=ring(y,.078,.021);pad(b,'#4d515b');for(let k=0;k<12;k++)c.line(I(Math.abs(u-.045-k*.030),b),.0034,INK)}
 if(z==='arm'){const a=AA(c);pad(I(ax-.262+.6*Math.max(0,a-.055),a-.080),P);nt(I(Math.abs(ax-.232+.6*Math.max(0,a-.05)),a-.07));ink(c);for(const q of[.305,.345])pad(ring(ax,q,.0105),D);pad(I(Math.hypot((ax-.325)*.8,a)-.026,-1),P);
  pad(I(a-.040+.05*(ax-.45),I(.44-ax,ax-.635)),P);nt(I(Math.abs(a-.030),I(.46-ax,ax-.62)));pad(ring(ax,.662,.017),'#767d8a');nt(I(Math.abs(ax-.662),-1));pad(I(Math.hypot(ax-.662,a)-.021,-1),'#a5adb9s')}
 if(hand(c)){c.fill(D);const n=F.near(ax,y,c.z);if(z[0]==='f'){c.shape(.032-n[1],'#e2ad86',{line:.0045})}else{pad(I(ring(ax,.765,.012),AA(c)-.045),P)}}
 if(z==='leg'){const a=LA(c),b=a*.066,w=Math.cos(a-1.57);pad(I(Math.abs(b-.045)-.052-.012*Math.sin((y+.1)*9),I(y+.045+.10*Math.max(0,b-.05),-.375-y)),P);const sp=I(Math.abs(b-.045)-.050,I(y+.06,-.36-y));for(const v of[-.165,-.265])c.line(I(Math.abs(y-v-.25*(b-.045)),sp),.0055,INK);
  nt(I(Math.abs(b-.045+.0),I(y+.07,-.15-y)));ink(c);foldLines(c,[[-.40,.02,1.8],[-.55,.018,.5]],L);
  pad(I(Math.abs(b-.098)-.046+.0*y,ring(y,-.478,.040)),P);nt(I(Math.abs(y+.478-.3*Math.abs(b-.098)),Math.abs(b-.098)-.036));pad(I(ring(y,-.478,.011),Math.abs(b-.098)*-1+.046),D);
  pad(I(Math.abs(b-.098)-.036+.05*(-.55-y)*.5,I(y+.545,-.86-y)),P);nt(I(Math.abs(Math.abs(b-.098)-.018),I(y+.57,-.84-y)));nt(I(Math.abs(y+.70-.6*Math.abs(b-.098)),Math.abs(b-.098)-.03));
  c.shape(y+.925-.02*w,D,{line:.0055});for(const v of[-.955,-.985,-1.01])nt(I(Math.abs(y-v-.03*w),.2-w));c.shape(y+1.085,'#5b616ci',{line:.004})}})}
/* ---------- Last Stand: leather jacket and jeans are 3D parts, the body below repeats the colours ---------- */
{const R='#c92a2e',K='#30343ei',RD='#7e181d';
A('last_stand','Last Stand Suit','Amazing Spider-Man vol. 2 #58 (2003)',35,720,c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(z==='leg'?K:R);
 if(kpf(c)||c.eye){if(!c.eye){c.line(I(Math.abs(c.z>0?c.fu:c.bu),-1),.0032,RD);c.line(I(Math.abs(y-.560-.35*Math.abs(c.fu)),.05-c.z),.0032,RD);c.line(I(Math.abs(Math.atan2(c.ax,c.z-.1)-1.75)*.1,.56-y),.0032,RD)}eyes(c,{frame:.0100,inset:.0095,col:WHITE,shade:'#a9b8c8w'});if(closeup(c))c.shape(I(F.lens(c.fu,y)-.0100,.690-y+.0),INK);return}
 ink(c);if(hand(c)){const n=F.near(ax,y,c.z);if(z[0]==='f')c.line(Math.abs(n[1]-.014),.0035,RD)}if(z==='arm')c.shape(.690-ax,R,{line:.005});
 if(z==='leg'){const w=Math.cos(LA(c)-1.57);c.shape(y+.84,'#4a4e59i',{line:.005});for(const v of[-.945,-.970,-.995])c.line(I(Math.abs(y-v-.03*w),.35-w),.0045,'#a4abb8');c.line(I(Math.abs(y+1.02-.05*w),-1),.0036,'#7c8493');c.shape(y+1.072,'#24262d',{line:.005})}})}
/* ---------- Iron Spider of the films: red, dark blue and gold; the four arms are 3D parts ---------- */
{const R='#c8262b',B='#33406ai',G='#dba845s',GD='#7d5519',L='#6f80ad';
const areaField=vs({fillM:['M0 60L30 60L30 46.6L17 46.6L12.6 44.0L8.6 43.0L6.0 40.4L4.4 36.6L5.2 29.0L6.4 21L6.6 14.6L4.8 9.0L4.8 6.2L0 6.2']});
const sp=vs({fillM:['M0 40.6L1.8 40.6L3.4 38.6L4.4 36.2L4.4 32.6L2.6 29.0L0 28.0'],stroke:[['M2.8 38.6L6.4 41.4L8.4 45.6L12.6 47.8L17.6 49.2',[1.2,1.4,1.5,1.5,1.2]],['M3.8 37.2L8.6 38.0L12.4 40.8L17.6 42.6L20.4 41.6',[1.2,1.4,1.5,1.5,1.2]],['M4.2 35.2L8.0 34.8L10.2 30.4L8.6 22.6L8.8 15.0L6.6 9.0',[1.2,1.4,1.6,1.5,1.4,.9]],['M4.0 33.0L6.4 31.0L7.2 26.4L6.2 20',[1.0,1.2,1.2,.3]]]});
const sr=vs({fillM:['M0 40.6L1.6 40.0L3.0 37.6L3.0 34.0L1.6 30.6L0 29.0'],stroke:[['M2.2 38.6L6.0 41.0L11.0 45.4L17.6 47.2',[1.2,1.5,1.7,1.4]],['M2.8 36.4L8.0 36.0L11.6 30.4L10.0 21.0L10.2 12.0',[1.2,1.5,1.6,1.4,.8]],['M2.4 33.6L4.8 30.4L4.6 22.0L2.4 13.0',[1.0,1.3,1.3,.4]]]});
A('iron_spider_mcu','Iron Spider Suit (Infinity War)','Avengers: Infinity War (2018)',45,725,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(B);const gold=(d)=>{c.shape(d-.0036,INK);c.shape(d,G)},web=(d,w=.0030)=>c.drawWeb(d,{w,color:'#3d0d14',...(kpf(c)?{}:FERN)}),rot=(d,g=.0072)=>{if(g)gold(d-g);c.shape(d,R,{line:.0030});web(d)};
 if(kpf(c)||c.eye){if(!c.eye){c.fill(R);web(-1,.0032);if(f){0}}eyes(c,{frame:.0075,inset:.0075,ring:.002,ringCol:'#7fd0ffw',col:'#d9f4ffw',shade:'#8fd4f6w'});return}
 if(z==='torso'){const u=um(c),q=Math.abs(c.pu);ink(c);
  if(f){const fe=areaField(px(c),y);c.shape(I(fe,-1),R);web(fe);if(y<.27&&fe<0)for(const v of[.245,.205,.165,.125])c.line(I(Math.abs(y-v-6*q*q),fe),.0040,'#5e1118');
   for(const[o,k]of[[.024,.10],[.050,.14]])c.line(I(Math.abs(u-.115-o-k*Math.max(0,y-.22)*.5),I(y-.36,.12-y)),.0036,L);gold(I(Math.abs(u-.148-.12*(y-.2))-.0036,I(y-.345,.14-y)));
   const e=sp(px(c),y);gold(e-.0070);c.shape(e,'#2b3558i',{line:.0026});c.line(I(Math.abs(e+.0085),-1),.0024,L)}
  else{const fe=.395-y+.55*Math.max(0,Math.abs(c.bu)-.06);c.shape(fe,R);web(fe);const e=sr(px(c),y);gold(e-.0070);c.shape(e,'#2b3558i',{line:.0026});for(const v of[.23,.19,.15,.11])c.line(I(Math.abs(y-v-.4*Math.abs(c.bu)),Math.abs(c.bu)-.02),.0045,L)}
  for(const v of[.088,.066,.044])c.line(I(Math.abs(chev(c,v,-.12)),f?.045-u:-1),.0034,L);c.shape(I(ring(y,.105,.0065),Math.abs(u-.092)-.013),'#e8f6ffw',{line:.003})}
 if(z==='arm'){const a=AA(c),s=c.arm*.045;const sh=join(c,f?areaField(ax,y):.395-y,I(ax-.255-.03*Math.cos(c.arm),a-.055),.045);c.shape(sh-.0072,G);c.shape(sh,R,{line:.003});web(sh);const e=join(c,(f?sp:sr)(ax,y),I(a-.012,ax-.275),.05);gold(e-.0066);c.shape(e,'#2b3558i',{line:.0026});ink(c);
  gold(I(ring(ax,.292+.30*a,.012),a-.075));c.shape(I(ring(ax,.292,.006),a-.018),'#e8f6ffw',{line:.0028});
  rot(I(Math.abs(s+.012)-.026,I(.330-ax,ax-.425)),.006);c.line(I(Math.abs(ax-.445-.02*Math.cos(c.arm)),-1),.0036,L);
  const g=I(.478+.8*Math.max(0,a-.03)-ax,-1);rot(g,.009);for(const v of[.525,.560,.595])c.line(I(Math.abs(ax-v-.012*Math.cos(c.arm*2)),g),.0042,'#4c0f16');gold(I(I(.610+.25*a-ax,ax-.676),a-.055));c.shape(I(ring(ax,.652,.008),a-.014),'#e8f6ffw',{line:.003})}
 if(z[0]==='f'){c.fill(R);web(-1);ink(c);c.line(Math.abs(F.near(ax,y,c.z)[1]-.014),.0042,'#4c0f16')}
 if(z==='leg'){const a=LA(c),b=a*.066,w=Math.cos(a-1.57),q=Math.abs(a-1.5)*.066;ink(c);
  c.line(I(Math.abs(Math.abs(b-.062-.2*Math.max(0,-.12-y)*.5)-.018-.05*Math.max(0,y+.10)),I(y-.02,-.26-y)),.0040,L);c.line(I(Math.abs(y+.265+.5*Math.abs(b-.06)),Math.abs(b-.06)-.05),.0040,L);
  for(const v of[-.395,-.435,-.475,-.515,-.555]){const d=I(Math.abs(y-v-.55*q),q-.055);c.line(d,.0085,INK);c.line(d-.003,.0034,L)}gold(I(Math.abs(y+.600-.45*q)-.0085,q-.060));
  const g=y+.632-.35*q;rot(g,.007);for(const v of[-.70,-.77,-.84,-.91])c.line(I(Math.abs(y-v-.5*q),q-.07),.0044,'#4c0f16');c.line(I(q,I(y+.64,-.98-y)),.0036,'#4c0f16');gold(I(ring(y,-.975+.03*w,.0045),-1));c.shape(y+1.082,'#7d161bi',{line:.0045})}})}
/* ---------- Armored Advanced: white plates over black, red web panels ---------- */
{const W='#dfe2e6s',WS='#aeb5bf',R='#d32a2c',K='#363a44i',L='#737b88';
const sp=em('advanced',1.62,.420),chestPart=vs({fillM:['M0 46.8L8 47.2L12.6 45.6L14.4 41.0L14.0 36.6L11.4 34.2L9.2 30.4L6.6 24L5.0 14L4.2 5.4L0 1.4']}),varnish=vs({fillM:['M0 50.6L9.4 50.2L14.6 47.6L17.4 44.8L40 44L40 60L0 60']});
const plf=vs({fill:['M9.8 32.2L12.8 35.4L15.6 36.6L18.4 33L17.4 27.0L12.0 24.6L8.4 26.6Z','M7.6 24.4L11.0 23.4L16.8 25.4L18 22L13.0 20.2L10.6 15.4L7.8 13.4L6.2 14.0L6.8 20Z','M6.0 11.4L7.6 11.8L10.6 14.0L13.6 18.6L20 20L20 1.0L14 3.0L5.6 2.2Z']}),seamFactor=lin(['M12 30.4L17.6 31.4','M13.4 24.8L14.2 20.6','M12.0 14.0L13.0 3.2','M15.6 18.8L15.8 2'],[.3,.3]);
A('armored_advanced','Armored Advanced Suit',"Marvel's Spider-Man Remastered (2020)",40,730,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);const wei=d=>{c.shape(d,W,{line:.0050})},rot=(d,rim=.0062)=>{if(rim)c.shape(d-rim,W,{line:.0042});c.shape(d,R,{line:.0032});c.drawWeb(d,{w:.0034,color:'#5c1015',...FERN})},nt=(d,w=.0032)=>c.line(d,w,L);
 if(kpf(c)||c.eye){if(!c.eye){c.fill(W);c.shape(I(Math.atan2(c.ax,c.z-.1)*.1-.0,9),W);if(f){const q=Math.abs(c.fu);nt(I(Math.abs(q-.032-.42*Math.max(0,.600-y)*.6),I(y-.610,.52-y)));nt(I(Math.abs(y-.612+.3*Math.abs(q-.0)),q-.032));nt(I(Math.abs(q-.052-.12*(y-.7)),.700-y));nt(I(Math.abs(y-.545-.6*(q-.04)),I(.04-q,q-.11)))}else{const q=Math.abs(c.bu);nt(I(Math.abs(q-.05),.60-y));nt(I(Math.abs(y-.64-.2*q),-1))}c.shape(I(-c.z+.115,I(.0-1,.62-y))*0+9,WS);c.shape(y-.535,K,{line:.0045})}
  eyes(c,{frame:.0035,frameCol:INK,inset:.0125,ring:.0145,ringCol:'#c92328',col:'#f1f3f5w',shade:'#c2c9d2w'});return}
 if(z==='torso'){const u=um(c);ink(c);
  if(f){const p=plf(px(c),y);wei(p);c.shape(I(seamFactor(px(c),y),p+.002),L);c.shape(I(p,.0-1,u-9,-(y-.045)),W);rot(I(ring(y,.062,.0185),.078-u),.006);const b=chestPart(px(c),y);rot(b,.0055);const e=sp(px(c),y);c.shape(e-.0050,'#5c1015');c.shape(e,'#eef0f2s')}
  else{const q=Math.abs(c.bu);wei(I(q-.100-.12*Math.max(0,y-.30),I(y-.44,.20-y+.5*q)));wei(I(Math.abs(q-.10)-.055,I(y-.17+.4*Math.max(0,.1-q),.0-y)));nt(I(Math.abs(q-.05),I(y-.42,.25-y)));for(const v of[.18,.145,.11])c.shape(I(ring(y,v,.011),q-.022),W,{line:.004});rot(I(ring(y,.062,.0185),-1),.006);const e=em('advanced',1.55,.385)(px(c),y);c.shape(e-.006,INK);c.shape(e,R)}
  const n=f?varnish(px(c),y):.495-y;wei(n);nt(I(Math.abs(n+.013),-1))}
 if(z==='arm'){const a=AA(c),s=c.arm*.045;ink(c);wei(I(I(.185-ax,ax-.300),a-.072));rot(I(I(.200-ax,ax-.272),a-.050),0);nt(I(Math.abs(ax-.286),a-.07));
  wei(I(a-.056+.03*Math.max(0,ax-.5),I(.318-ax,ax-.640)));nt(I(Math.abs(ax-.395-.4*a),a-.055));nt(I(Math.abs(ax-.425-.3*a),a-.055));rot(I(a-.024+.10*Math.abs(ax-.53),I(.440-ax,ax-.625)),.0055);
  wei(ring(ax,.662,.017));c.shape(I(ring(ax,.662,.008),Math.abs(s-.020)-.012),R,{line:.0035});if(ax>.69)wei(I(a-.042,.695-ax))}
 if(z[0]==='f'){ink(c);wei(I(.55-c.ny,F.near(ax,y,c.z)[1]-.034)*.01);c.line(Math.abs(F.near(ax,y,c.z)[1]-.014),.0036,L)}
 if(z==='leg'){const a=LA(c),b=a*.066,w=Math.cos(a-1.57),q=Math.abs(a-1.5)*.066;ink(c);
  wei(I(I(Math.abs(b-.015)-.078-.05*Math.max(0,-.18-y),y-.03),-.395-y+.35*Math.max(0,b-.03)));rot(I(Math.abs(b+.002)-.034+.04*Math.max(0,-.2-y),I(y+.0,-.285-y+.3*b)),.006);nt(I(Math.abs(y+.335-.35*(b-.03)),Math.abs(b-.02)-.08));nt(I(Math.abs(b-.064),I(y+.05,-.32-y)));
  wei(I(Math.abs(y+.395)-.022-.0*b,-(Math.abs(b-.015)-.084)));if(Math.abs(y+.395)<.02&&Math.abs(b-.015)>.085)c.line(Math.abs((b*90)%1-.5)*.011,.0024,L);
  const k=I(q-.040-.10*Math.max(0,.05-Math.abs(y+.485)),ring(y,-.485,.080));
  wei(I(q-.052,I(y+.55,-.955-y)));wei(k);nt(I(Math.abs(q-.020),I(k+.006,-1)));nt(I(Math.abs(y+.485),I(k+.004,.020-q)));
  rot(I(Math.abs(Math.abs(a-1.5)-1.28)*.066-.026+.10*Math.max(0,-.70-y),I(y+.560,-.850-y)),.006);nt(I(Math.abs(y+.80-.5*q),q-.05));
  wei(y+.975-.055*w);nt(I(Math.abs(y+1.005-.06*w),-1));nt(I(Math.abs(ax-.205-.45*c.z*.2),I(y+1.02,.03-c.z)));c.shape(y+1.086,'#2b2e36',{line:.004})}})}
/* ---------- Spider Armor MK I: plates of polished steel over a black suit ---------- */
{const K='#33373fi',M='#8f98a5',H='#eef2f6s',D='#4b525e';
const spin=vs({stroke:[['M0 44.6L1.7 42.6L2.0 39.6L1.2 37.0L0 35.8',[.9,.8]],['M1.6 41.4L4.6 43.2L6.4 46.4',[.8,1.0,.3]],['M1.8 40.2L6.4 41.0L9.2 43.4',[.8,1.0,.3]],['M1.8 38.8L6.2 38.0L8.8 35.2',[.8,1.0,.3]],['M1.4 37.4L4.2 35.4L5.6 32.4',[.8,1.0,.3]]]});
const shield=(c,u,v,d,qu,qv,o={})=>{// field of plates: bent grid, each plate with a hard reflection
 c.shape(d,M,{line:.0055});if(d>0)return;const n=Math.floor(v/qv),h=v/qv-n,w=u/qu+(o.vers?(n&1)*.5:0),m=Math.floor(w),k=w-m,r=Math.abs(Math.sin(m*12.9+n*78.2)*43758.5)%1;
 c.shape(I(h-.34-.26*r+.55*(k-.5),d)*qv,D);if(r>.30)c.shape(I(Math.abs(h-.74-.30*(k-.5))-.085-.05*r,I(.14-k,k-.60-.25*r))*Math.min(qu,qv)*.8,H);
 c.line(I(Math.min(h,1-h)*qv,d),.0066,INK);c.line(I(Math.min(k,1-k)*qu,d),.0066,INK)};
A('mk1','Spider Armor MK I Suit','Web of Spider-Man #100 (1993)',35,735,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);
 if(kpf(c)||c.eye){if(!c.eye){const t=Math.atan2(c.x,c.z-.1);c.fill(M);const g=Math.sin(t*1.0+y*9);c.shape(I(.62-y+.10*Math.abs(t),-1),D);c.shape(I(Math.abs(y-.762+.03*Math.abs(t+.4))-.009,Math.abs(t+.45)-.42),H);c.shape(I(Math.abs(y-.700)-.045,Math.abs(t+1.75)-.05),H);c.drawWeb(-1,{w:.0062,color:INK});c.shape(y-.527,K,{line:.005})}eyes(c,{frame:.0075,inset:.0060,col:'#dfe5ebw',shade:'#8a97a8w'});return}
 if(z==='torso'){const u=um(c),q=Math.abs(c.pu);ink(c);
  if(f){const k=y+.35*q*q*4-.02*Math.sin(q*18);shield(c,c.pu,k,I(.330+.10*Math.max(0,.03-Math.abs(q-.08))-y,I(y-.475-.12*q,u-.172)),.0520,.0460);
   const b=I(I(y-.318-.0*q,.112-y),q-.078+.03*Math.sin(y*14));shield(c,c.pu+.038,y+1.2*q*q,b,.0390,.0500);
   const e=spin(c.cu,y);c.shape(e-.0048,H);c.shape(e,INK)}
  else{const b=Math.abs(c.bu),r=Math.hypot(c.bu,(y-.290)*.95);shield(c,c.bu+.021,y,I(.180-y,y-.470,b-.150+.10*Math.max(0,.3-y)),.0520,.0480);for(let i=0;i<8;i++){const t=(i+.5)/8*Math.PI*2,s=Math.sin(t),k=Math.cos(t),v=c.bu*s+(y-.29)*k,w=c.bu*k-(y-.29)*s;c.shape(I(Math.abs(w)-.017,ring(v,.066,.026)),D,{line:.005})}
   c.shape(r-.058,M,{line:.006});c.shape(I(r-.054,Math.abs((c.bu+(y-.29))*.7-.018)-.012),H);const e=em('rund',.95,.290)(c.bu,y);c.shape(e-.003,D);c.shape(e,INK);c.line(Math.abs(r-.047),.0045)}
  shield(c,u,y+.0,ring(y,.080,.0205),.0360,.0410)}
 if(z==='arm'){const a=AA(c),s=c.arm*.045;ink(c);shield(c,s+.02,ax,I(I(.150-ax,ax-.300),a-.078),.0500,.0480);shield(c,s+.02,ax+.01*Math.cos(c.arm),I(I(.345-ax,ax-.425),a-.050),.0500,.0430);shield(c,s+.02,ax,I(.462-ax-.02*Math.cos(c.arm),ax-.690),.0480,.0460);if(ax>.70)shield(c,s+.02,ax,I(a-.040,.705-ax),.0400,.0400)}
 if(z[0]==='f'){ink(c);const n=F.near(ax,y,c.z)[1];shield(c,.02,n,I(.40-c.ny,.0-1)*.01,.05,.0230)}
 if(z==='leg'){const a=LA(c),b=a*.066,w=Math.cos(a-1.57);c.line(I(Math.abs(Math.abs(b)-.030-.02*Math.sin(y*8)),I(y-.02,-.42-y)),.0036,'#6b7382');ink(c);c.line(I(Math.abs(b-.05),I(y-.0,-.3-y)),.0062,'#8d96a4');
  c.line(I(Math.abs(y+.415-.01*w),-1),.0045,'#6b7382');shield(c,b-.099+.020,y,I(Math.abs(b-.099)-.040,ring(y,-.485,.052)),.0400,.0350);
  shield(c,b-.099+.020,y-.01*w,I(y+.590-.045*Math.max(0,w),-.945-y),.0500,.0560);c.shape(y+.950,K,{line:.0055});ink(c);shield(c,ax*.9,c.z,I(y+1.0,.015-c.z),.0300,.0420);c.shape(y+1.080,'#22252c',{line:.0045})}})}
/* ---------- Electrically Insulated: slate blue rubber, red quilted pads, diamonds ---------- */
{const B='#435775',R='#c62a30',RD='#6d131a',L='#8b9ebb',K='#2c313c';
const diamondShape=[['M0 47.6L4.2 44.4L-1.6 39.6L0 38.0L1.6 39.6L-4.2 44.4Z',[.9,.9,.9,.9,.9]],['M0 40.6L3.8 37.0L0 32.6L-3.8 37.0Z',[.9,.9,.9,.9]]],e1=V.shape({scale:.01,res:900,stroke:[['M0 47.6L4.6 44.2L0 40.2L-4.6 44.2L0 47.6',[.95,.95]],['M0 41.8L4.0 37.6L0 33.0L-4.0 37.6L0 41.8',[.95,.95]],['M-1.6 40.0L1.6 37.4',[.8,.8]],['M1.6 40.0L-1.6 37.4',[.8,.8]]],fill:['M0 40.0L1.1 38.4L0 36.6L-1.1 38.4Z']});
const e2=V.shape({scale:.01,res:900,stroke:[['M0 46L4.8 40.6L2.2 36.8L9.6 29.0L0 17.4L-9.6 29.0L-2.2 36.8L-4.8 40.6L0 46',[1.1,1.1]],['M1.0 31.6L4.2 34.0L5.0 36.6',[.9,.7,.4]],['M-1.0 31.6L-4.2 34.0L-5.0 36.6',[.9,.7,.4]],['M1.0 29.6L4.6 28.2L4.8 24.4',[.9,.7,.4]],['M-1.0 29.6L-4.6 28.2L-4.8 24.4',[.9,.7,.4]]],fill:['M0 34L1.5 31.6L1.0 29.4L1.8 26.4L0 22.8L-1.8 26.4L-1.0 29.4L-1.5 31.6Z']});
const seit=vs({fill:['M5.4 34.6L8.6 38.4L13.4 40.2L22 38L22 10L12.6 12.4L7.8 7.0L6.6 9.4L7.6 16L5.8 22L6.4 28Z']});
const blitz=as({fill:['M.9 2.6L-1.8 -.4L-.2 -.3L-1.0 -2.8L1.8 .3L.2 .3Z']},{pad:.02});
A('electrically_insulated','Electrically Insulated Suit','Amazing Spider-Man #425 (1997)',35,740,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(B);const nt=(d,w=.0034)=>c.line(d,w,L);
 const pol=(d,v,q,k)=>{c.shape(d,R,{line:.0060});if(d<0){const h=((v/q)%1+1)%1;c.shape(I(h-.30,d)*q,'#8f1b22');c.shape(I(Math.abs(h-.70)-.09,d+.012)*q,'#f0686a');c.line(I(Math.min(h,1-h)*q,d),.0062,INK)}c.line(I(Math.abs(d+.0070),-1),.0024,'#f0888a')};
 if(kpf(c)||c.eye){if(!c.eye){ink(c);nt(I(Math.abs(c.z>0?c.fu:c.bu),f?.70-y:-1),.003);nt(I(Math.abs(y-.552-.3*Math.abs(c.fu)),.05-c.z),.003)}eyes(c,{frame:.0060,inset:.0020,col:'#e4e8ecw',shade:'#aeb9c6w'});return}
 if(z==='torso'){const u=um(c);ink(c);if(f){for(const v of[.295,.245,.195,.145])nt(I(Math.abs(y-v-.5*Math.abs(c.pu-.058)*0-.45*(Math.abs(c.pu)-.055)),Math.abs(Math.abs(c.pu)-.050)-.011),.0060);nt(I(Math.abs(y-.030-.9*Math.abs(c.pu)),-1));const d=seit(px(c),y);pol(d,y-.35*u,.0560);const e=e1(c.cu,y);c.shape(e-.0050,INK);c.shape(e,'#dc2f35s')}
  else{const b=Math.abs(c.bu);nt(I(b,.17-y));pol(I(.115-y+.2*b,y-.405+1.4*Math.max(0,.07-b),.040-b+.35*Math.abs(y-.29)*.6),y-.35*u,.0560);const e=e2(c.bu,y);c.shape(e-.0050,INK);c.shape(e,'#dc2f35s')}}
 if(z==='arm'){const a=AA(c),s=c.arm*.045;ink(c);const r=Math.hypot(ax-.232,a);c.shape(r-.033,INK);c.shape(r-.029,'#e4e8ecs');c.shape(r-.0225,'#2f3947');c.shape(blitz((ax-.232)*1.0,s),'#e4e8ecs');
  c.shape(I(I(.318-ax,ax-.400),a-.062),'#3c4b63i',{line:.0050});nt(I(Math.abs(ax-.360),a-.055));c.shape(I(ring(ax,.425,.020),.040-a),K,{line:.0045});if(Math.abs(ax-.425)<.02&&a>.045)c.line(Math.abs((ax*130)%1-.5)*.0077,.003,L);
  pol(I(.420+.6*Math.max(0,a-.045)-ax,ax-.672),ax,.0420);c.line(Math.abs(ax-.690),.004,INK)}
 if(z[0]==='f'){ink(c);const n=F.near(ax,y,c.z);c.shape(I(c.ny-.35,.012-n[1])*.02,R,{line:.004});c.line(Math.abs(n[1]-.014),.0036,INK)}
 if(z==='leg'){const a=LA(c),b=a*.066,w=Math.cos(a-1.57),q=Math.abs(b-.099);nt(I(Math.abs(y+.02-.7*Math.max(0,b-.03)),w<0?9:-1));ink(c);pol(I(Math.abs(b-.010)-.040-.05*Math.max(0,y+.14)+.12*Math.max(0,-.33-y),I(y-.0,-.415-y+.5*b)),y,.0520);
  foldLines(c,[[-.42,.018,1.8],[-.57,.016,.5]],L);c.shape(I(q-.036,ring(y,-.485,.050)),K,{line:.0058});nt(I(Math.abs(q-.020),ring(y,-.485,.040)));nt(I(Math.abs(b-.099-.0),I(y+.60,-.98-y)));nt(I(Math.abs(q-.050),I(y+.60,-.95-y)));
  for(const v of[-.640,-.765,-.955]){const d=ring(y,v+.012*w,.0125);c.shape(d,R,{line:.0052});c.line(I(Math.abs(d+.006),-1),.0024,'#f0888a')}c.shape(y+1.072,R,{line:.0052})}})}
/* ---------- Cyborg Spider-Man: battered classic suit, steel left arm, eyepiece, bandages ---------- */
{const RT='#cf3033',B='#3f62bei',ST='#c9b9a4',M='#a4acb8',H='#f0f3f6s',D='#4c535f';
const seamLine=(p,n=9)=>{// stitched tear: dark line with cross stitches
 const o=[[p,[.5,.5]]];const m=p.match(/-?[\d.]+/g).map(Number);for(let i=0;i+3<m.length;i+=2){const[x,y,u,v]=m.slice(i,i+4),l=Math.hypot(u-x,v-y),k=Math.max(2,Math.round(l/1.5));for(let j=0;j<k;j++){const t=(j+.5)/k,a=x+(u-x)*t,b=y+(v-y)*t,nx=-(v-y)/l*1.0,ny=(u-x)/l*1.0;o.push([`M${a-nx} ${b-ny}L${a+nx+.3} ${b+ny}`,[.44,.44]])}}return as({stroke:o})};
const n1=seamLine('M-7.4 47.4L-5.0 43.6L-4.6 39.6'),n2=seamLine('M6.6 33.8L3.6 28.4L-4.2 24.6'),n3=seamLine('M-8 41.2L-13.6 43.2'),nb=seamLine('M-6.6 27L-1.4 22.6L3.4 23.6'),nl=seamLine('M4 -9L9 -21'),nm=seamLine('M1.4 -17L10.4 -12.6'),no=seamLine('M5.4 -26L8.0 -31'),na=seamLine('M42 1.4L48 -1.8'),nk=seamLine('M3 -72L6.4 -80'),nr=seamLine('M4.4 -28L9.4 -34.6');
const plateSet=(c,u,v,d,q)=>{c.shape(d,M,{line:.0058});if(d>0)return;const w=v+.014*Math.cos(c.arm*2),h=((w/q)%1+1)%1;c.shape(I(h-.34,d)*q,D);c.shape(I(Math.abs(h-.70)-.13,Math.abs(u-.006)-.020)*.6*q,H);c.line(I(Math.min(h,1-h)*q,d),.0066,INK)};
A('cyborg','Cyborg Spider-Man Suit','Spider-Man #21 (1992)',40,745,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0,li=c.x<0;c.fill(B);ink(c);const h=kpf(c)||c.eye;
 if(li&&armz(c)){// steel arm
  const a=AA(c),s=c.arm*.045;c.fill('#3a3f4ai');if(z==='arm'){ink(c);for(const v of[.215,.245,.275,.305,.335,.365,.395])c.line(I(Math.abs(ax-v-.012*Math.cos(c.arm*3)),-1),.0050,'#717a88');plateSet(c,s,ax,I(I(.300-ax,ax-.405),a-.042),.052);plateSet(c,s,ax,I(.440-.03*Math.cos(c.arm)-ax,ax-.690),.046);c.shape(I(ring(ax,.424,.013),-1),'#b9842e',{line:.0048});c.shape(I(Math.hypot(ax-.655,a)-.012,-1),'#5cc8f0w',{line:.004});const j=.186-ax;c.shape(-j<0?j:9,'#3a3f4a')}
  else{const n=F.near(ax,y,c.z);c.shape(I(ring(n[1],.004,.0085),-1),M,{line:.005});c.shape(I(ring(n[1],.031,.0085),-1),M,{line:.005})}if(ax>.70&&z==='arm')plateSet(c,s,ax,I(a-.040,.705-ax),.046);
  const g=join(c,classicRed(c),9,.02);c.shape(ax<.178?g:9,RT);return}
 const d=h?-1:classicRed(c,{arm:.043,glove:.43,boot:-.62});if(!c.eye){c.shape(d,RT);c.drawWeb(d,h?{w:.0032}:{w:.0034,...FERN});c.line(d,.0050)}
 const st=e=>{c.shape(e-.0030,INK);c.shape(e,ST)};
 if(h){if(!c.eye){if(!f)c.line(I(Math.abs(y-.735-.03*Math.sin(c.bu*30)),-1),.006)}eyes(c,{frame:.0070,inset:.0065,col:WHITE,shade:'#a9b8c8w'});if(closeup(c)&&li){const e=F.lens(c.fu,y);c.shape(e-.008,'#2b2f38')}return}
 if(z==='torso'){if(f){const e=em('smallOne',1.35,.395)(c.cu,y);c.shape(e-.0025,INK);c.shape(e,'#a9b0ba');st(n1(-c.cu,y));st(n2(-c.cu,y));st(n3(-c.cu,y))}else{const e=em('rund',1.2,.33)(c.bu,y);c.shape(e,'#e23a3cs',{line:.0045});st(nb(c.bu,y))}
  const b=ring(y,.080,.0205);c.shape(b,'#4a3328',{line:.0052});c.line(I(Math.abs(b+.007),-1),.0022,'#a98667')}
 if(z==='arm')st(na(ax,c.arm*.045));
 if(z==='leg'){const a=LA(c),b=a*.066;if(li){st(nl(b,y));st(nm(b,y));st(no(b,y))}else{const g=I(y+.115+.02*Math.sin(a+1),-.235-y+.02*Math.sin(a*2));c.shape(g,'#d9d6cc',{line:.0055});if(g<0){const v=(y+.018*Math.sin(a*1+Math.floor((y+1)*50)))/.0205,k=Math.abs(((v%1)+1)%1-.5);c.line(k*.0205,.0040,'#6f6a5e')}st(I(nr(b,y),-.245>y?-1:9));st(nk(b,y))}}})}
for(const s of S)if(s.id==='black_suit')s.webs='black';// webs of the black costume
module.exports=S;
