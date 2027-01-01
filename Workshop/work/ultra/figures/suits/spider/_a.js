// helpers shared by the costumes of group A (settings files with an own painter)
module.exports=T=>{const {V,U,I,F,em,front,back,ink,ss,px,join,um,poly,lin,lensAt}=T;
const kpf=c=>c.zone==='head',LA=c=>F.legA(c.ax,c.y,c.z),AA=c=>Math.abs(c.arm)*.045,VB=c=>(LA(c)-1.38)*.060,ring=(v,q,w)=>Math.abs(v-q)-w,rep=(v,p)=>Math.abs(((v/p)%1+1)%1-.5)*p,FI=c=>F.near(c.ax,c.y,c.z)[1],face=c=>c.eye||c.y>.50&&c.z>.02;
const vs=(o,x)=>V.shape(Object.assign({sym:true,scale:.01,res:1000},o,x)),as=(o,x)=>V.shape(Object.assign({scale:.01,res:1000},o,x));
const h1=(a,b,c,k)=>{let n=Math.sin(a*127.1+b*311.7+c*74.7+k*53.3)*43758.5453;return n-Math.floor(n)};
// straight-edged cells through space: no seams. Distance to the nearest edge, s = size of a cell
const cells=(x,y,z,s)=>{const X=x/s,Y=y/s,Z=z/s,i=Math.floor(X),j=Math.floor(Y),k=Math.floor(Z),P=[];for(let a=-1;a<2;a++)for(let b=-1;b<2;b++)for(let c=-1;c<2;c++)P.push([i+a+h1(i+a,j+b,k+c,1)-X,j+b+h1(i+a,j+b,k+c,2)-Y,k+c+h1(i+a,j+b,k+c,3)-Z]);let m=null,e=9;for(const p of P){const d=Math.hypot(...p);if(d<e){e=d;m=p}}let o=9;for(const p of P){if(p===m)continue;const q=[p[0]-m[0],p[1]-m[1],p[2]-m[2]],l=Math.hypot(...q);o=Math.min(o,((p[0]+m[0])*q[0]+(p[1]+m[1])*q[1]+(p[2]+m[2])*q[2])/(2*l))}return o*s};
// front/back symbol that is raised
const both=(c,f,b)=>c.z>0||c.y>.47&&c.z>-.02?front(c,f):b?back(c,b):9;
// own lens: e lens edge, r outer edge of the rim
const lens=(c,e,r)=>lensAt(c,e,r);
// run a painter with exchanged colours (arrays by their numbers, texts by their hex)
const recol=(c,map,run)=>{const m=x=>{if(x==null)return x;const k=Array.isArray(x)?x.slice(0,3).join():x.slice(0,7);return map[k]||x},n=['fill','shape','line','sheen'],o=n.map(k=>c[k]);c.fill=q=>o[0].call(c,m(q));c.shape=(d,q,p)=>o[1].call(c,d,m(q),p);c.line=(d,w,q,p)=>o[2].call(c,d,w,m(q),p);try{run()}finally{n.forEach(k=>delete c[k])}};
// one continuous web over neck, chest, back and shoulders: lines around the neck axis, sagging rings; no kinks between the zones. run() draws with it
const webnet=(c,o,run)=>{const n=o.n||20,s=o.ring||.056,T2=Math.PI*2,f=(x,y,z)=>{const a=Math.atan2(x,z+.022)/T2*n,u=a-Math.floor(a);return[a,(Math.hypot(x*.92,y-.590,z*.25)-.03)/s+.26*4*u*(1-u)]};const X=c.ax,Y=c.y,Z=c.z,e=.0006,p=f(X,Y,Z),g=[f(X+e,Y,Z),f(X,Y+e,Z),f(X,Y,Z+e)],N=[c.nx*(c.x<0?-1:1),c.ny,c.nz];let d=9;const rr=[9,9],sd=[0,0];for(const k of[0,1]){const v=g.map(q=>{let t=q[k]-p[k];if(k===0)t-=n*Math.round(t/n);return t/e}),h=v[0]*N[0]+v[1]*N[1]+v[2]*N[2],l=Math.hypot(v[0]-h*N[0],v[1]-h*N[1],v[2]-h*N[2])||1,r=Math.abs(p[k]-Math.round(p[k]));rr[k]=r/l;sd[k]=((p[k]-Math.round(p[k])>=0)!==(k===0&&c.x<0))?1:0}if(c.y>.44&&c.ax<.13){const q=((c.y-.508)+(c.z-.03)*.42)/1.085;if(Math.abs(q)<rr[1]){rr[1]=Math.abs(q);sd[1]=q>=0?1:0}}const kk=.0035,hh=Math.max(0,kk-Math.abs(rr[0]-rr[1]))/kk;d=Math.min(rr[0],rr[1])-hh*hh*kk/4;c.web=()=>{c.sd=rr[0]<=rr[1]?sd[0]:sd[1];c.kn=sd[0]!==sd[1]&&Math.abs(rr[0]-rr[1])<.0042&&d<.0075;return d};try{run()}finally{delete c.web}};
// coloured metal skin, painted: broad near black core, quick change, narrow hard light with a coloured edge. m={dark,mid,edge,light}
const metall=(c,m,k=1)=>{const x=c.x*17,y=c.y*17,z=c.z*17,w=.030*Math.sin(x*1.3+1.7*Math.sin(y*.9))+.025*Math.sin(y*1.7+z*2.1),n=[c.nx,c.ny,c.nz],q=(a,b,e)=>(n[0]*a+n[1]*b+n[2]*e)/Math.hypot(a,b,e);
 const s=q(.80,-.42,.12)+w,s2=q(-.60,-.60,-.50)+w;c.sheen([0,0,1],9,m.mid);const sh=(v,lo,col)=>{const a=Math.min(1,Math.max(0,(v-lo)/.007+.5));if(a>0)c.mix(col,a)};
 if(k<5){sh(s,.62-.06*(1-k),m.mid);sh(s,.62+.12*k,m.dark);sh(s2,.64-.06*(1-k),m.mid);sh(s2,.64+.13*k,m.dark)}
 const h=q(-.42,.40,.80)+w*.8,h2=q(.62,.30,-.72)+w*.8,band=(v,a,b,col)=>{const t=Math.min(1,Math.max(0,Math.min((v-a)/.007,(b-v)/.007)+.5));if(t>0)c.mix(col,t)};
 band(h,.945,2,m.edge);band(h,.982,2,m.light);band(h2,.955,2,m.edge);band(h2,.986,2,m.light);band(s,.93,1.2,m.edge)};
// fine scratches: short straight strokes in random directions
const scratchMarks=(c,u,v,s,col,dens=.4)=>{let d=9;const i=Math.floor(u/s),j=Math.floor(v/s);for(let a=-1;a<2;a++)for(let b=-1;b<2;b++){const r=h1(i+a,j+b,1,7);if(r>dens)continue;const X=(i+a+h1(i+a,j+b,2,7))*s-u,Y=(j+b+h1(i+a,j+b,3,7))*s-v,t=-.5+1.6*(h1(i+a,j+b,4,7)-.5),C=Math.cos(t),S=Math.sin(t),L=X*C+Y*S,Q=Math.abs(-X*S+Y*C),l=s*(.12+.45*h1(i+a,j+b,5,7));d=Math.min(d,Math.max(Q+.0004*Math.abs(L)/l,Math.abs(L)-l))}c.line(d,.0011,col)};
return{metall,scratchMarks,webnet,recol,kpf,LA,AA,VB,ring,rep,FI,face,vs,as,cells,both,lens,h1}};
