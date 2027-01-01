'use strict';
// Shared pieces of all costumes. Colours as in the original textures (spider red 206,52,49; blue 107,97,255).
const {V,U,I,sub}=require('./kernel/paint.js'),Z=require('./kernel/badges.js'),F=require('./kernel/basefigure_spider.js');
const RED='#ce3431',BLUE='#4a5fe0',INK='#0b0b0e',WHITE='#e2e6eaw';
const em=(n,s,y,o)=>V.shape(Object.assign({sym:true,scale:.01*s,at:[0,y],pad:.02},Z[n],o));
const front=(c,f)=>c.z>.0||c.y>.47&&c.z>-.02?f(c.cu,c.y):9, back=(c,f)=>c.z<0?f(c.bu,c.y):9;
const L=(...p)=>p;
// Eyes: inset makes the lens smaller, frame = black rim outside
function eyes(c,o){if(c.y<.56||c.z<.07&&c.ax<.05)return;const d=F.lens(c.fu,c.y);if(o.frame!==undefined)c.shape(d-o.frame,o.frameCol||INK);const e=d+(o.inset||0);
 if(o.ring)c.shape(e-o.ring,o.ringCol);c.shape(e,o.col);if(o.shade){const q=F.lens(Math.abs(c.fu)+.002,c.y+.011)+(o.inset||0);c.shape(I(e,-q),o.shade)}if(o.line)c.line(e,o.line,INK)}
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
function classicRed(c,o={}){const ax=c.ax,y=c.y;const z=c.zone;
 if(z==='head')return -1;
 if(z==='arm'||z.startsWith('finger')){const r=.045,s=Math.abs(c.arm)*r-(o.arm||.040);return U(s,(o.glove||.47)-ax)}
 if(z==='torso'||y>-.1){let d=c.z>0||y>.485?panel(c.pu,y):9;if(c.z<=.005){const b=I(.062-y,y-.114);d=U(d,b,(o.yoke||.468)-y)}return d}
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
module.exports={V,U,I,sub,Z,F,RED,BLUE,INK,WHITE,em,front,back,eyes,ink,panel,classicRed,ss,mixd,px,join,um,hand,armz,lin,poly,mark};
