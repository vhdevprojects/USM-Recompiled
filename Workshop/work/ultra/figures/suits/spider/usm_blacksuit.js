// Black suit of the 2005 game: violet black living surface, white spider with legs that run round the ribs, large steep white lenses without a rim. Spider and lenses are traced from the game's own model (usm_blacksuit_trace.js).
const TR=JSON.parse(require('fs').readFileSync(__dirname+'/usm_blacksuit_lines.json','utf8')),CELL=.02,GRID=new Map(),K=(a,b,c)=>a+','+b+','+c,FL=v=>Math.floor(v/CELL);
for(const L of TR.body)L.forEach((a,i)=>{const b=L[(i+1)%L.length],s=[a,b],k=new Set([K(...a.map(FL)),K(...b.map(FL))]);for(const q of k){if(!GRID.has(q))GRID.set(q,[]);GRID.get(q).push(s)}});
// metres to the edge of the white spider, minus = inside. The side comes from the direction of the nearest piece of the line; at corners the piece with the greater distance from its own straight decides
function spider(c,R=1){const p=[c.x,c.y,c.z],n=[c.nx,c.ny,c.nz],q=p.map(FL);let D=9,side=0,W=0;for(let i=-R;i<=R;i++)for(let j=-R;j<=R;j++)for(let k=-R;k<=R;k++)for(const[a,b]of GRID.get(K(q[0]+i,q[1]+j,q[2]+k))||[]){const e=[b[0]-a[0],b[1]-a[1],b[2]-a[2]],v=[p[0]-a[0],p[1]-a[1],p[2]-a[2]],l=e[0]**2+e[1]**2+e[2]**2,t=Math.max(0,Math.min(1,(v[0]*e[0]+v[1]*e[1]+v[2]*e[2])/l)),r=v.map((x,m)=>x-e[m]*t),d=Math.hypot(...r);if(d>D+1e-5)continue;const s=((e[1]*n[2]-e[2]*n[1])*r[0]+(e[2]*n[0]-e[0]*n[2])*r[1]+(e[0]*n[1]-e[1]*n[0])*r[2])/Math.sqrt(l),w=Math.abs(s);if(d<D-1e-5||w>W){W=w;side=s}D=Math.min(D,d)}return D>8?null:side>0?-D:D}
// far from every line: the same search over a wider space, only on the trunk near the middle, where the white is wide
module.exports={material:'symbiote',tone:false,oldEyes:false,web:{kind:'flat'},sign:{raise:0},lens:{scale:[1,1],move:[0,0],inset:.0006,frameTop:0,rim:0,depth:.0004,curve:.35,kind:'flat'},
paint:T=>{const{V,F,front,back,lensAt,ink}=T;
 // the head of the game's own model is 3 cm rounder at the back and 15 % taller: heights of the lens follow the same share of the face
 const e=TR.eye.find(l=>l[0][0]>0),q=e.filter((_,i)=>i%4===0).map(p=>[Math.abs(F.face(p[0],p[2]+.030)),.600+(p[1]-.602)*.87]),n=q.length;const sharp=q.map((p,i)=>{const a=q[(i+n-1)%n],b=q[(i+1)%n],u=[p[0]-a[0],p[1]-a[1]],v=[b[0]-p[0],b[1]-p[1]];return(u[0]*v[0]+u[1]*v[1])/Math.hypot(...u)/Math.hypot(...v)<.6?i:-1}).filter(i=>i>=0);
 const LE=V.shape({sym:true,pad:.02,res:1600,fill:[V.smooth('M'+q.map(p=>p[0].toFixed(4)+' '+p[1].toFixed(4)).join('L')+'Z',sharp)]});
 return c=>{c.fill('#7049a6i');ink(c);
  if(c.zone==='torso'||c.zone==='arm'){let d=spider(c);if(d===null&&c.zone==='torso'&&c.ax<.09)d=spider(c,3);if(d===null)d=9;if(d<.02){const g=()=>d;c.z>0?front(c,g):back(c,g);c.shape(d-.0009,'#060509');c.shape(d,'#eeeef2w')}}
  if(c.zone==='head'&&c.z>.02){const u=LE(c.fu,c.y);if(u<.02){lensAt(c,u,u-.0012);c.shape(u-.0012,'#050508i');c.shape(u,'#f3f4f7w')}}}}};
