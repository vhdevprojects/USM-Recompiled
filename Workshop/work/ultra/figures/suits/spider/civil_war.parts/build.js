'use strict';const USM_ROOT=require('../../../../../../root.js');
// Secret Wars: Civil War suit (2023 game): silver goggles with pointed wings, dark inner edge and nose bridge as solid parts, each eye with its own glass. Trousers, belt, pack, clasp, knee plates stay the parts of today.
// Reference: refs/pics/A/civil_war_dex.jpg
const S=require('../_solid.js'),{add,HEAD}=S,old=require((USM_ROOT+'work/suits3/peterC/tools/sharedparts3d.js')).civil_war(),g=S.P.garment('spider');
g.parts.push(...old.g.parts);for(const v of old.g.covered)g.covered.add(v);if(g.B.V.length!==old.g.B.V.length)throw Error('other body');
const LE=[[.0215,.6330],[.040,.6150],[.067,.6090],[.093,.6200],[.1080,.6470],[.1140,.6830],[.092,.6760],[.062,.6610]],FR=[[.0125,.6365],[.0330,.6085],[.0665,.5995],[.0990,.6120],[.1165,.6430],[.1220,.6945],[.0905,.6820],[.0595,.6670]];
const C=[.070,.643],N=44,inn=S.rays(S.outline(LE,[0,5]),C,N,[LE[5],LE[0]]),out=S.rays(S.outline(FR,[0,5]),C,N,[FR[5],FR[0]]);
// level 3: the frame of the breaking eye is bent in at the upper outer side, pushed out below, and stands off a little
const bend=(u,y)=>{const a=Math.atan2(y-C[1],u-C[0]),d=(m,w)=>{let e=Math.abs(a-m);e=Math.min(e,2*Math.PI-e);return Math.exp(-((e/w)**2))},k=-.0088*d(.85,.42)+.0044*d(-.75,.60)-.0026*d(2.5,.35);return[Math.cos(a)*k,Math.sin(a)*k,-.0050*d(.85,.42)+.0045*d(-.75,.60)]};
const at=S.frame(g,{bend,layer:'ring',out,inn,mid:.645,steps:[[0,-.004],[0,.0088],[.14,.0116],[.50,.0116],[.60,.0090],[.78,.0082],[.88,.0070],[1,.0060],[1,-.003]]});
// the glass reaches 1.5 mm under the lip of the frame, otherwise the mask shows in between
const wide=inn.map(([u,y])=>{const a=u-C[0],b=y-C[1],k=1+.0015/Math.hypot(a,b);return[C[0]+a*k,C[1]+b*k]});
S.glass(g,{inn:wide,spot:S.spotOf(g),lift:.0050,bulge:.0026});
S.block(g,{name:'head_goggles',layer:'bridge',c:add(at(0,.6405),[0,0,1],.0050),x:[1,0,0],y:[0,1,0],z:[0,0,1],h:[.0165,.0064,.0064],w:HEAD,bevel:.0022,top:1.1,bot:.85});
g.scaleOf=Object.fromEntries([...new Set(g.parts.map(p=>p.layer))].map(l=>[l,1]));
const size=2048;S.write(g,__dirname,c=>{const LY=c.layer.replace(/_[ab]$/,'');
 if(LY==='glass'){const[x,y]=S.disc(g,c,size);return y>.36+.10*Math.abs(x)?[196,204,214,122]:[238,242,246,122]}
 if(LY==='ring'){const k=S.rowAt(g,c,size)[1]*9-.5;return k>5.35?[26,27,32,110]:k>3.4&&k<4.4?[112,118,128,110]:k<1.6?[132,138,148,110]:[176,182,192,110]}
 if(LY==='bridge')return c.y>.6405?[201,206,214,110]:[154,161,172,110];return old.paint(c)},{flat:false,size});
