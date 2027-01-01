'use strict';
// Neutral dark people carrier, own design. Shared with the game's van only: outer size, wheel positions, road height and a box on the roof.
const A=require('./auto.js');
const sub=(a,b)=>a.map((v,k)=>v-b[k]),cr=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],nm=a=>{const l=Math.hypot(...a)||1;return a.map(v=>v/l)};
// closed shell from rounded rectangles [half width, z0, z1, y, corner radius]
const shell=(g,mat,rows,n,mid)=>{const ring=([x,z0,z1,y,r])=>{const p=[];for(const[sx,cz,a0]of[[1,z1,0],[-1,z1,1],[-1,z0,2],[1,z0,3]])for(let i=0;i<=n;i++){const a=(a0+i/n)*Math.PI/2;p.push([(x-r)*sx+r*Math.cos(a),y,(a0<2?cz-r:cz+r)+r*Math.sin(a)])}return p};
 const L=rows.map(ring),m=L[0].length,N=L.map((R,j)=>R.map((p,i)=>{let q=nm(cr(sub(L[Math.min(j+1,L.length-1)][i],L[Math.max(j-1,0)][i]),sub(R[(i+1)%m],R[(i+m-1)%m])));if(q[0]*p[0]+q[2]*(p[2]-mid)<0)q=q.map(v=>-v);return j===L.length-1?nm([q[0]*.35,1,q[2]*.35]):q}));
 const Q=(a,b,c,d,na,nb,nc,nd)=>{const f=cr(sub(b,a),sub(c,a));f[0]*na[0]+f[1]*na[1]+f[2]*na[2]>0?g.quad(mat,a,b,c,d,na,nb,nc,nd):g.quad(mat,a,d,c,b,na,nd,nc,nb)};
 for(let j=0;j+1<L.length;j++)for(let i=0;i<m;i++){const k=(i+1)%m;Q(L[j][i],L[j][k],L[j+1][k],L[j+1][i],N[j][i],N[j][k],N[j+1][k],N[j+1][i])}
 const T=L[L.length-1],e=N[L.length-1],c=[0,rows[rows.length-1][3]+.006,mid];for(let i=0;i<m;i++){const k=(i+1)%m;Q(c,T[i],T[k],T[k],[0,1,0],e[i],e[k],e[k])}};
const roofbox=(g,lod)=>{const n=lod>1?2:lod?4:8,mid=-.70;
 shell(g,'trim',[[.60,-1.68,.28,2.235,.14],[.625,-1.71,.31,2.262,.15],[.625,-1.71,.31,2.285,.15]],n,mid);              // tray
 shell(g,'paint',[[.625,-1.71,.31,2.293,.15],[.618,-1.70,.28,2.35,.16],[.585,-1.655,.17,2.41,.17],[.52,-1.57,.03,2.448,.18]],n,mid); // lid
 if(lod<2)for(const s of[-1,1]){const h={quad:(m,a,b,c,d,...n)=>g.quad(m,...[a,b,c,d].map(p=>[p[0]+s*.70,p[1],p[2]]),...n)};shell(h,"trim",[[.022,-1.95,.62,2.13,.02],[.022,-1.95,.62,2.205,.02],[.016,-1.94,.61,2.218,.015]],2,mid)}};
module.exports=A({name:'darkvan',road:-.999,cx:-.055,w:1.05,wz:[1.958,-1.736],tr:.38,track:[.885],belt:1.32,lean:.20,flare:.035,arch:.455,h:.036,r:.10,crown:.035,chrome:0,
 sil:[[2.55,.36,.10],[2.62,.62,.12],[2.52,.98,.16],[2.02,1.22,.22],[1.20,1.80,.30],[.62,2.12,.40],[-.5,2.175,3],[-1.9,2.15,.35],[-2.36,1.98,.22],[-2.52,1.30,.20],[-2.56,.80,.12],[-2.54,.36,.08],[-1.7,.26,.05],[1.9,.26,.05]],
 crease:z=>1.02+.03*z/2.5,
 win:[[[1.42,1.36,.04],[.86,1.90,.10],[.42,1.99,.05],[.36,1.36,.05]],[[.24,1.36,.05],[.30,1.99,.05],[-1.02,2.00,.06],[-1.10,1.36,.05]],[[-1.22,1.42,.05],[-1.14,2.00,.06],[-1.98,1.95,.12],[-2.22,1.50,.10]]],
 ws:{z:1.0,p:[[-.76,2.03,.10],[.76,2.03,.10],[.90,1.42,.08],[-.90,1.42,.08]]},rw:[{z:-2.0,p:[[-.70,1.98,.10],[.70,1.98,.10],[.84,1.46,.10],[-.84,1.46,.10]]}],
 lines:[[[1.60,1.34,.03],[1.55,.86,.06],[1.44,.60,.12],[1.38,.36,.05],[.30,.36,.05],[.30,1.34,.03]],[[.28,1.34,.03],[.28,.36,.05],[-1.12,.36,.06],[-1.17,1.34,.03]]],doors:[],
 hood:[[-.84,1.52,.08],[.84,1.52,.08],[.76,2.44,.14],[-.76,2.44,.14]],hoodY:1.0,
 front:[{l:'lamp',p:[[.60,.95,.04],[1.0,1.00,.05],[1.0,.84,.05],[.52,.82,.04]]},{l:'grille',bars:3,p:[[-.50,.93,.05],[.50,.93,.05],[.42,.76,.05],[-.42,.76,.05]]}],
 back:[{l:'tail',p:[[.86,1.40,.04],[1.0,1.40,.04],[1.02,.92,.05],[.90,.92,.04]],wrap:.12}],rlines:[[[-.80,1.40,.05],[.80,1.40,.05],[.80,.66,.07],[-.80,.66,.07]]],
 bumpers:[{front:1,y:.50,h:.30,d:.07,wrap:.34,mat:'paint'},{front:0,y:.50,h:.30,d:.07,wrap:.34,mat:'paint'}],low:.34,plate:.80,plateF:.46,
 mirror:[1.15,1.42,1.22],cab:[-2.3,1.9,.44],dash:[1.55,1.22],seats:[[.44,.84,.72,.58],[0,.82,-.35,1.55,true],[0,.82,-1.35,1.55,true]],steer:[.44,1.30,1.22],no:'R482T',rim:{kind:'disc',spokes:5,wo:.3,wi:.3},
 extra:roofbox,mats:{paint:{c:[.030,.040,.056],k:0},low:{c:[.012,.014,.018],k:3},trim:{c:[.016,.017,.019],k:3}},col:[.11,.13,.16],yd:.95,stars:[[0,2,[.35,1.75,1.35],.40,9],[1,2,[.9,1.75,.8],.26,7]]});
