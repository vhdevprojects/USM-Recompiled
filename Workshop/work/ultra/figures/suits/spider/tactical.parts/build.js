'use strict';
// Tactical Suit (Marvel's Spider-Man 2, 2023): the two helmet goggles as solid parts, dark frame with a raised lip, each eye with its own cyan glass. Shape and colours as painted before.
// Sources: refs/C.json. The helmet itself stays painted (hard zone).
const S=require('../_solid.js'),g=S.P.garment('spider');
const LE=[[.0210,.6300],[.0370,.6520],[.0680,.6680],[.0980,.6650],[.1080,.6500],[.0980,.6310],[.0720,.6190],[.0400,.6190]],C=[.066,.6425],N=44;
const grow=(L,d)=>L.map(([u,y])=>{const a=u-C[0],b=y-C[1],k=1+d/Math.hypot(a,b);return[C[0]+a*k,C[1]+b*k]});
const FR=grow(LE,.0062);FR[0]=[.0130,.6275];
const inn=S.rays(S.outline(LE,[0]),C,N,[LE[0]]),out=S.rays(S.outline(FR,[0]),C,N,[FR[0]]);
// level 3: the frame of the breaking eye is bent in at the upper outer side, pushed out below, and stands off a little
const bend=(u,y)=>{const a=Math.atan2(y-C[1],u-C[0]),d=(m,w)=>{let e=Math.abs(a-m);e=Math.min(e,2*Math.PI-e);return Math.exp(-((e/w)**2))},k=-.0066*d(.60,.42)+.0036*d(-.75,.60)-.0020*d(2.5,.35);return[Math.cos(a)*k,Math.sin(a)*k,-.0040*d(.60,.42)+.0036*d(-.75,.60)]};
S.frame(g,{bend,layer:'ring',out,inn,mid:.643,steps:[[0,-.004],[0,.0040],[.16,.0062],[.52,.0066],[.70,.0058],[.90,.0044],[1,.0034],[1,-.003]]});
// the glass reaches 1.5 mm under the lip of the frame, otherwise the helmet shows in between
S.glass(g,{inn:grow(inn,.0015),spot:S.spotOf(g),lift:.0026,bulge:.0034});
g.scaleOf={ring:1.4,ring_a:1.4,ring_b:1.4};
const size=2048;S.write(g,__dirname,c=>{const LY=c.layer.replace(/_[ab]$/,'');
 if(LY==='glass'){const[x,y]=S.disc(g,c,size);return y>.26-.16*x*x?[200,247,255,122]:[127,220,236,122]}
 const k=S.rowAt(g,c,size)[1]*8-.5;return k>4.6?[16,17,20,110]:k>1.5&&k<2.5?[66,69,77,110]:[34,35,41,110]},{flat:false,size});
