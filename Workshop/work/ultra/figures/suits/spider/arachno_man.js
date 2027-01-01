// Arachnoman (2005, costume of the original game): yellow hood, chest, gloves and boots, green suit, large round green glass eyes that stand out. The border yellow/green is traced from the game's own model (arachno_man_trace.js); the body is the same as the standard figure.
// The eyes are pieces of their own (arachno_man.parts/build.js): glass that cracks and breaks with Battle Damage.
const TR=JSON.parse(require('fs').readFileSync(__dirname+'/arachno_man_lines.json','utf8')),CELL=.012,A=new Map(),B=new Map(),K=(a,b,c)=>((a+512)*1024+b+512)*1024+c+512,FL=v=>Math.floor(v/CELL),put=(M,k,v)=>{const q=M.get(k);q?q.push(v):M.set(k,[v])};
for(const g of TR.seg){const k=new Set();for(const t of[0,.5,1])k.add(K(...[0,1,2].map(i=>FL(g[i]+(g[i+3]-g[i])*t))));for(const q of k)put(A,q,g)}for(const p of TR.pt)put(B,K(FL(p[0]),FL(p[1]),FL(p[2])),p);
// metres to the border, minus = green
function green(c){const X=c.x,Y=c.y,Z=c.z,cx=FL(X),cy=FL(Y),cz=FL(Z);let D=9,s=0,W=0;
 for(let i=-1;i<2;i++)for(let j=-1;j<2;j++)for(let k=-1;k<2;k++){const L=A.get(K(cx+i,cy+j,cz+k));if(L)for(const g of L){const u=g[3]-g[0],v=g[4]-g[1],w=g[5]-g[2],t=Math.max(0,Math.min(1,((X-g[0])*u+(Y-g[1])*v+(Z-g[2])*w)/(u*u+v*v+w*w))),p=X-g[0]-u*t,q=Y-g[1]-v*t,r=Z-g[2]-w*t,d=Math.sqrt(p*p+q*q+r*r);if(d>D+2e-5)continue;const e=p*g[6]+q*g[7]+r*g[8];if(d<D-2e-5||Math.abs(e)>W){W=Math.abs(e);s=e}D=Math.min(D,d)}}
 if(D<.0035)return s>0?-D:D;
 let b=9,f=0;for(let i=-1;i<2;i++)for(let j=-1;j<2;j++)for(let k=-1;k<2;k++){const L=B.get(K(cx+i,cy+j,cz+k));if(L)for(const p of L){const d=(X-p[0])**2+(Y-p[1])**2+(Z-p[2])**2;if(d<b){b=d;f=p[3]}}}
 return f?-Math.min(D,.012):Math.min(D,.012)}
module.exports={tone:false,oldEyes:false,web:{kind:'flat'},sign:{raise:0},lens:{scale:[1,1],move:[0,0],inset:0,frameTop:0,rim:0,depth:0,curve:.3,kind:'flat'},parts:(im,hard)=>{const d=im.data;for(let i=3,p=0;i<d.length;i+=4,p++)if(d[i]>=119&&d[i]<=125)hard(p%im.w,p/im.w|0,'smooth')},
paint:T=>{const{ink}=T;return c=>{const d=c.zone==='head'||c.eye?9:green(c);/* black shading only on the green, as in the game */c.fill('#18a24ei');ink(c);if(d>-.02){c.shape(-d,'#f2c315');if(d<.02)c.line(d,.0030)}}}};
