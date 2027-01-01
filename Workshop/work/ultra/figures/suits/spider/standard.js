// The Spider-Man every player starts with (Ultimate Spider-Man, 2005). Same drawing as the game: large pointed lenses with an icy shade, ink strokes and torn glints on the rim, tall slim spider on the chest, big red spider on the back, narrow belt that dips to the front, violet blue.
// Web lines and the red/blue border are traced from the game's own picture (standard_trace.js -> standard_lines.json).
const TR=JSON.parse(require('fs').readFileSync(__dirname+'/standard_lines.json','utf8')),RED=new Int8Array(new Uint8Array(Buffer.from(TR.red,'base64')).buffer),CELL=.012,GRID=new Map(),K=(a,b,c)=>((a+512)*1024+b+512)*1024+c+512,FL=v=>Math.floor(v/CELL);
for(const g of TR.seg){const k=new Set();for(const t of[0,.5,1])k.add(K(...[0,1,2].map(i=>FL(g[i]+(g[i+3]-g[i])*t))));for(const q of k){if(!GRID.has(q))GRID.set(q,[]);GRID.get(q).push(g)}}
// metres to the next traced line; side and knot as the renderer needs them
function web(){const X=this.x,Y=this.y,Z=this.z,n=[this.nx,this.ny,this.nz],a=[9,0,0],b=9;let D=9,G=null,E=9;const S=[];const cx=FL(X),cy=FL(Y),cz=FL(Z);
 for(let i=-1;i<2;i++)for(let j=-1;j<2;j++)for(let k=-1;k<2;k++){const L=GRID.get(K(cx+i,cy+j,cz+k));if(L)for(const g of L){const u=g[3]-g[0],v=g[4]-g[1],w=g[5]-g[2],l=u*u+v*v+w*w,t=Math.max(0,Math.min(1,((X-g[0])*u+(Y-g[1])*v+(Z-g[2])*w)/l)),p=X-g[0]-u*t,q=Y-g[1]-v*t,r=Z-g[2]-w*t,d=Math.sqrt(p*p+q*q+r*r);if(d<.0115){const m=Math.sqrt(l);S.push([d,u/m,v/m,w/m,p,q,r]);if(d<D){D=d;G=S[S.length-1]}}}}
 this.kn=false;this.sd=0;if(!G)return .0115;
 for(const s of S)if(Math.abs(s[1]*G[1]+s[2]*G[2]+s[3]*G[3])<.8&&s[0]<E)E=s[0];
 const c=[G[2]*n[2]-G[3]*n[1],G[3]*n[0]-G[1]*n[2],G[1]*n[1]-G[2]*n[0]];this.sd=c[0]*G[4]+c[1]*G[5]+c[2]*G[6]>=0?1:0;this.kn=E-D<.0042&&D<.0075;
 const h=Math.max(0,.0028-(E-D))/.0028;return D-h*h*.0028/4}
// metres to the border of red (minus = red), read at the place of the game's own texture
const TI=new WeakMap();function red(c){const t=c.tri;let q=TI.get(t);if(!q){const s=(a,b)=>a.map((v,i)=>v-b[i]),o=(a,b)=>a.reduce((m,v,i)=>m+v*b[i],0),e=s(t.p[1],t.p[0]),f=s(t.p[2],t.p[0]),U=t.old.map(u=>[u[0]*TR.w-.5,u[1]*TR.h-.5]),ee=o(e,e),ff=o(f,f),ef=o(e,f),dt=ee*ff-ef*ef,a2=Math.abs((U[1][0]-U[0][0])*(U[2][1]-U[0][1])-(U[2][0]-U[0][0])*(U[1][1]-U[0][1]));q={e,f,U,ee,ff,ef,dt,m:Math.min(.003,Math.sqrt(dt/Math.max(1,a2*a2)))};q.m=Math.min(.003,Math.sqrt(Math.sqrt(dt)/Math.max(1e-6,a2)));TI.set(t,q)}
 const p=[c.x-t.p[0][0],c.y-t.p[0][1],c.z-t.p[0][2]],a=p[0]*q.e[0]+p[1]*q.e[1]+p[2]*q.e[2],b=p[0]*q.f[0]+p[1]*q.f[1]+p[2]*q.f[2],B=(a*q.ff-b*q.ef)/q.dt,G=(b*q.ee-a*q.ef)/q.dt,x=q.U[0][0]+B*(q.U[1][0]-q.U[0][0])+G*(q.U[2][0]-q.U[0][0]),y=q.U[0][1]+B*(q.U[1][1]-q.U[0][1])+G*(q.U[2][1]-q.U[0][1]),X=Math.floor(x),Y=Math.floor(y),R=(i,j)=>RED[Math.max(0,Math.min(TR.h-1,j))*TR.w+Math.max(0,Math.min(TR.w-1,i))],u=x-X,v=y-Y;
 return-((R(X,Y)*(1-u)+R(X+1,Y)*u)*(1-v)+(R(X,Y+1)*(1-u)+R(X+1,Y+1)*u)*v)/10*q.m}
module.exports={fine:true,tone:false,web:{kind:'slight',loose:1.3,width:.0028},sign:{raise:.6},lens:{scale:[1,1],move:[0,0],inset:.0008,frameTop:0,rim:.0002,depth:.0005,curve:.4,kind:'curved'},
paint:T=>{const{V,INK,I,ink,front,eyes}=T,R='#cf3230',B='#6558e6i';
// chest: slim body, legs close beside it, pointing up and down
const e1=V.shape({sym:true,scale:.01,at:[0,.378],pad:.02,res:1000,fill:[V.smooth('M-.5 3.5L0 4.1L.5 3.5L.72 2.2L.50 .8L.30 .1L.80 -.7L1.05 -2.0L.75 -3.5L0 -4.4L-.75 -3.5Z',[1,9])],stroke:[['M.2 .5Q1.5 .6 1.75 2.0Q1.8 3.2 1.35 4.7',[.34,.40,.08]],['M.2 .2Q2.6 .2 3.2 1.7Q3.4 2.6 2.9 3.7',[.34,.40,.08]],['M.3 -.1Q2.0 -.4 2.2 -1.9Q2.2 -3.2 1.7 -4.6',[.34,.40,.08]],['M.3 .1Q2.9 -.1 3.5 -1.5Q3.7 -2.5 3.1 -3.7',[.34,.40,.08]]]});
// outline of glass and black frame, point for point from the game's own model and texture (data/e1.js, e2.js): glass pointed at the nose and at the upper outer corner, frame with a long tip there, thick outside and below, narrow at the nose
const GL=V.shape({sym:true,pad:.02,res:1600,fill:[V.smooth('M.0205 .6095L.0143 .6175L.0066 .6291L.0189 .6437L.0270 .6528L.0421 .6674L.0564 .6779L.0822 .6935L.0992 .7050L.1093 .7188L.1177 .7025L.1261 .6803L.1275 .6459L.1188 .6257L.1027 .6032L.0815 .5925L.0581 .5898L.0432 .5953L.0299 .6020Z',[2,9])]}),FR=V.shape({sym:true,pad:.02,res:1600,fill:[V.smooth('M0.0083 0.6292L0.0133 0.6458L0.0292 0.6725L0.0517 0.6930L0.0783 0.7133L0.1062 0.7350L0.1088 0.7492L0.1275 0.7330L0.1375 0.7163L0.1480 0.6867L0.1510 0.6625L0.1422 0.6275L0.1300 0.6117L0.1133 0.5938L0.0933 0.5808L0.0825 0.5772L0.0558 0.5765L0.0342 0.5850L0.0200 0.6058L0.0117 0.6158Z',[0,5,6])]});
// ink strokes on the lens as in the game's own picture: one brow line and four ticks towards the outer corner
const q=V.shape({sym:true,pad:.02,res:1200,stroke:[['M0.0142 0.6375L0.0217 0.6337',[.0006,.0018]],['M0.0217 0.6337Q0.0533 0.6550 0.0850 0.6742Q0.0908 0.6762 0.0967 0.6713',[.0018,.0006,.0024]],['M0.1008 0.6708L0.1000 0.6642',[.0008,.0018,.0008]],['M0.1053 0.6667L0.1037 0.6575',[.0008,.0018,.0008]],['M0.1097 0.6625L0.1073 0.6503',[.0008,.0018,.0008]],['M0.1147 0.6583L0.1105 0.6420',[.0008,.0018,.0008]]]});
const tri=x=>Math.abs((x-Math.floor(x))*2-1);
// lens: icy light at the outer upper edge, running to grey blue at the nose and below, with a soft shadow there
const ST=[[0,212,238,250],[.35,172,194,226],[.7,132,149,198],[1,98,112,170]],ice=t=>{t=Math.max(0,Math.min(1,t));let i=0;while(i<2&&t>ST[i+1][0])i++;const k=(t-ST[i][0])/(ST[i+1][0]-ST[i][0]);return[1,2,3].map(n=>ST[i][n]+(ST[i+1][n]-ST[i][n])*k).concat(1)},ss=x=>x<=0?0:x>=1?1:x*x*(3-2*x);
return c=>{const y=c.y,z=c.zone;c.web=web;c.fill(B);ink(c);let d=c.eye||z==='head'?-9:red(c);
 if(z==='torso'&&c.z<.02&&y<.36&&y>.2)d=Math.max(d,.291-y+c.ax*c.ax*7.5-Math.max(0,c.ax-.058)*4);/* round tip of the back spider, above the fold of the waist */
 if(z==='torso'&&c.z>.05&&y<.03)d=Math.min(d,(c.ax-(y+.009)*.55)*.876);/* point below the belt, straight to its end as in the game */
 c.shape(d,R);c.drawWeb(d,{w:.0028});c.line(d,.0040);
 if(z==='torso')c.shape(front(c,e1),INK);
 const f=z==='head'&&c.z>.02&&y>.56?FR(c.fu,y):9;if(f<.02){c.own=true;c.shape(f,'#050507i')}
 eyes(c,{lens:GL,inset:.0008,col:'#8898c0w'});if(f<9)c.rs=f;
 if(c.ls<.002){const u=Math.abs(c.fu),t=(.105-u)/.085*.56+(.675-y)/.085*.54,sh=ss((.614-y+(.05-u)*.45)/.010+.5);c.mix(ice(t*.88+sh*.30),c.cov(c.ls))}
 if(c.z>.03&&y>.57&&y<.76){const l=c.ls,u=Math.abs(c.fu);if(l<-.001)c.shape(q(c.fu,y),'#20242cw');
  else if(l<.014){const g=(u0,w,a,b)=>I(Math.abs(u-u0)-w+tri(l/.0030)*.0042,Math.abs(l-(a+b)/2)-(b-a)/2);const e=y>.655?g(.061,.0135,.0018,.0100):g(.103,.0110,.0018,.0110);c.shape(e-.0022,'#7fd0eaw');c.shape(e,'#eefaffw')}c.ls=l}}}};
