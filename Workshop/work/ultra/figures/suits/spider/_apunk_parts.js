// Extra parts of apunkalyptic (jacket, collar, shoulder plate, belt, trousers, hair), drawn new in full resolution after the official art. Used by apunkalyptic.js.
// The old picture is a flat projection: every band has its own offset, 247.2 pixels per metre at 1024. Front = left half, back = right half.
'use strict';
const hex=h=>[1,3,5].map(i=>parseInt(h.slice(i,i+2),16)),C={};const col=h=>C[h]||(C[h]=hex(h));
const seg=(x,y,a,b,c,d,r,q)=>{const X=c-a,Y=d-b,t=Math.max(0,Math.min(1,((x-a)*X+(y-b)*Y)/(X*X+Y*Y||1)));return Math.hypot(x-a-t*X,y-b-t*Y)-(r+(q-r)*t)};
const line=(x,y,P,w)=>{let d=9;for(let i=1;i<P.length;i++)d=Math.min(d,seg(x,y,...P[i-1],...P[i],w[i-1],w[i]));return d};
const poly=(x,y,P)=>{let d=9,s=1;for(let i=0,j=P.length-1;i<P.length;j=i++){const[a,b]=P[i],[c,e]=P[j];d=Math.min(d,seg(x,y,a,b,c,e,0,0));if((b>y)!==(e>y)&&x<(c-a)*(y-b)/(e-b)+a)s=-s}return s*d};
const n1=(a,b)=>{const n=Math.sin(a*127.1+b*311.7)*43758.5453;return n-Math.floor(n)};
const I=Math.max,U=Math.min,rep=(v,p)=>Math.abs(((v/p)%1+1)%1-.5)*p;
// white angular spider (shirt in front, jacket back)
const spider=(x,y,cy,s)=>{const u=Math.abs(x)/s,v=(y-cy)/s;return s*U(poly(u,v,[[-.01,.048],[.010,.046],[.016,.034],[.012,.020],[.026,.004],[.024,-.022],[.012,-.046],[0,-.064],[-.01,-.064]]),
 line(u,v,[[.012,.026],[.040,.060],[.034,.112]],[.0060,.0070,.0012]),line(u,v,[[.018,.014],[.068,.040],[.088,.088]],[.0060,.0070,.0012]),line(u,v,[[.022,-.004],[.074,-.010],[.092,-.062]],[.0060,.0070,.0012]),line(u,v,[[.018,-.020],[.046,-.044],[.044,-.100]],[.0060,.0068,.0012]))};
module.exports=(im,hard)=>{const S=im.w/1024,W=im.w,D=im.data,K=247.2,px=1/(K*S);
 let c,h;const put=(d,k,m)=>{const a=Math.max(0,Math.min(1,.5-d/px));if(a<=0)return;const q=col(k);for(let i=0;i<3;i++)c[i]+=(q[i]-c[i])*a;if(m!==undefined&&a>.5)h=m};
 const out=(d,w,k)=>put(Math.abs(d)-w/2,k);
 // band: y0,y1 (old pixels), half, last used column, offset x, offset y, painter(X,Y)
 const band=(y0,y1,half,x1,ox,oy,f)=>{for(let j=Math.round(y0*S);j<Math.round(y1*S);j++)for(let i=0;i<x1*S;i++){const x=half*W/2+i;c=[0,0,0];h=0;f((i/S-ox)/K,(oy-j/S)/K,half);const o=(j*W+x)*4;for(let k=0;k<3;k++)D[o+k]=c[k];D[o+3]=255;if(h)hard(x,j,h)}};
 for(const half of[0,1]){
  // trousers: charcoal, seams, folds, thigh straps
  band(0,223.5,half,140,67.4,18.4,(x,y,b)=>{const a=Math.abs(x),v=a-.128;put(-1,'#3a3b41');put(a-.040+.060*Math.min(1,Math.max(0,-y)/.5),'#303137');
   out(v+.0,.0022,'#1c1c20');out(v+.004,.0008,'#5a5c66');
   for(const q of[-.09,-.14,-.40,-.43,-.46,-.52,-.70,-.75]){const e=y-q-.9*(v*v)*10*(q<-.42?1:-1);out(I(e<0?-e:e,Math.abs(v)-.038+.3*Math.abs(q+.45)*.05),.0026,'#232328')}
   if(b)put(I(Math.abs(a-.088)-.034,Math.abs(y+.075)-.045),'#35363c'),out(I(Math.abs(a-.088)-.034,Math.abs(y+.075)-.045),.0024,'#1a1a1e');
   for(const[q,k,o]of[[-.152-.0,.10,0],[-.298,0,1],[-.584,0,0]]){if(o&&x<0)continue;const e=Math.abs(y-q-k*(x+.0))-.0115;put(e-.0028,'#151417');put(e,'#33231a');out(e+.0032,.0010,'#6b4c35');if(!b){const r=I(Math.abs(a-.108)-.013,Math.abs(y-q-k*x)-.0150);put(r-.002,'#151417');put(r,'#aab0ba','metal');put(r+.0055,'#33231a',0)}}
   if(!b){const X=(x-.128)/.044,Y=(y+.472)/.044,e=(Math.hypot(Math.abs(X)-.24,Y-.12)-.30)*.044,g=poly(Math.abs(X),Y,[[-.1,.2],[.50,.02],[.02,-.62],[-.1,-.62]])*.044;const z=U(e,g);put(z-.003,'#141316');put(z,'#a51f2a')}});
  // jacket
  band(223.5,340,half,120,59.3,360.2,(x,y,b)=>{const a=Math.abs(x);
   if(b){const e=y-(.250-.62*Math.max(0,a-.0));put(-1,'#8d1c29');put(I(y-.47,.44-y),'#7c1723');put(e,'#24406f');put(I(e+.010,rep(x+y*.5,.016)-.0045),'#2a4a7e');out(e,.0046,'#120d10');out(I(Math.abs(e+.0070),rep(x,.0090)-.0028),.0014,'#c08a4a');
    out(I(Math.abs(a-.150),y-.50,e*-1+.003),.0028,'#4a0c15');out(I(Math.abs(a-.074),e+.004),.0028,'#12203c');out(I(Math.abs(y-.135),e+.006),.0030,'#12203c');
    const s=spider(x,y,.356,1.0);put(s-.0030,'#2a070c');put(s,'#e3e6ea');return}
   // shirt in the opening: red with thin web, white spider, two brown straps with buckles
   const o=.050+.066*Math.max(0,Math.min(1,(y-.235)/.29));put(-1,'#a81f2a');
   out(rep(x-.0,.028),.0018,'#4a0a10');out(rep(y+1.4*x*x-0,.030)+.0,.0018,'#4a0a10');
   const s=spider(x,y,.377,.92);put(s-.0026,'#3a080d');put(s,'#e6e9ed');
   for(const[q,k]of[[.352,.42],[.298,.16]]){const e=(Math.abs(y-q-k*x)-.0190)/Math.hypot(1,k);put(e-.0030,'#17100c');put(e,'#4b3425');put(e+.0125,'#573d2b');out(I(Math.abs(e+.0045),rep(x,.0080)-.0026),.0012,'#8a6a4c');
    const g=x+.014-(k>.3?0:.030),r=I(Math.abs(g)-.0130,Math.abs(y-q-k*x)-.0225);put(r-.0022,'#17100c');put(r,'#b4bac4','metal');put(r+.0056,'#3a271b',0)}
   // jacket body: wine red above, denim below, border falls towards the zip
   const j=o-a;const e=y-(.268+.62*Math.max(0,a-o)-.6*Math.max(0,a-o)**1.6);
   put(j,'#8d1c29');put(I(j,.470-y),'#7e1824');put(I(j+.002,e),'#24406f');put(I(j+.002,e+.010,rep(x*.6+y,.016)-.0045),'#2a4a7e');out(I(Math.abs(e),j),.0050,'#120d10');out(I(Math.abs(e+.0078),j,rep(x+y,.0090)-.0028),.0014,'#c08a4a');
   out(I(Math.abs(y-.452+.35*(a-o)),j),.0026,'#4a0c15');out(I(Math.abs(a-.150-.1*(y-.2)),j,y-.262),.0030,'#12203c');
   // slanted pocket, small gold mending stitches, button
   out(I(Math.abs(y-.190-.40*(a-.115)),Math.abs(a-.118)-.028),.0050,'#0d1526');out(I(Math.abs(y-.1965-.40*(a-.115)),Math.abs(a-.118)-.028),.0016,'#7f9ac8');
   for(const[m,n]of x>0?[[.148,.415],[.150,.405]]:[[.145,.360],[.158,.360],[.171,.360]])out(line(a,y,[[m,n],[m+.010,n+.004]],[.0010,.0010]),.0014,'#d0a050');
   {const r=Math.hypot(a-o-.024,y-.430)-.0062;put(r-.0020,'#2a070c');put(r,'#c9ced6','metal')}
   // front edge: black leather strip and gold zip
   put(I(j,a-o-.0190),'#17161a');out(I(Math.abs(a-o-.0145),j),.0014,'#4b4c55');put(I(j-.0004,a-o-.0088),'#0d0c0e');put(I(j+.0008,a-o-.0080),'#c99b3f','metal');put(I(j+.0020,a-o-.0068,rep(y,.0072)-.0014),'#6b4a14','metal');put(I(Math.abs(a-o-.0040)-.0008,j),'#f0d17c','metal')});
  // collar: black lining, wine red outside with black upper edge and gold zip ends
  band(340,348.6,half,62,32,493.9,()=>put(-1,'#17161a'));
  band(348.6,374,half,66,32,490.0,(x,y,b)=>{const a=Math.abs(x);put(-1,'#8d1c29');put(.522-y,'#17161a');out(y-.517,.0014,'#4b4c55');out(y-.480,.0026,'#4a0c15');if(!b){put(a-.034,'#17161a');put(I(a-.030,.020-a),'#c99b3f','metal');put(I(Math.abs(a-.025)-.0010),'#f0d17c','metal')}});
  // belt: black leather, steel studs
  band(374,391,half,86,41.4,398,(x,y)=>{put(-1,'#1f1e22');out(Math.abs(y-.0675)-.0215,.0018,'#5a5b64');const r=Math.hypot(rep(x+.0125,.025),y-.0675)-.0050;put(r-.0020,'#0a0a0c');put(r,'#b9bfc9','metal')});
  // steel pieces (buckle, forearm, wrist)
  band(391,715,half,214,45.8,577.6,()=>put(-1,'#8f959f','metal'));
  // pouches on the belt
  band(715,738,half,98,47.4,738.8,(x,y)=>{put(-1,'#33241b');out(y-.062,.0030,'#130d0a');out(I(Math.abs(y-.0585),rep(x,.0080)-.0026),.0012,'#8a6a4c')});
  // shoulder plate: grey steel, gold edges in steps
  band(738,780,half,40,-35.7,875,(x,y)=>{const v=.42*Math.abs(x-.222);put(-1,'#575d67','metal');put(I(.500-y,x-.232-.3*(y-.5)),'#6d747f','metal');put(I(y-.500+.2*(x-.2),x-.215),'#494e57','metal');
   for(const q of[.470,.438,.408]){const e=y-q-v+.012;put(I(e-.012,-e-.0030),'#1a1715','metal');put(I(e-.0105,-e-.0015),'#c99b3f','metal');put(I(Math.abs(e-.0078)-.0010),'#f0d17c','metal');put(I(e+.0030,-(e+.0065)),'#1a1715','metal')}
   put(x-.1715,'#1a1715','metal');put(x-.1690,'#c99b3f','metal')});
  // lamps
  band(876,956,half,166,18,1061.6,()=>put(-1,'#fbdc8c','smooth'));
  // dark hair with drawn strands
  band(956,1024,half,20,8.8,1174.2,(x,y)=>{h='smooth';put(-1,'#2b1d18','smooth');const w=x*1.0+.004*Math.sin(y*60),i=Math.floor(w*520),r=n1(i,Math.floor(y*14+n1(i,3)*7));if(r>.60)put(-1,'#17100e','smooth');if(r<.22)put(-1,'#4a342a','smooth')})}
 // pocket on his left thigh and guard on his left shin
 band(780,820,0,28,49.5,724.8,(x,y)=>{put(-1,'#24406f');const r=I(Math.abs(x+.128)-.030,Math.abs(y+.300)-.050);put(r-.003,'#0d1526');put(r,'#8d1c29');put(I(r+.004,rep(y,.018)-.0040),'#3a0a10')});
 band(820,876,0,30,55,677.8,(x,y)=>{put(-1,'#8d1c29');out(rep(y,.038),.0040,'#3a0a10');out(rep(y+.004,.038),.0012,'#c8434e');out(Math.abs(x+.168)-.040,.0026,'#3a0a10')})};
