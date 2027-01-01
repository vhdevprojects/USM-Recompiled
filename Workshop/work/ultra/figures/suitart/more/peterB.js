'use strict';
// Peter B: eight costumes. References were only looked at, everything is drawn by ourselves.
const {V,U,I,F,RED,INK,WHITE,em,front,back,eyes,ink,classicRed,ss,px,join,um,hand,armz,lin,poly,mark}=require('../spider/sharedparts.js');
const S=[],A=(id,name,origin,price,order,paint)=>S.push({id,name,origin,price,order,shade:'mask',paint});
const FERN={torso:26,torsoRing:.040,leg:10,legRing:.055},GROB={torso:20,torsoRing:.052,leg:8,legRing:.070,arm:8,armRing:.046},K0={head:14,headRing:.044};
const kpf=c=>c.zone==='head',tor=(c,f,b)=>c.z>0?f(px(c),c.y):b(px(c),c.y),AA=c=>Math.abs(c.arm)*.045,LA=c=>F.legA(c.ax,c.y,c.z),ring=(v,q,w)=>Math.abs(v-q)-w;
const vs=(o,x)=>V.shape(Object.assign({sym:true,scale:.01,res:900},o,x)),closeup=c=>c.eye||c.y>.545&&c.z>.0;
const hx=c=>{const k=c.zone==='leg'?1:ss((.17-c.y)/.09);return px(c)*(1-k)+c.ax*k};// chest -> hip -> leg without a jump
const hos=c=>c.zone==='torso'||c.zone==='leg';
const rep=(v,p)=>Math.abs(((v/p)%1+1)%1-.5)*p;// distance to repeated lines
const hemLine=(c,d,w,col,k=.006)=>{c.line(d,w+k,INK);c.line(d,w,col)};
const atFront=c=>Math.cos(LA(c)-1.57);// 1 front, 0 outside/inside, -1 back
const VB=c=>(LA(c)-1.38)*.060;const kin=c=>.560-.85*Math.max(0,c.z-.015)-c.y;// the hem of the mask follows the jaw
const kv=c=>c.z>.075;// half of the head with the face
// curve from the middle of the leg at the front: - outside, + inside
const FI=(c)=>F.near(c.ax,c.y,c.z)[1];
const ADV={frame:.0095,inset:.010,col:WHITE,shade:'#a9b8c8w'};

/* ---------- Undies: mask of the Advanced Suit, web shooters, underpants with masks ---------- */
{const H=[234,180,150,.66],HL='#8a4b36',HR='#cf8270',G='#74767f',D='#2e3037',R='#d0302f';
const toeOne=V.shape({res:900,stroke:[['M-.030 .125L-.026 .160',[.0008,.004]],['M-.010 .130L-.008 .166',[.0008,.004]],['M.008 .130L.009 .166',[.0008,.004]],['M.024 .124L.026 .158',[.0008,.004]]]});
const face=(c,u,v)=>{const m=Math.hypot(u/.0112,v/.0138)*.012-.012;c.shape(m,R,{line:.0034});const e=Math.hypot((Math.abs(u)-.0045)/.0032,(v-.0012-Math.abs(u)*.35)/.0042)*.0034-.0034;c.shape(e-.0010,INK);c.shape(e,'#eef0f2')};
A('undies','Undies',"Marvel's Spider-Man (2018)",25,780,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(H);
 if(z==='leg'){const k=Math.hypot((LA(c)-1.5)*.06,(y+.475)*.8);c.mix(HR,.55*ss((.055-k)/.05))}
 if(!kpf(c))ink(c,HL);
 if(z==='torso'&&f){const n=Math.hypot(c.cu>0?c.cu-.083:c.cu+.083,(y-.352)*1.25);c.shape(n-.0085,'#b8685a',{line:.0018,lineColor:HL});const b=Math.hypot(c.cu*1.5,y-.150)-.0062;c.shape(b,'#5a2c22')}
 if(z==='leg'&&y<-.93){c.shape(toeOne(c.ax-.198,c.z),HL);c.line(I(Math.hypot(LA(c)*.05,y+1.0)-.010,-(Math.hypot(LA(c)*.05,y+1.0)-.006)),.003,HL)}
 if(hand(c)&&z[0]==='f'){const n=FI(c);c.line(I(ring(n,.030,0),-c.ny),.0024,HL);c.shape(I(ring(n,.062,.007),.004-c.ny*.012),'#efc9b4')}
 // underpants
 if(hos(c)){const hemLineY=-.128+.05*Math.min(.14,ax)*4*.25,d=I(hemLineY-y,y-.094-(f?-.10:.05)*Math.max(0,.07-ax));c.shape(d,G,{line:.0045});
  if(d<.004){const u0=um(c)*(c.x<0?-1:1)*(1+.10*ss((.05-y)/.15)),q=.0315,r=Math.round((y+.02)/q),o=(r&1)*.5,s=Math.round(u0/.034-o);const u=u0-(s+o)*.034,v=y+.02-r*q;const stp=Math.min(1,1);if(y<.052&&y>hemLineY+.016){const w=I(Math.abs(c.nx)-.93,-1);face(c,u,v)}
   c.shape(I(d,y>.05?-(y-.066):9),D);c.line(I(Math.abs(y-.066),d),.0036);
   if(y>.066){const t=((um(c)*(c.x<0?-1:1)/.017)%1+1)%1,i=Math.floor(um(c)*(c.x<0?-1:1)/.017);c.shape(I(Math.abs(t-.5)*.017-.0052,ring(y,.0805-(f?.05:-.025)*Math.max(0,.07-ax),.0050)),'#9aa0ac');c.shape(I(Math.abs(t-.5)*.017-.0020,ring(y,.0805+(i&1?.002:-.002)-(f?.05:-.025)*Math.max(0,.07-ax),.0025)),D)}
   c.line(I(ring(y,hemLineY+.010,0),-1),.0030,D);if(f){c.line(I(Math.abs(ax-.030-.16*(y+.03)),I(y-.062,-.055-y)),.0034,D)}}}
 // web shooter
 if(z==='arm'){c.shape(ring(ax,.662,.0085),D,{line:.0038});c.shape(I(ring(ax,.664,.019),Math.abs(Math.abs(c.arm)-3.14)*.045-.015),'#4b4f5a',{line:.0038});c.shape(I(ring(ax,.668,.008),Math.abs(Math.abs(c.arm)-3.14)*.045-.007),'#b9c2ceS'.replace('S','s'),{line:.0028})}
 // mask
 if(kpf(c)){const m=kin(c);c.shape(m,'#cf302f');c.drawWeb(m,{w:.0034});c.line(m,.0060)}
 eyes(c,ADV)})}

/* ---------- Arachnid Rider ---------- */
{const R='#d8262f',B=[50,132,236,.22],P=[78,62,102,.20],G='#eeb02c',N='#6a1018',PL='#8d84a0';
const trunkBody=vs({fillM:['M0 32.2L2.6 31.2L5.8 24.4L4.2 19.6L0 11.4']}),sphereBall=(u,y,h)=>Math.hypot(u,y-h)-.0305;
const legOne=vs({stroke:[['M1.6 36.6L3.4 39.0L1.8 42.2',[1.2,1.3,.5]],['M2.4 35.6L7.2 38.4L10.2 40.4L7.8 43.6L10.6 50',[1.5,2.3,2.5,2.3,2.7]],['M3.0 32.6L8.6 30.0L14.8 31.2L16.0 35.6L12.8 39.6',[1.4,2.4,2.7,2.1,.6]],['M3.4 29.2L9.0 27.0L14.2 24.8L21 25.6',[1.3,2.2,3.0,3.2]],['M4.8 23.0L9.4 18.6L14.4 17.8L21 19.8',[1.3,2.4,3.0,3.2]],['M21 13.6L13.4 14.2L7.6 6.4L12.6 -5.0L16.8 -15.5',[3.2,3.0,2.8,2.8,.3]]]});
const areaField=poly('M0 70L30 70L30 46L18 43L15.6 35L14.4 29.6L11.2 23L10.4 16.8L8.4 9.8L5.6 3.4L0 -3.4'),rf=poly('M0 70L30 70L30 46L18 43L15.6 35L14.4 29.6L11.2 23L11.6 16L9.4 9L8.6 2L6.4 -3.6L0 -5.6');
A('arachnid_rider','Arachnid Rider Suit',"Marvel's Spider-Man Remastered (2020)",45,790,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(B);ink(c);const NW={w:.0026,color:N};
 if(kpf(c)){const f=kv(c);c.shape(-1,R);c.drawWeb(-1,{w:.0030,color:'#4a0c14',...K0});
  if(f){const u=Math.abs(c.fu);const mu=I(.596-.42*Math.max(0,u-.02)+.10*u-y,-1);c.line(I(Math.abs(y-.606+.16*u-.0),u-.075),.0052);c.line(I(Math.abs(u-.070+.55*(.60-y)),I(y-.60,.53-y)),.0046)}
  c.shape(-kin(c)+(c.z<.02?.03:0),B,{line:.005});
  if(!f){c.line(Math.abs(Math.hypot(c.ax,y-.69)-.055-.006*Math.cos(6*Math.atan2(c.ax,y-.69))),.0040)}
  c.shape(I(Math.abs(c.z-.075)-.013,ring(y,.665,.050)),'#a51a26',{line:.0045})}
 let d=9;if(z==='torso')d=tor(c,areaField,rf);
 if(z==='torso'||z==='leg'){const u=hx(c);const e0=z==='torso'?d:9;
  if(z==='torso'){c.shape(d,R);c.drawWeb(d,{...NW,...GROB});c.line(d,.0050)}
  if(z==='leg'){const a=Math.abs(LA(c)),t=ss((-.03-y)/.25);d=a*.060-(.095+.095*t)+(y>-.30?0:-.2);if(y<-.30)d=-.05;
   c.shape(d,R);if(y>-.41)c.drawWeb(d,{...NW,...GROB});c.line(d,.0050)}
  // spider
  if(y>-.17){const h=(f?0:.012),k=u,l=U(trunkBody(k,y-h),sphereBall(k,y,.348+h)),b=legOne(k,y-h),e=U(l,b);c.shape(e-.0082,INK);c.shape(e-.0055,G);c.shape(e,P);
   if(l>-.002&&b<0||l<.0){c.line(Math.abs(trunkBody(k,y-h)),.0040,G,b);const q=sphereBall(k,y,.348+h);c.line(q,.0048,G,I(e,-1))}
   if(l<-.003){const sx=c.x;c.shape(I(l+.007,U(I(Math.abs(sx+.013+.10*(y-.24))-.0052,y-.305),Math.hypot(sx+.011,y-.357-h)-.0068)),PL);c.line(I(ax,I(y-.31,l+.003)),.0024,'#241a34')}
   c.shape(I(b+.0075,Math.abs(rep(u+y*1.1,.052)-.026)-.0055,.03-ax),'#6d6184')}
 }
 if(z==='torso'){c.line(I(Math.abs(y-.455-.12*ax),ax-.05),.0045,'#3c0a12',d)}
 if(z==='arm'){const a=AA(c);let q=join(c,(f?areaField:rf)(ax,y),-.05,.04);const u=I(.185-ax,I(ax-.445+.2*a,.072-a));q=I(q,-u);c.shape(q,R);if(ax<.44)c.drawWeb(q,{...NW,...GROB});c.line(q,.005);
  c.line(I(Math.abs(ax-.285-.25*Math.max(0,.05-a)),-1),.0050);hemLine(c,I(Math.abs(ax-.262-.35*a),a-.075),.0042,G);
  const g=.440+.12*a-ax;if(g<0){c.shape(g,R,{line:.0055});c.line(I(Math.abs(Math.abs(c.arm*.045-.02)-.030+.03*ss((ax-.46)/.16)),ax-.60),.0046);hemLine(c,Math.abs(ax-.585+.55*Math.abs(a-.05)),.0042,G);c.line(ax-.655-.2*a,.0050);c.shape(I(ring(ax,.505,.050),Math.abs(c.arm*.045-.022)-.007),'#ff6a5e')}}
 if(hand(c)){if(z==='arm'){if(ax>.69)c.shape(I(.69-ax,-1),R)}else{const n=FI(c);c.shape(-1,R);c.line(ring(n,.034,0),.0036);c.line(ring(n,.060,0),.0030);}if(c.ny<-.35)c.mix(P,1)}
 if(z==='leg'){const a=LA(c),b=VB(c),w=atFront(c);
  if(y<-.36){c.line(I(Math.abs(y+.405-.045*w+.25*Math.abs(b)*(w>0?1:0)),-w-.2),.0055);const kn=I(ring(y,-.475,.052),-w*.06+.012);c.shape(I(ring(y,-.470,.050),.018+w*.06),P,{line:.005});c.line(I(Math.abs(y+.47),.022+w*.06),.0035,PL);
   c.shape(I(Math.abs(b)-.036+.35*Math.abs(y+.475),ring(y,-.475,.075)),R,{line:.0055});c.shape(I(Math.abs(b+.010)-.0045,ring(y,-.470,.035)),'#ff6a5e');
   c.line(I(Math.abs(Math.abs(b)-.046+.028*ss((-.56-y)/.20)),I(y+.555,-.76-y)),.0048);hemLine(c,I(Math.abs(Math.abs(LA(c)+1.57)*.06-.034+.024*ss((y+.76)/.10)),I(y+.68,-.90-y)),.0038,G);
   c.shape(I(Math.abs(b+.022)-.005,I(y+.58,-.78-y)),'#ff6a5e');
   const bo=y+.845-.055*w;c.shape(bo,R,{line:.0060});c.line(I(Math.abs(y+.985+.30*Math.max(0,c.z-.01)-.02),-1),.0055);c.shape(I(Math.abs(b+.018)-.005,I(y+.86,-.95-y)),'#ff6a5e');c.shape(y+1.098,'#4a0f17',{line:.004})}
  else hemLine(c,I(Math.abs(LA(c)*.06+.012+.10*(y+.22)),I(y+.20,-.345-y)),.0040,G)}
 eyes(c,{frame:.0140,frameCol:'#1c1424',inset:.014,col:'#ffd23aw',shade:'#d9861cw'})})}

/* ---------- Saving Lives ---------- */
{const K=[92,95,105,.20],P=[156,92,216,.46],PD='#5a2e90',G='#e2a02c',GH='#ffd070',L='#8f95a4',SI='#b9bfcb';
const bug=vs({fillM:['M0 35.0L3.0 35.8L5.4 34.0L3.4 31.6L2.6 29.2L1.2 27.8L0 27.6'],stroke:[['M3.0 34.6L9.6 36.4L15.4 37.8L15.8 40.8L8.2 47.6',[1.3,1.1,1.8,2.5,1.7]],['M3.6 32.8L7.8 31.0L10.6 27.6L8.4 20.0L3.9 0.0',[1.0,1.3,1.5,1.7,1.9]],['M3.8 33.6L10.4 32.4L18.4 27.0',[.8,1.2,2.4]],['M0 26.4L3.8 26.6L5.4 23.6L4.6 17.0L0 12.4',[.9,1.1,1.2,1.2,1.0]]]});
const sideOf=vs({fill:['M10.4 26.6L40 34L40 0L4.4 0L8.8 18.6Z']}),atBack=poly('M0 13L6 15L10.4 24L14 27L40 32L40 0L0 0'),bh=vs({fillM:['M0 41L1.6 40.4L3.0 37.6L2.2 34.6L3.2 31.4L1.8 26L0 21.6'],stroke:[['M2.2 38.6L6.4 41.8L9.6 47.4',[1.1,1.5,1.6]],['M2.4 36.8L9.0 38.2L17.6 36.2',[1.1,1.5,2.0]],['M2.4 33.4L8.4 31.6L15.6 25.2',[1.1,1.5,1.4]],['M2.4 30.0L5.8 26.0L7.0 17.0L5.8 14.6',[1.0,1.4,1.4,1.0]]]});
const frameRim=vs({stroke:[['M1.0 62.0L4.2 60.0L8.0 58.6L11.4 60.4',[1.5,1.0,.9,.8]],['M1.2 63.0L4.6 67.4L8.6 70.6L11.2 74.0L9.6 76.6L6.8 77.2',[1.0,1.3,1.5,1.5,1.0,.2]],['M1.4 61.4L4.4 57.2L4.0 53.6',[1.1,1.5,1.3]],['M11.6 74L13.6 68L13.4 63L10.8 59.6L7.4 57.4',[.9,.9,.8,.7,.6]]]});
A('saving_lives','Saving Lives Suit',"Marvel's Spider-Man 2 (2023)",35,800,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);const gold=(e)=>{c.shape(e-.0038,INK);c.shape(e,G)};
 if(kpf(c)){const f=kv(c),u=f?Math.abs(c.fu):.2;const m=f?Math.abs(c.fu)-.026-.20*Math.max(0,y-.66):ax-.044+.12*Math.max(0,.72-y);
  c.shape(I(-m,kin(c)),P,{line:.0045});if(f){c.shape(I(u-.043+.20*Math.max(0,.60-y),y-.606),K,{line:.0042});for(const q of[.588,.574,.560])c.shape(I(ring(y,q-.25*(u-.02),.0028),ring(u,.022,.0085)),INK);gold(I(frameRim(c.fu,y),kin(c)))}
  c.line(I(Math.abs(kin(c)),-1),.0045,INK);c.line(I(Math.abs(kin(c)-.012),-1),.0030,L)}
 if(z==='torso'){const u=px(c);if(f){c.line(I(rep(y+.35*u-.01,.024),I(.365-y,u-.15)),.0034,L);const s=sideOf(u,y);c.shape(s,P,{line:.0048});c.line(I(rep(y-.85*u,.050),s+.004),.0042,PD);c.shape(I(ring(u,.125+.10*(y-.10),.011),ring(y,.095,.052)),SI,{line:.0045});
   gold(bug(c.cu,y));if(y<.47){const q=rep(y,.0085);c.shape(ax-.0058,INK);c.shape(I(ax-.0042,q-.0024),'#d5dae2w')}}
  else{const s=atBack(u,y);c.shape(s,P,{line:.0048});c.line(I(rep(y-.85*u,.050),s+.004),.0042,PD);c.line(I(rep(y+.3*u,.022),I(.42-y,u-.17)),.0034,L);gold(bh(c.bu,y))}
  const h=y-.030;c.shape(I(h,-.004-y),P,{line:.005});c.shape(I(h+.004,ring(um(c),f?.075:.30,.018)),SI,{line:.0035})}
 if(hos(c)&&y<.0){}
 if(z==='torso'&&y<-.004)c.shape(y+.004,K,{line:.005});
 if(z==='arm'){const a=AA(c),s=c.arm*.045;
  c.line(I(rep(ax,.012),I(ax-.195,a-.085)),.0034,L);
  const sch=I(.198-.35*Math.max(0,.03-a)-ax,I(ax-.292,a-.098));c.shape(sch,P,{line:.005});c.shape(I(a-.022,ring(ax,.243,.026)),SI,{line:.0045});for(const q of[.236,.250])c.shape(I(ring(ax,q,.0026),Math.abs(s-.006)-.009),INK);
  gold(I(ring(ax,.314,.0165),a-.095));c.line(I(rep(ax,.011),ring(ax,.352,.017)),.0036,L);
  const v=I(.385+.25*Math.max(0,a-.05)-ax,I(a-.088-.05*ss((ax-.44)/.12),ax-.655));gold(v-.0085);c.shape(v,P,{line:.0035});for(const q of[.44,.485,.53])c.line(I(Math.abs(ax-q-.55*Math.max(0,a-.01)),v+.006),.0040,PD);for(const q of[.455,.500,.545])c.shape(I(ring(ax,q,.0045),a-.012),G,{line:.003});
  c.line(I(ring(ax,.628,0),v),.0045);c.shape(I(ring(ax,.641,.007),Math.abs(a-.075)-.010),SI,{line:.003})
  if(ax>.655)c.fill('#34363ei')}
 if(hand(c)&&ax>.655){const n=z[0]==='f'?FI(c):-1;if(z[0]==='f')c.fill('#34363ei');if(z==='arm'){c.shape(I(.690-ax,-c.ny*.04+.018),P,{line:.004})}else{c.shape(I(n-.008,-c.ny*.04+.018),P,{line:.0035});c.shape(I(ring(n,.028,.0095),-c.ny*.04+.014),G,{line:.0035})}}
 if(z==='leg'){const a=LA(c),b=a*.066,w=atFront(c),vb=VB(c);
  c.shape(I(rep(b*1+y,.012)-.0022,rep(b-y,.012)-.0022,I(y+.02,-.33-y)),'#666a75');
  const t=(-.01-y)/.27,p=I(Math.abs(b-.012)-.060*(1-t*t*t)-.001,-.285-y);const d=p;if(y>-.31){gold(I(d-.009,-1));c.shape(d,P,{line:.004});c.line(I(rep(y-.9*b,.052),d+.005),.0042,PD)}
  const k0=I(ring(y,-.462,.088),-w*.06-.034);c.line(I(rep(y-.02*w,.0135),I(ring(y,-.462,.092),-(w+.55)*.05)),.0040,L);c.line(I(Math.abs(y+.366-.03*w),-1),.0045);c.line(I(Math.abs(y+.566-.02*w),-1),.0050,SI);
  const kp=V5(vb,y);c.shape(kp-.0055,INK);c.shape(kp,P);c.line(kp+.009,.0032,PD);c.line(I(Math.abs(y+.492-.6*Math.abs(vb)),kp+.013),.004,PD);c.line(I(Math.abs(y+.506-.6*Math.abs(vb)),kp+.013),.004,PD);
  const sg=I(Math.abs(b-.004)-.030-.020*ss((-.60-y)/.05)+.022*ss((-.76-y)/.12),I(y+.605,-.895-y));c.shape(sg,'#7a8090',{line:.0045});c.line(sg+.0065,.0036,SI);for(const q of[-.74,-.785,-.83])c.line(I(Math.abs(y-q-.8*b),sg+.009),.0040,INK);
  c.line(I(Math.abs(y+.655+.9*Math.abs(vb-.01)),I(-w,-.0)),.0045,SI);
  const bo=y+.912-.02*w;c.shape(bo,'#3c3f48i',{line:.005});hemLine(c,Math.abs(bo),.0035,G);hemLine(c,I(Math.abs(vb+.012+.10*(y+1)),I(bo+.004,-1.075-y)),.0034,G);c.line(I(Math.abs(c.z-.10),bo),.0042,L);c.shape(y+1.094,G,{line:.0045})}
 eyes(c,{frame:.0070,frameCol:'#16151b',inset:.0110,col:WHITE,shade:'#b7b4d0w'})});
var V5=V.shape({scale:.01,res:700,fill:['M0 -39.6L3.4 -42.2L2.7 -50.6L0 -52.6L-2.7 -50.6L-3.4 -42.2Z']})}

/* ---------- Stone Monkey ---------- */
{const R='#d2262d',RD='#9e1420',BL=[104,116,178,.24],K=[84,88,106,.18],G='#e3a92e',GH='#ffdc7a',N='#c9cfe4',LI='#6b76ac',FURRY='#d9b36a';
const middleOf=poly('M0 39.6L5.4 38.4L6.4 34L8.4 27L10.2 20L12.6 14.6L16.6 11.6L0 11.6'),sp=vs({stroke:[['M1.4 36.6L4.8 35.6L6.0 32.6L5.6 26.4L2.6 19.4',[.5,.8,.85,.8,.15]]]}),lot=vs({fillM:['M0 13.4L1.1 11.0L1.0 7.2L0 5.8'],stroke:[['M1.2 6.4L2.6 8.8L2.6 11.6',[1.6,1.4,.2]],['M1.8 6.0L4.4 7.4L5.4 9.8',[1.4,1.3,.2]]]});
const lotR=poly('M0 15.8L1.8 12.6L4.0 13.4L3.8 10.6L6.6 11.6L6.0 7.6L8.6 6.4L8.6 4.8L0 3.8');
const flam=V.shape({scale:.01,res:700,stroke:[['M-.4 -52.4L-1.5 -49.6L-.9 -46.4',[1.3,1.2,.1]],['M.2 -52.6L.2 -48.8L.9 -44.4',[1.5,1.2,.1]],['M.8 -52.2L2.0 -50.0L1.9 -47.6',[1.1,1.0,.1]]]}),kl=V.shape({scale:.01,res:700,fill:['M-1.6 -37.6L1.6 -37.6L3.6 -46.4L3.6 -51.6L0 -55.4L-3.6 -51.6L-3.6 -46.4Z']});
const mini=V.shape({scale:.01,res:500,pad:.02,sym:true,fillM:['M0 1.0L.6 .4L.3 0L.8 -.8L0 -2.2'],stroke:[['M.3 .4L1.5 1.4L1.3 2.6',[.3,.3,.15]],['M.4 .2L2.0 .6L2.4 1.6',[.3,.3,.15]],['M.4 -.1L1.9 -.5L2.2 -1.8',[.3,.3,.15]],['M.4 -.4L1.2 -1.4L1.2 -2.8',[.3,.3,.15]]]});
const hoop=vs({stroke:[['M0 70.3L1.6 71.2L5.6 72.0L10.4 74.2L20 75.0',[.8,.7,.6,.6,.6]],['M0 72.0L1.5 72.6L2.7 74.2L2.0 76.4',[1.3,1.3,1.0,.15]]]}),jew=vs({fillM:['M0 71.2L1.4 70.2L.9 68.4L0 66.8']});
A('stone_monkey','Stone Monkey Suit',"Marvel's Spider-Man 2 (2023)",45,810,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);const gold=e=>{c.shape(e-.0036,INK);c.shape(e,G)};
 const honeycomb=(u,v,cl)=>c.shape(I(Math.hypot(rep(u,.0135)-.0067,rep(v+(Math.floor(u/.0135)&1)*.006,.012)-.006)-.0024,cl),'#5f6579');
 if(kpf(c)){const f=kv(c);c.shape(-1,BL);c.drawWeb(-1,{w:.0033,color:N,...K0});if(f){const e=hoop(c.fu,y);gold(e);const j=jew(c.fu,y);c.shape(j-.0032,INK);c.shape(j,R);c.line(j+.0035,.0022,GH)}else gold(ring(y,.752-.02,.0032));c.shape(-kin(c),RD,{line:.005})}
 if(z==='torso'){const u=px(c);let d=f?-middleOf(u,y):(.115-y);c.shape(d,R);
  // blue slants
  const q=f?y+.62*(u-.07):y-.62*u;for(const h of f?[.415,.355,.292,.232,.172]:[.36,.29,.22,.15])c.shape(I(Math.abs(q-h-(f?.22*Math.max(0,u-.12):0))-.0068,I(d+.010,(f?.060:.012)-u)),LI,{line:.0040});
  if(f){honeycomb(c.cu,y,-d+.006);hemLine(c,d,.0060,G);gold(I(sp(c.cu,y),-1))}else{c.line(I(ax,-1),.0045,LI)}
  // belt with lotus, golden V
  const g=I(y-.118,.052-.30*Math.max(0,.085-(f?ax:9))-y);if(f||1){const s=ring(y,.078,.034),vv=f?.35*Math.max(0,.09-ax):0;const bt=I(y-.112,.046-vv-y);c.shape(bt-.018,INK);c.shape(I(y-.115,.030-vv-y),BL,{line:.004});c.shape(bt,RD,{line:.0048});c.line(I(Math.abs(y-.079+vv*.5),bt),.0032,'#d8434a');hemLine(c,I(Math.abs(y-.026+vv),-1),.0062,G);}
  if(f){const l=lotR(c.cu,y);c.shape(l,RD,{line:.0045});c.shape(I(lot(c.cu,y),l+.004),'#ff7468',{line:.0026})}
  if(y<.0)honeycomb(ax,y,y-.004)}
 if(z==='arm'){const a=AA(c),s=c.arm*.045;c.shape(-1,BL);ink(c);
  {const p=.062,i=Math.round((ax-.33)/p),o=(i&1)*.5,k=.0471,j=Math.round(s/k-o);const e=mini((s-(j+o)*k)*.95,(ax-.33-i*p)*-.95);c.shape(I(e,I(.27-ax,ax-.462)),'#8f9ae0')}
  c.shape(I(ax-.268+.55*Math.max(0,a-.045),a-.105),R,{line:.0055});c.line(I(Math.abs(Math.hypot(ax-.236,s-.012)-.017),I(ax-.262,a-.09)),.0045,INK);c.shape(Math.hypot(ax-.236,s-.012)-.0055,INK);
  const br=I(.462-ax,ax-.575);c.shape(br,R,{line:.0050});for(const q of[.490,.518,.546])c.shape(I(ring(ax,q+.10*(a-.05),.0050),br),LI,{line:.0036});
  c.shape(I(.578-ax,ax-.592),BL,{line:.004});c.shape(I(.592+.16*Math.max(0,a-.09)-ax,ax-.675),G,{line:.0050});c.shape(I(ring(ax,.632,.024),Math.abs(s-.01)-.0050),GH);c.line(I(Math.abs(ax-.612-.3*a),-1),.0036,'#7c5310');if(ax>.675)c.shape(-1,'#b51a24')}
 if(z[0]==='f'){c.shape(-1,'#b51a24');ink(c);c.line(ring(FI(c),.034,0),.0032)}
 if(z==='arm'&&ax>.69){const s=c.arm*.045;c.line(I(Math.abs(Math.abs(s)-.010-.3*(ax-.70)),-1),.0036,G)}
 if(z==='leg'){const a=LA(c),b=VB(c),w=atFront(c),u=a*.066;honeycomb(u,y,-.60-y);
  // red area at the front and outside, angled blue stripes
  const p=I(I(b-.030-.045*ss((-.02-y)/.10)+.035*ss((-.26-y)/.16),-b-.112),I(y-.010+.55*Math.max(0,b+.02),-.475-y));c.shape(p,R,{line:.0050});for(const q of[-.115,-.205,-.295])c.shape(I(Math.abs(y-q+1.05*Math.abs(b+.020))-.0072,p+.004),LI,{line:.0042});
  const k=kl(b+.008,y);c.shape(k,RD,{line:.0055});c.line(k+.0075,.0032,'#d8434a');const fl=flam(b+.008,y);gold(I(fl,k+.004));
  const ft=y+.665-.055*Math.max(0,w);c.shape(ft,BL,{line:.004});if(ft<0){ink(c);c.drawWeb(ft,{w:.0033,color:N,...GROB,legRing:.052})}c.shape(I(ft-.012,-ft-.010),FURRY,{line:.004});
  const sh=y+1.055+.0*w-.45*Math.max(0,.0-c.z)*0-.05*ss((c.z-.03)/.10);c.shape(sh,G,{line:.0055});c.shape(I(sh+.014,Math.abs(c.ax-.205)-.006,.06-c.z),GH);c.shape(y+1.103,'#6b4a12',{line:.003})}
 eyes(c,{frame:.0125,frameCol:INK,inset:.0085,ring:.0100,ringCol:R,col:'#e2b23cw',shade:'#a06a14w'})})}

/* ---------- Aurantia ---------- */
{const R='#cf222c',K=[82,86,98,.20],K2=[108,113,128,.30],G='#e6b32a',N='#6d0f18',L='#8b92a2';
const sp=vs({fillM:['M0 40.0L1.2 40.2L1.9 38.6L1.7 36.8L1.0 36.0L1.7 34.4L1.4 32.4L0 30.8'],stroke:[['M1.4 38.8L5.6 39.6L9.4 41.6L9.8 44.2',[.9,1.0,1.1,.15]],['M1.6 38.0L8.8 37.8L13.6 40.6',[.9,1.2,.15]],['M1.6 37.0L6.4 34.6L14.6 33.6',[.8,1.2,.3]],['M1.2 36.2L4.2 31.6L4.0 25.6L2.4 18.6',[.8,1.0,.9,.12]]],
 fill:['M15.4 34.2L8.8 32.2L8.0 25.0L3.9 12.6L5.7 12.6L10.0 24.6L11.2 30.6Z','M-15.4 34.2L-8.8 32.2L-8.0 25.0L-3.9 12.6L-5.7 12.6L-10.0 24.6L-11.2 30.6Z']});
const areaField=poly('M0 48.2L11.6 47.6L14.2 43L14.0 37.6L11.4 33.6L9.2 30.6L8.4 24.6L4.6 12.0L0 10.4'),li=lin(['M15.6 29.6L11.0 24L8.4 16.4L8.6 8.6','M17.4 24.4L14.0 19.4L13.0 13'],[.75,.85,.85,.7]);
const rf=poly('M0 70L30 70L30 43L16.6 43.4L14.6 37.4L9.4 35.2L4.8 28.6L0 24.4'),sb=vs({fillM:['M0 41.6L1.3 41.4L2.0 39.4L1.4 37.4L2.4 36.0L0 34.2'],stroke:[['M1.6 40.4L6.0 42.2L9.4 45.0',[1.0,1.2,.2]],['M1.8 39.2L8.6 39.4L14.2 42.6',[1.0,1.3,.2]],['M1.8 38.0L7.4 36.6L12.6 31.4L12.0 26.6',[1.0,1.3,1.1,.2]],['M1.6 36.6L5.6 33.0L7.2 26.4L5.0 21.0',[1.0,1.2,1.0,.2]],['M0 35.6L3.2 33.4L3.4 28.0L0 21.6',[.9,.9,.9,.9]]]});
const mouthPart=poly('M0 60.8L1.8 60.6L5.4 57.6L5.2 53.4L3.4 50L0 46');
A('aurantia','Aurantia Suit',"Marvel's Spider-Man 2 (2023)",45,820,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);const gold=e=>{c.shape(e-.0038,INK);c.shape(e,G)},NW={w:.0024,color:N};
 const mus=(u,v,cl)=>c.shape(I(rep(u+v,.011)-.0019,rep(u-v,.011)-.0019,cl),'#697080');
 if(kpf(c)){const f=kv(c),u=Math.abs(c.fu);c.shape(I(kin(c),-1),R);c.drawWeb(kin(c),{w:.0024,color:N,...K0});
  const s=f?I(.098+.10*Math.max(0,y-.66)-u,ring(y,.655,.070)):I(I(.052-ax,y-.725+.0*c.z),-1);const sd=f?s:I(.050-ax+.3*Math.max(0,y-.68),y-.715);c.shape(sd,K,{line:.0046});if(!f)c.shape(I(y-.600,ax-.06),K,{line:.0046});
  if(f){for(const q of[.012,.046])c.line(I(Math.abs(u-q-.34*Math.max(0,y-.665)),.660-y),.0050,'#2a2c33');const m=mouthPart(c.fu,y);c.shape(m,K2,{line:.0052});c.line(I(Math.abs(u-.018-.12*(.60-y)),m+.004),.0036);c.line(I(Math.abs(u-.036+.05*(.58-y)),I(m+.004,y-.572)),.0032,L);c.shape(I(u-.0016,m+.010),L)}
  c.line(I(Math.abs(kin(c)),-1),.005)}
 if(z==='torso'){const u=px(c);let d=f?areaField(u,y):rf(u,y);
  const tr=I(ring(u,.105,.032),.478-y);if(f)c.shape(tr,R,{line:.005});
  c.shape(d,R);c.drawWeb(d,{...NW,...FERN});c.line(d,.0055);if(f){for(const q of[.285,.235,.185,.135])c.line(I(Math.abs(y-q-.30*Math.abs(c.cu)),I(d+.005,Math.abs(c.cu)-.052)),.0042,'#4a0a12');c.line(I(ax,I(d,y-.30)),.0036,'#4a0a12')}
  if(f){mus(um(c),y,I(.150-um(c),ring(y,.20,.045)));const l=li(u,y);c.shape(l-.0035,INK);c.shape(l,R);c.line(I(Math.abs(u-.163+.2*(.35-y)),ring(y,.33,.09)),.0045,L);for(const q of[.27,.235])c.shape(I(Math.hypot(u-.128-.10*(q-.23),y-q)-.0052),G,{line:.003});gold(sp(c.cu,y))}
  else{gold(sb(c.bu,y));mus(c.bu,y,I(d+.012,y-.21,.115-y));c.line(I(Math.abs(Math.abs(c.bu)-.060-.12*Math.max(0,y-.12)),I(.012-d,I(.105-y,y-.30))),.0040,L)}
  const v=f?.55*Math.max(0,.080-ax):0,b=I(y-.102+(f?.25*Math.max(0,.07-ax):0),.044-v-y);c.shape(b-.010,K2,{line:.0045});c.shape(b,R,{line:.0045});if(b<0)c.line(I(Math.abs(y-.072+v*.6),.03-um(c)),.0034,'#ff7a70');
  if(um(c)>.110&&(f||um(c)<.24)){c.shape(I(ring(y,.082,.026),Math.abs(um(c)-.170)-.046),K2,{line:.005});c.line(I(rep(um(c)-.006,.031),ring(y,.082,.024),Math.abs(um(c)-.170)-.044),.004);c.line(I(Math.abs(y-.092),Math.abs(um(c)-.170)-.044),.0032,L)}}
 if(z==='arm'){const a=AA(c),s=c.arm*.045;let q=(f?9:9);
  const sch=Math.hypot((ax-.236)/.058,s/.082)*.06-.06;gold(I(sch-.016,Math.min(-1,0)+I(.215+.0*s-ax,-9)));c.shape(sch,R,{line:.0050});if(sch<0)c.drawWeb(sch,{...NW,...FERN});c.line(I(Math.abs(sch-.022),ax-.40),.0042,L);
  const e=Math.hypot((ax-.405)/.072,(s-.070)/.040)*.045-.045;if(f||s>.02){c.shape(e-.0065,INK);c.shape(e-.0038,R);c.shape(e+.0045,K2,{line:.0035});mus(ax,s,e+.010)}
  mus(ax,s,I(.47-ax,ax-.60,.02-Math.abs(s+.07)));
  const st=I(Math.abs(s-.004)-.008-.022*ss((ax-.47)/.12),I(.455-ax,ax-.615));c.shape(st,R,{line:.0048});c.line(I(Math.abs(Math.abs(s-.004)-.052),I(.47-ax,ax-.60)),.0036,L);
  gold(I(.603-ax,ax-.677));c.line(I(ring(ax,.640,.026),-1),.0034,'#7d5a12');const kn=Math.hypot(ax-.640,Math.abs(Math.abs(c.arm)-2.6)*.045)-.017;c.shape(kn,INK);c.line(kn+.004,.003,G);c.shape(kn+.010,R)
  if(ax>.677)c.shape(-1,c.ny<.1?R:'#33363fi')}
 if(z[0]==='f'){const p=c.ny*.03-.004;c.fill('#33363fi');c.shape(p,R,{line:.0034});c.drawWeb(p,{w:.0022,color:N});if(p>0)c.line(ring(FI(c),.034,0),.0034,L)}
 if(z==='leg'){const a=LA(c),b=a*.066,w=atFront(c),vb=VB(c);mus(b,y,I(y+.03,-.33-y,Math.abs(vb-.030)-.040));
  const pl=I(b-.050+.030*ss((-.18-y)/.16),-b-.070);c.shape(I(pl,I(y-.03,-.40-y)),K2,{line:.0050});c.line(I(Math.abs(pl+.010),I(y-.0,-.36-y)),.0034,L);
  const rl=I(Math.abs(vb+.028-.022*ss((-.05-y)/.15)+.014*ss((-.22-y)/.08)),I(y+.045,-.285-y));c.line(rl,.0110,INK);c.line(rl,.0062,R);
  const rs=I(Math.abs(b+.040+.02*Math.sin(y*9))-.0135+.010*ss((-.30-y)/.12),I(y-.03,-.43-y));c.shape(rs,R,{line:.0048});
  c.shape(I(Math.abs(vb-.018+.20*(y+.33))-.034*ss((-.255-y)/.11),-.415-y),K2,{line:.0050});
  const kn=Math.hypot(vb/.040,(y+.478)/.064)*.046-.046;c.shape(kn-.0085,INK);c.shape(kn-.0055,R);c.shape(kn+.0045,K2,{line:.004});c.shape(I(Math.abs(vb+.010)-.004,ring(y,-.470,.032)),L);c.shape(I(Math.abs(vb)-.020+.25*(-.545-y),ring(y,-.558,.0095)),G,{line:.0042});
  c.line(I(Math.abs(Math.abs(vb-.004)-.030-.010*Math.sin((y+.6)*12)),I(y+.585,-.745-y)),.0042,L);mus(b,y,I(y+.60,-.74-y,Math.abs(vb-.004)-.022));
  const bo=y+.775-.10*(1-Math.min(1,Math.abs(vb)/.05))-.12*ss((Math.abs(a+1.0)<1.0?(1-Math.abs(a+.6)):0));gold(I(bo-.0105,b-.030));c.shape(bo,R,{line:.0048});c.drawWeb(bo,{w:.0022,color:N,...FERN});c.line(I(Math.abs(bo+.030),Math.abs(vb)-.030),.0055,'#4a0a12');
  const so=y+1.050-.10*Math.max(0,c.z-.05)-(c.z<.02?.0:0);c.shape(I(so,-1),'#33363fi',{line:.0050});c.shape(I(.105-c.z,y+1.02),'#33363fi',{line:.0050});c.line(I(Math.abs(y+.965+.35*(c.z-.03)),bo),.0042,'#4a0a12')}
 eyes(c,{frame:.0105,frameCol:'#1d1f25',inset:.0110,ring:.0036,ringCol:G+'w',col:'#4a4f5a',shade:'#23262d'});
 if(c.eye){const e=F.lens(c.fu,y)+.013;c.shape(I(e,Math.abs(y-.665+.5*(Math.abs(c.fu)-.085))-.0050),'#b9c3d2w')}})}

/* ---------- 25th Century ---------- */
{const PZ=poly('M0 47.0L9.0 47.4L16.4 44.6L15.6 35.0L13.4 29.6L7.0 27.0L0 25.4'),PH=poly('M0 48.4L9.0 48.0L16.4 44.6L15.6 35.0L13.0 28.4L6.0 26.0L0 26.0'),PL1=lin(['M0 46L0 41.6','M6.6 47.2L8.4 42.8L15.8 41.6','M7.8 27.2L9.4 31.2L15.4 33.6','M0 31.2L0 25.6'],[.05,.05]),PL2=lin(['M0 44.6L16 43.4','M0 29.4L14 30.6'],[.05,.05]),NI=V.shape({sym:true,scale:.01,res:900,stroke:[['M11.0 45.6L11.05 45.6',[1.1,1.1]],['M14.4 43.6L14.45 43.6',[1.1,1.1]],['M13.8 32.0L13.85 32.0',[1.1,1.1]],['M10.6 29.6L10.65 29.6',[1.1,1.1]],['M3.4 27.2L3.45 27.2',[1.1,1.1]]]}),SPF=vs({fillM:['M0 41.0L2.6 37.4L2.2 34.6L0 30.6'],stroke:[['M3.0 38.4L7.0 39.6L9.2 43.6',[.6,.8,.5]],['M3.0 36.6L8.6 36.6L14.6 38.6',[.6,.8,.5]],['M2.8 35.0L7.4 33.0L10.4 29.8',[.6,.8,.5]]]}),SPR=vs({stroke:[['M3.4 37.5L8.6 38.1L14.8 40.4',[.5,.6,.4]],['M3.0 35.8L8.4 34.8L13.4 33.4',[.5,.6,.4]],['M2.0 33.4L5.0 30.6L5.6 28.0',[.6,.8,.5]]]}),SPB=vs({fillM:['M0 40.0L2.0 37.0L0 31.4'],stroke:[['M2.4 37.8L6.4 39.4L9.0 42.8',[.6,.8,.5]],['M2.4 36.4L7.6 36.4L12.6 38.2',[.6,.8,.5]],['M2.2 35.0L6.4 32.6L8.6 28.8',[.6,.8,.5]]]});
const R='#c41f2b',K=[66,69,80,.18],GR='#8c93a1',GD='#5d6371',BR=[104,62,58,.22],C='#8df2ecw',CD='#1d5a60',N='#2a0a0e',L='#7f8695';
A('century_25','25th Century Suit',"Marvel's Spider-Man 2 (2023)",50,830,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);const glow=(e)=>{c.shape(e-.0065,INK);c.shape(e-.0030,CD);c.shape(e,C)},NW={w:.0034,color:N};
 if(kpf(c)){const f=kv(c),u=Math.abs(c.fu);
  c.shape(kin(c),R);c.drawWeb(kin(c),{w:.0036,color:N});
  if(f||y>.74){const g=f?I(I(.618-.55*Math.max(0,.055-u)-.16*Math.max(0,u-.06)-y,u-.140),-1):ax-.06;const g2=f?g:9;c.shape(g2,'#6d7b8c',{line:.0052});
   if(f){c.line(I(Math.abs(u-.018-.75*Math.max(0,y-.700)),I(.664-y,u-.09)),.0046,'#2b323d');c.shape(I(Math.hypot((u)/.026,(y-.735)/.018)*.02-.02,g2),'#dce8f0w');c.line(I(Math.abs(F.lens(c.fu,y)-.022),g2+.004),.0048,'#2b323d')}}
  if(f){const rim=Math.hypot(u/.118,(y-.640)/.128)*.12-.12;c.shape(I(-rim-.001,-c.z+.09),'#a9b1bd',{line:.0055})}
  const k=-kin(c);c.shape(k,K,{line:.005});c.line(I(rep(y,.014),k+.004),.0040,L)}
 if(z==='torso'){const u=um(c);
  // below the armour: belly
  const m=f?u-.050-.10*Math.max(0,y-.16):Math.abs(c.bu)-.022;c.shape(I(m,y-.30),BR,{line:.0048});
  for(const q of[.205,.170,.135,.112]){const e=I(Math.abs(y-q-.018*Math.cos(u*22))-.0046,-(m-.024));c.shape(e-.0030,INK);c.shape(e,R)}
  c.line(I(rep(y-.017,.034),-(m-.020),y-.26),.0034,L);{const w=px(c),pl=f?PZ(w,y):PH(w,y);c.shape(pl,'#8b92a0',{line:.0060});c.line(I(Math.abs(pl+.013),-1),.0032,'#596070');const A1=f?PL1(w,y):PL2(w,y);c.line(I(A1,pl+.004),.0044,'#3d434f');c.shape(I(NI(w,y),pl+.004),'#d3d9e2',{line:.0028});const sp=f?SPF(c.cu,y):SPB(c.bu,y);if(f){c.shape(SPR(c.cu,y)-.0036,INK);c.shape(SPR(c.cu,y),R)}glow(sp)}
  glow(I(Math.abs(m-.014)-.0058,I(y-.27,.095-y)));for(const q of[.215,.130])c.shape(I(Math.abs(m-.014)-.0125,ring(y,q,.0095)),GR,{line:.0040});
  c.shape(ring(y,.062,.022),GD,{line:.005})}
 if(hos(c)&&y<.05){const h=hx(c);// hip pads
  const v=f?y+.075-1.0*Math.max(0,h-.028)*1.02:y+.07-.55*h;c.shape(I(y-.045,-1),BR);ink(c);if(f)for(const q of[.0,.0165,.033,.0495]){const e=I(Math.abs(v+q-.012)-.0066,I(.024-h,y-.042));c.shape(e-.0035,INK);c.shape(e,'#4c5160');c.line(I(Math.abs(v+q-.0145),e+.003),.0024,L)}
  else c.line(I(Math.abs(y+.045-.2*h),-1),.0048,INK)}
 if(z==='leg'){const a=LA(c),b=a*.066,w=atFront(c),vb=VB(c);if(y>-.40){if(y<-.0&&!(f&&y>-.09)){c.shape(-1,y<-.09||!f?BR:null)}
   c.line(I(Math.abs(vb+.006+.05*Math.sin(y*8)*.2),I(y+.12,-.40-y)),.0040,'#2c1614');c.line(I(Math.abs(vb-.052),I(y+.12,-.40-y)),.0040,'#2c1614');c.line(I(Math.abs(b+.052),I(y+.02,-.40-y)),.0044,'#2c1614');
   glow(I(Math.abs(b+.004)-.0066,I(y+.115,-.345-y)));for(const q of[-.135,-.235])c.shape(I(Math.abs(b+.004)-.0125,ring(y,q,.0075)),GD,{line:.0038})}
  // knee
  if(y<-.385){const kp=I(Math.abs(vb)-.060,ring(y,-.462,.070));const r1=I(.405+.10*Math.abs(vb)*0+y,0);c.shape(y+.40,K);ink(c);c.line(I(rep(y,.0145),kp*-1+.004,-.590-y),.0042,L);
   c.shape(I(kp,-1),R,{line:.0058});c.shape(I(Math.abs(vb)-.052,ring(y+.10*Math.abs(vb),-.455,.034)),'#4c5160',{line:.0055});c.shape(I(Math.abs(vb)-.010,ring(y,-.432,.0085)),GR,{line:.0036});c.line(I(Math.abs(y+.508-.35*Math.abs(vb)),kp+.004),.0036,'#ff7a78');
   // shin
   const sh=I(Math.abs(vb+.004)-.050+.10*Math.max(0,-.78-y),ring(y,-.752,.168));
   const seg=I(rep(y+.008,.042),I(y+.585,-.925-y));c.line(seg,.0062,INK);c.line(I(Math.abs(rep(y+.008,.042)-.0062),I(y+.585,-.925-y)),.0026,L);for(const g of[1])glow(I(rep(y-.013,.042)-.0024,Math.abs(Math.abs(LA(c)-1.38)*.060-.098)-.0105,I(y+.60,-.91-y)));
   c.shape(sh,R,{line:.0062});c.line(I(Math.abs(sh+.009),-1),.0030,'#7a1019');const nx=Math.abs(vb+.004)-.040,ny=ring(Math.abs(y+.752),.153,0);c.shape(Math.hypot(nx,ny)-.0050,GR,{line:.0030});c.shape(I(Math.abs(vb+.022)-.0045,ring(y,-.752,.12)),'#f0626a');
   // boots
   const bo=y+.955-.02*w;c.shape(bo,'#3a3d47i',{line:.0055});c.shape(I(bo+.012,Math.abs(vb)-.042,-c.z+.045,-(y+1.055)),R,{line:.0048});for(const q of[-.985,-1.035]){const e=I(ring(y+.25*(c.z-.05),q,.0095),bo+.01);c.shape(e,q<-1?'#4c5160':R,{line:.0045});c.shape(I(e+.002,Math.abs(b-.040)-.009),GR,{line:.0032})}
   c.line(y+1.078,.0052,C);c.shape(y+1.088,'#23252c',{line:.0045});c.shape(I(.150-c.z,y+1.03),'#4c5160',{line:.0045})}}
 if(z==='arm'){const a=c.arm*.045,q=Math.abs(a+.012)-.074+.018*ss((ax-.40)/.08);c.shape(q,R);c.drawWeb(q,{...NW,arm:12});c.line(q,.0055);
  c.line(I(rep(ax+.4*Math.abs(Math.abs(a)-.14),.020),-q+.008,.40-ax),.0046,L);
  glow(I(Math.abs(a+.034)-.0052,I(.30-ax,ax-.600)));for(const p of[.395,.50])c.shape(I(Math.abs(a+.034)-.0115,ring(ax,p,.0075)),GD,{line:.0036});
  const g=ring(ax,.645,.030);c.shape(g,GD,{line:.0058});c.line(I(Math.abs(ax-.632),g),.0040,INK);c.line(I(Math.abs(ax-.658),g),.0032,L);glow(I(Math.hypot(ax-.645,Math.abs(a)-.075)-.0072));
  if(ax>.677)c.shape(-1,'#3a3d47i')}
 if(hand(c)&&ax>.677){const t=-c.ny*.04+.012,h=I(t,-1);if(z[0]==='f')c.shape(-1,'#3a3d47i');c.shape(h,R,{line:.0040});c.drawWeb(h,{w:.0030,color:N});}
 eyes(c,{frame:.0120,frameCol:'#1b2028',inset:.0135,ring:.0040,ringCol:C,col:'#f4ffffw',shade:'#9febeaw'})})}

/* ---------- Fluro ---------- */
{const K=[64,67,78,.20],KM=[84,88,102,.28],NE='#e2f046w',ND='#5c6414';
const spf=vs({fillM:['M0 42.2L1.4 42.6L2.4 41.4L2.4 38.6L4.0 37.0L4.2 33.6L3.0 29.4L1.8 27.4L.9 23.4L0 21.6'],stroke:[['M1.8 40.6L5.0 41.4L7.6 44.4L6.6 48.6',[1.8,1.9,1.6,.3]],['M2.2 39.6L6.6 39.6L10.4 43.4L10.0 47.0',[1.6,1.9,1.6,.3]],['M3.0 37.8L9.0 36.0L13.6 38.6',[1.6,2.0,.3]],['M3.4 36.0L8.0 32.6L14.0 33.0',[1.5,2.0,.3]],['M3.2 34.6L6.0 29.6L6.4 20.4L4.6 11.4',[1.4,1.9,1.7,.3]],['M4.6 33.2L8.6 27.4L9.0 18.4L7.0 7.6',[1.0,1.8,1.6,.3]]]});
const spb=vs({fillM:['M0 41.6L1.4 41.4L2.2 39.4L1.6 37.4L2.8 35.6L2.4 31.4L0 24.4'],stroke:[['M1.6 40.0L6.0 43.4L9.4 47.6',[1.6,1.9,.3]],['M1.8 38.8L8.0 39.4L14.0 43.0',[1.6,1.9,.3]],['M2.2 36.0L8.4 34.4L12.4 27.0',[1.6,1.9,.3]],['M2.2 33.8L5.8 29.6L7.4 20.6L6.4 12.4',[1.5,1.8,1.6,.3]]]});
const vl=lin(['M5.4 52.0L10.2 45.6L16.4 45.8L28.0 46.4','M10.2 45.6L12.6 40.4L17.2 36.0','M16.4 45.8L15.4 41.8L12.6 40.4','M12.6 40.4L15.0 35.4L13.6 28.6L15.2 34.6L17.4 33.6','M13.6 28.6L11.0 21.4L11.6 14.4L13.8 6.4','M0 17.4L5.2 17.8'],[.62,.62]),hl=lin(['M5.0 52.0L9.4 46.0L16.6 45.8L28 46.4','M9.4 46.0L6.0 43.0L0 41.8','M15.6 33L11.6 25.6L10.6 16.8L13.4 6.4','M0 14.4L4.6 15.6L10.6 16.8'],[.62,.62]);
const hu=lin(['M0 3.8L3.6 3.0L7.2 -.8L8.4 -5.4L9.4 -14L12.4 -23.4L15.0 -26.6','M0 9.0L5.4 8.4L9.8 6.0L13.0 7.2L20 7.0','M9.8 6.0L7.6 1.6L7.2 -.8'],[.64,.64]);
A('fluro','Fluro Suit',"Marvel's Spider-Man 2 (2024)",40,840,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c);const n=(e,cl=-1)=>{e=I(e,cl);c.shape(e-.0034,ND);c.shape(e,NE)},ln=(d,cl=-1,w=.0033)=>n(Math.abs(d)-w,cl);
 const wab=(u,v,cl)=>{if(cl>.004)return;const j=Math.round(v/.0075),o=(j&1)*.5,i=Math.round(u/.0088-o);c.shape(I(Math.hypot(u-(i+o)*.0088,v-j*.0075)-.0026,cl),'#1a1b21')};
 if(kpf(c)){c.shape(-1,'#3a3d47i');c.line(I(rep(y,.013),-kin(c)+.003,.02-c.z+9*0),.003,'#7a8090')}
 if(z==='torso'){const u=px(c);const tg=(.55-Math.abs(c.nz))*.05;n((f?vl:hl)(u,y),tg);const e=(f?spf:spb)(f?c.cu:c.bu,y);c.shape(e,KM);n(Math.abs(e)-.0030,tg);wab(um(c),y,I(.158-um(c),um(c)-.232,ring(y,.22,.10)))}
 if(hos(c)&&y<.13&&y>-.30&&f)n(hu(hx(c),y));if(hos(c)&&!f&&y<.13)ln(y-.062-.10*Math.max(0,.10-ax),y-.12);
 if(z==='arm'){const a=AA(c),s=c.arm*.045;wab(s,ax,I(ax-.282+.10*a,.19-ax));ln(ax-.290+.10*a);n((f?vl:hl)(ax,y),I(ax-.285,(.40-Math.abs(c.nz))*.05));
  const k=s-(-.055+.115*ss((ax-.40)/.13));ln(k,I(.40-ax,ax-.605));const k2=s+.075-.05*ss((ax-.52)/.10);ln(k2,I(.43-ax,ax-.605));ln(ax-.610-.0*a);wab(s,ax,I(-k+.006,k2*-1+.006<-9?9:-k+.006,.42-ax,ax-.60));ln(ax-.672);
  if(ax>.676){c.line(I(ring(Math.abs(s),.030,0),-1),.003,'#7a8090')}}
 if(hand(c)&&ax>.70){const t=c.nz*0+Math.abs(c.ny)-.30;if(z[0]==='f'){ln(ring(FI(c),.032,0),.10-c.ny,.0024)}else ln(ax-.728+.012*Math.cos(c.arm*3),-c.ny*.1,.0028)}
 if(z==='leg'){const a=LA(c),b=a*.066,w=atFront(c),vb=VB(c);
  // thigh outside: long loop, knee and calf
  ln(b+.030-.055*ss((-.10-y)/.22),I(y-.02,-.330-y));if(!f||b<0)ln(b+.085-.035*ss((-.10-y)/.22),I(y+.03,-.335-y));
  ln(y+.335-.060*Math.sin(a+.35));const kk=y+.565-.055*Math.cos((a-1.30)*1.0)-.012*Math.cos((a-1.30)*3);ln(kk);
  ln(vb+.048-.030*Math.sin((-.36-y)*14),I(y+.360,-.515-y));ln(vb-.050-.018*Math.sin((-.36-y)*14),I(y+.345,-.525-y));wab(b,y,I(Math.abs(Math.abs(vb)-.10)-.028,ring(y,-.45,.06)));
  ln(b-.012-.042*ss((-.60-y)/.24),I(y+.535,-.865-y));ln(b+.058-.030*ss((-.60-y)/.24),I(y+.60,-.865-y));ln(y+.865+.050*Math.cos(a-1.38));
  c.shape(y+.900,'#33363fi');c.line(I(Math.abs(y+.965+.45*(c.z-.03)),-1),.0036,'#7a8090');ln(y+1.045-.18*Math.max(0,c.z-.02),.020-c.z);c.shape(y+1.092,'#1f2127',{line:.004});ln(c.z-.135,y+1.03)}
 if(c.eye)c.fill('#16171c');else eyes(c,{frame:.004,frameCol:'#16171c',inset:0,col:'#16171c'})})}

/* ---------- MARVEL Tokon: Fighting Souls ---------- */
{const R='#e0262e',B=[62,104,226,.20],BD=[34,48,112,.12],Kk='#25262f',N='#7c0f1a',W='#dde1e9',WL='#8d95a8',Y='#f4dc2ew';
const sp=vs({fillM:['M0 38.6L1.0 38.4L1.5 37.0L1.1 36.0L2.8 33.4L2.4 30.6L0 26.6'],stroke:[['M1.0 38.0L2.4 39.8L2.2 42.4',[.7,.8,.15]],['M1.2 37.4L4.6 39.8L5.2 43.6L7.6 47.6',[.9,1.2,1.3,.9]],['M1.4 36.8L6.4 37.6L8.4 41.2L11.6 44.6',[1.0,1.4,1.4,1.0]],['M1.6 36.0L6.8 35.0L9.4 28.4L7.0 20.4L7.4 12.6',[1.0,1.5,1.5,1.3,1.0]],['M1.6 35.2L4.6 32.6L6.2 26.6L4.2 19.0L4.6 8.4',[1.0,1.4,1.4,1.2,.9]],['M1.8 32.0L3.4 26.4L2.0 18.6L2.2 4.4',[.6,1.1,1.0,.8]]]});
const areaField=poly('M0 80L7.6 80L7.8 50L11.8 45.4L12.6 40.6L10.8 34L9.6 26L9.8 14L9.0 8.4L0 .4'),bs=vs({fillM:['M0 40.6L2.8 40.6L4.4 37.4L4.4 33.6L2.6 30.4L0 30.4'],stroke:[['M2.4 39.6L4.4 43.0L3.0 45.4',[1.5,1.4,.9]],['M3.6 38.0L7.4 40.6L10.2 39.6',[1.4,1.4,.9]],['M4.0 35.0L7.6 33.8L10.0 35.0',[1.4,1.4,.9]],['M3.4 32.0L6.2 28.8L5.2 26.0',[1.4,1.4,.9]]]});
A('tokon','MARVEL Tokon: Fighting Souls Suit','MARVEL Tokon: Fighting Souls (2026)',45,850,c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(B);ink(c);const NW={w:.0026,color:N,...GROB},kl=(d,w,cl=-1)=>c.line(I(Math.abs(d),cl),w,Kk);
 if(kpf(c)){const k=kin(c);c.shape(-1,R);c.drawWeb(-1,{w:.0030,color:N,...K0});if(!kv(c)){c.shape(y-.575,B,{line:.0065,lineColor:Kk})}else{c.shape(I(-k+.004,.052-ax),B,{line:.0065,lineColor:Kk});c.shape(I(-k+.012,ring(ax,.050,.0045),y-.535),Y)}c.line(I(Math.abs(k),c.z<.02?9:-1),.0045);
  if(kv(c)){c.shape(I(Math.hypot((c.fu-.052)/.012,(y-.735)/.018)*.013-.013,-1),'#ff6d7a')}}
 if(z==='torso'){const u=px(c);if(f){const d=areaField(u,y);kl(u-.150+.25*(y-.2),.0042,I(y-.30,.06-y));c.shape(d,R);c.drawWeb(d,NW);c.line(d-.004,.0125,Kk);const e=sp(c.cu,y);c.shape(I(e,d-.003),Kk);
   kl(y-.030-.55*ax+.02,.0045,.09-ax)}
  else{kl(y-.445+.10*Math.max(0,ax-.02),.0105);c.shape(I(y-.44,ax-.115+.12*(.44-y),.10-y),BD);const e=bs(c.bu,y);c.shape(e-.0040,INK);c.shape(e,R);const b=ring(y,.070,.021);c.shape(b,R,{line:.0050});c.drawWeb(b,NW);kl(Math.abs(c.bu)-.105+.10*(.44-y),.0044,I(y-.44,.095-y))}}
 if(z==='arm'){const a=AA(c),s=c.arm*.045;let d=.205-.42*Math.max(0,a-.045)-ax;d=I(d,ax-.665);
  c.shape(d,R);c.drawWeb(d,{...NW,arm:10});c.line(d,.0060,Kk);
  // white area inside the upper arm, blue frame
  const p=I(Math.abs(s-.082)-.034+.30*Math.max(0,Math.abs(ax-.345)-.040),ring(ax,.345,.072));c.shape(p-.0110,B,{line:.0045});c.shape(p,W,{line:.0040});c.drawWeb(p,{w:.0018,color:WL,...GROB});
  kl(ax-.292-.18*a,.0085,p*-1-.0+.011);kl(ax-.438+.25*Math.abs(s-.02),.0095,-1);
  const q=I(Math.abs(s-.072)-.036+.022*ss((.50-ax)/.05),I(.462-ax,ax-.600));c.shape(q-.006,Kk);c.shape(q,B,{line:.003});
  // web shooter: white cuff
  const m=ring(ax,.638,.033);c.shape(m,W,{line:.0060});c.line(I(Math.abs(ax-.638),m),.0085,INK);c.line(I(Math.abs(ax-.638),Math.abs(rep(s,.047)-.0235)-.018),.0042,Y);c.line(I(rep(s+.012,.047),m),.0036,WL);if(ax>.671){c.shape(-1,B);ink(c)}}
 if(hand(c)&&ax>.671){if(z[0]==='f'){const n=FI(c);c.shape(-1,B);c.shape(.018-n,R,{line:.0060,lineColor:Kk});c.drawWeb(.018-n,{w:.0024,color:N});c.shape(I(Math.abs(n-.004)-.0105,.35-c.ny),W,{line:.0036})}else kl(ax-.700,.0040,c.ny)}
 if(z==='leg'){const a=LA(c),b=a*.066,w=atFront(c),vb=VB(c);
  // darker inside, angular black bands
  const inn=.030+.085*ss((-.13-y)/.22)-vb*(vb>0?1:1)+(vb>.15?.0:0);c.shape(I(inn,y+.062-.62*ax),BD);kl(I(inn,y+.062-.62*ax),.0044,-.36-y);
  const wf=I(Math.abs(b+.038)-.036+.35*Math.max(0,-.095-y),I(y-.030,-.175-y));c.shape(wf,W,{line:.0055});c.drawWeb(wf,{w:.0018,color:WL,...GROB});
  kl(b-.012-.050*ss((-.16-y)/.16),.0044,I(y-.02,-.325-y));
  const kb=y+.345+.95*Math.abs(vb-.002)-.055;kl(kb,.0165,I(Math.abs(vb-.002)-.066,-1));c.line(I(Math.abs(kb-.0045),Math.abs(vb)-.062),.003,'#565a6b');
  kl(y+.505-.02*w,.0042,I(-w,-1));c.shape(I(Math.hypot(vb/.022,(y+.470)/.030)*.024-.024,-1),'#6f9bff');
  const bo=y+.655-.030*w*w-.012*Math.cos(a*4);c.shape(bo-.0145,Kk);c.shape(bo,R,{line:.003});c.drawWeb(bo,{w:.0028,color:N,leg:10,legRing:.052});c.shape(I(Math.abs(Math.abs(a+1.57)*.06)-.013+.4*Math.max(0,-bo-.012),bo+.002),Y,{line:.0045});
  // shoes: white sole, heel and rims, yellow toe cap
  const so=y+1.066-.055*ss((.045-c.z)/.05)-.25*Math.max(0,Math.abs(ax-.200-.12*c.z)-.028);c.shape(so,W,{line:.0058});c.line(I(Math.abs(y+1.092),-1),.0044,INK);c.line(I(rep(c.z+.01,.046),so+.003),.0036,WL);c.shape(I(.142-c.z,Math.abs(ax-.200-.12*c.z)-.022,-(y+1.085)),Y,{line:.0048})}
 if(!c.eye&&closeup(c)){const g=F.lens(Math.abs(c.fu)-.003,y-.012)-.010;if(y>.60&&Math.abs(c.fu)>.012)c.shape(g,'#1c1c24')}
 eyes(c,{frame:.0070,frameCol:'#1c1c24',inset:.0075,col:'#eef0f6w',shade:'#b7bccfw'})})}
module.exports=S;
