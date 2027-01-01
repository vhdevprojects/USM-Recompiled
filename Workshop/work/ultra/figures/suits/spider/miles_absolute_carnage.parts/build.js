'use strict';const USM_ROOT=require('../../../../../../root.js');
// Absolute Carnage Suit (Miles, Marvel's Spider-Man 2, 2023): fine tendrils that grow from the outer corners of the lenses; the tendrils of the body stay the parts of today.
// Reference: refs/pics/B/miles_absolute_carnage_game.jpg
const S=require('../_solid.js'),{HEAD,add}=S,old=require((USM_ROOT+'work/suits3/miles/tools/sharedparts3d.js')).miles_absolute_carnage(),g=S.P.garment('spider');if(g.B.V.length!==old.g.B.V.length)throw Error('other body');
// tendrils of the body: places and bends of today, new even shape with a clean point
const skin=(o,d,ok)=>{d=S.norm(d);return add(o,d,g.ray(o,d,ok))},A=(layer,o,d,b,L,r,curl,ok)=>{d=S.norm(d);const p=skin(o,d,ok);S.tendril(g,{name:'tendril',layer,p,d,bend:b.map(x=>x*curl*.62),L:L*1.12,r:r*.92,w:S.skinW(g,p,.02),k:12,wave:.35})};
  for(const s of[-1,1]){const k=s>0?1:0,arm=v=>v.p[0]*s>.15&&v.p[1]>.2,legOne=v=>v.p[0]*s>0&&v.p[1]<.02;
   A('blackTone',[s*.10,.42,-.03],[s*.45,1,-.25],[s*1,-.5-.3*k,0],.150,.0105,2.4,v=>v.p[1]>.36);A('blackTone',[s*.15,.42,-.03],[s*.5,1,-.7],[s*.8,-.2,-.5],.115,.0095,2.2,v=>v.p[1]>.33);A('rot',[s*.20,.42,-.02],[s*.6,1,.35],[s*.2,.2,1],.075,.0085,2.0,arm);
   A('rot',[s*.36,.42,-.02],[s*.3,1,-.4],[s*1,.2,-.3],.085,.0085,2.2,arm);A('blackTone',[s*.47,.41,-.02],[-s*.1,1,.5],[s*.9,.3,.6],.080,.0080,2.3,arm);A('rot',[s*.58,.40,-.03],[s*.2,-1,-.4],[s*1,-.3,0],.090,.0085,2.4,arm);A('blackTone',[s*.63,.39,-.03],[s*.3,1,-.5],[s*1,.4,-.2],.065,.0070,2.2,arm);
   A('blackTone',[s*.0,.20,.0],[s*1,.1,-.15],[-s*.2,1,-.4],.070,.0085,2.3,v=>v.p[1]>.02&&v.p[1]<.34&&Math.abs(v.p[0])<.16);
   A('rot',[s*.09,-.13,.01],[s*1,.2,.1],[-s*.2,1,.2],.085,.0100,2.2,legOne);A('blackTone',[s*.10,-.26,.02],[s*1,.1,-.5],[s*.2,1,-.3],.070,.0090,2.3,legOne);A('rot',[s*.12,-.42,.02],[s*1,.0,.3],[s*.1,1,.5],.070,.0088,2.4,legOne);
   A('blackTone',[s*.15,-.62,-.04],[s*1,.1,-.3],[s*.1,1,-.4],.085,.0088,2.3,legOne);A('blackTone',[s*.155,-.68,-.04],[-s*.5,.1,1],[-s*.4,1,.3],.055,.0075,2.2,legOne);A('rot',[s*.175,-.80,-.035],[s*.8,.2,-.8],[s*.2,1,-.3],.060,.0075,2.3,legOne)}
const at=(a,y)=>{const d=[Math.sin(a),0,Math.cos(a)],c=[0,y,.055];return add(c,d,g.ray(c,d,v=>v.p[1]>.5&&Math.abs(v.p[0])<.16))};
for(const s of[-1,1])for(const[a,y,d,b,L,r,l]of[[1.02,.706,[s*1,.55,-.25],[-s*.25,1.5,.2],.066,.0050,'rot'],[1.08,.694,[s*1,.15,-.45],[s*.1,1.2,-.2],.048,.0042,'blackTone'],[1.06,.676,[s*1,-.15,-.5],[s*.1,.9,.1],.038,.0038,'rot'],[1.00,.650,[s*1,-.35,-.5],[s*.2,-.5,-.4],.030,.0034,'rot']])S.tendril(g,{name:'head_tendril',layer:l,p:at(s*a,y),d,bend:b,L:L*(s>0?1:.88),r,w:HEAD,wave:.5});
S.write(g,__dirname,old.paint,{flat:false});
