'use strict';const USM_ROOT=require('../../../../../../root.js');
// Spider-Man Noir (comic), outfit of Marvel's Spider-Man (2018): round steel goggles as real double rings on a leather pad, bridge over the nose. The rest stays the parts of today.
// Reference: refs/pics/B/noir_comic_game.jpg
const S=require('../_solid.js'),{add,HEAD}=S,old=require((USM_ROOT+'work/suits3/peterC/tools/sharedparts3d.js')).noir_comic(),g=old.g;
for(let i=g.parts.length-1;i>=0;i--)if(/^head_/.test(g.parts[i].name))g.parts.splice(i,1);
// collar and rolled neck new: the old sheet cut through neck and roll. Vest collar high, spread wide, pointed in front
for(let i=g.parts.length-1;i>=0;i--)if(/^(collar|neck)$/.test(g.parts[i].name))g.parts.splice(i,1);
const ss=S.ss,OPEN=.62;S.collar(g,{layer:'collar',open:OPEN,base:{rx:.098,rz:.094,z:-.004},top:{rx:a=>.128+.034*Math.exp(-(((a-OPEN)/.5)**2)),rz:a=>.112+.040*Math.exp(-(((a-OPEN)/.42)**2)),z:0},y0:a=>.446-.030*Math.max(0,Math.cos(a))+.012*Math.max(0,-Math.cos(a)),y1:a=>.572-.030*Math.exp(-(((a-OPEN)/.22)**2)),thick:.0085,n:44,rows:5,bend:1.2,neck:.25});
S.collar(g,{name:'neck',layer:'neck',base:{rx:.066,rz:.080,z:-.004},top:{rx:.064,rz:.078,z:.006},y0:a=>.455-.012*Math.cos(a),y1:a=>.512-.006*Math.cos(a),thick:.010,n:40,rows:3,neck:.6});
// even armholes
for(const q of g.parts)if(q.name==='coat'){const k=v=>v.p.map(x=>Math.round(x*5000)).join(),rim=new Set(q.V.filter(v=>v.g==='l'&&Math.abs(v.p[0])>.145&&v.p[1]>.22).map(k));for(const v of q.V)if(rim.has(k(v)))v.p=[Math.sign(v.p[0])*(.176+.25*(Math.abs(v.p[0])-.176)),v.p[1],v.p[2]]}
const N=40,ring=r=>[...Array(N)].map((_,i)=>{const t=i/N*2*Math.PI;return[.0600+r*Math.cos(t),.650+r*Math.sin(t)/.97]}),r0=.0545,r1=.0355,T=r=>(r0-r)/(r0-r1);
// leather pad, outer steel ring, groove, inner steel ring, wall down to the glass
// level 3: the ring of the breaking eye is bent in at the upper outer side, pushed out below, and stands off a little
const bend=(u,y)=>{const a=Math.atan2(y-.650,u-.0600),d=(m,w)=>{let e=Math.abs(a-m);e=Math.min(e,2*Math.PI-e);return Math.exp(-((e/w)**2))},i=d(.85,.42),o=d(-.75,.60),n=d(2.5,.35),k=-.052*.20*i+.052*.10*o-.052*.06*n;return[Math.cos(a)*k,Math.sin(a)*k,-.0050*i+.0045*o]};
const at=S.frame(g,{bend,layer:'ring',out:ring(r0),inn:ring(r1),mid:.650,steps:[[0,-.004],[0,.0042],[T(.0530),.0056],[T(.0508),.0060],[T(.0500),.0095],[T(.0480),.0120],[T(.0458),.0118],[T(.0444),.0090],[T(.0432),.0088],[T(.0424),.0122],[T(.0404),.0138],[T(.0382),.0124],[T(.0368),.0080],[T(.0358),.0010],[1,-.004]],crease:50});
S.glass(g,{inn:ring(.0362),spot:S.spotOf(g),lift:.0045,bulge:.0060});
const f=(y,o)=>add(at(0,y),[0,0,1],o);
S.block(g,{name:'head_goggles',layer:'bridge',c:f(.653,.0075),x:[1,0,0],y:[0,1,0],z:[0,0,1],h:[.0135,.0048,.0045],w:HEAD,bevel:.002});
for(const s of[-1,1])S.block(g,{name:'head_goggles',layer:'bridge',c:add(f(.653,.0085),[s*.0095,0,0]),x:[1,0,0],y:[0,1,0],z:[0,0,1],h:[.0030,.0078,.0052],w:HEAD,bevel:.0018});
g.scaleOf={...g.scaleOf,ring:1.4,bridge:1.4,ring_a:1.4,ring_b:1.4};
S.write(g,__dirname,c=>{if(/^glass/.test(c.layer)){const[x1,y1]=S.disc(g,c),x=x1*.0373,y=y1*.0373,q=Math.hypot(x,y);if(q>.0348)return[16,18,22,122];const k=x*.75+y;return Math.abs(k-.004)<.0042?[160,164,166,122]:Math.abs(k+.0065)<.0014?[136,150,164,122]:y+.5*x>.012?[86,97,113,122]:[52,58,67,122]}if(c.layer==='bridge')return[196,196,196,190];if(c.layer==='collar'){const v=S.place(g,c)[1],q=v>.5?1-v:v;return q>.462?[142,120,104,130]:q>.40&&q<.412?[36,28,26,60]:v>.5?[52,42,37,90]:[78,64,56,100]}if(c.layer==='neck'){const[u,v]=S.place(g,c);return v>.2&&v<.225?[40,42,48,80]:Math.abs((u*46)%1-.5)<.13?[52,54,62,80]:[96,98,108,110]}if(!/^ring/.test(c.layer))return old.paint(c);const k=S.place(g,c)[1]*15-.5;return k<3.2?[52,43,39,90]:k<4.2?[150,150,150,190]:k<6.4?[206,206,206,190]:k<8.4?[58,58,60,110]:k<11.6?[214,214,214,190]:[60,60,62,110]},{flat:[1],size:2048});
