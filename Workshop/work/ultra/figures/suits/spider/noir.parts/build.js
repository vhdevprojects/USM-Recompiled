'use strict';const USM_ROOT=require('../../../../../../root.js');
// Spider-Man Noir (Spider-Man: Into the Spider-Verse, 2018): fedora with creased, pinched crown and curved brim, very wide pointed coat collar up to the ears, raised goggle rings. Coat and tail stay the parts of today.
// Reference: refs/pics/B/noir_film.jpg (back of hat and collar not shown: they run round evenly)
const fs=require('fs'),Module=require('module'),S=require('../_solid.js'),{add,HEAD,ss}=S;
// the old file builds everything when it is loaded: read it without its last line, nothing is written
const F0=(USM_ROOT+'work/suitparts/tools/suits3d.js'),m=new Module(F0);m.filename=F0;m.paths=[];const t0=fs.readFileSync(F0,'utf8'),cut=t0.lastIndexOf('\nfor(const id of process.argv');if(cut<0)throw Error('old file changed');m._compile(t0.slice(0,cut)+'\nmodule.exports=S;',F0);
// moved into the newer garment, which gives goggles their own section (they go with the mask)
const old=m.exports.noir(),g=S.P.garment('spider');g.parts.push(...old.g.parts);for(const v of old.g.covered)g.covered.add(v);if(g.B.V.length!==old.g.B.V.length)throw Error('other body');for(let i=g.parts.length-1;i>=0;i--)if(/^(hat|collar)$/.test(g.parts[i].name))g.parts.splice(i,1);
// hat: rings from the inside of the brim over its edge up to the crown. [radius share (0 crown .. 1 brim edge) or crown factors, height]
{const N=48,Y=.686,Z=.104,RX=.105,RZ=.122,BX=.178,BZ=.190,ring=(fx,fz,y,o={})=>[...Array(N)].map((_,i)=>{const a=i/N*2*Math.PI,A=Math.min(a,2*Math.PI-a),b=o.b||0,sx=Math.sin(a),cz=Math.cos(a);
  const pinch=o.p?1-o.p*Math.exp(-(((A-.62)/.36)**2)):1,lift=b*(.026*sx*sx-.020*Math.max(0,cz)**2+.004*Math.max(0,-cz));
  let h=y+lift+(o.t?o.t*(cz>0?.010*cz:-.006*cz):0);if(o.d)h-=o.d*Math.exp(-((sx*fx/.34)**2));return{p:[sx*fx*pinch,h+.045*(-(cz*fz))*.0,Z+cz*fz],uv:[i/N,o.v]}});
 const R=[ring(RX*.93,RZ*.93,Y-.006,{v:.02}),ring(RX+(BX-RX)*.5,RZ+(BZ-RZ)*.5,Y-.0055,{b:.35,v:.06}),ring(BX,BZ,Y-.004,{b:1,v:.10}),ring(BX+.002,BZ+.002,Y-.0005,{b:1,v:.14}),ring(BX,BZ,Y+.003,{b:1,v:.18}),ring(RX+(BX-RX)*.5,RZ+(BZ-RZ)*.5,Y+.001,{b:.35,v:.26}),ring(RX*1.035,RZ*1.035,Y+.002,{v:.34}),ring(RX*1.03,RZ*1.03,Y+.030,{v:.40}),ring(RX*1.0,RZ*1.0,Y+.032,{v:.44}),ring(RX*.955,RZ*.97,Y+.062,{p:.10,v:.55}),ring(RX*.86,RZ*.91,Y+.098,{p:.26,t:1.2,v:.68}),ring(RX*.76,RZ*.84,Y+.122,{p:.36,t:1.5,v:.78}),ring(RX*.62,RZ*.74,Y+.134,{p:.38,t:1.6,d:.003,v:.85}),ring(RX*.36,RZ*.58,Y+.133,{p:.28,t:1.4,d:.016,v:.92}),ring(RX*.10,RZ*.36,Y+.130,{t:1,d:.019,v:.98})];
 S.solid(g,{name:'hat',layer:'hat',polys:S.loft(R),w:HEAD,crease:42})}
// the coat ends under the foot of the collar; before, scraps of it stood at the neck
{const inC=p=>p[1]>.440&&Math.hypot(p[0]/.090,(p[2]+.004)/.086)<1;for(const q of g.parts)if(q.name==='coat')q.T=q.T.filter(t=>!t.every(i=>inC(q.V[i].p)));for(const i of[...g.covered])if(g.B.V[i].p[1]>.430&&Math.hypot(g.B.V[i].p[0]/.104,(g.B.V[i].p[2]+.004)/.100)<1)g.covered.delete(i)}
const OPEN=.60;S.collar(g,{layer:'collar',open:OPEN,base:{rx:.100,rz:.098,z:-.004},top:{rx:a=>.172+.110*Math.exp(-(((a-OPEN)/.50)**2)),rz:a=>.140+.060*Math.exp(-(((a-OPEN)/.45)**2)),z:-.006},
 y0:a=>.446-.030*Math.max(0,Math.cos(a))+.012*Math.max(0,-Math.cos(a)),y1:a=>.600-.018*ss((a-1.4)/1.6)-.010*Math.exp(-(((a-OPEN)/.22)**2)),thick:.009,n:44,rows:5,bend:1.25,neck:.25});
// goggles
const N=40,X=.0500,Y=.6265/* the brim of the hat ends right above the rings */,el=k=>[...Array(N)].map((_,i)=>{const t=i/N*2*Math.PI;return[X+(.0315+k)*Math.cos(t),Y+(.0320+k)*Math.sin(t)]});
// level 3: the ring of the breaking eye is bent in at the upper outer side, pushed out below, and stands off a little
const bend=(u,y)=>{const a=Math.atan2(y-Y,u-X),d=(m,w)=>{let e=Math.abs(a-m);e=Math.min(e,2*Math.PI-e);return Math.exp(-((e/w)**2))},i=d(.85,.42),o=d(-.75,.60),n=d(2.5,.35),k=-.040*.20*i+.040*.10*o-.040*.06*n;return[Math.cos(a)*k,Math.sin(a)*k,-.0050*i+.0045*o]};
const at=S.frame(g,{bend,layer:'ring',out:el(.0108),inn:el(-.0002),mid:Y,crease:50,steps:[[0,-.004],[0,.0120],[.14,.0158],[.40,.0168],[.52,.0146],[.62,.0150],[.80,.0136],[.90,.0070],[1,-.003]]});
S.glass(g,{inn:el(.0010),spot:S.spotOf(g),lift:.0045,bulge:.0050});
// strap from ring to ring round the head
{const p=[];for(let i=0;i<=30;i++){const a=1.00+(2*Math.PI-2.00)*i/30;p.push({p:at(a,Y+.010-.006*Math.cos(a)),n:[Math.sin(a),0,Math.cos(a)]})}S.band(g,{name:'head_strap',layer:'strap',path:p,width:.0190,thick:.0036,w:HEAD})}
S.block(g,{name:'head_goggles',layer:'ring2',c:add(at(0,Y+.004),[0,0,1],.0085),x:[1,0,0],y:[0,1,0],z:[0,0,1],h:[.0125,.0062,.0060],w:HEAD,bevel:.0022});
g.scaleOf={coat:1,collar:1.3,hat:1.3,ring:1.4,ring2:1,ring_a:1.4,ring_b:1.4,strap:1};
S.write(g,__dirname,c=>{const LY=c.layer.replace(/_[ab]$/,'');if(/^glass/.test(c.layer)){let[x,y]=S.disc(g,c);x*=1.16;const q=Math.hypot(x,y);if(q>.965)return[70,70,74,122];const k=x*.8+y*.9,m=Math.hypot(x+.28,y-.30);return Math.abs(k+.12)<.055||Math.abs(k-.10)<.024?[214,214,218,122]:m>1.02?[192,192,197,122]:[250,250,250,122]}if(c.layer==='strap')return[44,44,47,80];
 if(c.layer==='ring2')return[62,62,65,110];if(LY==='ring'){const k=S.place(g,c)[1]*9-.5;return k>1.4&&k<2.6?[205,205,214,110]:[122,122,129,110]}
 if(c.layer==='hat'){const v=S.place(g,c)[1];return v>.345&&v<.43?[18,18,20,110]:v>.115&&v<.165?[120,120,124,66]:v<.115?[40,40,43,66]:[92,92,96,66]}
 if(c.layer==='collar'){const v=S.place(g,c)[1],q=v>.5?1-v:v;return q>.465?[140,140,145,80]:q>.41&&q<.42?[26,26,29,90]:v>.5?[62,62,66,66]:[96,96,101,66]}return old.paint(c)},{flat:false,size:2048});
