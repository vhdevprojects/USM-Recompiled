'use strict';
// Last Hunt Suit (Marvel's Spider-Man 2, 2023): real fur. Collar round the neck and down both lapels, trim along the lower edge of the sleeves, strip at the back of the calves.
// Reference: refs/pics/B/last_hunt_game.jpg (front). The back of the collar is not shown there: it simply runs round the neck.
const S=require('../_solid.js'),{P,add,sub,norm,cross,dot,rnd,mix,len}=S,F=require('../../../suitart/kernel/basefigure_spider.js');
const g=P.garment('spider'),B=g.B,CELL=16;let N=0,MID=false;
// room for chin and jaw when the head turns: inside this circle round the neck nothing stands higher than the limit
const free=p=>p[2]<-.075||p[1]<.510||Math.hypot(p[0],p[2]-.02)>.142;
const blend=(p,sig)=>{const l=B.V.map(v=>[len(sub(v.p,p)),v]).sort((a,b)=>a[0]-b[0]).slice(0,30),d0=l[0][0],m=new Map();for(const[d,v]of l){const k=Math.exp(-(((d-d0)/sig)**2));for(const[b,x]of v.w)m.set(b,(m.get(b)||0)+x*k)}const o=[...m].sort((a,b)=>b[1]-a[1]).slice(0,4),s=o.reduce((q,x)=>q+x[1],0);return o.map(([b,x])=>[b,x/s])};
const skinN=p=>B.V.reduce((b,v)=>{const d=len(sub(v.p,p));return d<b[0]?[d,v]:b},[9])[1];
// one tuft: tapered, bent strand bundle; the picture has 16 drawn bundles side by side (root at the top, tip at the bottom)
function tuft(p,d,bend,L,W,up,w){for(let k=0;;k++){let q=p,v=norm(d),ok=true;for(let i=0;i<3&&ok;i++){v=norm(add(v,bend,1.15/3));q=add(q,v,L/3);ok=free(q)}if(ok)break;if(k>9)break;L*=.94;d=add(norm(d),[Math.sign(p[0])*.30,-.22,p[2]>0?.12:-.12])}
 const n=N++,curl=(rnd(n,11)-.5)*.62,c=Math.floor(rnd(n,3)*CELL),u0=(c+.06)/CELL,u1=(c+.94)/CELL,K=MID?2:3,R=[];let q=p,v=norm(d);for(let i=0;i<=K;i++){const t=i/K,s=norm(cross(v,up)),o=norm(cross(s,v)),h=W*.5*(i===K?.03:(MID?[1,.72]:[.92,.86,.50])[i]),z=h*.34,um=(u0+u1)/2;R.push([{p:add(q,s,-h),uv:[u0,t]},{p:add(q,o,z),uv:[um,t]},{p:add(q,s,h),uv:[u1,t]}]);v=norm(add(add(v,bend,1.15/K),s,curl*(i<K/2?1:-1.3)));q=add(q,v,L/K)}
 S.solid(g,{name:MID?'fur_mid':'fur',layer:'fur',polys:S.loft(R).slice(0,-6),w,crease:80}).V.forEach(v=>v.n=norm(add(v.n,up,1.5)))}// the light runs over the fur as one mass
// collar: core along a horseshoe, tufts standing out of it
const HS=[[0,.475,-.100,.034],[.055,.478,-.092,.037],[.108,.470,-.062,.036],[.140,.460,-.014,.034],[.142,.446,.034,.033],[.122,.424,.074,.032],[.098,.398,.096,.027],[.088,.372,.106,.016]];
const cr=(A,t)=>{const m=A.length-1,i=Math.min(m-1,Math.floor(t*m)),f=t*m-i,a=A[Math.max(0,i-1)],b=A[i],c=A[i+1],e=A[Math.min(m,i+2)];return b.map((_,k)=>.5*(2*b[k]+(c[k]-a[k])*f+(2*a[k]-5*b[k]+4*c[k]-e[k])*f*f+(3*b[k]-a[k]-3*c[k]+e[k])*f**3))};
const line=[];for(let i=-24;i<=24;i++){const q=cr(HS,Math.abs(i)/24);line.push({p:[Math.sign(i)*q[0],q[1],q[2]],r:q[3]})}
// the core lies on the body, never in it
for(let k=0;k<3;k++){for(const o of line){const v=skinN(o.p),h=dot(sub(o.p,v.p),v.n);if(h<.014)o.p=add(o.p,v.n,.014-h)}const c=line.map(o=>o.p);line.forEach((o,i)=>{if(i&&i<48)o.p=mix(c[i],mix(c[i-1],c[i+1],.5),.5)})}
line.forEach((o,i)=>{o.t=norm(sub(line[Math.min(48,i+1)].p,line[Math.max(0,i-1)].p));const s=skinN(o.p);o.n=norm(add(s.n,o.t,-dot(s.n,o.t)));o.s=cross(o.t,o.n);o.w=blend(o.p,.045)});
function coat(mid){MID=mid;const A1=mid?120:330,A2=mid?140:400,A3=mid?26:84,WW=mid?1.75:1;
{const n=MID?6:9,V=line.filter((_,i)=>i%(MID?4:2)===0).map(o=>[...Array(n)].map((_,k)=>{const a=k/n*2*Math.PI;return{p:add(add(o.p,o.n,Math.cos(a)*o.r*.8),o.s,Math.sin(a)*o.r),uv:[(k%2?.3:.7),.12]}}));const at=new Map();V.forEach((r,i)=>r.forEach(x=>at.set(x.p.map(y=>Math.round(y*20000)).join(),line[i*(MID?4:2)].w)));S.solid(g,{name:MID?'fur_mid':'fur',layer:'fur',polys:S.loft(V),w:p=>at.get(p.map(y=>Math.round(y*20000)).join())||blend(p,.045),crease:60})}
// the last 170 lie closer on the shoulders, where the arms pull the collar apart
for(let i=0;i<A2;i++){const u=i<A1?(i+.5)/A1:(i%2?.5+(7+11*((i*.7548777)%1))/48:.5-(7+11*((i*.7548777)%1))/48),f=u*48,k=Math.min(47,Math.floor(f)),A=line[k],o=line[k+1],m=f-k,c=mix(A.p,o.p,m),r=A.r+(o.r-A.r)*m,n=norm(mix(A.n,o.n,m)),t=norm(mix(A.t,o.t,m)),s=cross(t,n),a=((i*.618034)%1-.5)*Math.PI*1.26,dir=norm(add(n.map(x=>x*Math.cos(a)),s,Math.sin(a)));
 const side=c[0]<0?-1:1,front=Math.max(0,Math.min(1,(c[2]+.02)/.10)),neck=norm([-c[0],0,-.01-c[2]]),in_=Math.max(0,dot(dir,neck)),flow=norm(add([side*(.55-.35*front),-.10-.75*front,front?.15:-.35],[rnd(i,5)-.5,rnd(i,6)-.5,rnd(i,7)-.5],.55));
 const L=(.088+.040*rnd(i,1))*(1-.42*in_)*(.72+.28*Math.min(1,r/.034)),W=(.0190+.0085*rnd(i,2))*WW;tuft(add(c,dir,r*.62),norm(add(dir,flow,1.15)),add([0,-.75,0],flow,.35),L,W,dir,A.w)}
// top of the shoulders and the side towards the neck: short tufts lying over the core
for(let i=0;i<A3;i++){const sg=i%2?1:-1,k=24+sg*(5+Math.floor(((i*.7548777)%1)*14)),A=line[k],side=A.p[0]<0?-1:1,x=cross(A.t,A.n),o=x[0]*side>0?x:x.map(q=>-q),e=(i*.5698403)%1,dir=norm(add(A.n.map(q=>q*(.55+.45*e)),o,-.85+1.15*e)),fr=A.p[2]>-.03;tuft(add(A.p,dir,A.r*.74),norm(add(add(o,dir,.42),[0,-.05,fr?.55:-.25],1)),[side*.35,-.62,fr?.25:-.1],.082+.026*rnd(i,8),(.021+.007*rnd(i,4))*WW,dir,A.w)}
// short fur on the skin: where(vertex data)<0; spread evenly over the surface
function patch(where,gap,make){const C=[];B.T.forEach((t,f)=>{const v=t.map(i=>B.V[i]),ar=len(cross(sub(v[1].p,v[0].p),sub(v[2].p,v[0].p)))/2,k=Math.ceil(ar*60000);for(let i=0;i<k;i++){let a=rnd(f,i),b=rnd(i+.5,f);if(a+b>1){a=1-a;b=1-b}const p=v[0].p.map((x,e)=>x+(v[1].p[e]-x)*a+(v[2].p[e]-x)*b);if(where(p)<0)C.push([rnd(f*3+i,9),p,norm(add(add(v[0].n.map(x=>x*(1-a-b)),v[1].n,a),v[2].n,b))])}});C.sort((a,b)=>a[0]-b[0]);const D=[];for(const[,p,n]of C)if(D.every(q=>len(sub(q,p))>gap)){D.push(p);make(p,n,D.length)}return D.length}
const arm=patch(([x,y,z])=>{const a=F.armA(Math.abs(x),y,z);return Math.max(Math.abs(Math.abs(x)-.487-.03*Math.cos(a+2.6))-.019,0-1)},mid?.030:.0150,(p,n,i)=>{const s=Math.sign(p[0]);tuft(add(p,n,-.003),add(n.map(x=>x*.75),[s*(.75+.3*rnd(i,1)),(rnd(i,2)-.5)*.5,(rnd(i,3)-.5)*.5]),[s*.5,-.1,0],.034+.014*rnd(i,4),(.0165+.005*rnd(i,5))*WW,n,blend(p,.02))});
const leg=patch(([x,y,z])=>{const a=F.legA(Math.abs(x),y,z);return y>-.58||y<-.90?1:Math.max(Math.abs(Math.abs(a-1.5)-3.1416)*.066-.024,y+.63,-.86-y)},mid?.036:.0175,(p,n,i)=>tuft(add(p,n,-.003),add(n.map(x=>x*.85),[(rnd(i,2)-.5)*.6,-.85,(rnd(i,3)-.5)*.3]),[0,-.45,-.1],.054+.024*rnd(i,4),(.0195+.006*rnd(i,5))*WW,n,blend(p,.02)));
console.log(mid?'mid':'near','tufts: collar',A2+A3,'sleeves',arm,'calves',leg)}
coat(false);coat(true);
const lay=()=>g.finish(1024).L.find(l=>l.l==='fur'),hex=[[72,49,33],[134,95,60],[182,142,95],[217,184,136]];
S.write(g,__dirname,c=>{const l=lay(),u=(c.x-l.a[0])/l.w*CELL,t=(l.h-(c.y-l.a[1]))/l.h,i=Math.floor(u),f=u-i;if(c.back)return[72,49,33,60];
 // every lock has one tone (brown, sand brown, sand), a dark root and one light streak that ends in a point; no lines inside
 const m=1+(i*7%16<5?0:i*7%16<12?.55:1),z=Math.abs(f-.5)*2,dark=t<.17+.10*(1-z)+.05*Math.sin(f*19),st=Math.abs(f-.38-.10*Math.sin(t*3+i))<.15*Math.min(1,(t-.30)*2.2)*(1.08-t*.55)&&t>.30,q=mix(hex[Math.floor(m)],hex[Math.min(3,Math.floor(m)+1)],m%1);return[...(dark?hex[0]:st?mix(q,hex[3],.55):q),60]},{flat:false,stage:p=>/_mid/.test(p.name)?6:1});
