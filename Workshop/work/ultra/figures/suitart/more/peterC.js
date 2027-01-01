'use strict';
// Suits of Peter Parker, group C. References were only looked at, everything is drawn here
const {V,U,I,F,RED,INK,WHITE,eyes,ink,ss,px,join,um,hand,lin,poly}=require('../spider/sharedparts.js');
const S=[],A=(id,name,origin,price,order,paint)=>S.push({id,name,origin,price,order,shade:'mask',paint});
const FERN={torso:26,torsoRing:.040,leg:10,legRing:.055},GROB={torso:20,torsoRing:.052,leg:8,legRing:.070,arm:8,armRing:.046},K0={head:14,headRing:.044};
const kpf=c=>c.zone==='head',AA=c=>Math.abs(c.arm)*.045,LA=c=>F.legA(c.ax,c.y,c.z),ring=(v,q,w)=>Math.abs(v-q)-w;
const vs=(o,x)=>V.shape(Object.assign({sym:true,scale:.01,res:900},o,x)),as=(o,x)=>V.shape(Object.assign({scale:.01,res:900},o,x));
const rep=(v,p)=>Math.abs(((v/p)%1+1)%1-.5)*p,atFront=c=>Math.cos(LA(c)-1.57),VB=c=>(LA(c)-1.38)*.060,FI=c=>F.near(c.ax,c.y,c.z)[1];
const kin=c=>.560-.85*Math.max(0,c.z-.015)-c.y,kv=c=>c.z>.075,hemLine=(c,d,w,col,k=.006)=>{c.line(d,w+k,INK);c.line(d,w,col)};
const hx=c=>{const k=c.zone==='leg'?1:ss((.17-c.y)/.09);return px(c)*(1-k)+c.ax*k};
const rnd=(a,b)=>{const s=Math.sin(a*127.1+b*311.7)*43758.5;return s-Math.floor(s)};
const SP1="Marvel's Spider-Man (2018)",SP2="Marvel's Spider-Man 2 (2023)";
const H=[234,180,150,.66],HL='#8a4b36';
const haut=c=>{c.fill(H);if(!kpf(c))ink(c,HL)};
const handLineSet=(c,col)=>{if(c.zone[0]==='f'){const n=FI(c);c.line(ring(n,.034,0),.0028,col);c.line(ring(n,.060,0),.0024,col)}};
const ADV={frame:.0095,inset:.010,col:WHITE,shade:'#a9b8c8w'};
const adv=(c,rot='#cf302f')=>{if(kpf(c)){const m=kin(c);c.shape(m,rot);c.drawWeb(m,{w:.0034});c.line(m,.0060)}};
// lacing: crossed bands on the front of a boot
const cordLine=(c,vb,y0,y1,w,p,col)=>{const cl=I(c.y-y0,y1-c.y),t=((c.y/p)%1+1)%1;if(cl>.004)return;const q=(Math.abs(t-.5)*4-1)*w;c.line(I(Math.min(Math.abs(vb-q),Math.abs(vb+q))*.8,cl),.0034,col);c.shape(I(Math.hypot(Math.abs(vb)-w-.002,rep(c.y+p/2,p))-.0038,cl),'#aab0bb',{line:.0024})};

/* ---------- ESU: shirt of the university, jeans, trainers; shirt and jeans are 3D parts ---------- */
A('esu','ESU Suit',SP1,20,860,c=>{const z=c.zone,ax=c.ax,y=c.y;haut(c);
 if(z==='torso'){c.fill('#c3bdb2');if(y>.478)haut(c);if(y<.05)c.fill('#30384ai')}
 if(z==='arm'){if(ax<.285)c.fill('#c3bdb2');const g=ring(ax,.655,.010);c.shape(g,'#23252c',{line:.004});c.shape(Math.hypot(ax-.655,Math.abs(Math.abs(c.arm)-3.14)*.045+.0)-.018,'#23252c',{line:.004});c.shape(Math.hypot(ax-.655,Math.abs(Math.abs(c.arm)-3.14)*.045)-.011,'#8fd6dfw')}
 handLineSet(c,HL);
 if(z==='leg'){c.fill([64,76,100,.2]);ink(c);const vb=VB(c),d=y+.972;if(d>=0&&y<-.88)c.fill('#dedad2s');if(d<0){c.fill('#b9a68es');const so=y+1.066;c.shape(I(y+1.0-.55*Math.max(0,c.z-.05),-(y+1.066),Math.abs(vb)-.060),'#cdbca6s');c.line(I(Math.abs(y+1.0+.35*(c.z-.05)),-c.z+.02),.0040,'#6b5a45');c.line(I(Math.abs(Math.hypot(c.z-.115,y+1.06)-.062),-so),.0044,'#6b5a45');
   for(const q of[.040,.062,.084,.106])c.shape(I(Math.abs(c.z-q)-.0042,Math.abs(c.ax-.198-.10*(c.z-.05))-.026,-(y+1.052)),'#efe6d6s',{line:.0032});c.shape(so,'#8d7a62',{line:.0050});c.line(Math.abs(y+1.086),.0036,'#5d4e3b')}}
 adv(c);eyes(c,ADV)});

/* ---------- Arachknight: hood, cape and scarf are 3D parts ---------- */
{const R='#c2242e',W='#e4e6ebs',G='#a9adb6s',GD='#6e737e',N='#7b8088',ST='#8f95a3';
const herz=vs({fillM:['M0 42.6L3.0 44.6L5.4 43.6L6.6 40.6L6.2 36.8L4.0 33.0L3.8 28.4L4.6 22.4L3.6 9L0 9']}),
 legOne=vs({stroke:[['M5.6 41.6L11.6 42.4L15.6 44.8',[2.2,2.6,2.0]],['M6.0 38.6L11.4 37.6L15.0 38.4',[2.0,2.8,1.8]],['M5.2 35.6L10.0 32.0L12.2 25.8',[1.7,2.6,1.2]],['M4.0 32.4L6.8 27.0L6.4 18.6L6.8 9.4',[1.3,1.9,1.7,1.5]],['M4.6 34.4L9.0 28.0L9.2 19.0L10.0 9.4',[1.2,1.5,1.4,1.5]]]});
A('arachknight','Arachknight Suit','Infinity Wars #3 (2018)',35,870,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(R);const NW={w:.0026,color:'#6a1018'},schup=(u,v,cl)=>{const j=Math.round(v/.013),i=Math.round(u/.016-(j&1)*.5);const d=Math.hypot((u-(i+(j&1)*.5)*.016)*.9,v-j*.013+.004)-.0085;c.line(I(Math.abs(d),cl,-(v-j*.013)-.003),.0022,'#8b919c')};
 if(kpf(c)){c.shape(-kin(c),G);if(kv(c)){const u=Math.abs(c.fu),st=u-.0085,w=I(.640-.10*Math.min(.1,u)-y+(u<.02?.03:0),-st);c.shape(w,W);schup(c.fu,y,w);c.line(w,.0045);c.shape(I(st,y-.745),R,{line:.0040});c.line(I(Math.abs(u),I(y-.60,.55-y)),.003,'#7c141c')}else c.fill('#b9bdc6s')}
 if(z==='torso'){const u=px(c),h=f?U(herz(c.cu,y),legOne(c.cu,y)):U(poly_(c.bu,y),9);c.shape(h-.0052,INK);c.shape(h,W);if(f){c.line(I(Math.abs(c.cu),h),.0034,N);for(const q of[.33,.27,.215,.165,.12])c.line(I(Math.abs(y-q-.10*Math.abs(c.cu)),I(h+.003,Math.abs(c.cu)-.036)),.0034,N);c.shape(I(Math.abs(c.cu)-.010+.35*(.45-y),.395-y,-9),R,{line:.004})}
  if(y>.492)c.fill(G);const b=ring(y,.078,.026);if(y<.052)c.fill(G);c.shape(b,'#b9bdc6s',{line:.0050});c.line(Math.abs(b+.007),.0026,GD)}
 if(z==='arm'){const a=AA(c),s=c.arm*.045;c.sheen&&0;ink(c,'#5a0c14');
  for(const[x0,x1]of[[.215,.315],[.33,.415]]){const p=I(Math.abs(s-.004)-.036+.25*Math.max(0,Math.abs(ax-(x0+x1)/2)-(x1-x0)/2+.02),x0-ax,ax-x1);c.shape(p,ST,{line:.0060});c.line(p+.010,.0034,'#d9dde6');c.shape(I(Math.abs(s+.012)-.004,p+.016),'#e9ecf2')}
  const q=I(Math.abs(s-.004)-.040+.10*Math.max(0,ax-.5),.455-ax,ax-.615);c.shape(q,ST,{line:.0060});c.line(q+.010,.0034,'#d9dde6');c.shape(I(Math.abs(s+.014)-.004,q+.016),'#e9ecf2');
  const g=ring(ax,.640,.018);c.shape(g,'#565b67',{line:.0055});c.shape(I(rep(s,.030)-.006,g+.005),'#aab0bc');if(ax>.658){c.fill(R);c.drawWeb(-1,{w:.0028,color:'#3a080e',arm:10,armRing:.022})}}
 if(z[0]==='f'){c.drawWeb(-1,{w:.0028,color:'#3a080e'});handLineSet(c,'#3a080e')}
 if(z==='leg'){const vb=VB(c),b=LA(c)*.066;c.fill('#c9ccd4s');if(y<-.60){c.fill('#3a3d47i');ink(c);const w=atFront(c),s=y+1.035-.10*Math.max(0,c.z-.04)+.035*(c.z>.02&&c.z<.10?Math.sin((c.z-.02)*39):0);c.shape(s,'#b01f2a',{line:.0050});c.shape(y+1.095,'#5d0f18',{line:.003});c.line(I(Math.abs(b-.02),I(y+.64,-1.0-y)),.0034,'#7a808e')}}
 eyes(c,{frame:.0080,frameCol:'#15151a',inset:.0105,col:WHITE,shade:'#b9c2cfw'})});
function poly_(u,y){return RUE(u,y)}
var RUE=vs({fillM:['M0 40L3 38L3.6 33L2.6 28L0 20'],stroke:[['M3 37L9 40L14 44',[1.6,2.0,1]],['M3 34L9 33L13 28',[1.6,2.0,1]],['M2.4 31L6 25L6 14',[1.4,1.8,1]]]})}

/* ---------- Secret Wars: Civil War: jet pack, chest clasp, trousers and pads are 3D parts ---------- */
{const R='#d4242f',RD='#a51a25',B=[62,88,176,.50],K='#3c3f49i',L='#8a909d',SI='#b9bec9';
const areaField=poly('M0 70L30 70L30 43L17.6 41.2L11.0 37.4L5.4 32.4L5.6 8L0 8'),rf=poly('M0 70L30 70L30 44L16 42L8.4 37L4.6 31L4.4 8L0 8');
const xv=lin(['M10.4 52L8.6 45L3.6 38.6','M4.0 35.0L9.4 30.4L20 25.4'],[1.55,1.55]),xh=lin(['M10.4 52L8.6 45L6 40','M5.0 33.0L9.4 29.4L20 25.4'],[1.55,1.55]);
A('civil_war','Secret Wars: Civil War Suit','Civil War vol. 2 #1 (2015)',35,880,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;haut(c);
 if(kpf(c)){c.fill(R);const k=kv(c),u=Math.abs(c.fu);if(k){c.line(I(Math.abs(u-.040-.25*Math.max(0,.745-y)),.725-y),.0050);c.line(I(Math.abs(u-.062+.30*Math.max(0,.60-y)),I(y-.598,.545-y)),.0050);c.line(I(Math.abs(y-.545-.35*u),.062-u),.0048)}else{c.line(I(Math.abs(ax-.045),.60-y),.0046);c.shape(ring(y,.712,.0135),K,{line:.005})}
  c.shape(I(ring(y,.712-.02,.012),Math.abs(c.z-.095)-.022),K,{line:.005})}
 if(z==='torso'){const u=px(c),d=f?areaField(u,y):rf(u,y);c.fill(B);ink(c);c.line(I(Math.abs(u-.100-.12*Math.max(0,.28-y)),d<.01?9:y-.34),.0036,'#8aa0e2');c.line(I(Math.abs(y-.235+.55*(u-.09)),I(.02-d,u-.16)),.0036,'#1b2550');c.line(I(Math.abs(y-.165+.55*(u-.09)),I(.02-d,u-.16)),.0036,'#1b2550');c.shape(d,R);c.line(d,.0056);
  if(f){c.shape(I(d+.002,I(y-.345,.300-y+.35*c.ax)),RD,{line:.004});c.line(I(Math.abs(y-.478-.18*Math.abs(c.cu)+.02),Math.abs(c.cu)-.075),.0046);for(const q of[.24,.18,.13])c.line(I(Math.abs(y-q-.05*Math.cos(c.cu*50)*.2),Math.abs(c.cu)-.034),.0030,'#8a1019')}else c.line(I(Math.abs(c.bu),d),.0034,'#8a1019');
  const e=(f?xv:xh)(u,y);c.shape(e-.0042,INK);c.shape(e,K);c.line(I(e+.0055,-1),.0018,'#6b7180');if(f)c.shape(I(e-.001,Math.abs(y-.440)-.0060),SI,{line:.0034});
  c.shape(y-.105,'#6b6a35',{line:.005});c.shape(ring(y,.080,.021),K,{line:.005})}
 if(z==='arm'){const a=AA(c),s=c.arm*.045;let q=I(Math.abs(s-.050)-.052+.10*Math.max(0,ax-.36),.21-ax);const en=ax-.480;c.shape(en,R);if(ax<.285){const m=en+.0;c.line(I(Math.abs(ax-.285-.12*a),m),.0044);c.shape(ax-.283-.12*a,RD);for(let k=0;k<1;k++)c.shape(I(I(rep(ax+s,.012)-.0018,rep(ax-s,.012)-.0018),ax-.278-.12*a),'#c93a45')}
  const bl=I(.30-a*2.4-ax<9?.105-a*.0-Math.abs(a-.105):9,-1);const w=I(.070-a,I(.190-ax,ax-.462));c.shape(w,B,{line:.0050});if(w<0){ink(c)}c.line(I(Math.abs(en),-1),.0062);
  const h=.615-ax;c.shape(h,R,{line:.0055});c.shape(I(ring(ax,.640,.012),Math.abs(s)-.05),'#e35a60',{line:.004});c.line(I(Math.abs(ax-.662),-1),.0040);if(ax>.70)c.shape(I(Math.abs(s)-.032,.705-ax),K,{line:.004})}
 if(z[0]==='f'){const n=FI(c);c.shape(n-.016,R,{line:.0050});handLineSet(c,HL)}
 if(z==='leg'){c.fill([128,120,62,.42]);ink(c,'#3a3718');const vb=VB(c),b=LA(c)*.066;if(y<-.80){c.fill(K);ink(c);c.line(I(Math.abs(Math.abs(vb)-.036),I(y+.82,-1.03-y)),.0040,L);cordLine(c,vb,-.825,-1.02,.018,.030,'#6d7380');c.shape(y+1.040-.12*Math.max(0,c.z-.06),'#4c505di',{line:.0052});c.shape(y+1.078,'#23252c',{line:.005});c.shape(I(rep(c.z,.026)-.0075,y+1.082),'#5b606e')}}
 eyes(c,{frame:.0165,frameCol:'#30333c',inset:.0110,ring:.0052,ringCol:'#a4aab6',col:WHITE,shade:'#b9c2cfw'})})}

/* ---------- Spirit Spider: flames are a 3D part ---------- */
{const W=[222,230,238,.62],BL=[122,152,178,.50],K='#141a24',M='#33485e';
const sp=vs({fillM:['M0 39.2L.9 39.0L1.5 37.8L1.3 36.4L.9 35.4L.6 34.2L0 33.4'],stroke:[['M.7 38.6L2.4 40.4L1.9 42.2L3.0 43.6',[.35,.5,.45,.12]],['M1.0 37.8L4.4 38.2L6.2 42.6L8.6 47.0L10.0 47.4',[.4,.6,.55,.45,.12]],['M1.1 37.0L4.0 36.6L4.8 35.0L4.4 32.6L2.6 30.8L2.2 31.4',[.4,.55,.5,.45,.35,.1]],['M1.0 36.4L3.4 36.0L5.8 33.8L6.6 32.6L6.0 30.0L6.4 27.6L3.6 23.2L3.2 23.8',[.4,.5,.5,.6,.5,.5,.4,.1]]]});
const sm=lin(['M2.2 26L6 29.6L12 31.4','M3 22.4L7.4 26.4L13 28.6','M2.6 18.4L7 22.4L12.6 25.2','M3.4 14.4L7.6 18.4L12 21.0','M2.0 6L4.4 9.4L9.4 13.6','M3.0 2.6L6.4 6.4L11 10.0'],[.12,.42,.12]);
A('spirit_spider','Spirit Spider Suit','Incredible Hulks Annual #1 (2011)',45,890,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(W);
 const t=z==='torso'?ss((.32-y)/.24):z==='arm'?ss((ax-.26)/.20):z==='leg'?1:0;c.mix(BL,t);ink(c,'#2a3a4d');
 if(z==='torso'){if(f){const e=sm(c.cu,y);c.shape(e,M);const s=sp(c.cu,y);c.shape(s-.0022,'#8fa3b5');c.shape(s,K);c.shape(Math.hypot((Math.abs(c.cu)-.0058)*1.6,y-.375+.0)-.0036,W)}else{c.line(I(Math.abs(c.bu),y-.46),.0044,M);c.shape(sm(c.bu,y+.10),M);c.line(I(rep(y,.030)*1+.0,Math.abs(c.bu)-.012+.0),.0034,M)}}
 if(z==='arm'){const s=c.arm;for(const[p,q]of[[.4,.0],[1.3,.6],[2.3,.2],[-.7,.4],[-1.7,.9],[-2.6,.1]])c.line(I(Math.abs(s-p-.35*Math.sin(ax*16+q*7))*.045,I(.30+.05*q-ax,ax-.62-.03*q)),.0030,M)}
 if(z==='leg'){const a=LA(c);for(const[p,q]of[[.3,.0],[1.1,.7],[1.9,.3],[2.7,.9],[-.6,.4],[-1.5,.8],[-2.4,.2]])c.line(I(Math.abs(a-p-.30*Math.sin(y*13+q*7))*.062,rep(y+q*.21,.42)-.150),.0034,M);if(y<-1.0)for(const q of[-.030,-.010,.008,.024])c.line(I(Math.abs(ax-.198-q*(1+c.z)-.06*(c.z-.06)),.070-c.z),.0032,M)}
 if(z[0]==='f')c.fill(BL);handLineSet(c,M);
 if(kpf(c)){const k=kv(c),u=Math.abs(c.fu),w='#eef7fbs';const s=kin(c);c.shape(s,w);c.mix('#a8dcecs',.75*ss((.10-c.z)/.12)*(s<0?1:0));
  if(k){// jaw and teeth
   const m=I(u-.060,I(y-.592,.546-y));if(m<.006){c.line(I(Math.abs(y-.569-.10*u),u-.058),.0040,K);for(let i=-5;i<=5;i++){const q=i*.0108;c.line(I(Math.abs(c.fu-q),I(y-.588-.06*u,.550-y)),.0028,K)}c.line(I(Math.abs(y-.590-.10*u),u-.056),.0026,'#6d8797');c.line(I(Math.abs(y-.548-.12*u),u-.054),.0026,'#6d8797')}
   c.shape(NOSEPART(c.fu,y),K,{line:.003,lineColor:'#6d8797'});
   const wa=CHEEK(c.fu,y);c.shape(wa,'#4c6f84');for(const q of LINESET)c.shape(q(c.fu,y),'#7d9fb1')}
  else{c.line(I(Math.abs(Math.hypot(ax*.9,y-.66)-.085),-1),.0030,'#7d9fb1');c.line(I(Math.abs(ax-.012*Math.sin(y*160)),.68-y),.0030,'#7d9fb1')}
  c.shape(I(-s,.535-y+9*0-.02),W)}
 const e=c.eye||kpf(c)&&kv(c)?AUG(c.fu,y):9;if(e<.02){c.shape(e-.0050,'#5d8296');c.shape(e,K);c.shape(e+.017,'#16465e');c.shape(Math.hypot(Math.abs(c.fu)-.060,y-.650)-.0058,'#7df0ffw')}else if(c.eye)c.fill('#eef7fbs')});
var AUG=vs({fill:['M2.2 64.4L3.6 67.6L7.0 68.6L9.8 67.2L10.4 64.2L8.6 61.6L5.0 61.0L2.8 62.2Z']}),NOSEPART=vs({fillM:['M0 63.4L.9 62.6L2.0 60.4L1.0 59.8L0 60.6']}),CHEEK=vs({fill:['M7.0 58.6L9.8 59.8L10.0 56.6L7.6 53.8L6.8 56.0Z']}),LINESET=[lin(['M4.4 60.0L8.0 60.2L11.6 61.8','M1.4 70.4L4.4 70.6L8.4 71.4','M3.0 72.6L3.8 75.6L3.0 77.6','M9.8 69.6L11.4 72.2'],[.1,.42,.1])]}

/* ---------- Kumo: headscarf, hip cloth and trousers are 3D parts ---------- */
{const R='#cc3226',B=[112,146,172,.55],BD='#2c4658',W='#e6e0dcs',K=[72,76,86,.22],NV='#2b3266',S1='#d6b77a',T='#3a0c0c';
const g1=lin(['M0 47.6L3.4 43.0L6.2 46.8L8.6 50','M12.6 46L8.0 41.6L3.6 38.8L0 41.6','M12.8 32L7.4 37.0L0 28.6','M0 33.2L3.2 28L0 18.4','M12.6 26.4L6.6 17.6L0 12.4'],[.62,.62]),g2=lin(['M13 40.4L9.6 43.8L10.6 48','M12.8 34.6L8.4 38.8','M12.6 29.4L8.6 31.4L4.4 28.0','M12.6 22.4L7.2 14.4L0 9.4'],[.55,.55]),g3=lin(['M12.8 29.6L7.6 21.4L0 14.8'],[1.0,1.0]),ra=poly('M0 27.6L1.9 24.4L0 20.6');
const kl=lin(['M0 37.2L1.5 35.9L0 34.4','M1.0 36.6L1.9 37.8L1.4 39.4','M1.2 35.0L2.2 33.8'],[.40,.40]);
const spin=vs({fillM:['M0 37L2 36L2.6 32L1.8 28L0 24'],stroke:[['M2 35L6 39L5.4 45',[.8,1.0,.2]],['M2.4 34L8 36L10.4 41',[.8,1.0,.2]],['M2.4 31L8 29L10 23',[.8,1.0,.2]],['M2 29L5 24L5 16',[.8,1.0,.2]]]}),strapBelt=lin(['M9.6 52L7.2 42L3.0 33.6L-1 28','M2 36L8 26L14 20'],[1.1,1.1]);
const blume=(c,u,v,r,cl)=>{const d=Math.hypot(u,v),a=Math.atan2(v,u);for(let k=0;k<3;k++){const q=r*(1-.31*k),n=9-2*k,m=q*(.86+.14*Math.abs(Math.cos(a*n/2+k)));c.shape(I(d-m,cl),k===2?T:R,{line:.0030,lineColor:T});c.line(I(Math.abs(Math.sin(a*n/2+k))*d/n*2,I(d-m+.002,m*.62-d),cl),.0024,T)}};
A('kumo','Kumo Suit',SP2,30,900,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(R);ink(c,T);
 if(kpf(c)){const k=kv(c),u=Math.abs(c.fu);c.line(I(Math.abs(u-.0055),k?.600-y:9),.0030,'#ff9a72');c.line(I(Math.abs(u-.020-.25*Math.max(0,y-.63)),k?.61-y:9),.0034,T);if(k){c.line(I(Math.abs(y-.556),u-.045),.0036,T);c.line(I(Math.abs(y-.572-.004*Math.cos(u*130)),u-.05),.0030,T)}}
 if(z==='torso'){const u=um(c),q=f?U(-9,-1):1;const lp=(f?1:1)*(Math.min(u,.4)-.158+.10*Math.max(0,y-.36)+(f?0:0));const p=I(lp,.0+y-.492);
  if(p<.012){c.shape(p,B);const e=c.cu;if(f){c.shape(I(U(g3(e,y),9),p),BD);for(const[g,w]of[[g2,'#456780'],[g1,'#e9e4d8s']]){const d=I(g(e,y),p);c.shape(d-.0030,'#22384a');c.shape(d,w)}const d=ra(e,y);c.shape(d,'#2a2348',{line:.0036});c.shape(kl(e,y),'#22283a')}}
  c.shape(I(Math.abs(p-.004)-.0120,y-.50),'#26282ei',{line:.0044});
  if(!f){const s=spin(c.bu,y-.01);c.shape(s,T);for(const q of[.40,.33,.26])c.line(I(Math.abs(y-q-.18*Math.abs(c.bu)),I(Math.abs(c.bu)-.10,.045-Math.abs(c.bu))),.0034,T);const g=strapBelt(c.bu,y);c.shape(g,'#26282ei',{line:.0044})}
  if(y<.13)c.fill(W)}
 if(z==='arm'){const s=c.arm*.045,a=AA(c);for(let i=0;i<7;i++){const w=-.9+i*.38;c.line(I(Math.abs(c.arm-w-.5*Math.sin((ax-.18)*14))*.045,I(.185-ax,ax-.29)),.0052,T)}
  blume(c,ax-.262,s-.006,.040,-1);blume(c,ax-.535,s-.012,.036,ax-.592);blume(c,ax-.49,s+.035,.024,-1);
  c.line(I(Math.abs(s-.040-.02*Math.sin(ax*24)),I(.30-ax,ax-.50)),.0048,T);c.line(I(Math.abs(s+.030-.018*Math.sin(ax*26+1)),I(.31-ax,ax-.47)),.0040,T);for(const q of[.345,.375,.405,.435])c.line(I(Math.abs(Math.hypot(ax-q,s-.012)-.018),I(q-ax,-1)),.0032,T);
  const g=ring(ax,.632,.030);c.shape(g,NV,{line:.0052});c.shape(I(ring(ax,.632,.0095)),S1,{line:.0036});c.line(I(rep(ax+s*.8,.0075),ring(ax,.632,.008)),.0022,'#7a5f2c');if(ax>.662){c.fill(R);c.line(I(Math.abs(Math.abs(s)-.012-.35*(ax-.67)),-1),.0036,T)}}
 if(z[0]==='f'){const n=FI(c);c.line(ring(n,.020,0),.0036,T);c.line(ring(n,.042,0),.0036,T);c.line(ring(n,.062,0),.0032,T)}
 if(z==='leg'){c.fill(K);ink(c);const a=LA(c),w=atFront(c);if(y<-.62){const rope=(d,cl=-1)=>{d=I(d,cl);c.line(d,.0118,INK);c.line(d,.0078,S1);c.line(I(d-.0036,rep(y*1.0+a*.05,.0085)-.0010),.0016,'#7a5f2c')};
   for(const q of[-.668,-.684])rope(Math.abs(y-q-.006*w));for(const k of[1,-1]){rope(Math.abs(y+.775-k*.052*(a-1.38)*(Math.abs(a-1.38)<2?1:0)),I(-w+.02,-1));rope(Math.abs(y+.905-k*.040*(a-1.38)),I(-w+.02,-1))}rope(Math.abs(y+.965));c.line(I(rep(y+.03*Math.sin(a),.036),w-.1),.0036,'#6d717c');
   const t=.075-c.z+.12*(y+1.05);c.shape(t,'#dcd6cbs',{line:.0055});c.line(I(Math.abs(ax-.188),I(t,.10-c.z)),.0050);c.shape(y+1.094,'#6b6458',{line:.004})}}
 eyes(c,{frame:.0065,frameCol:'#1c1012',inset:.0075,col:'#efe9dcw',shade:'#cfc8bcw'});
 if((c.eye||kpf(c)&&kv(c))&&F.lens(c.fu,y)<-.004)for(const[u0,y0,r]of[[.090,.676,.0225],[.056,.631,.0195]]){const d=Math.hypot(Math.abs(c.fu)-u0,y-y0);c.line(Math.abs(d-r),.0030,'#4c4038');c.shape(d-r*.42,'#6b6c6e',{line:.0026});c.shape(d-r*.20,'#121216')}})}

/* ---------- Spider-Clan: flat colours like the manga; wraps and trainers are 3D parts ---------- */
{const R=[226,62,88,.46],B=[22,108,190,.40],HF=[250,190,160,.62],G='#a99da0s',BR='#8a5444';
const areaField=poly('M0 70L30 70L30 43.5L14.0 42.6L11.2 37.4L9.0 30.0L6.6 14.8L12.2 17.6L20 18.6L20 10.8L0 4.0'),rf=poly('M0 70L30 70L30 43.5L14.0 42.6L11.2 37.4L9.4 30.0L7.6 15.8L12.2 17.2L20 18.6L20 10.8L0 9.0');
const emb=vs({fill:['M.7 44.4L1.7 42.8L1.1 41.4L.5 41.6L.8 42.8L.3 44.2Z','M1.5 41.8L4.6 42.6L6.8 40.2L7.0 38.4L4.4 40.6L1.8 40.4Z','M1.7 38.8L4.6 39.0L6.0 36.2L5.8 33.8L4.2 36.6L2.2 37.4Z','M.9 36.6L2.3 35.6L2.2 33.6L.7 32.4L1.2 34.4Z']});
A('spider_clan','Spider-Clan Suit','Marvel Mangaverse: Spider-Man (2002)',30,910,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(B);
 if(kpf(c)){c.fill(R);c.drawWeb(kin(c)+.01,{w:.0030,color:'#4a0c1c',...K0});c.line(I(Math.abs(kin(c)),-1),.0046,'#3a0a16')}
 if(z==='torso'){const u=px(c),d=f?areaField(u,y):rf(u,y);c.shape(d,R);c.line(d,.0050,'#160a14');if(f){const e=emb(c.cu,y);c.shape(e-.0036,'#ff9fae');c.shape(e,'#0c0a10')}else{const e=emb(c.bu,y);c.shape(e-.0036,'#ff9fae');c.shape(e,'#0c0a10')}}
 if(z==='arm'){const a=AA(c);c.fill(HF);const e=ax-.325,b=I(.076-a,e);c.shape(e,R);c.shape(b,B,{line:.0050});c.line(e,.0060,'#160a14');
  const g=.505-ax;c.shape(g,G,{line:.0060});for(const[q,k]of[[.525,.35],[.548,-.4],[.572,.3],[.595,-.35],[.618,.25]])c.line(I(Math.abs(ax-q-k*(c.arm*.045-.02)*.4),g),.0036,'#4d4046');c.shape(.632-ax,BR,{line:.0060});if(ax>.632)c.line(I(Math.abs(ax-.690),-1),.0040,'#3a1f18')}
 if(z[0]==='f'){const n=FI(c);c.shape(-1,HF);c.shape(n-.026,BR,{line:.0050});c.line(ring(n,.052,0),.0028,'#a35a48')}
 if(z==='leg'){const d=y+.955;c.shape(d,'#6b6570')}
 if(!c.eye&&kpf(c)&&kv(c)){const e=OEFF(c.fu,y);c.shape(e,'#0d0a12')}
 eyes(c,{frame:.0080,frameCol:'#0d0a12',inset:.0085,col:'#f2f2f6w',shade:'#c6c4d6w'})});
var OEFF=vs({fill:['M1.0 62.2L.6 65.0L1.6 66.6L3.2 64.4Z'],stroke:[['M9.4 70.6L6.6 73.4L2.8 73.0',[1.5,1.2,.1]],['M11.6 69L12.6 73.4',[1.3,.2]]]})}
/* ---------- Apunkalyptic: jacket, trousers, armour and mohawk are 3D parts ---------- */
{const R='#c62b2e',B=[44,84,160,.40],LB=[112,72,46,.40],LD='#3a2114',ST='#8d929c',SI='#c3c7cfs',GO='#c89a3as',K=[58,60,68,.25],OR='#ff9a2ew';
A('apunkalyptic','Apunkalyptic Suit',SP2,40,920,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0,L=c.x>0;c.fill(R);
 if(kpf(c)){const m=kin(c),k=kv(c),u=Math.abs(c.fu);c.drawWeb(k?-1:9,{w:.0032});if(!k){c.line(Math.abs(Math.abs(c.bu)-.030),.0046);c.line(I(Math.abs(y-.640-.3*Math.abs(c.bu)),-1),.0046);c.shape(I(Math.abs(c.bu)-.028,y-.60),'#a3202a')}
  if(k){c.shape(PLATEONE(c.fu,y),SI,{line:.0050});c.line(I(Math.abs(u-.012),PLATEONE(c.fu,y)+.003),.0024,'#6d727d')}c.line(Math.abs(m),.005)}
 if(z==='torso'){const u=px(c);c.fill(R);c.drawWeb(-1,{w:.0030,color:'#5a0d12',...FERN});if(y<.052)c.fill(K)}
 if(z==='arm'){c.fill(LB);ink(c,LD);const s=c.arm*.045,a=AA(c);for(const q of[.24,.33,.36,.44,.47])c.line(I(Math.abs(ax-q-.012*Math.sin(s*60+q*40)),Math.abs(Math.sin(s*24+q*50))*.05-.030),.0036,LD);c.line(I(Math.abs(s-.05),ax-.50),.0032,LD);
  if(L){// mechanical forearm
   const g=.485-ax;c.shape(g,'#4b4f5ai',{line:.006});for(const q of[.505,.545,.585,.625])c.shape(ring(ax,q,.0085),ST,{line:.0040});c.shape(I(Math.abs(s)-.012,g,ax-.655),SI,{line:.0040});c.shape(I(Math.hypot(ax-.565,s)-.0075,-1),'#ffb43cw',{line:.0034});if(ax>.65){c.fill('#4b4f5ai');for(const q of[.665,.690,.715])c.line(Math.abs(ax-q),.0034,ST)}}
  else{const h=.520-ax;c.shape(h,H,{line:.0058});if(h<0)ink(c,HL);c.shape(ring(ax,.500,.014),LD,{line:.004});c.shape(ring(ax,.625,.026),ST,{line:.0055});for(const q of[.612,.638])c.line(Math.abs(ax-q),.0028,'#5b606b');c.shape(I(rep(s,.026)-.0042,ring(ax,.625,.0055)),GO,{line:.002});if(ax>.655)c.fill(LB)}}
 if(z[0]==='f'){const n=FI(c);if(L){c.fill('#4b4f5ai');for(const q of[.024,.044,.064])c.shape(ring(n,q,.0052),ST,{line:.0026})}else{c.fill(H);c.shape(n-.020,LB,{line:.0050});handLineSet(c,HL)}}
 if(z==='leg'){c.fill(K);ink(c);const vb=VB(c);if(y<-.80){c.fill([92,60,40,.36]);ink(c,LD);c.line(I(Math.abs(Math.abs(vb)-.034),I(y+.82,-1.03-y)),.0040,LD);cordLine(c,vb,-.825,-1.02,.018,.030,'#d8c9a8');for(const q of[-.862,-.955])c.shape(I(ring(y,q,.0105),.030-Math.abs(vb)),LD,{line:.004});c.shape(y+1.040-.12*Math.max(0,c.z-.06),'#6e4a32',{line:.0052});c.shape(y+1.078,'#241a16',{line:.005});c.shape(I(rep(c.z,.026)-.0075,y+1.082),'#5a463a')}}
 eyes(c,{frame:.0110,inset:.0085,ring:.0050,ringCol:'#7a3a10',col:OR,shade:'#ffc657w'})});
var PLATEONE=vs({fillM:['M0 69.8L2.2 73.2L6.8 75.6L6.2 77.6L2.6 76.6L0 74.2']})}

/* ---------- Fly N' Fresh: windbreaker, tracksuit and headphones are 3D parts ---------- */
{const R=[232,64,46,.55],GO='#ffcf5as',V1='#3a2352',T='#2fb8b0s',PU=[116,74,168,.55],BL=[46,120,205,.6];
const st=lin(['M0 64.6L3.2 72.4L3.0 79','M0 67.4L1.2 73L1.0 79','M4.8 71.6L7.4 75.4L10.8 76.6','M1.6 60.0L4.6 57.6L5.4 53.6'],[.34,.34]);
A('fly',"Fly N' Fresh Suit",'Fly N\' Fresh Suit Pack (2024)',25,930,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(R);
 if(kpf(c)){const m=kin(c);if(kv(c)){const d=I(st(c.fu,y),m);c.line(d,.0052,'#8c1f22');c.shape(d,GO)}else{c.line(Math.abs(Math.abs(c.bu)-.032),.0036,GO);c.line(I(Math.abs(y-.60),-1),.0036,GO)}c.shape(-m-.004,V1)}
 if(z==='torso'){c.fill(BL);if(y>.48)c.fill(V1);if(y<.06)c.fill(PU)}
 if(z==='arm'){c.fill(BL);c.shape(ring(ax,.630,.020),T,{line:.0050});c.line(I(Math.abs(ax-.630)),.0036,'#14716c');if(ax>.652)c.fill('#33283ei')}
 if(z[0]==='f'){const n=FI(c);c.fill('#33283ei');c.shape(.030-n,R,{line:.0050});handLineSet(c,'#7c1a1c')}
 if(z==='leg'){const vb=VB(c);c.fill(BL);if(y>-.86)c.fill(PU);if(y<-.965){c.fill('#40295ei');const so=y+1.066;c.shape(I(Math.abs(vb)-.024,I(y+.985,-1.04-y)),'#57407c',{line:.004});cordLine(c,vb,-.985,-1.035,.020,.022,'#6fe08a');c.shape(I(ring(y,-1.044+.25*Math.max(0,c.z-.05),.0105),-so),'#ff6fa8s',{line:.004});c.shape(so,'#ff8a3as',{line:.0050});c.line(I(Math.abs(y+1.084),-1),.0034,'#a14a14')}}
 eyes(c,{frame:.0100,frameCol:V1,inset:.0095,col:WHITE,shade:'#c2c6dcw'})})}

/* ---------- Hellfire Gala 2022: all painted ---------- */
{const K=[34,34,44,.16],VI=[66,50,92,.40],VL='#8d74c0',R1='#ff5a24w',R2='#ffb14aw',DR='#7c1420',SI='#a9adbd',BZ='#8f5cf0';
const T4=[1.1,2.1,1.6,.12],bodyPart=as({fill:['M15.6 52.4L19.4 51.2L22.2 47.4L21.6 42.6L18.6 39.4L15.4 40.8L13.4 44.6L13.6 49.4Z','M17.6 39.8L20.0 35.6L18.6 30.8L16.2 33.4L15.8 37.6Z'],
 stroke:[['M14.4 48.6L7.0 50.0L-2.0 46.4L-11.4 48.6L-19 46.4',T4],['M13.8 45.8L6.4 43.8L-2.6 38.4L-10.6 38.6L-15.4 33.8',T4],['M14.2 42.6L8.0 37.0L2.4 27.0L-3.6 21.6L-8.6 12.4',T4],['M15.8 39.6L11.0 30.0L7.6 17.4L1.6 5.0L.4 -3',T4],['M17.6 36.4L14.4 24.4L13.6 9.0L17.4 -9.0L18.0 -28L15.4 -46',[1.2,2.0,2.3,2.4,1.8,.12]],['M21.0 47.4L27 50L33 45.6L41 42',T4],['M21.4 43.6L28 41.6L34 37.6L40 36.6',T4]]});
const riss=as({stroke:[['M-3 40L-6.4 35.2L-5.0 32.6L-9.0 28.2L-8.0 25.2L-11.8 20.4',[.1,.45,.4,.5,.35,.1]],['M-6.0 34L-2.4 30.6L-3.0 27.6',[.1,.4,.1]],['M3.0 24L5.4 19.6L3.8 16.4L6.6 11.4L5.4 8.4',[.1,.45,.4,.45,.1]],['M-12 6L-14.6 -4L-12.4 -8L-15.6 -17L-13.2 -22L-15.2 -32',[.1,.5,.4,.5,.4,.1]],['M-14.6 -12L-10.6 -17L-10.8 -23',[.1,.4,.1]],['M8.0 -10L10.8 -18L8.8 -22L11.6 -32',[.1,.45,.4,.1]],['M-17.6 -56L-14.4 -63L-17.0 -68L-14.6 -80L-17.6 -88',[.1,.5,.4,.5,.1]],['M15.6 -58L18.4 -66L16.0 -71L18.8 -84',[.1,.5,.4,.1]],['M-2 12L-4.2 6L-2.8 2',[.1,.4,.1]],['M-25 44L-31 41.4L-34 43L-42 39.4',[.1,.45,.35,.1]]]});
const flameOne=vs({stroke:[['M11.4 69.8L12.6 74.6L10.4 78.4',[1.3,1.0,.1]],['M9.8 69.8L8.4 74.4L9.0 77.0',[1.0,.8,.1]],['M11.8 62.4L12.8 58.4L11.0 54.4',[1.0,.7,.1]]],fill:['M1.0 70.6L2.4 73.0L2.0 77.4L.7 74.6Z']});
A('hellfire_gala','Hellfire Gala 2022 Suit','X-Men: Hellfire Gala #1 (2022)',35,940,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);
 const strei=(d,v,p=.0085)=>{c.shape(d,VI);if(d<0)c.line(I(rep(v,p),d+.003),.0022,VL);c.line(Math.abs(d),.0060,INK);c.line(Math.abs(d),.0026,SI)};
 if(z==='torso'){const u=um(c),q=Math.abs(px(c));strei(I(Math.abs(u-.170-.03*Math.sin(y*14))-.034,.06-y,y-.36),y+.6*u);if(f)strei(I(q-.052+.18*Math.max(0,y-.12),y-.215,.045-y),y-.4*q);ink(c,'#0b0b12')}
 if(z==='arm'){const s=c.arm*.045;strei(I(ring(ax,.325,.065),Math.abs(s-.06)-.040),ax+s*.5);strei(I(ring(ax,.565,.055),Math.abs(s-.02)-.045+.3*Math.max(0,ax-.56)),ax-s*.5);if(ax>.655)c.line(I(Math.abs(Math.sin(s*60+ax*50))*.010,ax*0-1),.0034,'#ff5a24w')}
 if(z==='leg'){const b=LA(c)*.066,vb=VB(c);strei(I(Math.abs(b+.030)-.036-.02*Math.sin(y*9),y+.02,-.40-y),y+.6*b);const kn=Math.hypot(vb*1.1,(y+.49)*.75);strei(I(kn-.058,.034-kn),Math.atan2(vb,y+.49)*.03,.0075);if(y<-.94)c.line(Math.abs(Math.sin(b*42+y*36+Math.sin(y*90)))*.012,.0036,'#ff5a24w')}
 if(z[0]==='f'){const n=FI(c);c.line(I(Math.abs(Math.sin(n*70+c.x*90)*.008),-1),.0030,'#ff5a24w')}
 if(!kpf(c)&&z[0]!=='f'){const cl=ax>.64||y<-.94?9:-1,r=I(riss(f?c.x:-c.x,y),cl);c.line(r,.0070,'#3a2470');c.shape(r,BZ);c.shape(r+.0012,'#d9c4ffw');
  const lg=LA(c)*.066,d=z==='leg'?(c.x>0?U(I(Math.abs(lg-.018-.07*Math.max(0,-y)-.010*Math.sin(y*16))-.026*Math.max(0,1-Math.max(0,-y)/.47)**.6,-.47-y),9):9):z==='arm'&&ax>.235?(c.x>0?I(Math.abs(c.arm*.045-.012-.016*Math.sin((ax-.235)*24))-.022*Math.max(0,1-(ax-.235)/.21)**.6,ax-.445):9):I(bodyPart(c.x,y),cl);c.shape(d-.0085,'#4a0d18');c.shape(d-.0045,DR);c.shape(d,R1);c.shape(d+.0048,R2);c.line(I(Math.abs(Math.sin(c.x*130+y*170))*.006,d+.004),.0020,'#d8330e')}
 if(kpf(c)){ink(c);if(kv(c)){const d=flameOne(c.fu,y);c.shape(d-.0035,DR);c.shape(d,R1);c.shape(d+.0030,R2);c.line(I(Math.abs(Math.abs(c.fu)-.030-.3*Math.max(0,.60-y)),y-.60),.0026,'#55557a');c.line(I(Math.abs(y-.565),Math.abs(c.fu)-.034),.0026,'#55557a')}else{c.line(Math.abs(Math.abs(c.bu)-.030),.0028,'#55557a');c.line(Math.abs(y-.60),.0028,'#55557a')}}
 eyes(c,{frame:.0070,frameCol:DR,inset:.0060,ring:.0050,ringCol:'#ffb14aw',col:'#ff6a2aw',shade:'#e8431ew'})})}

/* ---------- Motorchic: biker jacket, belt and fringe are 3D parts ---------- */
{const O=[240,120,34,.62],K=[54,56,70,.32],SI='#c9cdd6s',OR='#ff8a2as',WEB={w:.0058,color:'#0c0a0e'};
A('motorchic','Motorchic Suit',SP2,35,950,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(O);const seamLine=(d,w=.0034)=>{c.line(d,w+.005,INK);c.line(d,w,OR)};
 if(kpf(c))c.drawWeb(-1,{...WEB,head:12,headRing:.050});
 if(z==='torso'){c.drawWeb(-1,{...WEB,torso:16,torsoRing:.05});if(y<.05)c.fill(K)}
 if(z==='arm'){const s=c.arm*.045,a=AA(c);c.fill(K);ink(c);seamLine(I(Math.abs(s-.012),ax-.60));for(const q of[.23,.26,.42,.445,.47])seamLine(I(Math.abs(ax-q-.012*Math.cos(s*40)),Math.abs(s-.012)-.046),.0026);seamLine(I(Math.abs(Math.abs(s-.012)-.046),ax-.60),.0028);seamLine(Math.abs(ax-.585));c.shape(I(ring(ax,.612,.0085),Math.abs(s-.012)-.055),'#2b2c36',{line:.004});c.shape(I(Math.abs(ax-.612)-.0125,Math.abs(s-.012)-.012),SI,{line:.0040});c.shape(I(Math.abs(ax-.612)-.0055,Math.abs(s-.012)-.0055),'#2b2c36');if(ax>.640){c.fill(O);c.drawWeb(-1,{...WEB,w:.0046,arm:9,armRing:.026})}c.line(Math.abs(ax-.640),.006)}
 if(z[0]==='f'){c.drawWeb(-1,{...WEB,w:.0040});handLineSet(c,'#0c0a0e')}
 if(z==='leg'){const b=LA(c)*.066,vb=VB(c);c.fill(K);ink(c);seamLine(I(Math.abs(b-.006),-.86-y));seamLine(I(Math.abs(b-.180),-.86-y));seamLine(I(Math.abs(Math.abs(vb)-.040-.05*Math.max(0,y+.34)),I(y+.05,-.40-y)),.0028);
  const kn=I(Math.abs(vb)-.044,Math.abs(y+.485)-.078);c.shape(kn,'#3a3c4a',{line:.006});seamLine(Math.abs(kn),.0030);if(kn<0){for(const k of[-1,0,1])seamLine(I(Math.abs(vb-k*.35*(y+.485)),kn+.004),.0022);for(const r of[.030,.058])seamLine(I(Math.abs(Math.hypot(vb,y+.485)-r-.004*Math.cos(Math.atan2(vb,y+.485)*6)),kn+.004),.0022)}
  const st=y+.80-.03*atFront(c);if(st<0){c.fill('#30313ci');ink(c);c.line(I(rep(b,.030),st),.0028,SI);for(const q of[-.835,-.880,-.925,-.985])c.line(I(Math.abs(y-q+.010*Math.cos(b/.030*6.283)),st),.0028,SI);c.shape(I(rep(b+.015,.030),rep(y+.0,.045))<9?I(Math.hypot(rep(b,.030),rep(y+.0125,.045))-.0050,st,-(y+1.03)):9,'#f2f4f8w',{line:.0022});c.shape(ring(y,-.955,.0125),'#22232b',{line:.005});c.shape(Math.hypot(rep(b,.020),y+.955)-.0055,SI,{line:.0024});c.shape(y+1.062,'#1b1b22',{line:.005});c.line(Math.abs(y+1.066),.0030,OR)}c.line(Math.abs(st),.0070);c.line(Math.abs(st+.008),.0034,OR)}
 eyes(c,{frame:.0125,frameCol:'#7d818d',inset:.0100,ring:.0048,ringCol:'#1b1b22',col:WHITE,shade:'#c4c9d4w'})})}

/* ---------- Noir #1: leather coat, collar and goggles are 3D parts ---------- */
{const LE=[74,66,62,.24],N='#a08f7e',W=[92,94,102,.30],WL='#4a4c55',WH='#747782',H1=[62,64,74,.25],NS='#8c909e',SCH=[40,38,42,.14],HA=[52,46,44,.18];
A('noir_comic','Spider-Man Noir Suit (Comic)','Spider-Man Noir #1 (2009)',35,960,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(W);
 const rip=(v,cl=-1,p=.0088)=>{c.line(I(rep(v,p),cl),.0026,'#33353d')};
 if(kpf(c)){c.fill(LE);ink(c);const q=Math.abs(c.fu),st=(d,cl=-1)=>{d=I(d,cl);c.line(d,.0046);c.line(I(Math.abs(d-.0062),rep(y+c.z,.0100)-.0026),.0020,N)};if(kv(c)){st(Math.abs(q-.020),.685-y);st(Math.abs(y-.700-.0*q),q<.02?9:.045-q>0?.0:-1);st(Math.abs(q-.050+.42*Math.max(0,.60-y)),y-.602);c.line(I(Math.abs(y-.588+.15*q),q-.050),.0044);c.shape(I(Math.abs(y-.556)-.0095,q-.020),'#2c2826',{line:.0036});for(const k of[-.012,0,.012])c.line(I(Math.abs(c.fu-k),Math.abs(y-.556)-.006),.0026,'#8b8078')}
   else{st(Math.abs(Math.abs(c.bu)-.024),.56-y);c.shape(ring(y,.672,.0125),'#2c2826',{line:.0048});st(Math.abs(y-.590))}c.shape(-kin(c)-.012,W,{line:.005});if(-kin(c)-.012<0)rip(Math.atan2(c.x,c.z)*.09)}
 if(z==='torso'){ink(c);rip(um(c));if(y<.05)c.fill(H1)}
 if(z==='arm'){ink(c,'#1c1d24');rip(c.arm*.045);for(const q of[.33,.43,.46,.54])c.line(I(Math.abs(ax-q-.014*Math.sin(c.arm*2+q*30)),Math.abs(Math.sin(c.arm*1.4+q*40))*.06-.03),.0040,'#24252c');c.shape(ring(ax,.625,.020),WL,{line:.004});rip(c.arm*.045,ring(ax,.625,.019),.0070);if(ax>.644){c.fill(HA);ink(c);c.line(Math.abs(ax-.648),.006);c.line(Math.abs(ax-.660),.0022,N)}}
 if(z[0]==='f'){c.fill(HA);handLineSet(c,'#8a7a6c')}
 if(z==='leg'){c.fill(H1);ink(c);const vb=VB(c),b=LA(c)*.066;c.line(rep(b,.016),.0018,NS);if(y<-.62){c.fill(SCH);ink(c);cordLine(c,vb,-.70,-1.02,.020,.032,'#8d8a90');c.line(I(Math.abs(Math.abs(vb)-.036),I(y+.68,-1.03-y)),.0040,'#77747c');c.shape(ring(y,-.655,.0150),'#4a3a30',{line:.0052});c.shape(I(Math.abs(b-.055)-.012,Math.abs(y+.655)-.018),'#a9a59c',{line:.004});c.shape(I(Math.abs(b-.055)-.006,Math.abs(y+.655)-.010),'#4a3a30');c.shape(y+1.040-.12*Math.max(0,c.z-.06),'#4a474c',{line:.0052});c.shape(y+1.078,'#1c1a1e',{line:.005})}}
 // round glass inside the metal rim
 if(kpf(c)&&kv(c)||c.eye){const d=Math.hypot(Math.abs(c.fu)-.064,(y-.650)*1.0);if(d<.060){c.shape(d-.0555,'#2c2826',{line:.0040});c.shape(d-.0425,'#dfe5ebw',{line:.0044});c.shape(I(d-.0405,(y-.650)*.8-(Math.abs(c.fu)-.064)*.6*Math.sign(c.fu)*-1-.012),'#aab4c0w');c.shape(I(Math.abs((y-.650)-.9*c.fu*0-.012)-.0035,d-.028),'#ffffffw')}else if(c.eye){c.fill(LE)}}})}
module.exports=S;
