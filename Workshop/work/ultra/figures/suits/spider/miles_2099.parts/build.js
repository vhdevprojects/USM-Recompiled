'use strict';
// Miles Morales 2099 Suit (Marvel's Spider-Man: Miles Morales, 2020): real open hood with red, white and blue edge; the edges run together to a point at the throat.
// Reference: refs/pics/B/miles_2099_game.jpg (front; back of the hood not shown: plain navy)
const S=require('../_solid.js'),{add,mix,norm,ss}=S,g=S.P.garment('spider'),C=[0,.64,.055],DOWN=2.34;
const hole=(a,p)=>{const x=Math.sin(p)*Math.sin(a),z=Math.sin(p)*Math.cos(a),y=Math.cos(p);return z>0?Math.hypot(x/(.66-.22*Math.max(0,-.40-y)),(y+.12)/(y>-.12?.80:1.5)):9};
g.dome({name:'head_hood',layer:'hood',center:C,down:DOWN,stiff:[5,1.95,2.45],rows:32,cols:60,gap:.026,thick:.010,soft:8,ok:v=>v.p[1]>.50&&Math.abs(v.p[0])<.15,hole,brim:(k,a)=>.026*Math.exp(-((k/.16)**2))+.018*Math.max(0,Math.cos(a))*Math.exp(-(((k-.28)/.14)**2))-.006*ss((k-.90)/.10)});
for(const v of g.parts[0].V){const q=S.sub(v.p,C),l=S.len(q),h=hole(Math.atan2(q[0],q[2]),Math.acos(q[1]/l));v.fix=[Math.min(1,Math.abs(Math.atan2(q[0],q[2]))/Math.PI),Math.max(0,Math.min(1,(h-.92)/1.0))]}
// cowl: lies on collarbones and shoulders, goes up under the hood, open in front down to a point
const N=10,M=52,J=[0,.360,-.005],foot=a=>{const c=Math.cos(a),d=norm([Math.sin(a)*.088,.104+.022*(1-c)/2,c*(c>0?.078:.070)]);return h=>add(J,d,g.ray(J,d,v=>v.p[1]>.34&&v.p[1]<(c>.2?.512:.545)&&Math.abs(v.p[0])<.22)+h)};
const row=k=>{const v=k/N,o=.04+.52*(1-v)**.85,up=[],dn=[];for(let i=0;i<=M;i++){const a=o+(2*Math.PI-2*o)*i/M,c=Math.cos(a),T=[Math.sin(a)*.086,.568-.022*Math.max(0,c),.030+c*(c>0?.092:.090)],f=foot(a),e=ss(v),b=Math.sin(Math.PI*v)*.010,out=[Math.sin(a),0,c],P=t=>add(mix(T,f(t),e),out,b+t*(1-e)),u=Math.min(a-o,2*Math.PI-o-a);up.push({p:P(v>.96?.001:.011),uv:[Math.min(1,u/3),.02+.90*v]});dn.unshift({p:P(-.004),uv:[Math.min(1,u/3),.98]})}return[...up,...dn]};
S.solid(g,{name:'cowl',layer:'cowl',w:p=>S.skinW(g,p,.03),crease:42,polys:S.loft([...Array(N+1)].map((_,k)=>row(k)))});
g.scaleOf={hood:1,cowl:1};
S.write(g,__dirname,c=>{const[u,v]=S.place(g,c),L=[14,16,28,60],NV=[42,50,82,60],R=[224,44,46,60];if(c.layer==='cowl'){const a=u*3;return a<.13?R:v>.95?[24,28,48,50]:a<.155?L:Math.abs(v-.86)<.010?L:NV}
 return v<.245?R:v<.262?L:v<.345?[232,235,241,60]:v<.360?L:v<.440?[63,127,214,60]:v<.455?L:NV},{flat:false});
