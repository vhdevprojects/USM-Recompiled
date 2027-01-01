'use strict';
// Body coordinates of the Spider-Man figure (rest pose, arms to the sides, y up, +z front, left side = -x).
const V=require('./vec.js');
const lut=(t,y)=>{if(y>=t[0][0])return t[0];for(let i=1;i<t.length;i++)if(y>=t[i][0]){const a=t[i-1],b=t[i],k=(a[0]-y)/(a[0]-b[0]);return a.map((v,j)=>v+(b[j]-v)*k)}return t[t.length-1]};
// axis of the leg: y, x, z
const LEG=[[.02,.075,.0],[-.22,.10,.022],[-.46,.125,.02],[-.58,.145,-.02],[-.70,.165,-.045],[-.88,.185,-.035],[-1,.197,-.03]];
const TW=[[.53,.0125],[.47,.0185],[.42,.0225],[.36,.0245],[.20,.0235],[.12,.0225],[0,.025]],ss=t=>t<=0?0:t>=1?1:t*t*(3-2*t);// distance of the lines at the front
const TZ=[[.52,-.03],[.45,-.022],[.38,0],[.26,.012],[.14,.024],[.05,.014],[0,.002]];// middle of the trunk in z
const F1=[0,.614,.205],B1=[0,.38,-.06],D1=Math.hypot(.275,.265);const AX=[0,(B1[1]-F1[1])/D1,(B1[2]-F1[2])/D1],UP=[0,-AX[2],AX[1]];// UP at a right angle to the axis, upwards
const RING=.614;const FING=[[[.72,.37,-.01],[.76,.36,.02],[.81,.35,.03],[.85,.342,.045]],[[.80,.38,-.01],[.84,.38,0],[.86,.38,0],[.90,.365,.005]],[[.80,.39,-.04],[.84,.39,-.04],[.86,.38,-.04],[.91,.365,-.04]],[[.79,.39,-.06],[.83,.39,-.07],[.86,.38,-.07],[.905,.365,-.075]],[[.78,.38,-.08],[.81,.38,-.09],[.83,.38,-.10],[.87,.365,-.115]]];
const segd=(x,y,z,a,b)=>{const u=b[0]-a[0],v=b[1]-a[1],w=b[2]-a[2],l=u*u+v*v+w*w;let t=((x-a[0])*u+(y-a[1])*v+(z-a[2])*w)/l;const tt=t;t=t<0?0:t>1?1:t;return[Math.hypot(x-a[0]-t*u,y-a[1]-t*v,z-a[2]-t*w),tt,Math.sqrt(l)]};
const slut=(t,y)=>{const n=t.length;if(y>=t[0][0])return t[0];for(let i=1;i<n;i++)if(y>=t[i][0]){const a=t[i-1],b=t[i],p=t[Math.max(0,i-2)],q=t[Math.min(n-1,i+1)],h=b[0]-a[0],k=(y-a[0])/h,m0=i>1?(b[1]-p[1])/(b[0]-p[0])*h:0,m1=i<n-1?(q[1]-a[1])/(q[0]-a[0])*h:0;return[y,(1+2*k)*(1-k)*(1-k)*a[1]+k*(1-k)*(1-k)*m0+k*k*(3-2*k)*b[1]+k*k*(k-1)*m1]}return t[n-1]};
const sag=p=>{const u=p-Math.floor(p);return 4*u*(1-u)};
const TAU=Math.PI*2;
// Every web zone: f(x,y,z,o)->[phase along, phase of the rings]; |x| is used
const web={
 head(x,y,z,o){{/* the eye piece lies some millimetres in or out of the mask, with small steep walls: the web of the face follows a smooth head instead (radius by direction, data/fit2.js) */const cy=y-.655,cz=z-.05,r=Math.hypot(x,cy,cz)||1e-9,X=x*x/r/r,Y=cy/r,Z=cz/r,k=ss((Z-.3)/.3)*ss((Y+.6)/.2)*ss((.8-Y)/.25);if(k>0){const R=.108545+.057412*Z+Y*(.007327+.012025*Z+Y*(.012506+.04015*Z+Y*(.006055-.03632*Z-.011397*Y)))+X*(-.048563-.013463*Z+Y*(.007559+.001567*Z+.006562*Y)+.016801*X),q=1+k*(R/r-1);x*=q;y=.655+cy*q;z=.05+cz*q}}const n=o.head||20,s=o.headRing||.034;const py=y-F1[1],pz=z-F1[2],u=py*UP[1]+pz*UP[2],a=Math.atan2(x,u)/TAU*n;const v=py*AX[1]+pz*AX[2],q0=Math.hypot(x,py,pz)+.3*(v+Math.sqrt(v*v+.002))-.013;let q=q0;/* Back of the head: rings as a fan around a point at the throat */const p=Math.atan2(y-.54,z-.07);const g=p<-1.7?p+TAU:p,k=ss((g-1.15)/.75)*ss((.075-z)/.045);if(k>0)q=q0*(1-k)+k*(.195+(g-1.571)*.125);return[a,q/s+.3*sag(a)]},
 // front and back fanned by (x,y), at the sides by the angle around the middle of the body
 torso(x,y,z,o){const n=o.torso||32,s=o.torsoRing||.036,q=z-slut(TZ,y)[1],h=q<0,g=Math.atan2(x,Math.abs(q)),k=ss((g-.75)/.5),w=(slut(TW,y)[1]+(h?.006*ss((y-.40)/.1):0))*32/n;let a=(1-k)*x/w+k*g/TAU*n;if(h)a=n/2-a;const d=Math.hypot(x*.9,y-.575,q*.2);return[a,-d/s-.28*sag(a)+100.9]},
 arm(x,y,z,o){const n=o.arm||10,s=o.armRing||.033;const yc=.445-(x-.18)*.118,zc=-.012-(x-.18)*.04;const a=Math.atan2(z-zc,y-yc)/TAU*n;return[a,(x-.19)/s+.3*sag(a)+50]},
 leg(x,y,z,o){const n=o.leg||12,s=o.legRing||.045,Q=[-1,.058];let r,g,xc;if(y>Q[0]){const L=lut(LEG,y);xc=L[1];r=L[2]-z;g=Q[0]-y;const a=Math.atan2(x-xc,-r)/TAU*n;return[a,g/s+.3*sag(a)+50]}
  xc=.198;const q=Q[0]-y,w=Q[1]-z;if(w>0){r=Math.hypot(q,w);g=Math.atan2(q,w)*.085}else{r=q;g=Math.PI/2*.085-w;xc=.198+Math.min(.012,-w*.1)}
  /* towards the toes the middle sinks with the foot, so that the lines do not meet on top of it */const ax=.088+(w<0?.022*ss((-w-.02)/.12):0);const a=Math.atan2(x-xc,ax-r)/TAU*n;return[a,g/s+.3*sag(a)+50]}};
const finger=[];FING.forEach((f,i)=>{finger[i]=(x,y,z,o)=>{let b=null,L=0,acc=0;for(let k=0;k<3;k++){const s=segd(x,y,z,f[k],f[k+1]);if(!b||s[0]<b[0]){b=s;b.k=k;L=acc+s[1]*s[2]}acc+=s[2]}const p=f[b.k],q=f[b.k+1],c=[0,1,2].map(j=>p[j]+(q[j]-p[j])*b[1]);const a=Math.atan2(z-c[2],y-c[1])/TAU*4+.5;return[a,L/(o.fingRing||.022)+.25*sag(a)+50]}});
// Choice of the zone; c = distance to the base of the neck, k = place along the finger
const collar=(y,z)=>((y-.508)+(z-.03)*.42)/1.085,shoulder=(x,y)=>(x-.16-(.47-y)*-.10)/1.005;
const near=(x,y,z)=>{let m=9,k=-1;for(let i=0;i<5;i++){let d=9;for(let j=0;j<3;j++)d=Math.min(d,segd(x,y,z,FING[i][j],FING[i][j+1])[0]);if(d<m){m=d;k=i}}const s=segd(x,y,z,FING[k][0],FING[k][1]);return[k,s[1]*s[2]-(k?-.004:.012)]};
function zone(x,y,z){x=Math.abs(x);
 if(x<.13&&collar(y,z)>0)return'head';
 if(shoulder(x,y)>0&&y>.24&&y<.56){if(x>.72){const n=near(x,y,z);if(n[1]>0)return'finger'+n[0]}return'arm'}
 if(y>-.02+Math.max(0,x-.02)*.35)return'torso';return'leg';}
// Distance to the seams of the web zones: a web line always lies there, so no pattern meets another one abruptly
function seam(x,y,z){x=Math.abs(x);let d=9;if(x<.13&&y>.44&&y<.6)d=Math.abs(collar(y,z));if(y>.24&&y<.56){d=Math.min(d,Math.abs(shoulder(x,y))+(x<.1?1:0));if(x>.72)d=Math.min(d,Math.abs(near(x,y,z)[1]))}if(y<.1&&y>-.06)d=Math.min(d,Math.abs(y+.02-Math.max(0,x-.02)*.35)/1.06);return d}
// Arm coordinates: angle around the axis (0 = top/outside, + = front), side of the trunk and so on
const armA=(x,y,z)=>Math.atan2(z-(-.012-(x-.18)*.04),y-(.445-(x-.18)*.118));
const legA=(x,y,z)=>{const l=lut(LEG,y);return Math.atan2(z-l[2],x-l[1])};// 0 = outside, + = front
// unrolled coordinates (length along the curve)
const face=(x,z)=>Math.atan2(x,z-.1)*.1, chest=(x,z)=>Math.atan2(x,z+.02)*.125, back=(x,z)=>Math.atan2(x,-z)*.125;
const lens=V.shape({sym:true,fill:[V.smooth('M.0140 .618L.0205 .610L.029 .602L.043 .595L.057 .590L.0815 .593L.1025 .603L.1190 .626L.1275 .646L.126 .680L.118 .703L.109 .716L.099 .705L.082 .694L.056 .678L.0415 .667L.027 .653L.019 .644L.0078 .629Z')]});
module.exports={RING,legA,seam,armA,collar,shoulder,near,web,finger,zone,face,chest,back,lens,LEG,lut,FING,segd};
