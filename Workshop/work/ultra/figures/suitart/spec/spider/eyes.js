'use strict';
// Eye outline traced from the reference picture (right eye, 5.7 times enlarged; x to the outside, y down). Smooth closed curves,
// the corners (true) stay sharp.
const FR=[[880,1272,1],[905,1165],[960,1075],[1040,975],[1150,875],[1265,800],[1360,765],[1435,752],[1478,800],[1492,870],[1482,1000],[1452,1125],[1400,1235],[1325,1315],[1225,1358],[1100,1366],[965,1345],[893,1308]];
const LE=[[932,1262,1],[980,1165],[1050,1078],[1135,992],[1208,936],[1270,920],[1322,942],[1350,1000],[1356,1072],[1336,1152],[1290,1226],[1218,1282],[1120,1304],[1020,1290]].map(p=>[1085+(p[0]-1085)*.86,1200+(p[1]-1200)*.88,p[2]]);// a little smaller: the head bends away at the side
// the belly hangs below the inner corner; the face bends back there, so it is drawn longer
const belly=(x,y)=>y-Math.max(0,1-Math.abs((x-1190)/330)**2)*(y>1150?(y-1150)*.42:0);
module.exports=({x0,y0,kx,ky})=>{const m=p=>[(p[0]-880)*kx+x0,(1274-(2*p[1]-belly(p[0],p[1])))*ky+y0,p[2]],f=v=>v.toFixed(5);
 const path=P=>{const Q=P.map(m),n=Q.length;let s='M'+f(Q[0][0])+' '+f(Q[0][1]);for(let i=0;i<n;i++){const a=Q[(i+n-1)%n],b=Q[i],c=Q[(i+1)%n],d=Q[(i+2)%n];
  const t=(p,q,r,k)=>q[2]?null:[(r[0]-p[0])/6*k,(r[1]-p[1])/6*k];const u=t(a,b,c,1)||[(c[0]-b[0])/3,(c[1]-b[1])/3],v=t(b,c,d,1)||[(c[0]-b[0])/3,(c[1]-b[1])/3];
  s+='C'+[b[0]+u[0],b[1]+u[1],c[0]-v[0],c[1]-v[1],c[0],c[1]].map(f).join(' ')}return s+'Z'};
 return{frame:path(FR),lens:path(LE)}};

// closed smooth curve through any points [x,y,corner] after a mapping
module.exports.trace=(P,m)=>{const Q=P.map(p=>[...m(p),p[2]]),n=Q.length,f=v=>v.toFixed(5);let s='M'+f(Q[0][0])+' '+f(Q[0][1]);for(let i=0;i<n;i++){const a=Q[(i+n-1)%n],b=Q[i],c=Q[(i+1)%n],d=Q[(i+2)%n],
 u=b[2]?[(c[0]-b[0])/3,(c[1]-b[1])/3]:[(c[0]-a[0])/6,(c[1]-a[1])/6],v=c[2]?[(c[0]-b[0])/3,(c[1]-b[1])/3]:[(d[0]-b[0])/6,(d[1]-b[1])/6];
 s+='C'+[b[0]+u[0],b[1]+u[1],c[0]-v[0],c[1]-v[1],c[0],c[1]].map(f).join(' ')}return s+'Z'};
