'use strict';
// Skull of the Spirit Spider suit: own shape, built from round bodies (distance function), figure in the rest pose, metres. x mirrored, y up, z forward.
// Used by build.js. bone(p) = skull with lower jaw and teeth, neck(p) = neck with strands. Both return the distance to the surface.
const {hypot,min,max,abs,sqrt,exp}=Math,cl=(x,a,b)=>x<a?a:x>b?b:x;
const su=(a,b,k)=>{const h=max(k-abs(a-b),0)/k;return min(a,b)-h*h*k*.25},sd=(a,b,k)=>-su(-a,b,k); // soft union, soft cut (b taken out of a)
const ell=(x,y,z,c,r)=>{const a=(x-c[0])/r[0],b=(y-c[1])/r[1],d=(z-c[2])/r[2],k=hypot(a,b,d),q=hypot(a/r[0],b/r[1],d/r[2]);return q<1e-9?-min(...r):k*(k-1)/q};
const cap=(x,y,z,a,b,r,s=r)=>{const u=b[0]-a[0],v=b[1]-a[1],w=b[2]-a[2],X=x-a[0],Y=y-a[1],Z=z-a[2],t=cl((X*u+Y*v+Z*w)/(u*u+v*v+w*w),0,1);return hypot(X-u*t,Y-v*t,Z-w*t)-r-(s-r)*t};
// smooth curve through points [x,y,z,radius]; bounding ball lets far places skip it
const curve=(P,n=6)=>{const o=[],g=i=>P[max(0,min(P.length-1,i))];for(let i=0;i<P.length-1;i++)for(let k=0;k<n;k++){const t=k/n,a=g(i-1),b=g(i),c=g(i+1),d=g(i+2);o.push([0,1,2,3].map(j=>.5*(2*b[j]+(c[j]-a[j])*t+(2*a[j]-5*b[j]+4*c[j]-d[j])*t*t+(3*b[j]-a[j]-3*c[j]+d[j])*t*t*t)))}o.push(P[P.length-1]);const m=[0,1,2].map(j=>o.reduce((q,p)=>q+p[j],0)/o.length);o.m=m;o.r=max(...o.map(p=>hypot(p[0]-m[0],p[1]-m[1],p[2]-m[2])+p[3]));return o};
const K=new Map(),chain=(x,y,z,id,k)=>{const P=CV[id],e0=hypot(x-P.m[0],y-P.m[1],z-P.m[2])-P.r;if(e0>.03)return e0;let d=9;for(let i=1;i<P.length;i++)d=min(d,cap(x,y,z,P[i-1],P[i],P[i-1][3],P[i][3]));return d};
const CV={};
CV.c0=curve([[0,.6880,.2050,.0082],[0,.6740,.2095,.0076],[0,.6640,.2125,.0066]]);
CV.c1=curve([[.0060,.6830,.2090,.0070],[.0240,.6875,.2090,.0082],[.0440,.6960,.1990,.0080],[.0590,.6900,.1790,.0062]]);
CV.c2=curve([[.0590,.6900,.1790,.0060],[.0610,.6700,.1750,.0055],[.0590,.6480,.1780,.0075]]);
CV.c3=curve([[.0590,.6460,.1780,.0085],[.0440,.6390,.1910,.0078],[.0260,.6420,.2000,.0058],[.0150,.6560,.2050,.0050]]);
CV.c4=curve([[.0600,.6420,.1740,.0070],[.0730,.6430,.1420,.0052],[.0740,.6470,.1140,.0050],[.0660,.6520,.0920,.0060]]);
CV.c5=curve([[.0580,.6420,.0800,.0095],[.0560,.6180,.0740,.0060]]);
CV.c6=curve([[0,.5440,.1960,.0105],[.0120,.5430,.1930,.0105],[.0275,.5490,.1700,.0090],[.0415,.5590,.1350,.0082],[.0465,.5670,.1130,.0080]]);
CV.c7=curve([[0,.5640,.1970,.0088],[.0130,.5645,.1925,.0088],[.0235,.5660,.1770,.0084],[.0310,.5680,.1550,.0078],[.0390,.5715,.1330,.0066]]);
// eye socket: middle, tilt (outer side higher = angry brow)
const EYE=[.0335,.6635,.200],TIP=[.0350,.6640,.1790];
// teeth on two arches: half width, y gum, y tip
const arch=(a,b,zc)=>t=>[a*Math.sin(t),zc+b*Math.cos(t)],UP=arch(.0300,.0400,.1680),LOW=arch(.0278,.0375,.1670);
const row=(A,W,gum,tip,root,sgn)=>{const T=[];let t=0;for(const[w,l,r]of W){/* middle of the tooth on the arch */let s=0,u=t;const p0=A(t);while(s<w){u+=.002;const p=A(u);s=hypot(p[0]-p0[0],p[1]-p0[1])}const m=(t+u)/2,p=A(m),q=A(m+.01),e=norm2(q[0]-p[0],q[1]-p[1]);T.push({x:p[0],z:p[1],ex:e[0],ez:e[1],w:w/2-.00035,gum,tip:tip+sgn*l,root:root+sgn*r});t=u}return T};
const norm2=(a,b)=>{const l=hypot(a,b);return[a/l,b/l]};
const TU=row(UP,[[.0092,0,0],[.0072,.0012,.001],[.0080,-.0012,.005],[.0076,.0006,.001],[.0076,.0010,0],[.0105,.0016,-.002],[.0098,.0024,-.004]],.6035,.5905,.6150,1);
const TL=row(LOW,[[.0058,0,0],[.0062,0,0],[.0074,-.0012,.004],[.0078,.0004,.001],[.0080,.0006,0],[.0108,.0010,-.002],[.0104,.0014,-.004]],.5735,.5858,.5625,-1);
const tooth=(x,y,z,T)=>{let d=9,r=9;for(const t of T){const X=x-t.x,Z=z-t.z,u=X*t.ex+Z*t.ez,v=-X*t.ez+Z*t.ex/* across */;if(u*u+v*v>4e-4)continue;const m=(t.gum+t.tip)/2,h=abs(t.gum-t.tip)/2+.0022,k=t.tip<t.gum?1:-1,q=(y-m)*k/h/* -1 tip, 1 gum */;const w=t.w*(1-.14*max(0,q)-.05*q*q),a=abs(u)-w+.0022,b=abs(y-m)-h+.0022,c=abs(v)-.0036+.0022+.0010*max(0,-q);d=min(d,hypot(max(a,0),max(b,0),max(c,0))+min(max(a,b,c),0)-.0022);r=min(r,cap(u,y,v,[0,t.gum,.0004],[0,t.root,-.0012],t.w*.62,t.w*.30))}return[d,r]};
function upper(x,y,z){const X=abs(x);
 // brain case: long, round, high; forehead leaning back a little
 let d=ell(X,y,z,[0,.7150,.1020],[.0765,.0800,.1040]);d=su(d,ell(X,y,z,[0,.7180,.1480],[.0610,.0640,.0660]),.020);
 d=su(d,ell(X,y,z,[0,.6720,.0720],[.0560,.0430,.0580]),.024); // back of the head, down to the neck
 d=su(d,ell(X,y,z,[.040,.690,.075],[.0380,.0400,.0400]),.022);
 d=sd(d,ell(X,y,z,[.0860,.6800,.1560],[.0235,.0360,.0330]),.014); // sunk temples
 d=su(d,ell(X,y,z,[.0400,.6640,.1580],[.0230,.0300,.0300]),.010); // walls of the sockets
 // block of the face
 d=su(d,ell(X,y,z,[0,.6480,.1640],[.0400,.0450,.0400]),.014);
 let m=ell(X,y,z,[0,.6190,.1720],[.0310,.0230,.0350]);d=su(d,m,.012); // upper jaw
 d=su(d,chain(X,y,z,'c0'),.007); // bridge of the nose
 d=su(d,chain(X,y,z,'c1'),.009); // brow
 d=su(d,chain(X,y,z,'c2'),.006); // outer rim
 d=su(d,chain(X,y,z,'c3'),.008); // lower rim, cheekbone
 d=su(d,ell(X,y,z,[.0530,.6360,.1810],[.0150,.0110,.0130]),.008);
 d=su(d,chain(X,y,z,'c4'),.006); // cheek arch, free from the skull
 d=su(d,chain(X,y,z,'c5'),.010); // bone behind the ear
 // openings: eye sockets, nose
 const ey=y-EYE[1]-.20*(X-EYE[0]),ez=z-EYE[2],s=1-cl(-ez/.075,0,1)*.42,ex=(X-EYE[0]+.10*min(0,ez))/(.0224*s),e2=ey/(.0203*s);const er=Math.pow(Math.pow(abs(ex),2.5)+Math.pow(abs(e2),2.5),.4);const so=max((er-1)*.0185*s,-(ez+.042));d=sd(d,so,.0045);
 d=su(d,cap(X,y,z,[.0370,.6640,.1540],TIP,.0085,.0042),.010);
 {const t=cl((y-.6250)/.031,0,1),w=.0122*Math.pow(1-t,.8)+.0012*t,a=X-.0004;const q=y<.6250?9:a-w;let n=min(q,hypot(X-.0062,y-.6245)-.0064);n=max(n,y-.6565,-(z-.166));d=sd(d,n,.0028);d=min(d,max(X-.0008,y-.6450,z-.2000,.150-z,.6150-y))}
 {const[t,r]=tooth(X,y,z,TU);if(r<1)d=su(d,r,.0030);d=min(d,t)}
 return d}
function lower(x,y,z){const X=abs(x);
 let d=chain(X,y,z,'c6');
 d=su(d,chain(X,y,z,'c7'),.014); // part that holds the teeth
 d=su(d,ell(X,y,z,[.0085,.5390,.2020],[.0120,.0090,.0090]),.007); // two humps of the chin
 // rising branch: flat plate with two horns
 // it leans back, is narrow in the middle, with a round angle below, a hinge head under the root of the cheek arch and a thin horn in front
 const px=.0470+.20*(y-.565)+.25*max(0,.118-z)*0,qa=su(cap(0,y,z,[0,.5680,.1190],[0,.5980,.1110],.0125,.0098),cap(0,y,z,[0,.5980,.1110],[0,.6240,.0990],.0098,.0055),.006),qb=su(cap(0,y,z,[0,.5760,.1310],[0,.6040,.1190],.0085,.0090),cap(0,y,z,[0,.6040,.1190],[0,.6360,.1250],.0090,.0034),.008),bk=.0040+.0022*exp(-(((z-(.108-.45*(y-.568)))/.006)**2));const pl=sd(su(qa,qb,.007),-(abs(X-px)-bk),.005);
 d=su(d,pl,.018);d=su(d,ell(X,y,z,[.0600,.6310,.0965],[.0100,.0068,.0066]),.006);
 const[t,r]=tooth(X,y,z,TL);if(r<1)d=su(d,r,.0030);return min(d,t)}
// dark filling: closes the view through the mouth and under the cheek arch
const core=(x,y,z)=>{const X=abs(x);let d=ell(X,y,z,[0,.5960,.1370],[.0195,.0320,.0350]);d=su(d,ell(X,y,z,[0,.6200,.1050],[.0340,.0300,.0400]),.01);return su(d,ell(X,y,z,[0,.6040,.1020],[.0400,.0380,.0230]),.01)};
// neck: thin column, strands from the skull into chest and shoulders
CV.n0=curve([[0,.4600,-.0160,.0480],[0,.5100,.0000,.0460],[0,.5550,.0290,.0440],[0,.6100,.0660,.0400]]);
CV.n1=curve([[.0500,.6260,.0840,.0070],[.0420,.5720,.0660,.0105],[.0220,.5150,.0560,.0100],[.0100,.4800,.0400,.0070],[.0060,.4640,.0200,.0050]]);
CV.n2=curve([[.0220,.6360,.0440,.0130],[.0360,.5700,.0100,.0150],[.0620,.5120,-.0160,.0150],[.1000,.4740,-.0340,.0080]]);
CV.n3=curve([[.0460,.6000,.0660,.0060],[.0490,.5450,.0300,.0090],[.0560,.5020,.0040,.0080],[.0600,.4760,-.0200,.0060]]);
CV.n4=curve([[0,.5800,.1040,.0080],[0,.5450,.0860,.0120],[0,.5000,.0580,.0090],[0,.4720,.0340,.0060]]);
CV.n5=curve([[.0120,.6480,.0380,.0085],[.0130,.5820,-.0030,.0105],[.0165,.5200,-.0400,.0095],[.0200,.4750,-.0720,.0050]]);
const neck=(x,y,z)=>{const X=abs(x);let d=chain(X,y,z,'n0');for(const[i,k]of[['n5',.008],['n2',.014],['n3',.009],['n1',.008],['n4',.012]])d=su(d,chain(X,y,z,i),k);return max(d,.462-y)};
const bone=(x,y,z)=>min(upper(x,y,z),lower(x,y,z),core(x,y,z));
module.exports={neck,upper,lower,core,bone,EYE,TIP,cap,ell,su,sd,chain,cl,TU,TL};
