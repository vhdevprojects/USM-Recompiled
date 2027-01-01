'use strict';const USM_ROOT=require('../../../../../../root.js');
// Last Stand Suit, version of Marvel's Spider-Man (2018): the leather collar stands up to the jaw, open in front, with a turned seam. Jacket and trousers stay the parts of today.
// Reference: refs/pics/B/last_stand_game.jpg (front; the back of the collar is not shown and simply runs round)
const S=require('../_solid.js'),old=require((USM_ROOT+'work/suits3/peter/tools/sharedparts3d.js')).last_stand(),g=old.g,ss=S.ss;
for(let i=g.parts.length-1;i>=0;i--)if(g.parts[i].name==='collar')g.parts.splice(i,1);
// the jacket ends under the foot of the collar; before, its edge stood up at the throat
const inC=p=>p[1]>.435&&Math.hypot(p[0]/.086,(p[2]+.004)/.082)<1;for(const q of g.parts)if(q.name==='jacket')q.T=q.T.filter(t=>!t.every(i=>inC(q.V[i].p)));for(const i of[...g.covered])if(g.B.V[i].p[1]>.425&&Math.hypot(g.B.V[i].p[0]/.100,(g.B.V[i].p[2]+.004)/.096)<1)g.covered.delete(i);
// two loose scraps of the old jacket hung in front of the throat
for(const q of g.parts)if(q.name==='jacket')q.T=q.T.filter(t=>!t.every(i=>q.V[i].p[1]>.472&&Math.abs(q.V[i].p[0])<.075&&q.V[i].p[2]>.02));
const OPEN=.46;S.collar(g,{layer:'collar',open:OPEN,base:{rx:.094,rz:.090,z:-.004},top:{rx:a=>.100+.012*Math.exp(-(((a-OPEN)/.35)**2)),rz:a=>.098+.016*Math.exp(-(((a-OPEN)/.35)**2)),z:.012},
 y0:a=>.448-.030*Math.max(0,Math.cos(a))+.010*Math.max(0,-Math.cos(a)),y1:a=>.538+.034*ss((a-.5)/1.5)-.010*Math.exp(-(((a-OPEN)/.16)**2)),thick:.0075,neck:.30});
// the smooth cloth of the mask runs down into the collar, as in the reference; it also hides the cut edge of the jacket
S.collar(g,{name:'head_neck',layer:'neck',base:{rx:.080,rz:.088,z:-.002},top:{rx:.064,rz:.076,z:.008},y0:a=>.446-.026*Math.max(0,Math.cos(a)),y1:a=>.520-.004*Math.cos(a),thick:.006,n:40,rows:4,neck:.6});
g.scaleOf={...g.scaleOf,collar:1.5};
S.write(g,__dirname,c=>{if(c.layer==='neck')return[201,42,46,60];if(c.layer!=='collar')return old.paint(c);const[u,v]=S.place(g,c),q=v>.5?1-v:v,R=v>.5?[112,22,28,100]:[202,40,46,110];if(q>.468)return[226,78,80,170];if(q>.415&&q<.425)return[104,16,24,90];if(v<.5&&(u<.030&&u>.024||u>.970&&u<.976))return[104,16,24,90];return R},{flat:false});
