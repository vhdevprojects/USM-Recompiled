'use strict';const USM_ROOT=require('../../../../../../root.js');
// Homemade Suit (Homecoming, 2017): the two round camera rings as solid parts, each with its own glass behind the shutter lids. Hoodie, hood and web shooters stay the parts of today.
// Reference: refs/pics/A/homemade_ht.jpg, homemade_ppx25.jpg; homemade_ppx52.jpg shows the back: no strap.
const fs=require('fs'),Module=require('module'),S=require('../_solid.js'),{add,HEAD}=S;
// the old file builds everything when it is loaded: read it without its last line, nothing is written
const F0=(USM_ROOT+'work/suitparts/tools/suits3d.js'),m=new Module(F0);m.filename=F0;m.paths=[];const t0=fs.readFileSync(F0,'utf8'),cut=t0.lastIndexOf('\nfor(const id of process.argv');if(cut<0)throw Error('old file changed');m._compile(t0.slice(0,cut)+'\nmodule.exports=S;',F0);
const old=m.exports.homemade(),g=S.P.garment('spider');g.parts.push(...old.g.parts);for(const v of old.g.covered)g.covered.add(v);if(g.B.V.length!==old.g.B.V.length)throw Error('other body');
const N=40,X=.0535,Y=.6510,R0=.0385,R1=.0292,el=r=>[...Array(N)].map((_,i)=>{const t=i/N*2*Math.PI;return[X+r*Math.cos(t),Y+r*Math.sin(t)]});
// level 3: the ring of the breaking eye is bent in at the upper outer side, pushed out below, and stands off a little
const bend=(u,y)=>{const a=Math.atan2(y-Y,u-X),d=(m,w)=>{let e=Math.abs(a-m);e=Math.min(e,2*Math.PI-e);return Math.exp(-((e/w)**2))},k=-.0077*d(.85,.42)+.0038*d(-.75,.60)-.0023*d(2.5,.35);return[Math.cos(a)*k,Math.sin(a)*k,-.0050*d(.85,.42)+.0045*d(-.75,.60)]};
// tube: outer wall, ribbed grip ring, step down, inner ring, wall down to the glass
S.frame(g,{bend,layer:'ring',out:el(R0),inn:el(R1-.0002),mid:Y,crease:42,steps:[[0,-.004],[0,.0105],[.10,.0135],[.34,.0142],[.42,.0118],[.62,.0118],[.70,.0142],[.88,.0136],[1,.0058],[1,-.003]]});
S.glass(g,{inn:el(R1+.0008),spot:S.spotOf(g),lift:.0042,bulge:.0034});
// small lug with a screw at the upper outer side
const spot=S.spotOf(g);for(const s of[1,-1]){const a=.62,p=spot(X+.0405*Math.cos(a),Y+.0405*Math.sin(a)),z=S.norm([p[0],0,p[2]-.055]),x=S.norm([z[2],0,-z[0]]),f=q=>[q[0]*s,q[1],q[2]];S.solid(g,{name:'head_goggles',layer:'lug',w:HEAD,crease:34,polys:S.loft([[-.004,.0082],[.0082,.0082],[.0100,.0066],[.0100,.0036],[.0114,.0030]].map(([h,r])=>[...Array(12)].map((_,i)=>{const t=i/12*2*Math.PI;return f(add(add(add(p,z,h),x,Math.cos(t)*r),[0,1,0],Math.sin(t)*r))})))})}
g.scaleOf={vest:1,hood:1,cuff:1,lug:1,ring:1.4,ring_a:1.4,ring_b:1.4};
const rep=(v,p)=>Math.abs(((v/p)%1+1)%1-.5)*p,size=2048;
S.write(g,__dirname,c=>{const LY=c.layer.replace(/_[ab]$/,'');
 if(LY==='glass'){const u=S.rowAt(g,c,size)[0],s=u<.5?1:-1;let[dx,dy]=S.disc(g,c,size);dx*=-s*g.glassH;dy*=g.glassH;
  // two lids, the upper one falls to the nose; between them the bright opening
  const q=.18,v=dy*Math.cos(q)-dx*Math.sin(q),w=dx*Math.cos(q)+dy*Math.sin(q),bow=.0165-.35*w*w/.020,e=Math.max(Math.hypot(dx,dy)-.0262,Math.abs(v+.001)-bow);
  if(e<0)return v-bow+.0062>0?[170,182,194,122]:[238,242,244,122];if(e<.0014)return[11,11,14,122];return Math.abs(Math.abs(v+.001)-bow-.0058)<.0010?[80,84,94,122]:[43,45,52,122]}
 if(LY==='ring'){const[u,v]=S.rowAt(g,c,size),k=v*10-.5;return k>1.6&&k<3.1&&rep(u,1/18)<.0055?[74,77,86,110]:k>3.7&&k<5.2?[90,94,104,110]:k>5.7&&k<7.2?[52,55,63,110]:[34,35,41,110]}
 if(c.layer==='lug')return[96,101,110,120];return old.paint(c)},{flat:false,size});
