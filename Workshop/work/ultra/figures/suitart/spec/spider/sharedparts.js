'use strict';
// Shared pieces of all costumes. Colours as in the original textures (spider red 206,52,49; blue 107,97,255).
const {V,U,I,sub}=require('../kernel/paint.js'),Z=require('../kernel/badges.js'),F=require('../kernel/basefigure_spider.js');
const RED='#ce3431',BLUE='#4a5fe0',INK='#0b0b0e',WHITE='#e2e6eaw';
const em=(n,s,y,o)=>V.shape(Object.assign({sym:true,scale:.01*s,at:[0,y],pad:.02},Z[n],o));
const sign=(c,d)=>{c.sg=d;c.sgB=c.z<=0;if(d<c.es)c.es=d;return d};// keep the distance to the spider symbol: it is raised as one piece
const front=(c,f)=>c.z>.0||c.y>.47&&c.z>-.02?sign(c,(c.signF||f)(c.cu,c.y)):9, back=(c,f)=>c.z<0?sign(c,(c.signB||f)(c.bu,c.y)):9;
const L=(...p)=>p;
// Eyes: inset makes the lens smaller, frame = black rim outside
// frame tip: from the point [x, y] straight to both sides of the round frame, touching it, so only the tip changes
const TIPS=new WeakMap();function tipOf(o,Fr){let q=TIPS.get(o.tip);if(q)return q;const[x,y]=o.tip,P=[];for(let i=0;i<=240;i++)for(let j=0;j<=240;j++){const u=x-.06+i*.0004,v=y-.075+j*.0004;if(u>.004&&Math.abs(Fr(u,v))<.0003)P.push([u,v])}const an=p=>{let a=Math.atan2(p[1]-y,p[0]-x);return a>0?a-2*Math.PI:a};if(!P.length)return()=>9;P.sort((a,b)=>an(a)-an(b));const a=P[0],b=P[P.length-1];if(o.tip[2]){/* third value: one single outline. The curve leaves the tip and joins the upper edge of the old frame smoothly after this share (0..1) of the way to the nose; from there on the old frame runs on */
const mx=.066+(o.move||[0])[0],my=.650,O=[],M=720;for(let i=0;i<M;i++){const w=i/M*2*Math.PI,cx=Math.cos(w),cy=Math.sin(w);let l=0,h=.09;for(let k=0;k<26;k++){const m=(l+h)/2;if(mx+cx*m<.002||Fr(mx+cx*m,my+cy*m)>0)h=m;else l=m}O.push(l)}
const sm=O.map((_,i)=>{let a=0;for(let k=-3;k<=3;k++)a+=O[(i+k+M)%M];return a/7}),pt=i=>{i=(i%M+M)%M;const w=i/M*2*Math.PI;return[mx+Math.cos(w)*sm[i],my+Math.sin(w)*sm[i]]};
const side=(i,p)=>{const a=pt(i-2),b=pt(i+2);return(b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0])};/* < 0 = the point is outside of the tangent */const wt=Math.round(Math.atan2(y-my,x-mx)/2/Math.PI*M);let lo=wt,up=wt;while(side(lo-1,[x,y])<0&&wt-lo<M/3)lo--;while(side(up+1,[x,y])<0&&up-wt<M/3)up++;
let N=up;for(let k=up;k<up+M/2;k++)if(pt(k)[0]<pt(N)[0])N=k;const j=Math.round(up+(N-up)*o.tip[2]),J=pt(j),t0=pt(j-3),t1=pt(j+3),tl=Math.hypot(t0[0]-t1[0],t0[1]-t1[1]),L=Math.hypot(J[0]-x,J[1]-y)*.5,K=[J[0]+(t0[0]-t1[0])/tl*L,J[1]+(t0[1]-t1[1])/tl*L],W=[[x,y]];
for(let k=1;k<=30;k++){const t=k/30;W.push([(1-t)*(1-t)*x+2*t*(1-t)*K[0]+t*t*J[0],(1-t)*(1-t)*y+2*t*(1-t)*K[1]+t*t*J[1]])}for(let k=j+1;k<=lo+M;k++)W.push(pt(k));if(process.env.TIPLOG)console.error('tip',o.tip,'touches',pt(lo),pt(up),'joins',J,'nose',pt(N));
q=V.shape({sym:true,pad:.02,res:1600,fill:['M'+W.map(p=>p.map(v=>v.toFixed(5)).join(' ')).join('L')+'Z']});TIPS.set(o.tip,q);return q}q=V.shape({sym:true,pad:.02,res:1600,fill:['M'+[[x,y],a,[.066+(o.move||[0])[0],.650],b].map(p=>p.map(v=>v.toFixed(5)).join(' ')).join('L')+'Z']});TIPS.set(o.tip,q);return q}
function eyes(c,o){if(c.noEyes)return;if(c.y<.56||c.z<.07&&c.ax<.05)return;if(c.lensSet)o={...o,...c.lensSet};if(o.tip)o={...o,frame0:o.frame||0};const L0=o.lens||F.lens,mv=o.move||[0,0],sc=o.scale||[1,1],tu=(o.turn||0)*Math.PI/180,cs=Math.cos(tu),sn=Math.sin(tu),LX=.066,LY=.650;/* place, size and tilt around the middle of the eye; move[0] > 0 = further apart, turn > 0 = outer corner up */const Lf=(u,y)=>{const a=Math.abs(u)-LX-mv[0],b=y-LY-mv[1],p=(a*cs+b*sn)/sc[0]+LX,q=(-a*sn+b*cs)/sc[1]+LY;return p<0?.05:L0(p,q)*Math.min(sc[0],sc[1])};const d=Lf(c.fu,c.y);if(o.frameTop)o={...o,frame:(o.frame||0)+o.frameTop*(t=>t*t*(3-2*t))(Math.max(0,Math.min(1,.12+((Math.abs(c.fu)-LX-mv[0])*.35+(c.y-LY-mv[1])*.94)/.055)))};{c.own=true;const e=d+(o.inset||0);if(e<c.ls)c.ls=e;let r=d-(o.frame||0);if(o.tip)r=(o.tip[2]?(a,b)=>b:Math.min)(r,tipOf(o,(u,y)=>{const a=o.frameTop||0,k=(t=>t*t*(3-2*t))(Math.max(0,Math.min(1,.12+((u-LX-mv[0])*.35+(y-LY-mv[1])*.94)/.055)));return Lf(u,y)-(o.frame0+a*k)})(c.fu,c.y));if(r<c.rs)c.rs=r;if(o.tip&&o.frame!==undefined)c.shape(r,o.frameCol||INK)}if(o.frame!==undefined&&!o.tip)c.shape(d-o.frame,o.frameCol||INK);const e=d+(o.inset||0);
 if(o.ring)c.shape(e-o.ring,o.ringCol);c.shape(e,o.col);if(o.shade){const q=Lf(Math.abs(c.fu)+.002,c.y+.011)+(o.inset||0);c.shape(I(e,-q),o.shade)}if(o.line)c.line(e,o.line,INK)}
// Ink lines of the muscles (chest, belly, ribs, back, legs, arms): brush strokes that run out
const T3=(a,b=.0008)=>[b,a,b],mf=V.shape({sym:true,res:1000,stroke:[['M.012 .338Q.050 .318 .092 .340Q.118 .356 .130 .385',T3(.0065)],['M0 .40L0 .335',[.0008,.004,.0008]],['M0 .30L0 .10',T3(.0045)],['M.006 .285Q.028 .276 .046 .290',T3(.0045)],['M.006 .230Q.026 .221 .044 .234',T3(.0045)],['M.006 .175Q.024 .167 .040 .180',T3(.004)],['M.054 .300Q.066 .240 .058 .180Q.056 .140 .066 .105',T3(.005)],['M.128 .318Q.104 .306 .088 .312',T3(.005)],['M.132 .288Q.106 .274 .086 .282',T3(.005)],['M.130 .258Q.106 .244 .084 .252',T3(.005)],['M.018 .478Q.060 .462 .115 .470',T3(.005)],['M.100 .085Q.066 .040 .030 -.02',T3(.006)]]});
const mb=V.shape({sym:true,res:1000,stroke:[['M0 .47Q.002 .30 0 .08',T3(.007)],['M.020 .425Q.060 .400 .066 .345Q.060 .310 .034 .300',T3(.006)],['M.075 .395Q.110 .380 .128 .345',T3(.006)],['M.030 .270Q.070 .240 .085 .180',T3(.005)],['M.024 .16Q.034 .120 .026 .085',T3(.005)]]});
const leg=V.shape({res:1000,stroke:[['M.055 -.06Q.075 -.20 .052 -.40',T3(.007)],['M.108 -.24Q.120 -.34 .098 -.45',T3(.006)],['M.070 -.455Q.094 -.475 .118 -.455',T3(.006)],['M.074 -.545Q.096 -.560 .114 -.540',T3(.006)],['M.112 -.58Q.126 -.72 .108 -.90',T3(.007)],['M.000 -.10Q.010 -.28 -.004 -.44',T3(.006)],['M-.052 -.60Q-.034 -.74 -.062 -.84',T3(.007)],['M-.100 -.62Q-.104 -.74 -.086 -.84',T3(.006)],['M-.050 -.07Q-.100 -.085 -.150 -.05',T3(.008)]]});
const armI=V.shape({res:900,stroke:[['M.205 .055Q.262 .034 .272 .004Q.262 -.034 .205 -.055',T3(.006)],['M.290 .050Q.350 .070 .405 .048',T3(.006)],['M.290 -.040Q.350 -.056 .410 -.036',T3(.006)],['M.440 .040Q.500 .052 .570 .030',T3(.006)],['M.445 -.036Q.510 -.044 .590 -.022',T3(.005)]]});
function ink(c,col=INK){const z=c.zone,y=c.y;let d=9;if(z==='torso'||z==='leg'&&y>-.03&&c.ax<.1)d=c.z>0?mf(c.pu,y):mb(c.pu,y);if(z==='leg'){const a=F.legA(c.ax,y,c.z);d=U(d,leg(a*.066,y))}else if(z==='arm')d=armI(c.ax,c.arm*.045);c.shape(d,col)}
// red area as on the classic costume: chest, belt, shoulders, stripes on the arms, boots
const panel=V.shape({sym:true,fillM:['M0 .7L.30 .7L.30 .475L.165 .468L.134 .43L.105 .36L.086 .28L.073 .20L.064 .125L.064 .114L.30 .114L.30 .062L.052 .062L.030 .02L.012 -.03L0 -.062'],res:900});
const backYoke=(c,y=.47)=>I(y-c.y,-(-c.z+.02))// upper back red
;
function classicRed(c,o={}){if(c.red)o={...o,...c.red};const ax=c.ax,y=c.y;const z=c.zone;
 if(z==='head')return -1;
 if(z==='arm'||z.startsWith('finger')){const r=.045,s=Math.abs(c.arm)*r-(o.arm||.040);return U(s,(o.glove||.47)-ax)}
 if(z==='torso'||y>-.1){let d=c.z>0||y>.485?panel(c.pu,y):9;if(c.z<=.005){const b=I(.062-y,y-.114);d=U(d,b,(o.yoke||.468)-y)}if(c.belt==='straight'&&y<.1)d=I(d,.062-y);if(c.belt==='v'&&y<.1)d=c.z>0?I(U(d,I(y-.114,.062-y)),(.062-.050*Math.max(0,1-c.ax/.085)-y)*.85):d;return d}
 return y-(o.boot===undefined?-.70:o.boot)}

const ss=t=>t<=0?0:t>=1?1:t*t*(3-2*t),mixd=(a,b,k)=>a+(b-a)*k;
// place across chest/back that turns into |x| at the shoulder without a jump: there the shapes of trunk and arm meet exactly
const px=c=>{const k=ss((c.ax-.115)/.04);return c.pu*(1-k)+c.ax*k};
const join=(c,torso,arm,w=.09)=>mixd(torso,arm,ss((c.ax-.165)/w));
const um=c=>Math.atan2(c.ax,c.z+.008)*.125;// around the trunk: 0 front, .196 side, .393 back
const hand=c=>c.zone.startsWith('finger')||c.zone==='arm'&&c.ax>.70, armz=c=>c.zone==='arm'||c.zone.startsWith('finger');
const lin=(pts,w,o)=>V.shape(Object.assign({sym:true,scale:.01,res:900,stroke:pts.map(p=>[p,w])},o));
// Symbol with a free rim in the base colour, so that it stands out from the web
const mark=(c,e,col,halo,w=.0065)=>{if(halo)c.shape(e-w,halo);c.shape(e,col)};
const poly=(p,o)=>V.shape(Object.assign({sym:true,scale:.01,res:900,fillM:[p]},o));
// film suits 2002-2007: angular lens, straight upper edge, pointed outer corner (Propstore photos of the worn suit)
const LENS_RAIMI=V.shape({sym:true,fill:[V.smooth('M.0165 .632L.030 .612L.052 .601L.076 .601L.096 .613L.108 .636L.1130 .664L.1130 .693L.088 .684L.060 .668L.034 .649Z',[0,7])]});
// for costumes that draw their eyes themselves: e = distance to the lens edge, r = to the outer edge of the rim
const OUTLINE={game:F.lens,raimi:null,mcu:V.shape({sym:true,fill:[V.smooth('M.026 .624L.040 .609L.060 .604L.082 .609L.100 .625L.109 .648L.111 .676L.086 .670L.058 .657L.037 .642Z',[0,7])]}),round:V.shape({sym:true,fill:[V.smooth('M.022 .640L.030 .612L.052 .597L.080 .598L.104 .616L.112 .644L.106 .672L.084 .684L.056 .676L.034 .660Z')]}),slit:V.shape({sym:true,fill:[V.smooth('M.018 .628L.046 .621L.078 .628L.104 .648L.116 .674L.088 .664L.054 .648Z',[0,4])]})};
const lensAt=(c,e,r)=>{c.own=true;if(e<c.ls)c.ls=e;if(r<c.rs)c.rs=r};
OUTLINE.raimi=LENS_RAIMI;
module.exports={OUTLINE,lensAt,LENS_RAIMI,V,U,I,sub,Z,F,RED,BLUE,INK,WHITE,em,front,back,eyes,ink,panel,classicRed,ss,mixd,px,join,um,hand,armz,lin,poly,mark};
