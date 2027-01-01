'use strict';const USM_ROOT=require('../../../../../../root.js');
// Fluro Suit (2024): the black visor of the helmet as one curved glass of its own. It cracks and never opens. The helmet stays the part of today.
// Reference: refs/pics/A/fluro_psb.jpg
const S=require('../_solid.js'),{HEAD,sub,cross,norm,add}=S,old=require((USM_ROOT+'work/suits3/peterB/tools/sharedparts3d.js')).fluro(),g=S.P.garment('spider');
g.parts.push(...old.g.parts);for(const v of old.g.covered)g.covered.add(v);if(g.B.V.length!==old.g.B.V.length)throw Error('other body');
const H=g.parts[0],TR=H.T.map(t=>t.map(i=>H.V[i].p));
// front of the helmet at x, y
const front=(x,y)=>{let z=-9;for(const[a,b,c]of TR){const d=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1]);if(Math.abs(d)<1e-12)continue;const u=((x-a[0])*(c[1]-a[1])-(c[0]-a[0])*(y-a[1]))/d,v=((b[0]-a[0])*(y-a[1])-(x-a[0])*(b[1]-a[1]))/d;if(u<-1e-6||v<-1e-6||u+v>1.000001)continue;z=Math.max(z,a[2]+(b[2]-a[2])*u+(c[2]-a[2])*v)}return[x,y,z]};
const Q=[[0,.722],[.046,.718],[.088,.702],[.1045,.672],[.1005,.628],[.076,.598],[.036,.582],[0,.576]],full=[...Q,...Q.slice(1,-1).reverse().map(([x,y])=>[-x,y])].reverse();
const N=56,C=[0,.650],rim=S.rays(S.outline(full),C,N),R=7,HH=.1045,LIFT=.0030,BULGE=.0030;
const at=(t,i,h)=>{const x=C[0]+(rim[i][0]-C[0])*t,y=C[1]+(rim[i][1]-C[1])*t,p=front(x,y),e=.003,dx=front(x-Math.sign(x||1)*e,y),dy=front(x,y+(y>.65?-e:e)),nx=(dx[2]-p[2])/(dx[0]-p[0]),ny=(dy[2]-p[2])/(dy[1]-p[1]),n=norm([-nx,-ny,1]);return{p:add(p,n,h),sq:[-x/HH,(y-C[1])/HH,.75]}};
const L=[],T=k=>k?1-(1-k/R)**1.25:.02;for(let k=0;k<=R;k++)L.push(rim.map((_,i)=>at(T(k),i,LIFT+BULGE*(1-T(k)**2))));for(let k=R;k>=0;k--)L.push(rim.map((_,i)=>at(T(k),i,-.0020)));
S.fixRow(g,'glass',.215);S.solid(g,{name:'head_glass',layer:'glass',polys:S.loft(L).map(t=>t.map(v=>v.sq?v:{p:v.p||v,sq:[0,0,.75]})),w:HEAD,crease:34});
g.scaleOf={helm:1};const size=2048;
S.write(g,__dirname,c=>{if(c.layer!=='glass')return old.paint(c);const[x,y]=S.disc(g,c,size),X=x*HH,Y=C[1]+y*HH,q=old.paint({...c,x:X,y:Y,back:0,layer:'helm'});return q[0]>200&&q[2]>200?[222,232,246,122]:[17,18,24,122]},{flat:false,size});
