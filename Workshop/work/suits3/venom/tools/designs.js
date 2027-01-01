'use strict';const USM_ROOT=require('../../../../root.js');
// The real symbiotes of the wish list, painted on the figure. d(q) -> [r,g,b,a]; a = share of black comic shadows (0 full, .5 soft, .82 bright, 1 none). q: p (canonical), n, c (curvature), part, arm/leg params.
const fr=x=>x-Math.floor(x),hs=(x,y,z,k)=>fr(Math.sin(x*127.1+y*311.7+z*74.7+k*53.3)*43758.5453);
const sm=(a,b,x)=>{if(a>b)return 1-sm(b,a,x);x=Math.max(0,Math.min(1,(x-a)/(b-a)));return x*x*(3-2*x);},mix=(a,b,t)=>[a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t,a[2]+(b[2]-a[2])*t];
const hex=s=>[1,3,5].map(i=>parseInt(s.slice(i,i+2),16));
function ns(x,y,z){const X=Math.floor(x),Y=Math.floor(y),Z=Math.floor(z),s=t=>t*t*(3-2*t),u=s(x-X),v=s(y-Y),w=s(z-Z);let r=0;for(let i=0;i<8;i++){const a=i&1,b=i>>1&1,c=i>>2;r+=hs(X+a,Y+b,Z+c,1)*(a?u:1-u)*(b?v:1-v)*(c?w:1-w);}return r*2-1;}
const fb=(x,y,z)=>ns(x,y,z)*.65+ns(x*2.1+5,y*2.1,z*2.1)*.35;
function vor(x,y,z){const X=Math.floor(x),Y=Math.floor(y),Z=Math.floor(z);let f1=9,f2=9,id=0;for(let i=-1;i<2;i++)for(let j=-1;j<2;j++)for(let k=-1;k<2;k++){const a=X+i,b=Y+j,c=Z+k,d=Math.hypot(a+hs(a,b,c,2)-x,b+hs(a,b,c,3)-y,c+hs(a,b,c,4)-z);if(d<f1){f2=f1;f1=d;id=hs(a,b,c,5);}else if(d<f2)f2=d;}return [f2-f1,id,f1];}
// cell edges with even width on the surface: edge value divided by its slope along the skin
function crack(q,f){const h=.004,t=Math.abs(q.ny)<.8?[q.nz,0,-q.nx*q.sx]:[0,q.nz,-q.ny],l=Math.hypot(...t)||1,a=t.map(v=>v/l),n=[q.nx*q.sx,q.ny,q.nz],b=[n[1]*a[2]-n[2]*a[1],n[2]*a[0]-n[0]*a[2],n[0]*a[1]-n[1]*a[0]];const e=f(q.x,q.y,q.z),g=Math.hypot(f(q.x+a[0]*h,q.y+a[1]*h,q.z+a[2]*h)[0]-e[0],f(q.x+b[0]*h,q.y+b[1]*h,q.z+b[2]*h)[0]-e[0])/h;return [e[0]/Math.max(g,1.2),e[1]];}
// canonical coordinates: pelvis y=0, neck y=1, foot sole about -1.5; J = joints of the figure
function canon(F){const J=F.J,H=J.NECK[1],nk=J.NECK,sh=J['R UPPERARM'],hd=J['R HAND'],th=J['R THIGH'],kn=J['R CALF'],ft=J['R FOOT'];const seg=(p,a,b)=>{const d=[0,1,2].map(i=>b[i]-a[i]),l=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];return ((p[0]-a[0])*d[0]+(p[1]-a[1])*d[1]+(p[2]-a[2])*d[2])/l;};
 const eb=J['R FOREARM'];
 return (P,o,part)=>{const x=P[o],y=P[o+1],z=P[o+2],ax=Math.abs(x),p=[ax,y,z];const m=Math.hypot(P[o+3],P[o+4],P[o+5])||1;
  const q={x:x/H,ax:ax/H,y:y/H,z:z/H,nx:P[o+3]/m*(x<0?-1:1),ny:P[o+4]/m,nz:P[o+5]/m,c:P[o+6],part,sx:x<0?-1:1,arm:-1,leg:-1,ang:0,head:part==='eye'||part==='mouth'||(y>F.C.headY&&ax<F.C.headX&&z>-.02*F.C.k)||(F.fig==='carnage'?y>.42&&z>.13&&ax<.12&&y>.42+.0*z&&(z>.165||y>.5):y>1.0&&z>.27&&ax<.25)};
  if(ax>sh[0]*.98&&y>F.C.armY){const t=seg(p,sh,hd);q.arm=t;q.ang=Math.atan2(y-(sh[1]+(hd[1]-sh[1])*Math.min(1,t)),z-(sh[2]+(hd[2]-sh[2])*Math.min(1,t)));}
  else if(y<th[1]-.02*H){const up=y>kn[1],a=up?th:kn,b=up?kn:ft,t=seg(p,a,b);q.leg=(up?0:1)+t;const s=Math.max(0,t);q.ang=Math.atan2(ax-(a[0]+(b[0]-a[0])*s),z-(a[2]+(b[2]-a[2])*s));}
  q.hx=ax/H;const ve=F.fig==='venom';q.u=Math.atan2(ax,z-(ve?.22:.12))*(ve?.182:.162);q.fz=z-(ve?.12:.05);q.ta=Math.atan2(ax,z-(ve?-.03:-.03));q.H=H;q.hy=(y-J.HEAD[1])/H;q.hz=(z-J.HEAD[2])/H;return q;};}

const Vk=require((USM_ROOT+'work/suitart/kernel/vec.js')),Z=require((USM_ROOT+'work/suitart/kernel/badges.js'));
const rgb=(s,a=.5)=>[...hex(s),a];
const INK=rgb('#0b0b10',.5),BLK=rgb('#343b52',0),WHITE=rgb('#e6e9ee',1),CLAW=rgb('#dfe3e8',.8);
const em=(z,s,y)=>Vk.shape({...Z[z],sym:true,scale:s,at:[0,y],res:900});
const half=(fill,scale=.01)=>Vk.shape({sym:true,scale,res:700,fill});
// Colour with the underside in the shadow tone and an ink stroke in the deep folds
const fin=(q,c,sh,o={})=>{const n=fb(q.x*9,q.y*9,q.z*9);let r=sh&&q.ny*.55+q.nz*.12-n*.12<-.3?[...mix(c,sh,.75),c[3]]:c;if(q.c>(o.ink||.085)+n*.04)r=INK;return r;};
// Rim with running tongues: L>0 inside. tip(a,n): length of the tongue 0..1 at the angle a
const tip=(a,n,k=0,p=1.7)=>{const v=a*n/6.283+k,i=Math.floor(v),x=Math.abs(v-i-.5)*2,w=.35+.65*hs(((i%n)+n)%n,k,3,7);return w*Math.pow(1-x,p);};
// black streaks: contour lines of a warped noise, the width varies
const swirl=(q,s,w,st=1,off=0)=>{const f=(x,y,z)=>{const a=fb(x*2.3+off,y*2.3,z*2.3)*1.1,b=fb(x*2.3+7+off,y*2.3,z*2.3+3)*1.1;return [Math.abs(ns(x*s+a,y*s*st+b+off,z*s+a))];};const k=fb(q.x*4+2+off,q.y*4,q.z*4+1);return crack(q,f)[0]<w*Math.max(.12,.75+1.5*k);};
const blot=(q,s,off=0)=>fb(q.x*s+off,q.y*s*.7,q.z*s+off);
// Eyes: distance shape over the curve u and the height hy
const EYEONE={
 venom:half(['M1.6 4.6L3.4 9.2L7.2 13.4L12.0 16.6L17.0 18.6L22.6 19.2L19.8 16.6L23.4 15.4L19.6 13.8L22.0 11.6L17.6 11.0L18.0 8.6L13.8 8.6L12.6 6.4L9.6 7.0L7.6 4.8L5.4 5.6L3.4 4.0Z']),
 calmOne:half(['M1.6 5.0Q4 11.5 10 15.4Q15.6 18.6 21.4 18.2Q21 12.6 16.4 9.0Q10 5.0 1.6 5.0Z']),
 agent:half(['M1.4 5.4L4.2 10.6L9.6 15.6L17 19.0L23.6 19.4L21.2 14.4L16.4 9.8L9.6 6.8Z']),
 slitCut:half(['M1.8 6.0L6.6 9.8L12.6 13.4L20.6 16.6L17.6 12.6L18.4 10.6L12.8 9.0L7.8 6.2L4.6 5.0Z']),
 film:half(['M2.2 6.0L5.0 9.6L9.6 12.8L14.2 15.6L21.6 19.0L19.0 15.4L22.6 14.8L18.2 12.8L20.0 10.4L15.2 10.4L13.0 7.8L10.4 8.4L7.6 5.4L5.2 6.4Z']),
 carnage:half(['M1.6 6.6L4.2 12.4L8.0 17.0L12.6 21.0L18.6 24.6L17.4 20.8L21.4 20.2L18.0 17.4L20.2 14.8L15.6 14.2L15.4 11.2L11.6 11.4L9.2 8.0L6.6 8.8L4.4 5.8Z']),
 goblinOne:half(['M2.2 6.4L5.4 11.6L10.4 14.8L18.6 18.6L16.4 14.2L17.6 11.8L12.4 10.6L8.6 7.4L5.2 5.4Z'])};
const ON=q=>(q.part==='eye'||q.head)&&q.fz>0&&q.part!=='claw';
/* o: base, shade, eyeOne (eye), eyeColour (its colour), rimLine (rim), throatPart (throat), toothOne (tooth), clawOne (claw), face(q,c), paint(q,c), emblem */
const D={};
const suit=(fig,id,name,ini,o)=>D[fig+'/'+id]={fig,id,name,ini,d:q=>{const sk=o.eyeOne||(fig==='venom'?EYEONE.venom:EYEONE.carnage);
 if(q.part==='mouth')return q.tooth?rgb(o.toothOne||'#efe8d2',.8):rgb(o.throatPart||(fig==='venom'?'#8c1a26':'#16060a'),.5);
 if(q.part==='claw')return o.clawOne||CLAW;
 let e=9;if(ON(q))e=sk(q.u,q.hy);
 if(q.part==='eye'&&fig==='venom'){const c=e<0?(o.eyeColour||WHITE):INK;return [c[0],c[1],c[2],e<(o.rimLine===undefined?.006:o.rimLine)?1:0];}
 if(e<0)return o.eyeColour||WHITE;if(e<(o.rimLine===undefined?.009:o.rimLine))return INK;
 if(q.part==='eye')q.c=-1;
 let c=o.colourOf?o.colourOf(q):o.base;if(fig==='carnage'&&ON(q))c=[c[0],c[1],c[2],Math.max(c[3],.5)];c=fin(q,c,o.shade&&(typeof o.shade==='function'?o.shade(q):o.shade),o);
 if(o.paint)c=o.paint(q,c);return c;},toothOne:o.toothOne,throatPart:o.throatPart||(fig==='venom'?'#8c1a26':'#16060a')};
// Symbol on chest and back, runs around the side
const mark=(q,c,front,back,col,halo,w=.008)=>{if(q.head||q.leg>=0||q.arm>.3)return c;const e=(q.nz>-.05?front:back)(q.ax,q.y);return e<0?col:e<w?halo:c;};
const handfleck=q=>q.arm>.90&&q.arm<1.04&&q.ny>.45;
/* ===== VENOM ===== */
{const f=em('black',.0225,.665),b=em('black',.0225,.67);
suit('venom','classic1988','Classic Venom',[15,200,'23252F','Amazing Spider-Man 300 (1988)'],{base:BLK,shade:hex('#1c2030'),paint:(q,c)=>{if(handfleck(q))return WHITE;return mark(q,c,f,b,WHITE,INK);}});
suit('venom','lethal','Lethal Protector',[20,205,'2C3F8C','Venom: Lethal Protector 1 (1993)'],{base:rgb('#3c59b4',.15),shade:hex('#1b2450'),rimLine:.012,throatPart:'#a01828',paint:(q,c)=>{if(handfleck(q))return WHITE;
  if(!q.head&&c!==INK&&swirl(q,3.0,.0042,.6))c=INK; // ink strokes of the comic book
  return mark(q,c,f,b,WHITE,INK,.014);}});}
{const f=em('anti',.0235,.665),b=em('anti',.022,.68),W=rgb('#d5d9e0',.82),K=rgb('#15161c',.5);
suit('venom','antivenom','Anti-Venom',[30,210,'E9EBEE','Amazing Spider-Man 569 (2008)'],{base:W,shade:hex('#9aa3b6'),eyeOne:EYEONE.slitCut,eyeColour:rgb('#ee3b28',1),rimLine:.004,throatPart:'#c8501c',clawOne:rgb('#1c1e26',.5),
 paint:(q,c)=>{if(q.head&&q.fz>-.02){const L=.168+.05*tip(q.u*9,9,2)-.55*Math.max(0,q.u-.13)-q.hy;return L>0?K:c;} // black face with a jagged rim
  if(handfleck(q))return K;
  if(q.arm>.2){const L=q.arm-(1.06-.22*tip(q.ang,8,1));if(L>0)return K;}
  if(q.leg>1.2){const L=q.leg-(2.02-.35*tip(q.ang,7,4));if(L>0)return K;}
  return mark(q,c,f,b,K,K);}});}
suit('venom','riot','Riot',[20,220,'8D949F','Lethal Protector 4 (1993)'],{base:rgb('#8390a6',.27),shade:hex('#4a5468'),ink:.06,clawOne:rgb('#5a6478',.4)});
{const f=em('advanced',.034,.66),b=em('advanced',.034,.69),G=rgb('#8791a3',.5),D1=rgb('#535b6c',.36),L=rgb('#0b0b10',.5);
suit('venom','agent','Agent Venom',[35,230,'2A2C33','Venom 1 (2011)'],{base:BLK,shade:hex('#171a24'),eyeOne:EYEONE.agent,throatPart:'#0a0a0e',toothOne:'#17181e',clawOne:rgb('#2a2d36',.3),
 paint:(q,c)=>{const v=q.nz>0;
  if(q.leg<0&&q.arm<0&&!q.head){if(Math.abs(q.y-.05)<.045){const x=fr(q.ta*2.6);if(Math.abs(q.y-.05)>.038||x<.07)return L;return x>.55?G:D1;} // Belt with pouches
   const k=.90+.05*Math.abs(q.x)-q.y;if(k<0&&k>-.012)return L;if(k<0)c=D1;
   const r=Math.abs(q.ta-1.57)*.2-.05;if(q.y>.12&&q.y<.62&&r<0){const s=fr(q.y*13+Math.abs(q.ta-1.57)*.9);return s<.12?L:D1;}}
  if(q.arm>.02&&q.arm<.26){const s=fr(q.arm*15+.35*Math.cos(q.ang));return s<.13?L:D1;} // shoulder pieces
  if(q.arm>.60&&q.arm<.96){const s=fr((q.arm-.60)*14);if(q.arm<.612||s<.14)return L;return Math.abs(Math.sin(q.ang))>.8?G:D1;}
  if(q.leg>=0){if(q.leg>.30&&q.leg<.36||q.leg>.52&&q.leg<.57)return Math.abs(q.leg-(q.leg<.45?.33:.545))>.022?L:G;const kn=Math.hypot(q.ang/1.5,(q.leg-1)/.2)-.75;if(kn<0)return kn>-.09?L:G;if(q.leg>1.35){const s=fr(q.leg*7);if(q.leg<1.365||s<.12)return L;return D1;}
   const s=Math.abs(Math.abs(q.ang)-1.9)-.07;if(q.leg<.9&&s<0)return WHITE;}
  return mark(q,c,f,b,WHITE,INK);}});}
{const g=half(['M0 80L2.6 82L3.8 78L3.0 73L4.6 70L9 76L14 88L19 99L25 102L23.6 95L18 84L13 72L21 75L29 83L36 90L48 92L48 84L38 81L30 74L22 67L13.6 65L20 60L28 60L36 66L46 68L46 61L38 58L29 52L19 53L11 58L15 48L22 40L30 36L38 30L36 25L28 30L19 35L11 43L6.4 53L5.0 44L5.4 34L3.4 22L0 8Z']);
suit('venom','space_knight','Venom: Space Knight',[35,240,'2B3760','Venom: Space Knight 1 (2015)'],{base:rgb('#38456e',0),shade:hex('#1b2138'),eyeOne:EYEONE.agent,rimLine:.010,throatPart:'#0a0a0e',toothOne:'#1b2030',clawOne:rgb('#2c3450',.3),
 paint:(q,c)=>{if(q.arm>.12){const L=I3(q.arm,.34,.40),M=I3(q.arm,.46,.51),k=Math.sin(q.ang+.3)*.06;const d=Math.max(Math.abs(q.arm+k-.36)-.045,-Math.sin(q.ang)-.1);const d2=Math.max(Math.abs(q.arm+k-.52)-.03,-Math.sin(q.ang)-.1);const m=Math.min(d,d2);if(m<0)return WHITE;if(m<.014)return INK;
    const h=Math.max(Math.abs(q.arm-.86)-.10*(1-.5*Math.abs(q.ang-1.57)),Math.abs(q.ang-1.57)-1.1);if(h<0)return WHITE;if(h<.012)return INK;}
  if(q.leg>1.2){const L=q.leg-(1.42+.30*Math.pow(Math.abs(q.ang)/3.14,2)),w=Math.abs(L)-.045;if(w<0)return WHITE;if(w<.012)return INK;}
  return mark(q,c,g,g,WHITE,INK);}});}
function I3(){return 0;}
{const f=em('symb',.0235,.70),b=em('symb',.0235,.70),R=rgb('#d2222c',.9);
suit('venom','king_in_black','King in Black',[45,250,'2A2A32','Venom 1 (2021)'],{base:rgb('#353743',0),shade:hex('#1a1a24'),rimLine:.010,throatPart:'#7a1020',clawOne:rgb('#c9ccd4',.8),
 paint:(q,c)=>{if(q.arm>.45&&q.arm<1.0){const s=Math.abs(q.ang-1.57+.25*Math.sin(q.arm*20))*.09-.012*Math.sin((q.arm-.45)/.55*3.14);if(s<0)return R;if(s<.007)return INK;}
  if(q.leg>.1&&q.leg<1.7){const s=Math.abs(q.ang-1.4+.2*Math.sin(q.leg*7))*.11-.011*Math.sin((q.leg-.1)/1.6*3.14);if(s<0)return R;if(s<.007)return INK;}
  return mark(q,c,f,b,R,INK);}});}
suit('venom','film2018','Film Venom',[30,260,'1E2026','Venom (2018)'],{base:rgb('#31343d',0),shade:hex('#14161c'),eyeOne:EYEONE.film,rimLine:.012,throatPart:'#7a1420',clawOne:rgb('#4a4e58',.4),
 paint:(q,c)=>{if(q.head||c===INK)return c;const hot=(q.arm>=0?.9-Math.abs(q.arm-.5)*.5:q.leg>=0?.12:q.y>.40?1.15:.45),v=fb(q.x*2.2+3,q.y*2.2,q.z*2.2);const e=crack(q,(x,y,z)=>{const w=fb(x*4,y*4,z*4)*.55;return vor(x*4.6+w,y*4.0+w,z*4.6);})[0];return v>.42-hot*.55&&e<.0045+.005*Math.max(0,v)?rgb('#9aa3b2',.7):c;}});
/* ===== shared symbiotes: painted the same on every figure ===== */
const bothOf=(id,name,ini,mk)=>{for(const fig of ['venom','carnage']){const ve=fig==='venom';suit(fig,id,name,[ini[0],(ve?200:300)+ini[1],ini[2],ini[3]],mk(ve));}};
{const RED=rgb('#cc2a2e',.34),NA=rgb('#36426a',.08);
bothOf('toxin','Toxin',[30,70,'2A3252','Venom/Carnage 4 (2004)'],ve=>{const L=q=>q.head?1:q.leg>=0?-1:q.arm>=0?.40+.34*tip(q.ang,7,2)-q.arm:q.y-(.34-.34*tip(q.ta*q.sx,13,3)+(q.nz<0?.10:0)); // red tongues run into the dark
 return{colourOf:q=>L(q)>0?RED:NA,shade:q=>L(q)>0?hex('#6e1018'):hex('#141a30'),eyeColour:rgb('#ece6cf',1),rimLine:.012,throatPart:ve?'#2c4a1c':'#14060a',clawOne:rgb('#3a4568',.3),
 paint:(q,c)=>{const l=L(q);if(Math.abs(l)<.011)return INK;if(l>0&&!q.head&&c!==INK&&swirl(q,ve?3.2:4.0,.0075,.55))return INK;return c;}};});}
{const Y=rgb('#e6b82a',.45),R=rgb('#c0282e',.34);
bothOf('scream','Scream',[25,80,'B8262C','Lethal Protector 4 (1993)'],ve=>{const hairPart=q=>q.nz<-.05&&q.arm<0&&q.leg<0&&!q.head?q.y-(.62-.62*tip(q.ta*q.sx,11,1,1.2)):-1; // hair lies painted on the back
 const rot=q=>q.head?1:q.arm>=0?q.arm-(.74-.40*tip(q.ang,6,2)):q.leg>=0?q.leg-(1.52-.75*tip(q.ang,6,5)):hairPart(q);
 return{colourOf:q=>rot(q)>0?R:Y,shade:q=>rot(q)>0?hex('#5e1016'):hex('#a8701c'),rimLine:.014,throatPart:ve?'#7a1420':'#14060a',clawOne:rgb('#8c1a20',.3),
 paint:(q,c)=>{const l=rot(q);if(Math.abs(l)<.014)return INK;if(c===INK)return c;if(l>0){if(!q.head&&(q.arm>.9||q.leg>1.85))return INK;if(hairPart(q)>0&&Math.abs(fr(q.ta*q.sx*7+.5*Math.sin(q.y*9))-.5)<.10)return INK;if(hairPart(q)>0&&Math.abs(fr(q.ta*q.sx*3.5+.25*Math.sin(q.y*9))-.5)<.12)return Y;return c;}
  const b=blot(q,ve?4.2:5.0,3);if(b>.40)return R;if(b>.34)return INK;return c;}};});}
{const O=rgb('#e0932a',.42);
bothOf('phage','Phage',[25,90,'D98A26','Lethal Protector 4 (1993)'],ve=>({base:O,shade:hex('#8c4c12'),rimLine:.016,throatPart:ve?'#7a1420':'#14060a',clawOne:rgb('#1c1a1e',.3),
 paint:(q,c)=>{if(c===INK)return c;const w=.5*fb(q.x*6,q.y*6,q.z*6);let s=9; // tiger stripes, pointed towards the middle
  if(q.head){if(q.part!=='eye'&&q.hy>.05){const a=Math.abs(fr(q.hy*11+q.hx*3+w*.4)-.5);s=a*.09-.030*sm(.05,.16,q.u);}}
  else if(q.arm>=0)s=Math.abs(fr(q.arm*8+.35*Math.cos(q.ang)+w*.5)-.5)*.10-.020*sm(-.5,1,Math.sin(q.ang*1.0+.4))-(q.arm>.88?.05:0);
  else if(q.leg>=0)s=Math.abs(fr(q.leg*4.6+.3*Math.cos(q.ang*2)+w*.5)-.5)*.13-.024*sm(.2,1.4,Math.abs(q.ang))-(q.leg>1.92?.07:0);
  else{const m=q.nz>0?q.ax:q.ax+.05;s=Math.abs(fr(q.y*8-m*1.6+w*.6)-.5)*.11-.021*sm(.02,.26,m);if(q.nz>0&&q.y<.92)s=Math.min(s,q.ax-.012-.012*Math.abs(w)*2);}
  return s<0?INK:c;}}));}
{const G=rgb('#3f8a45',.24),H=rgb('#86cf55',.45);
bothOf('lasher','Lasher',[25,100,'3F8A45','Lethal Protector 4 (1993)'],ve=>{const L=q=>q.head?(q.hy>.03&&q.u<.10+.03*tip(q.hy*30,8,1)&&q.hz>0?.05:-.2):q.leg>=0?-.2:q.arm>=0?.10+.16*tip(q.ang,6,2)-q.arm:q.nz>.05?.20+.09*tip(q.y*9,7,4,1.2)-q.ax*(ve?.62:.95)-.24*(1-sm(-.08,.40,q.y)):-.2;
 return{colourOf:q=>L(q)>0?H:G,shade:q=>L(q)>0?hex('#3f8a45'):hex('#143a22'),rimLine:.014,throatPart:ve?'#7a1420':'#14060a',clawOne:rgb('#1d3324',.3),
 paint:(q,c)=>{const l=L(q);if(Math.abs(l)<.009)return INK;if(c===INK)return c;if(l<0&&!q.head&&swirl(q,ve?2.8:3.6,.008,.45,5))return INK;return c;}};});}
{const P=rgb('#cc5cc4',.45),V=rgb('#6a3596',.22);
bothOf('agony','Agony',[25,110,'6A3596','Lethal Protector 4 (1993)'],ve=>{const L=q=>q.head?-.3:q.leg>=0?.42+.45*tip(q.ang,6,3)-q.leg-(Math.abs(q.ang)>1.9?.6:0):q.arm>=0?(q.arm<.5?-.1-q.arm:q.arm-(.62-.25*tip(q.ang,6,1))-(q.arm>.98?9:0)):q.nz>-.1?.24+.08*tip(q.y*9,7,2,1.2)-q.ax*.7-Math.max(0,q.y-.80)*1.5:-.3;
 return{colourOf:q=>L(q)>0?P:V,shade:q=>L(q)>0?hex('#7a2a86'):hex('#2a1248'),rimLine:.014,throatPart:ve?'#7a1420':'#14060a',clawOne:rgb('#2e1a44',.3),
 paint:(q,c)=>{const l=L(q);if(Math.abs(l)<.010)return INK;if(c===INK)return c;if(l<0&&!q.head&&swirl(q,ve?2.6:3.4,.007,.5,9))return INK;return c;}};});}
suit('carnage','riot','Riot',[20,375,'8D949F','Lethal Protector 4 (1993)'],{base:rgb('#8390a6',.27),shade:hex('#4a5468'),ink:.06,rimLine:.014});
/* ===== CARNAGE ===== */
const CR=rgb('#d02c2e',.36);
const blackTone=(q,o={})=>{if(q.head)return false;const h=q.arm>.55?(q.arm-.55)*.9:q.leg>1.3?(q.leg-1.3)*.55:0;if(blot(q,5.5,1)>.44-h)return true;return swirl(q,o.s||4.4,o.w||.013,o.st||.6)||swirl(q,(o.s||4.4)*1.7,(o.w||.011)*.5,.7,4);};
suit('carnage','classic1992','Classic Carnage',[15,300,'CF2A2C','Amazing Spider-Man 361 (1992)'],{base:CR,shade:hex('#7a1018'),rimLine:.016,paint:(q,c)=>c!==INK&&blackTone(q)?INK:c});
{const f=em('symb',.0175,.64),C=rgb('#ecdcae',1),M=rgb('#961e26',.30);
suit('carnage','darkcarnage','Dark Carnage',[35,310,'5E0F16','Absolute Carnage (2019)'],{base:M,shade:hex('#3a0a10'),rimLine:.016,eyeColour:rgb('#f0e2c4',1),
 paint:(q,c)=>{if(q.head&&q.fz>-.02){const x=q.x,y=(q.hy-.245)*1.1,r=Math.hypot(x,y),a=Math.atan2(y,x);if(r<.056)return Math.abs(fr(r/.020-a/6.283)-.5)<.24?WHITE:INK;}
  if(q.nz<-.15&&q.arm<0&&q.leg<0&&!q.head){const w=.022+.012*Math.abs(fr(q.y*11)-.5)*2;if(q.ax<w)return fr(q.y*11)<.80?C:INK;if(q.ax<w+.012)return INK;}
  const m=q.nz>0?mark(q,c,f,f,C,INK,.012):c;if(m!==c)return m;return c!==INK&&blackTone(q,{w:.016})?INK:c;}});}
{const O=rgb('#ffb02a',1);
suit('carnage','redgoblin','Red Goblin',[40,320,'C9282B','Amazing Spider-Man 799 (2018)'],{colourOf:q=>K1(q)>0?rgb('#2c2a34',0):CR,shade:q=>K1(q)>0?hex('#121016'):hex('#7a1018'),eyeOne:EYEONE.goblinOne,eyeColour:O,rimLine:.016,throatPart:'#d8641a',toothOne:'#f3e2b0',
 paint:(q,c)=>{const k=K1(q);if(Math.abs(k)<.010)return INK;if(c===INK)return c;if(k>0)return !q.head&&swirl(q,4.2,.0055,.7,2)?rgb('#d8342c',.8):c;if(q.head)return c;return blackTone(q,{w:.009,s:4.8})?INK:c;}});}
function K1(q){if(q.head)return q.fz>-.01?.205-.55*q.u+.035*tip(q.u*20,9,2)-q.hy:-.3;if(q.leg>=0)return q.leg<.7?-.1-q.leg*.2+.35*tip(q.ang,5,2)*(q.ang<0?1:.3)-.12:q.leg-(1.95-.3*tip(q.ang,6,1));if(q.arm>=0)return q.arm-(.92-.3*tip(q.ang,6,3));return q.nz>-.05?.25+.06*tip(q.y*9,7,1,1.2)-q.ax-Math.max(0,q.y-.86)*1.2-.27*(1-sm(-.06,.34,q.y)):-.3;}
suit('carnage','film2021','Film Carnage',[35,330,'8E1C24','Venom: Let There Be Carnage (2021)'],{base:rgb('#b4262e',.33),shade:hex('#4c0c14'),eyeOne:EYEONE.film,rimLine:.014,ink:.05,
 paint:(q,c)=>{if(c===INK)return c;if(q.head)return swirl(q,9,.004,.5,3)&&q.part!=='eye'?rgb('#4c0c14',.3):c; // tight sinews along the limbs
  const r=q.arm>=0?crack(q,(x,y,z)=>[Math.abs(fr((Math.atan2(y-.93,z+.1))*3.2+1.6*fb(x*5,y*3,z*3))-.5)])[0]:swirlD(q);const w=.006+.010*Math.max(0,fb(q.x*5,q.y*5,q.z*5)+.25);return r<w?rgb('#2a070c',.2):c;}});
function swirlD(q){return crack(q,(x,y,z)=>[Math.abs(fr(Math.atan2(Math.abs(x)-(q.leg>=0?.30:0),z+.05)*2.6*(1+.0*y)+1.9*fb(x*3,y*2.2,z*3)+y*.7)-.5)])[0];}
module.exports={D,canon,hex,ns,fb,sm,mix,crack,rgb,tip,EYEONE,hs,fr};
