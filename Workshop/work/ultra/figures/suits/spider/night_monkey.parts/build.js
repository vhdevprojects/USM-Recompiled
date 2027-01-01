'use strict';const USM_ROOT=require('../../../../../../root.js');
// Stealth Suit "Night Monkey" (Spider-Man: Far From Home, 2019): goggles as a real raised frame in steps, folding clip on the forehead, straps. Belt, pouches and knee pads stay the parts of today.
// References: refs/pics/B/night_monkey_film.jpg, night_monkey_game.jpg. The back of the head is not shown there: the straps simply run round.
const S=require('../_solid.js'),{add,sub,norm,cross,HEAD}=S,F=require('../../../suitart/kernel/basefigure_spider.js');
const old=require((USM_ROOT+'work/suits3/peter/tools/sharedparts3d.js')).night_monkey(),g=old.g;
for(let i=g.parts.length-1;i>=0;i--)if(/^head_/.test(g.parts[i].name))g.parts.splice(i,1);
const ok=v=>v.p[1]>.5&&Math.abs(v.p[0])<.16,at=(a,y)=>{const d=[Math.sin(a),0,Math.cos(a)],c=[0,y,.055];return add(c,d,g.ray(c,d,ok))};
// skin point for the painter's face coordinate (arc length u, height y)
const spot=(u,y)=>{let a=0,b=1.9;for(let i=0;i<26;i++){const m=(a+b)/2,p=at(m,y);Math.abs(F.face(p[0],p[2]))<u?a=m:b=m}return at((a+b)/2,y)};
const FR=[[.007,.650],[.018,.655],[.040,.671],[.072,.688],[.098,.700],[.1240,.722],[.1285,.690],[.123,.656],[.108,.626],[.086,.606],[.058,.597],[.034,.603],[.016,.620],[.007,.630]],LE=[[.0275,.632],[.044,.621],[.064,.619],[.082,.629],[.094,.648],[.0985,.672],[.078,.666],[.052,.653]];
const C=[.064,.646],N=44,out=S.rays(S.outline(FR,[0,5,13]),C,N,[[.1240,.722],[.007,.650],[.007,.630]]),inn=S.rays(S.outline(LE,[0,5]),C,N,[[.0985,.672],[.0275,.632]]);
// steps from the outside to the lens: [share of the way, height above the mask]
const ST=[[0,-.004],[0,.0120],[.05,.0150],[.30,.0158],[.36,.0118],[.58,.0108],[.64,.0068],[.86,.0060],[.93,.0026],[1.0,.0022],[1.0,-.004]];
// level 3: the ring of the breaking eye is bent in at the upper outer side, pushed out below, and stands off a little
const bend=(u,y)=>{const a=Math.atan2(y-.655,u-.066),d=(m,w)=>{let e=Math.abs(a-m);e=Math.min(e,2*Math.PI-e);return Math.exp(-((e/w)**2))},i=d(.85,.42),o=d(-.75,.60),n=d(2.5,.35),k=-.046*.20*i+.046*.10*o-.046*.06*n;return[Math.cos(a)*k,Math.sin(a)*k,-.0050*i+.0045*o]};
g.levels={frame_a:[0,2],frame_b:[3,3]};const out0=out,inn0=inn;
for(const[s,lay,B]of[[1,'frame_a'],[1,'frame_b',bend],[-1,'frame']]){const W=q=>{if(!B)return q;const d=B(...q);return[Math.max(.0005,q[0]+d[0]),q[1]+d[1]]},DH=out0.map(q=>B?B(...q)[2]:0),out=out0.map(W),inn=inn0.map(W);const base=out.map((o,i)=>ST.map(([t])=>{const u=o[0]+(inn[i][0]-o[0])*t,y=o[1]+(inn[i][1]-o[1])*t;return spot(Math.max(.0005,u),y)}));
 // direction of the frame: away from the head, evened out so that the steps stay calm over nose and temple
 const nr=out.map((o,i)=>{const p=base[i][0],q=base[i][5];return norm([p[0]*.5+q[0]*.5,(o[1]-.655)*.15,(q[2]*.5+p[2]*.5-.055)])});
 const rings=ST.map(([,h],k)=>out.map((_,i)=>{const p=add(base[i][k],nr[i],h<0?h:h+DH[i]);return[p[0]*s,p[1],p[2]]}));
 S.fixRow(g,lay,.045);S.solid(g,{name:'head_goggles',layer:lay,polys:S.ringLoft(rings),w:HEAD,crease:34})}
S.glass(g,{inn:inn.map(p=>p),spot,lift:.0030,bulge:.0022});
const f=(y,o=0)=>add(at(0,y),[0,0,1],o),X=[1,0,0],Y=[0,1,0],Z=[0,0,1],tilt=(a)=>[[0,Math.cos(a),-Math.sin(a)],[0,Math.sin(a),Math.cos(a)]];
// bridge under the clip, joins both frames
S.block(g,{name:'head_goggles',layer:'bridge',c:f(.638,.0045),x:X,y:Y,z:Z,h:[.0150,.0110,.0085],w:HEAD,bevel:.003,top:1.1,bot:.75});
// clip: broad block over the bridge, hinge, buckle of the crown strap
{const[y1,z1]=tilt(.10);S.block(g,{name:'head_goggles',layer:'clip',c:f(.6585,.0085),x:X,y:y1,z:z1,h:[.0205,.0115,.0115],w:HEAD,bevel:.0032,top:1,bot:.86});
 S.block(g,{name:'head_goggles',layer:'clip',c:f(.6585,.0205),x:X,y:y1,z:z1,h:[.0125,.0060,.0022],w:HEAD,bevel:.0014});
 for(const s of[-1,1])S.block(g,{name:'head_goggles',layer:'clip',c:add(f(.6765,.0085),[s*.0110,0,0]),x:X,y:y1,z:z1,h:[.0036,.0085,.0080],w:HEAD,bevel:.002});
 S.block(g,{name:'head_goggles',layer:'clip',c:f(.6765,.0060),x:X,y:y1,z:z1,h:[.0072,.0070,.0070],w:HEAD,bevel:.002});
 const[y2,z2]=tilt(.20);S.block(g,{name:'head_goggles',layer:'clip',c:f(.6950,.0065),x:X,y:y2,z:z2,h:[.0172,.0088,.0078],w:HEAD,bevel:.0026});
 S.block(g,{name:'head_goggles',layer:'clip',c:f(.6950,.0148),x:X,y:y2,z:z2,h:[.0105,.0030,.0016],w:HEAD,bevel:.001})}
// strap over the crown, from the buckle to the band at the back of the head
{const c=[0,.665,.075],p=[];for(let i=0;i<=20;i++){const a=.32+(3.02-.32)*i/20,d=[0,Math.sin(a),Math.cos(a)];p.push({p:add(c,d,g.ray(c,d,ok)),n:d})}S.band(g,{name:'head_strap',layer:'strap',path:p,width:.0250,thick:.0042,w:HEAD});}
// strap round the head, from frame to frame
{const p=[];for(let i=0;i<=30;i++){const a=1.02+(2*Math.PI-2.04)*i/30,y=.682-.006*Math.cos(a),q=at(a,y);p.push({p:q,n:[Math.sin(a),0,Math.cos(a)]})}S.band(g,{name:'head_strap',layer:'strap',path:p,width:.0230,thick:.0042,w:HEAD});}
// side clips at the temples
for(const s of[-1,1]){const q=(a,y=.683)=>add(at(s*a,y),[Math.sin(s*a),0,Math.cos(a)],.0045),z=[Math.sin(s*1.24),0,Math.cos(1.24)],x=[z[2],0,-z[0]];S.block(g,{name:'head_goggles',layer:'clip',c:q(1.24),x,y:Y,z,h:[.0125,.0150,.0085],w:HEAD,bevel:.0028});S.block(g,{name:'head_goggles',layer:'clip',c:add(q(1.24),z,.0088),x,y:Y,z,h:[.0035,.0105,.0016],w:HEAD,bevel:.001})}
{const z=[0,0,-1];S.block(g,{name:'head_strap',layer:'clip',c:add(at(Math.PI,.686),z,.004),x:X,y:Y,z,h:[.0185,.0165,.0065],w:HEAD,bevel:.0025})}
g.scaleOf={frame:1.6,clip:1.4,frame_a:1.6,frame_b:1.6,strap:1.1,belt:.8,metal:.8,pouch:.8};
const dark=q=>{const l=.3*q[0]+.59*q[1]+.11*q[2];return l>150?[60,61,66,q[3]]:[l*.58,l*.585,l*.61,q[3]]};
// thin cool light on the outer edge and, weaker, on the steps
S.write(g,__dirname,c=>/^glass/.test(c.layer)?(()=>{const[x,y]=S.disc(g,c),v=(y/.72+1)/2,X1=x*15+40,Y1=y*15+40,row=Math.floor(Y1),dx=((X1+(row&1)*.5)%1)-.5,dy=(Y1%1)-.5;return Math.hypot(dx,dy)<.24?[132,138,148,122]:v>.80?[190,197,207,122]:[238,241,245,122]})():/^frame/.test(c.layer)?(()=>{const l=g.finish(2048).L.find(x=>x.l===c.layer),k=(l.h-(c.y-l.a[1]))/l.h*11-.5;return k>.75&&k<2.35?[128,142,168,110]:k>2.7&&k<3.5||k>4.8&&k<5.4?[74,80,94,110]:[42,44,51,110]})():c.layer==='bridge'?[46,48,55,110]:c.layer==='clip'?[54,56,62,120]:c.layer==='strap'?(Math.abs(Math.abs(c.x)-.0088)<.0009&&c.y>.70?[62,64,70,90]:[42,44,50,80]):dark(old.paint(c)),{flat:[1],size:2048});
