'use strict';
// Poses for the menu pictures, for Spider-Man, Venom and Carnage alike. A pose is described in metres and degrees; every bone gets a turn away from the rest pose (arms sideways, palms down),
// so the axes of the bones do not matter. x = his right, y up, z = where he looks at yaw 0. Angles [lean forwards, turn to his right, tilt to his right] count in the world, not against the bone below.
const fs=require('fs'),P=require('path'),S=require('../fig/tools/source.js'),HERE=P.resolve(__dirname,'..').replace(/\\/g,'/')+'/',G=Math.PI/180;
const add=(a,b)=>a.map((x,i)=>x+b[i]),sub=(a,b)=>a.map((x,i)=>x-b[i]),mu=(a,s)=>a.map(x=>x*s),dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],cr=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],len=a=>Math.hypot(...a),un=a=>mu(a,1/(len(a)||1)),flat=(a,n)=>un(sub(a,mu(n,dot(a,n))));
// matrices: columns act on column vectors, M[row][col]
const MV=(M,v)=>M.map(r=>dot(r,v)),MM=(A,B)=>A.map(r=>[0,1,2].map(c=>r[0]*B[0][c]+r[1]*B[1][c]+r[2]*B[2][c])),TR=A=>[0,1,2].map(i=>A.map(r=>r[i])),ID=[[1,0,0],[0,1,0],[0,0,1]];
// turn that moves direction a towards direction b by d degrees
const turn=(a,b,d)=>{a=un(a);b=flat(b,a);const c=Math.cos(d*G)-1,s=Math.sin(d*G);return[0,1,2].map(i=>[0,1,2].map(j=>(i===j?1:0)+c*(a[i]*a[j]+b[i]*b[j])+s*(b[i]*a[j]-a[i]*b[j])))};
const X=[1,0,0],Y=[0,1,0],Z=[0,0,1],eul=([p,y,r])=>MM(turn(Z,X,y),MM(turn(Y,Z,p),turn(Y,X,r)));
// turn that takes the pair (a0,b0) to (a,b): a exactly, b as near as possible
const fr=(a,b)=>{a=un(a);b=flat(b,a);return TR([a,b,cr(a,b)])},pair=(a0,b0,a,b)=>MM(fr(a,b),TR(fr(a0,b0)));
const ang=(a,b)=>Math.acos(Math.max(-1,Math.min(1,dot(un(a),un(b)))))/G;
const RIG={
 spider:{sk:'ULTIMATE_SPIDERMAN',spine:[1,2,3],neck:4,head:5,mouth:[],arm:[[7,8,9,10],[31,32,33,34]],twist:[[27,28,29],[51,52,53]],hang:[[30],[54]],leg:[[58,59,60,61],[62,63,64,65]],
  fing:[[[11,12,13],[14,15,16],[17,18,19],[20,21,22],[23,24,25]],[[35,36,37],[38,39,40],[41,42,43],[44,45,46],[47,48,49]]]},
 venom:{sk:'VENOM',spine:[1,2,3],neck:5,neck0:4,head:6,mouth:[7],arm:[[8,9,10,11],[30,31,32,33]],twist:[[28,29],[50,51]],hang:[[],[]],leg:[[52,53,54,55],[56,57,58,59]],
  fing:[[[12,13,14],[15,16,17],[18,19,20],[21,22,23],[24,25,26]],[[34,35,36],[37,38,39],[40,41,42],[43,44,45],[46,47,48]]]},
 carnage:{sk:'CARNAGE',spine:[1,2,3],neck:5,neck0:4,head:6,mouth:[7],arm:[[8,9,10,11],[24,25,26,27]],twist:[[22,23],[38,39]],hang:[[],[]],leg:[[40,41,42,43],[44,45,46,47]],
  fing:[[[12,13,14],[15,16,17],null,null,[18,19,20]],[[28,29,30],[31,32,33],null,null,[34,35,36]]]}};
// hands: per finger (index, middle, ring, little) [three joints bent towards the palm, spread]; thumb [across the palm, bend, bend, spread away from the hand]
const HAND={
 open:{f:[[4,10,8,8],[2,8,6,1],[4,10,8,-5],[6,12,10,-12]],t:[10,4,4,8]},
 splay:{f:[[-6,14,12,17],[-8,12,10,4],[-6,14,12,-9],[-4,18,14,-22]],t:[6,2,8,18]},
 relax:{f:[[14,22,12,3],[20,28,16,1],[26,32,18,-1],[30,36,20,-4]],t:[22,12,14,-2]},
 web:{f:[[-4,4,3,7],[74,92,58,0],[76,94,58,0],[-2,8,6,-10]],t:[4,0,0,14]},
 fist:{f:[[80,98,62,-4],[82,98,62,0],[84,98,62,-4],[86,98,60,-32]],t:[60,58,46,12]},
 grip:{f:[[62,84,48,-4],[66,86,50,0],[70,88,50,-4],[74,90,50,-32]],t:[56,52,42,14]},
 plant:{f:[[14,6,-4,16],[14,4,-4,4],[14,6,-4,-8],[14,10,-4,-20]],t:[8,2,2,16]},
 tips:{f:[[34,30,8,16],[34,28,8,4],[34,30,8,-8],[34,32,8,-20]],t:[30,8,4,14]},
 claw:{f:[[-4,48,38,16],[-6,46,36,5],[-4,48,38,-8],[-2,50,40,-20]],t:[26,20,26,14]},
 tuck:{f:[[18,30,18,1],[18,30,18,0],[20,32,18,-1],[22,34,20,-2]],t:[8,14,14,-10]},
 knee:{f:[[30,34,20,8],[32,34,20,2],[34,36,20,-4],[36,38,22,-10]],t:[24,14,14,10]},
 alert:{f:[[9,16,10,-3],[13,20,12,-1],[17,24,14,1],[21,27,15,5]],t:[12,6,10,-1]},
 // second round (the fingers of the model are already a little bent at rest, so straight is about -8)
 thwip:{f:[[-12,-8,-6,9],[84,98,60,1],[86,100,60,-1],[-12,-6,-6,-13]],t:[-6,-10,-8,30]},
 rock:{f:[[-10,-8,-6,7],[84,98,56,1],[86,100,56,-1],[-8,-6,-6,-11]],t:[84,74,40,34]},
 loose:{f:[[13,17,9,-6],[17,21,11,-2],[21,24,13,3],[25,27,14,9]],t:[14,6,8,-6]},
 wide:{f:[[-12,-2,-2,17],[-10,0,-2,4],[-8,2,-2,-9],[-6,4,0,-23]],t:[2,-6,-4,28]},
 pads:{f:[[10,16,-14,17],[12,18,-14,4],[12,18,-14,-9],[8,16,-12,-24]],t:[14,2,-4,26]},
 fist2:{f:[[84,100,62,2],[84,102,62,0],[84,102,62,-3],[82,98,60,-44]],t:[96,64,56,24]},
 hold:{f:[[68,84,46,1],[70,86,48,0],[72,88,48,-3],[72,86,48,-40]],t:[88,58,50,24]},
 hip:{f:[[14,14,8,2],[16,15,8,0],[18,16,9,-2],[20,18,10,-4]],t:[-4,-4,0,26]},
 rip:{f:[[-30,40,22,20],[-20,30,18,7],[-26,42,24,-9],[-12,34,20,-26]],t:[6,8,14,30]},
 rip2:{f:[[-14,30,18,18],[-28,44,26,6],[-16,32,18,-8],[-26,46,26,-24]],t:[12,12,18,26]},
 prop:{f:[[24,26,4,17],[28,26,4,5],[28,26,4,-9],[22,28,4,-24]],t:[24,6,6,24]},
 brim:{f:[[28,18,8,3],[36,24,10,1],[44,30,14,-1],[50,36,16,-4]],t:[40,2,2,10]}};
// models of their own: three with the bones of Spider-Man, two of Peter with one more bone in the neck
for(const o of['usm_blacksuit','usm_wrestling','arachno_man'])RIG[o]=RIG.spider;{const u=a=>a.map(x=>Array.isArray(x)?u(x):x+1),q=RIG.spider;for(const o of['peter_parker','peter_hooded'])RIG[o]={...q,sk:o.toUpperCase(),spine:q.spine,neck0:4,neck:5,head:6,arm:u(q.arm),twist:u(q.twist),hang:u(q.hang),leg:u(q.leg),fing:u(q.fing)}}
const suitOf=f=>f==='venom'?'classic1988':f==='carnage'?'classic1992':undefined;
const cache={};function rig(f){if(cache[f])return cache[f];const g=S.figure(f,suitOf(f)),J=g.inv.map(I=>[0,1,2].map(r=>-dot(I.t,I.R[r])));return cache[f]={...RIG[f],f,J,n:J.length,inv:g.inv}}
// two bones from a to b with the middle joint towards the pole
function ik(a,b,l1,l2,pole){let d=sub(b,a),l=Math.max(Math.abs(l1-l2)*1.02,Math.min(len(d),(l1+l2)*.9985));const w=un(d),al=(l1*l1-l2*l2+l*l)/(2*l),h=Math.sqrt(Math.max(l1*l1-al*al,0)),q=flat(pole,w),m=add(a,add(mu(w,al),mu(q,h)));return{m,e:add(a,mu(w,l)),short:len(d)-l}}
// p.world = turn of the whole figure (angles); p.spin=[yaw,pitch,angle] = built for a camera at yaw/pitch, then the picture is turned by the angle (wall instead of ground)
const camM=(y,q)=>{y*=G;q*=G;return[[-Math.cos(y),0,Math.sin(y)],[-Math.sin(q)*Math.sin(y),Math.cos(q),-Math.sin(q)*Math.cos(y)],[Math.cos(q)*Math.sin(y),Math.sin(q),Math.cos(q)*Math.cos(y)]]};
const worldOf=p=>p.world?eul(p.world):p.spin?MM(TR(camM(p.yaw,p.pitch)),MM(turn(X,Y,p.spin[2]),camM(p.spin[0],p.spin[1]))):null;
// centre of mass (shares of the body weight)
function balance(b){const r=b.r,T=b.T,J=[];const m=(w,a,c,t=.45)=>J.push([w,add(mu(a,1-t),mu(c,t))]);m(.50,T[0],T[r.neck],.5);m(.08,T[r.head],T[r.head]);for(const s of[0,1]){const[,u,f,h]=r.arm[s],[th,sh,ft,to]=r.leg[s];m(.028,T[u],T[f]);m(.016,T[f],T[h]);m(.006,T[h],T[h]);m(.105,T[th],T[sh]);m(.045,T[sh],T[ft]);m(.015,T[ft],T[to])}const W=J.reduce((a,j)=>a+j[0],0);return mu(J.reduce((a,j)=>add(a,mu(j[1],j[0])),[0,0,0]),1/W)}
function hull(P){P=[...P].sort((a,b)=>a[0]-b[0]||a[1]-b[1]);const c=(o,a,b)=>(a[0]-o[0])*(b[1]-o[1])-(a[1]-o[1])*(b[0]-o[0]),h=q=>{const r=[];for(const p of q){while(r.length>1&&c(r[r.length-2],r[r.length-1],p)<=0)r.pop();r.push(p)}r.pop();return r};return[...h(P),...h([...P].reverse())]}
// where the weight stands: distance to the edge of the contact area (hands and feet lower than 2.5 cm) and which contact is nearest
function support(b,p){const S2=[];for(const g of['Lfoot','Rfoot','Lhand','Rhand'])for(const v of part(p.fig)[g]){const q=skinPoint(b,v.p,v.w);if(q[1]<.025&&q[1]>-.03)S2.push([q[0],q[2],g])}if(!S2.length||!(p.ground||[]).length)return;const c=[b.com[0],b.com[2]],H=hull(S2);let d=1e9;for(let i=0;i<H.length;i++){const a=H[i],e=H[(i+1)%H.length],n=[e[1]-a[1],a[0]-e[0]],l=Math.hypot(...n)||1;d=Math.min(d,-((c[0]-a[0])*n[0]+(c[1]-a[1])*n[1])/l)}const load={};for(const g of p.ground){const q=S2.filter(x=>x[2]===g);if(!q.length)continue;const m=[0,1].map(k=>q.reduce((a,x)=>a+x[k],0)/q.length);load[g]=1/Math.max(.03,Math.hypot(m[0]-c[0],m[1]-c[1]))}const t=Object.values(load).reduce((a,x)=>a+x,0);return(d*100).toFixed(0)+' cm '+(d>=0?'inside':'OUTSIDE')+', '+Object.entries(load).map(([k,v])=>k+' '+(v/t*100).toFixed(0)+'%').join(' ')}
function build(p){const r=rig(p.fig||'spider'),J=r.J,D=[],T=[],rep=[];const put=(b,par,M)=>{D[b]=M;T[b]=par<0?p.hip:add(T[par],MV(D[par],sub(J[b],J[par])))};
 put(0,-1,eul(p.pelvis));r.spine.forEach((b,i)=>put(b,i?r.spine[i-1]:0,eul(p.spine[i])));const ch=r.spine[2];if(r.neck0)put(r.neck0,ch,eul(p.neck));put(r.neck,r.neck0||ch,eul(p.neck));put(r.head,r.neck,eul(p.head));/* head by directions from the camera: headC/neckC = [face, crown] */if(p.headC){const W=worldOf(p),cv=v=>{const q=MV(TR(camM(p.yaw,p.pitch)),v);return W?MV(TR(W),q):q},hd=([f,u])=>pair(Z,Y,cv(f),cv(u));if(p.neckC){put(r.neck,r.neck0||ch,hd(p.neckC))}put(r.head,r.neck,hd(p.headC))}for(const b of r.mouth)put(b,r.head,MM(D[r.head],turn(Z,mu(Y,-1),p.jaw||0)));
 rep.push('bend '+[['belly',0,r.spine[0]],['waist',r.spine[0],r.spine[1]],['chest',r.spine[1],ch],['neck',ch,r.neck],['head',r.neck,r.head]].map(([n,a,b])=>{const M=MM(TR(D[a]),D[b]);return n+' '+(Math.acos(Math.max(-1,Math.min(1,(M[0][0]+M[1][1]+M[2][2]-1)/2)))/G).toFixed(0)}).join(' '));
 for(const s of[0,1]){const sd=s?1:-1,A=p[s?'R':'L'],[c,u,f,h]=r.arm[s],l1=len(sub(J[f],J[u])),l2=len(sub(J[h],J[f])),out=[sd,0,0];
  /* wrist beside a knee: on:['RL',[x,y,z]] */if(A.on){const k=p[A.on[0]]._k||p.hip;A.to=add(k,A.on[1])}
  // shoulder blade follows the arm
  let up;for(let k=0;k<3;k++){let ra=A.raise||0,fo=A.forward||0;if(up){const v=MV(TR(D[ch]),up),el=Math.asin(Math.max(-1,Math.min(1,v[1])))/G,fw=Math.atan2(v[2],Math.max(.15,v[0]*sd))/G;ra+=el>0?el*.38:el*.10;fo+=Math.max(-14,Math.min(26,fw*.26*Math.cos(el*G)))}
   put(c,ch,MM(D[ch],MM(turn(out,Z,fo),turn(out,Y,ra))));T[u]=add(T[c],MV(D[c],sub(J[u],J[c])));
   if(A.to){const q=ik(T[u],A.to,l1,l2,A.pole);A._e=q.m;A._w=q.e;if(k===2&&q.short>.004)rep.push('ARM '+'LR'[s]+' too short by '+(q.short*100).toFixed(1)+' cm')}else{A._e=add(T[u],mu(un(A.upper),l1));A._w=add(A._e,mu(un(A.fore),l2))}up=un(sub(A._e,T[u]))}
  const fo=un(sub(A._w,A._e)),u0=un(sub(J[f],J[u])),f0=un(sub(J[h],J[f])),h0=cr(u0,Z);let hi=cr(up,fo);if(len(hi)<.12)hi=A.hinge?un(A.hinge):cr(up,A.flex||Z);
  D[u]=pair(u0,h0,up,hi);T[f]=A._e;const nat=mu(un(hi),sd),x=flat(nat,fo),fx=cr(hi,up);/* directions seen from the camera: [right in the picture, up, towards the viewer] */const cw=v=>{const a=p.yaw*G,q=p.pitch*G,m=add(add(mu([-Math.cos(a),0,Math.sin(a)],v[0]),mu([-Math.sin(q)*Math.sin(a),Math.cos(q),-Math.sin(q)*Math.cos(a)],v[1])),mu([Math.cos(q)*Math.sin(a),Math.sin(q),Math.cos(q)*Math.cos(a)],v[2]));const W=worldOf(p);return W?MV(TR(W),m):m};if(A.handC)A.hand=cw(A.handC);if(A.palmC)A.palm=cw(A.palmC);if(!A.hand)A.hand=fo;/* wrist at most A.max degrees out of the line of the forearm; more only where the hand carries weight */{const w=ang(fo,A.hand),mx=A.max||25;if(w>mx)A.hand=MV(turn(fo,A.hand,mx),fo)}/* roll in degrees instead of a palm direction: 0 = thumb towards the upper arm, + = palm turned to the crease of the elbow */if(A.roll!==undefined)A.palm=MV(turn(x,mu(cr(fo,x),Math.sign(dot(cr(fo,x),fx))||1),A.roll),x);const pl=flat(A.palm,fo);let roll=Math.atan2(dot(cr(x,pl),fo),dot(x,pl))/G;const DF=pair(f0,h0,fo,hi),y2=cr(fo,x);
  D[f]=MM(turn(x,y2,roll*.55),DF);T[h]=A._w;for(const b of r.twist[s])put(b,Math.abs(J[b][0])<Math.abs(J[f][0])-.01?u:f,D[Math.abs(J[b][0])<Math.abs(J[f][0])-.01?u:f]);for(const b of r.hang[s])put(b,c,D[c]);
  const F=r.fing[s],mid=F[2]||F[1],d0=un(sub(J[mid[0]],J[h])),q0=flat(sub(J[F[4][0]],J[F[1][0]]),d0),p0=(v=>v[1]>0?mu(v,-1):v)(un(cr(d0,q0)));D[h]=pair(d0,p0,A.hand,A.palm);
  rep.push('LR'[s]+' elbow '+ang(up,fo).toFixed(0)+' roll '+roll.toFixed(0)+' wrist '+ang(fo,A.hand).toFixed(0)+' face '+dot(flat(A.palm,un(A.hand)),cw([0,0,1])).toFixed(1));if(Math.abs(roll)>95)rep.push('ROLL '+'LR'[s]);if(ang(fo,A.hand)>75)rep.push('WRIST '+'LR'[s]);
  const H=typeof A.fingers==='string'?HAND[A.fingers]:A.fingers,put2=(b,par,R)=>{D[b]=MM(D[par],R);T[b]=add(T[par],MV(D[par],sub(J[b],J[par])))};
  F.forEach((ch2,k)=>{if(!ch2)return;if(k){const[a,b,c2,sp]=H.f[k-1];put2(ch2[0],h,MM(turn(q0,d0,sp),turn(d0,p0,a)));put2(ch2[1],ch2[0],turn(d0,p0,b));put2(ch2[2],ch2[1],turn(d0,p0,c2))}
   else{const[o,a,b,sp]=H.t,t0=un(sub(J[ch2[2]],J[ch2[0]]));put2(ch2[0],h,MM(turn(mu(q0,-1),p0,o),turn(d0,mu(q0,-1),sp)));put2(ch2[1],ch2[0],turn(t0,q0,a));put2(ch2[2],ch2[1],turn(t0,q0,b))}});
  const L=p[s?'RL':'LL'],[th,sh,ft,to]=r.leg[s];put(th,0,ID);const a1=len(sub(J[sh],J[th])),a2=len(sub(J[ft],J[sh]));if(L.to){const q=ik(T[th],L.to,a1,a2,L.pole);L._k=q.m;L._a=q.e;if(q.short>.004)rep.push('LEG '+'LR'[s]+' too short by '+(q.short*100).toFixed(1)+' cm')}else{L._k=add(T[th],mu(un(L.thigh),a1));L._a=add(L._k,mu(un(L.shin),a2))}
  const tv=un(sub(L._k,T[th])),sv=un(sub(L._a,L._k)),t0=un(sub(J[sh],J[th])),s0=un(sub(J[ft],J[sh])),k0=cr(t0,mu(Z,-1));let kh=cr(tv,sv);if(len(kh)<.1)kh=cr(tv,mu(L.pole||Z,-1));D[th]=pair(t0,k0,tv,kh);T[sh]=L._k;D[sh]=pair(s0,k0,sv,kh);T[ft]=L._a;
  const toe0=un([J[to][0]-J[ft][0],0,J[to][2]-J[ft][2]]);D[ft]=pair(toe0,mu(Y,-1),L.toe,L.sole||[0,-1,0]);put2(to,ft,turn(toe0,Y,L.toes||0));rep.push('LR'[s]+' knee '+ang(tv,sv).toFixed(0)+' ankle '+(ang(sv,L.toe)-90).toFixed(0))}
 for(let b=0;b<r.n;b++)if(!D[b]){/* helper bones without mesh: stay with the chest or the hips */const par=J[b][1]<.1*(r.f==='venom'?2:1)?0:Math.abs(J[b][0])>.3*(r.f==='venom'?2:1)?r.arm[J[b][0]<0?0:1][3]:ch;put(b,par,D[par])}
 const WM=worldOf(p);if(WM){const M=WM,c=p.hip;for(let b=0;b<r.n;b++){D[b]=MM(M,D[b]);T[b]=add(c,MV(M,sub(T[b],c)))}}
 return{r,D,T,rep}}
// place of a rest point under a bone set
const skinPoint=(b,q,w)=>{const o=[0,0,0];for(const[k,x]of w){const v=add(b.T[k],MV(b.D[k],sub(q,b.r.J[k])));for(let i=0;i<3;i++)o[i]+=x*v[i]}return o};
// rows of the .skin file of the figure renderer
function skinFile(file,frames){const n=frames[0].r.n,b=Buffer.alloc(16+frames.length*n*48);b.writeUInt32LE(n,0);b.writeUInt32LE(frames.length,4);frames.forEach((f,i)=>{for(let k=0;k<n;k++){const t=sub(f.T[k],MV(f.D[k],f.r.J[k]));for(let q=0;q<3;q++)[...f.D[k][q],t[q]].forEach((v,j)=>b.writeFloatLE(v,16+(i*n+k)*48+q*16+j*4))}});fs.writeFileSync(file,b)}
// the .out file of the older picture tools (bone matrices of the game, row vectors): bone = rest of the bone x turn. Carnage's jaw stands at place 39 there
const MAP={carnage:k=>k===7?39:k>7&&k<40?k-1:k};
function outFile(file,f){const n=f.r.n,b=Buffer.alloc(16+n*64),mp=MAP[f.r.f]||(k=>k);b.writeUInt32LE(n,0);b.writeUInt32LE(1,4);b.writeFloatLE(1,12);for(let k=0;k<n;k++){const I=f.r.inv[k],m=[];/* rest bone (row vectors) = inverse of inv.R */for(let r=0;r<3;r++)m.push(...MV(f.D[k],[I.R[0][r],I.R[1][r],I.R[2][r]]),0);m.push(...f.T[k],1);m.forEach((v,i)=>b.writeFloatLE(v,16+mp(k)*64+i*4))}fs.writeFileSync(file,b)}
// mirrored pose
const mir=p=>{const e=a=>a&&[a[0],-a[1],-a[2]],v=a=>a&&[-a[0],a[1],a[2]],lim=L=>{const o={...L};for(const k of['to','pole','upper','fore','hand','palm','hinge','thigh','shin','toe','sole'])if(L[k])o[k]=v(L[k]);return o};return{...p,hip:v(p.hip),pelvis:e(p.pelvis),spine:p.spine.map(e),neck:e(p.neck),head:e(p.head),world:e(p.world),L:lim(p.R),R:lim(p.L),LL:lim(p.RL),RL:lim(p.LL),yaw:-p.yaw,ground:(p.ground||[]).map(g=>g.replace(/^[LR]/,c=>c==='L'?'R':'L'))}};
// coarse mesh for the ground: lowest point of a part. parts: Lfoot Rfoot Lhand Rhand
const low={};function part(f){if(low[f])return low[f];const g=S.figure(f,suitOf(f)),r=rig(f),o={Lfoot:[],Rfoot:[],Lhand:[],Rhand:[],all:g.V};for(const v of g.V){const b=v.w.reduce((a,c)=>c[1]>a[1]?c:a)[0];for(const s of[0,1]){if(r.leg[s].slice(2).includes(b))o['LR'[s]+'foot'].push(v);if(b===r.arm[s][3]||r.fing[s].some(c=>c&&c.includes(b)))o['LR'[s]+'hand'].push(v)}}return low[f]=o}
// builds and brings all named contacts to y = 0 (moves wrist and ankle targets up or down)
function solve(p0){const p=JSON.parse(JSON.stringify(p0));p.fig=p.fig||'spider';let b;const W={world:p.world,spin:p.spin};if(p.spin)delete p.spin;if((p.L&&p.L.on)||(p.R&&p.R.on))build(p);for(let i=0;i<8;i++){b=build(p);let worst=0;for(const g of p.ground||[]){const y=Math.min(...part(p.fig)[g].map(v=>skinPoint(b,v.p,v.w)[1])),t=p[g.endsWith('foot')?g[0]+'L':g[0]];b.rep.push(g+' '+(y*100).toFixed(1));worst=Math.max(worst,Math.abs(y));if(i<7&&t.to){t.to[1]-=y;if(t.on)t.on[1][1]-=y}}if(worst<.001)break}b.com=balance(b);const bal=support(b,p);if(bal)b.rep.push('BALANCE '+bal);if(W.spin){/* contacts are solved on the ground, then the figure is turned onto the wall */const R=b.rep;p.spin=W.spin;b=build(p);b.rep=R}return b}
module.exports={worldOf,camM,balance,MV,MM,TR,eul,turn,un,build,solve,skinFile,outFile,mir,rig,part,skinPoint,HAND,HERE,S,dot,sub,add,mu,cr,len,un,ang};
