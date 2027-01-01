'use strict';const USM_ROOT=require('../../../../../../root.js');
// Motorchic Suit (Marvel's Spider-Man 2, 2023): biker jacket with standing leather collar and open lapels over a small orange V; studs, zip and spider buckle stay the parts of today.
// Reference: refs/pics/B/motorchic_game.jpg (one small render, front; back of the collar not shown)
const S=require('../_solid.js'),{add}=S,old=require((USM_ROOT+'work/suits3/peterC/tools/sharedparts3d.js')).motorchic(),g=S.P.garment('spider');g.parts.push(...old.g.parts.filter(p=>!/^(collar|lapel|fringe)$/.test(p.name)));for(const v of old.g.covered)g.covered.add(v);if(g.B.V.length!==old.g.B.V.length)throw Error('other body');
S.clearNeck(g,['jacket'],.440,.090,.086);const ss=S.ss,OPEN=.52;
// the shoulder ends of the jacket lie down on the sleeve instead of standing off like a vest
for(const q of g.parts)if(q.name==='jacket')for(const v of q.V){const k=ss((Math.abs(v.p[0])-.135)/.065);if(!k)continue;let b=null,d=9;for(const w of g.B.V){const e=S.len(S.sub(w.p,v.p));if(e<d){d=e;b=w}}v.p=add(v.p,b.n,-.0145*k)}
// the mask runs down into the collar and hides the cut edge at the throat
S.collar(g,{name:'head_neck',layer:'neck',base:{rx:.080,rz:.088,z:-.002},top:{rx:.064,rz:.076,z:.008},y0:a=>.446-.026*Math.max(0,Math.cos(a)),y1:a=>.520-.004*Math.cos(a),thick:.006,n:40,rows:4,neck:.6});
S.collar(g,{layer:'collar',open:OPEN,base:{rx:.098,rz:.094,z:-.004},top:{rx:a=>.116+.030*Math.exp(-(((a-OPEN)/.45)**2)),rz:a=>.108+.030*Math.exp(-(((a-OPEN)/.40)**2)),z:.002},y0:a=>.446-.030*Math.max(0,Math.cos(a))+.012*Math.max(0,-Math.cos(a)),y1:a=>.540-.022*Math.exp(-(((a-OPEN)/.25)**2)),thick:.0085,n:40,rows:4,bend:1.2,neck:.25});
// lapels: rows from the bottom to the collar with inner and outer edge
const ok=v=>Math.abs(v.p[0])<.20&&v.p[1]>.2&&v.p[1]<.52,Z=(x,y)=>g.ray([x,y,-.02],[0,0,1],ok)-.02;
for(const s of[-1,1]){const R=[[.306,.036,.040],[.328,.026,.054],[.345,.021,.068],[.366,.022,.086],[.386,.025,.106],[.400,.029,.118],[.4035,.030,.098],[.4075,.031,.094],[.412,.033,.120],[.426,.033,.116],[.440,.038,.098],[.454,.044,.082],[.464,.050,.074]].map(([y,i,o],k,A)=>{const up=[],dn=[],M=5;for(let e=0;e<=M;e++){const x=i+(o-i)*e/M,z=Z(s*x,y),b=.030+.004*Math.sin(Math.PI*e/M),v=(k+.5)/A.length;up.push({p:[s*x,y,z+b],uv:[.04+.92*e/M,v]});dn.unshift({p:[s*x,y,z+.014],uv:[.04+.92*e/M,v]})}return[...up,...dn]});S.solid(g,{name:'lapel',layer:'lapel',w:p=>S.skinW(g,[p[0],p[1],p[2]-.03],.025),crease:40,polys:S.loft(R)})}
g.scaleOf={...old.g.scaleOf,collar:1.2,lapel:1.5};
const K=[56,58,72,70],O=[250,138,44,210];
S.write(g,__dirname,c=>{if(c.layer==='neck'){const[u,v]=S.place(g,c);return Math.abs((u*9)%1-.5)<.028||Math.abs(v-.25)<.016?[16,14,18,60]:[240,124,40,170]}
 if(c.layer==='collar'){const v=S.place(g,c)[1],q=v>.5?1-v:v;return q>.38&&q<.405&&v<.5?O:q>.465?[92,95,112,130]:v>.5?[38,39,48,70]:K}
 if(c.layer==='lapel'){const[u,v]=S.place(g,c);return Math.abs(u-.86)<.022||v>.52&&v<.60?O:u<.05||u>.95?[92,95,112,130]:[64,66,82,90]}
 if(c.layer==='jacket'&&!c.back&&c.y>.365&&Math.abs(c.x)>(c.y-.385)*.60&&Math.abs(c.x)<.12)return K;return old.paint(c)},{flat:false});
