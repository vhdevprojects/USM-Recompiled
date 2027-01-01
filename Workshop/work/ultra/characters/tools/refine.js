'use strict';
// Refines a figure: Loop subdivision on the welded surface, control points corrected so that the smooth surface
// goes back through the old corners (as far as opt.hold says). Texture places are halved linearly: every new
// triangle covers exactly its quarter of the old one in the picture, so no picture can shift.
// Bones and weights are carried by the same masks, at most 4 per corner. No new shape is invented.
const sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]],dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],len=a=>Math.hypot(a[0],a[1],a[2]),norm=a=>{const l=len(a)||1;return[a[0]/l,a[1]/l,a[2]/l]};
const EK=(a,b)=>a<b?a*2097152+b:b*2097152+a;
function weld(g){const id=new Map(),w=new Int32Array(g.V.length),grp=[];for(const t of g.T){const s=g.secs[t[3]],G=s.kind==='part'?'p'+s.index:'b';for(let k=0;k<3;k++)grp[t[k]]=G}
 g.V.forEach((v,i)=>{const k=grp[i]+v.p.map(x=>Math.round(x*5000)).join()+(g.sig?g.sig[i]:'');if(!id.has(k))id.set(k,id.size);w[i]=id.get(k)});return{w,n:id.size}}
// faces F: corners f*3 -> welded ids; sharp: set of edges
function edges(F){const E=new Map();for(let f=0;f<F.length;f+=3)for(let e=0;e<3;e++){const k=EK(F[f+e],F[f+(e+1)%3]);let q=E.get(k);if(!q)E.set(k,q=[]);q.push(f+e)}return E}
function rules(F,n,sharp,E){const nb=Array.from({length:n},()=>[]),cr=Array.from({length:n},()=>[]);for(const[k,q]of E){const a=Math.floor(k/2097152),b=k%2097152;nb[a].push(b);nb[b].push(a);if(sharp.has(k)){cr[a].push(b);cr[b].push(a)}}
 return{nb,cr}}
const beta=n=>n===3?3/16:(5/8-(3/8+Math.cos(2*Math.PI/n)/4)**2)/n;
function limit(C,R,D){const o=new Float64Array(C.length);const n=C.length/D;for(let v=0;v<n;v++){const nb=R.nb[v],cr=R.cr[v];if(!nb.length||cr.length>2){for(let d=0;d<D;d++)o[v*D+d]=C[v*D+d];continue}
  if(cr.length===2){for(let d=0;d<D;d++)o[v*D+d]=(4*C[v*D+d]+C[cr[0]*D+d]+C[cr[1]*D+d])/6;continue}
  const k=nb.length,x=1/(3/(8*beta(k))+k);for(let d=0;d<D;d++){let s=0;for(const j of nb)s+=C[j*D+d];o[v*D+d]=(1-k*x)*C[v*D+d]+x*s}}return o}
// one missing triangle (three open edges in a ring) is invisible while flat, but opens when the surface gets round: close it with the corners of its neighbours
function close3(g){const{w}=weld(g),E=new Map();g.T.forEach(t=>{const a=[w[t[0]],w[t[1]],w[t[2]]];if(a[0]===a[1]||a[1]===a[2]||a[0]===a[2])return;for(let k=0;k<3;k++)E.set(a[k]+','+a[(k+1)%3],[t,t[k],t[(k+1)%3]])});
 const open=new Map();for(const[k,v]of E){const[a,b]=k.split(',');if(!E.has(b+','+a))open.set(b,open.has(b)?null:[a,v])}
 const add=[],done=new Set();for(const[a,q]of open){if(!q||done.has(a))continue;const b=q[0],q2=open.get(b),c=q2&&q2[0],q3=c&&open.get(c);if(!q3||q3[0]!==a||c===a)continue;done.add(a).add(b).add(c);const t=q[1][0],near=(l)=>l.find(i=>t.includes(i))??l.sort((x,y)=>{const d=i=>Math.hypot(g.V[i].t[0]-g.V[t[0]].t[0],g.V[i].t[1]-g.V[t[0]].t[1]);return d(x)-d(y)})[0];
  add.push([near([q[1][2],q3[1][1]]),near([q[1][1],q2[1][2]]),near([q2[1][1],q3[1][2]]),t[3],false])}
 return add.length?{...g,T:[...g.T,...add]}:g}
function refine(g,opt={}){const EXI=g.ex&&new Map(g.V.map((v,i)=>[v,g.ex[i]])),M=g.ex?g.M:0;g=close3(g);const O={levels:2,hold:.85,rounds:6,angle:62,smoothUV:false,joint:2,uvRounds:3,swim:.15,...opt};const{w,n:n0}=weld(g);
 let F=[],sec=[],hid=[],cor=[],root=[];g.T.forEach((t,i)=>{const a=[w[t[0]],w[t[1]],w[t[2]]];if(a[0]===a[1]||a[1]===a[2]||a[0]===a[2])return;F.push(...a);sec.push(t[3]);hid.push(!!t[4]);root.push(i);for(let k=0;k<3;k++){const v=g.V[t[k]];cor.push([v.t[0],v.t[1],v.s[0],v.s[1]])}});
 let n=n0;{const pos=[];g.V.forEach((v,i)=>pos[w[i]]=v.p);const nrm=i=>norm(cross(sub(pos[F[i*3+1]],pos[F[i*3]]),sub(pos[F[i*3+2]],pos[F[i*3]])));const E0=edges(F),par=Int32Array.from(F,(_,i)=>i),fd=i=>{while(par[i]!==i)i=par[i]=par[par[i]];return i};const join=(a,b)=>{const f=(a/3|0)*3,h=(b/3|0)*3;for(const x of[a,f+(a%3+1)%3])for(const y of[b,h+(b%3+1)%3])if(F[x]===F[y])par[fd(x)]=fd(y)};
  for(const q of E0.values()){if(q.length!==4){for(let i=1;i<q.length;i++)join(q[0],q[i]);continue}const fw=q.filter(c=>F[c]<F[(c/3|0)*3+(c%3+1)%3]),bw=q.filter(c=>!fw.includes(c));if(fw.length!==2){for(let i=1;i<4;i++)join(q[0],q[i]);continue}const d=(a,b)=>dot(nrm(a/3|0),nrm(b/3|0));if(d(fw[0],bw[0])+d(fw[1],bw[1])>=d(fw[0],bw[1])+d(fw[1],bw[0])){join(fw[0],bw[0]);join(fw[1],bw[1])}else{join(fw[0],bw[1]);join(fw[1],bw[0])}}
  const seen=new Map(),used=new Set();const F0=Int32Array.from(F);for(let c=0;c<F.length;c++){const r=fd(c);if(!seen.has(r)){if(!used.has(F0[c])){used.add(F0[c]);seen.set(r,F0[c])}else seen.set(r,n++)}F[c]=seen.get(r)}}
 const own=[];const P0=new Float64Array(n*3);for(let c=0;c<F.length;c++){const v=g.V[g.T[root[c/3|0]][c%3]];own[F[c]]=v;for(let k=0;k<3;k++)P0[F[c]*3+k]=v.p[k]}const NB=g.inv.length;
 let W=Array.from({length:n},()=>null);own.forEach((v,i)=>{W[i]=new Map(v.w)});for(let i=0;i<n;i++)if(!W[i])W[i]=new Map([[0,1]]);
 // sharp edges: open borders, more than two faces, and a fold the artist made hard (corner normals apart) or very acute
 const at=v=>[P0[v*3],P0[v*3+1],P0[v*3+2]],fn=[];for(let f=0;f<F.length;f+=3)fn.push(norm(cross(sub(at(F[f+1]),at(F[f])),sub(at(F[f+2]),at(F[f])))));
 let E=edges(F),sharp=new Set();/* shoes: the edge round the bottom of the sole stays an edge, the profile is drawn right on it */let floor=9e9;if(O.sole)for(let i=1;i<P0.length;i+=3)floor=Math.min(floor,P0[i]);const cs=Math.cos(O.angle*Math.PI/180);const st={open:0,multi:0,hard:0};
 const origN=(f,v)=>{const t=g.T[root[f]];for(let k=0;k<3;k++)if(F[f*3+k]===v)return g.V[t[k]].n};
 for(const[k,q]of E){if(q.length===1){sharp.add(k);st.open++;continue}if(q.length>2){sharp.add(k);st.multi++;continue}
  const f=q[0]/3|0,h=q[1]/3|0,d=dot(fn[f],fn[h]),a=Math.floor(k/2097152),b=k%2097152,sp=dot(origN(f,a),origN(h,a))<.7&&dot(origN(f,b),origN(h,b))<.7;
  const kind=x=>g.secs[sec[x]].kind;const low=O.sole&&P0[a*3+1]<floor+O.sole&&P0[b*3+1]<floor+O.sole&&d<.5;if(low||(sp&&d<.8)||d<cs-.6||(kind(f)!==kind(h)&&(kind(f)==='eye'||kind(h)==='eye'||kind(f)==='mouth'||kind(h)==='mouth'))){sharp.add(k);st.hard++}}
 const UV=O.levels&&O.smoothUV?layout(F,cor,O):null;
 // control points
 let R=rules(F,n,sharp,E),C=Float64Array.from(P0);const rim=new Uint8Array(n);if(O.rim)for(const[k,q]of E)if(q.length===1)rim[Math.floor(k/2097152)]=rim[k%2097152]=1;for(let r=0;r<O.rounds;r++){const L=limit(C,R,3);for(let i=0;i<C.length;i++){const h=rim[i/3|0]?1:O.hold;C[i]+=.7*(P0[i]*h+limit0(i)*(1-h)-L[i])}}
 function limit0(i){limit0.L=limit0.L||limit(P0,R,3);return limit0.L[i]}
 const mult=new Uint8Array(n);for(const[k,q]of E)if(q.length>2&&g.secs[sec[q[0]/3|0]].kind!=='part'){mult[Math.floor(k/2097152)]=1;mult[k%2097152]=1}
 const mix0=W.map(m=>Math.max(...m.values())<.92);if(O.levels)for(let v=0,q=mix0.slice();v<n;v++)if(q[v])for(const j of R.nb[v])mix0[j]=true;
 if(O.levels)for(let r=0;r<O.joint+4;r++){const N=W.map((m,v)=>{const nb=R.nb[v];if(!nb.length||(R.cr[v].length&&!mult[v])||(r>=O.joint&&!mult[v]&&!mix0[v]))return m;const o=new Map();const add=(q,k)=>{for(const[b,x]of q)o.set(b,(o.get(b)||0)+x*k)};add(m,.5);for(const j of nb)add(W[j],.5/nb.length);return o});W=N}
 let XC=null,XF=null;if(M){const X0=new Float64Array(n*M);own.forEach((v,i)=>{const e=EXI.get(v);if(e)X0.set(e,i*M)});XC=Float64Array.from(X0);XF=X0;const L0=limit(X0,R,M);for(let r=0;r<O.rounds;r++){const L=limit(XC,R,M);for(let i=0;i<XC.length;i++)XC[i]+=.7*(X0[i]*O.hold+L0[i]*(1-O.hold)-L[i])}}
 let FL=P0;for(let l=0;l<O.levels;l++){const mid=new Map();let m=n;for(const k of E.keys())mid.set(k,m++);const X=new Float64Array(m*3),Y=new Array(m),Z=new Float64Array(m*3);Z.set(FL);const XX=M&&new Float64Array(m*M),XZ=M&&new Float64Array(m*M);if(M)XZ.set(XF);
  const mix=L=>{const o=new Map();for(const[v,q]of L)for(const[b,x]of W[v])o.set(b,(o.get(b)||0)+x*q);return o};
  for(let v=0;v<n;v++){const nb=R.nb[v],cr=R.cr[v];let L;if(!nb.length||cr.length>2)L=[[v,1]];else if(cr.length===2)L=[[v,.75],[cr[0],.125],[cr[1],.125]];else{const b=beta(nb.length);L=[[v,1-nb.length*b],...nb.map(j=>[j,b])]}
   for(const[j,q]of L){for(let c=0;c<3;c++)X[v*3+c]+=q*C[j*3+c];for(let c=0;c<M;c++)XX[v*M+c]+=q*XC[j*M+c]}Y[v]=l?mix(L):W[v]}
  const ns=new Set();for(const[k,q]of E){const a=Math.floor(k/2097152),b=k%2097152,x=mid.get(k);let L;if(sharp.has(k)){L=[[a,.5],[b,.5]];ns.add(EK(a,x));ns.add(EK(b,x))}else{const o=q.map(c=>F[(c/3|0)*3+(c%3+2)%3]);L=[[a,.375],[b,.375],[o[0],.125],[o[1],.125]]}
   for(const[j,z]of L){for(let c=0;c<3;c++)X[x*3+c]+=z*C[j*3+c];for(let c=0;c<M;c++)XX[x*M+c]+=z*XC[j*M+c]}for(let c=0;c<M;c++)XZ[x*M+c]=(XF[a*M+c]+XF[b*M+c])/2;for(let c=0;c<3;c++)Z[x*3+c]=(FL[a*3+c]+FL[b*3+c])/2;Y[x]=mix(L)}
  const F2=[],s2=[],h2=[],c2=[],r2=[];const h=(a,b)=>a.map((x,i)=>(x+b[i])/2);for(let f=0,i=0;f<F.length;f+=3,i++){const[a,b,c]=[F[f],F[f+1],F[f+2]],x=mid.get(EK(a,b)),y=mid.get(EK(b,c)),z=mid.get(EK(c,a)),A=cor[f],B=cor[f+1],D=cor[f+2],AB=h(A,B),BD=h(B,D),DA=h(D,A);
   F2.push(a,x,z, x,b,y, z,y,c, x,y,z);c2.push(A,AB,DA,AB,B,BD,DA,BD,D,AB,BD,DA);for(let k=0;k<4;k++){s2.push(sec[i]);h2.push(hid[i]);r2.push(root[i])}}
  F=F2;sec=s2;hid=h2;cor=c2;root=r2;n=m;C=X;W=Y;FL=Z;if(M){XC=XX;XF=XZ}sharp=ns;E=edges(F);R=rules(F,n,sharp,E)}
 let XL=M?(O.levels?limit(XC,R,M):XF):null;let L=O.levels?limit(C,R,3):P0;if(O.levels){const N=new Float64Array(L.length);for(let f=0;f<F.length;f+=3){const p=[0,1,2].map(k=>[L[F[f+k]*3],L[F[f+k]*3+1],L[F[f+k]*3+2]]),q=cross(sub(p[1],p[0]),sub(p[2],p[0]));for(let k=0;k<3;k++)for(let c=0;c<3;c++)N[F[f+k]*3+c]+=q[c]}
  const o=new Float64Array(L.length);for(let v=0;v<n;v++){const q=norm([N[v*3],N[v*3+1],N[v*3+2]]),d=[0,1,2].map(c=>L[v*3+c]-FL[v*3+c]),h=dot(q,d),s=R.cr[v].length?1:O.swim;for(let c=0;c<3;c++)o[v*3+c]=FL[v*3+c]+q[c]*h+(d[c]-q[c]*h)*s;for(let k=0;k<M;k+=3){const a=v*M+k,e=[0,1,2].map(c=>XL[a+c]-XF[a+c]),z=dot(q,e);for(let c=0;c<3;c++)XL[a+c]=XF[a+c]+q[c]*z+(e[c]-q[c]*z)*s}}L=o}
 if(O.levels){const pin=new Set();for(const[k,q]of E)if(q.length>2&&g.secs[sec[q[0]/3|0]].kind!=='part'){pin.add(Math.floor(k/2097152));pin.add(k%2097152)}for(let r=0;r<2;r++){const add=[...pin].flatMap(v=>R.nb[v]);for(const v of add)pin.add(v)}const L1=Float64Array.from(L);for(let r=0;r<4;r++){const M=[];for(const v of pin){const nb=R.nb[v],o=[0,0,0];for(const j of nb)for(let c=0;c<3;c++)o[c]+=L[j*3+c]/nb.length;M.push([v,o])}for(const[v,o]of M)for(let c=0;c<3;c++)L[v*3+c]+=.45*(o[c]-L[v*3+c])}
  // at most 3 mm: the step is meant for the forks between fingers; double cloth (hem of a coat) lost up to 8 cm here
  for(const v of pin){const d=[0,1,2].map(c=>L[v*3+c]-L1[v*3+c]),h=Math.hypot(...d);if(h>.003)for(let c=0;c<3;c++)L[v*3+c]=L1[v*3+c]+d[c]*.003/h}}
 // cones left where three or more faces met (between fingers): even out place and bones around them
 if(O.levels){const body=new Uint8Array(n);F.forEach((v,c)=>{const k=g.secs[sec[c/3|0]].kind;if(k==='body'||k==='plain')body[v]=1});/* pointed things (a visor) keep their points */if(O.points)F.forEach((v,c)=>{if(O.points.test(g.secs[sec[c/3|0]].mat))body[v]=0});/* soles are flat and keep their edge */if(O.sole)for(let v=0;v<n;v++)if(FL[v*3+1]<floor+O.sole){body[v]=0;for(let c=0;c<3;c++)L[v*3+c]=FL[v*3+c]}const m0=new Uint8Array(n);for(const[k,q]of E)if(q.length>2){m0[Math.floor(k/2097152)]=1;m0[k%2097152]=1}
  const cone=v=>{const nb=R.nb[v],m=[0,0,0];for(const j of nb){const d=[0,1,2].map(c=>L[j*3+c]-L[v*3+c]),h=Math.hypot(...d)||1;for(let c=0;c<3;c++)m[c]+=d[c]/h}return Math.hypot(...m)/nb.length};
  let near=[...m0.keys()].filter(v=>body[v]&&R.nb[v].length>3&&(m0[v]||cone(v)>.44));const zone=new Set(near);for(let r=0;r<4;r++){const a=[];for(const v of near)for(const j of R.nb[v])if(!zone.has(j)&&body[j]){zone.add(j);a.push(j)}near=a}
  const L0=Float64Array.from(L);for(let r=0;r<14;r++){const M=[];for(const v of zone)if(cone(v)>.36){const nb=R.nb[v],o=[0,0,0];for(const j of nb)for(let c=0;c<3;c++)o[c]+=L[j*3+c]/nb.length;M.push([v,o])}if(!M.length)break;for(const[v,o]of M)for(let c=0;c<3;c++)L[v*3+c]+=.6*(o[c]-L[v*3+c])}
  /* never further than 8 mm */for(const v of zone){const d=[0,1,2].map(c=>L[v*3+c]-L0[v*3+c]),h=Math.hypot(...d);if(h>.008)for(let c=0;c<3;c++)L[v*3+c]=L0[v*3+c]+d[c]*.008/h}
  for(let r=0;r<5;r++){const M=[];for(const v of zone){const nb=R.nb[v],o=new Map();const add=(q,x)=>{for(const[b,y]of q)o.set(b,(o.get(b)||0)+y*x)};add(W[v],.4);for(const j of nb)add(W[j],.6/nb.length);M.push([v,o])}for(const[v,o]of M)W[v]=o}}
 // distance to the nearest open edge (hem of coats and hoods), at most 5 cm
 const HD=new Float32Array(n).fill(9);{const op=new Set();for(const[k,q]of E)if(q.length===1){op.add(Math.floor(k/2097152));op.add(k%2097152)}let q=[...op];for(const v of q)HD[v]=0;for(let r=0;r<40&&q.length;r++){const o=new Set();for(const v of q)for(const j of R.nb[v]){const d=HD[v]+Math.hypot(L[v*3]-L[j*3],L[v*3+1]-L[j*3+1],L[v*3+2]-L[j*3+2]);if(d<HD[j]-1e-6&&d<.05){HD[j]=d;o.add(j)}}q=[...o]}}
 if(UV)cor=UV.cor;
 // outline direction: mean normal of the place, also across hard edges
 const ON=new Float64Array(L.length);
 // normals by smooth groups around each corner
 const FN=[];const ang=new Float64Array(F.length);for(let f=0;f<F.length;f+=3){const p=[0,1,2].map(k=>[L[F[f+k]*3],L[F[f+k]*3+1],L[F[f+k]*3+2]]);FN.push(norm(cross(sub(p[1],p[0]),sub(p[2],p[0]))));for(let k=0;k<3;k++){const a=norm(sub(p[(k+1)%3],p[k])),b=norm(sub(p[(k+2)%3],p[k]));ang[f+k]=Math.acos(Math.max(-1,Math.min(1,dot(a,b))))}}
 const par=new Int32Array(F.length).map((_,i)=>i),find=i=>{while(par[i]!==i)i=par[i]=par[par[i]];return i};
 for(const[k,q]of E){if(q.length!==2||sharp.has(k))continue;const[a,b]=q,f=(a/3|0)*3,h=(b/3|0)*3;for(const x of[a,f+(a%3+1)%3])for(const y of[b,h+(b%3+1)%3])if(F[x]===F[y])par[find(x)]=find(y)}
 const acc=new Map();for(let c=0;c<F.length;c++){const r=find(c);let a=acc.get(r);if(!a)acc.set(r,a=[0,0,0]);const q=FN[c/3|0];for(let i=0;i<3;i++){a[i]+=q[i]*ang[c];ON[F[c]*3+i]+=q[i]*ang[c]}}
 // calm direction for the light tones: small bumps of the mesh must not catch their own highlight
 for(let r=0;r<O.levels*8;r++){const N=new Float64Array(ON.length);for(let v=0;v<n;v++){const l=Math.hypot(ON[v*3],ON[v*3+1],ON[v*3+2])||1;for(let c=0;c<3;c++)ON[v*3+c]/=l}for(let v=0;v<n;v++){const nb=R.nb[v];for(let c=0;c<3;c++){let t=ON[v*3+c];for(const j of nb)t+=ON[j*3+c];N[v*3+c]=t}}ON.set(N)}
 // the winding of the game may be the other way round
 let turn=0;for(let i=0;i<g.T.length;i+=7){const t=g.T[i],v=t.slice(0,3).map(k=>g.V[k]);turn+=Math.sign(dot(cross(sub(v[1].p,v[0].p),sub(v[2].p,v[0].p)),v[0].n))}const sg=turn<0?-1:1;
 const top=W.map(x=>{let a=[...x].filter(q=>q[1]>1e-4).sort((p,q)=>q[1]-p[1]).slice(0,4);const s=a.reduce((p,q)=>p+q[1],0);return a.map(q=>[q[0],q[1]/s])});
 const map=new Map(),V=[],T=[],full=O.keepHidden;for(let f=0,i=0;f<F.length;f+=3,i++){if(hid[i]&&!full)continue;const t=[];for(let k=0;k<3;k++){const c=f+k,key=F[c]+'|'+find(c)+'|'+cor[c].map(x=>x.toFixed(6)).join();let v=map.get(key);if(v===undefined){v=V.length;map.set(key,v);const N=norm(acc.get(find(c)));V.push({p:[L[F[c]*3],L[F[c]*3+1],L[F[c]*3+2]],n:N.map(x=>x*sg),o:norm([ON[F[c]*3],ON[F[c]*3+1],ON[F[c]*3+2]]).map(x=>x*sg),t:cor[c].slice(0,2),s:cor[c].slice(2),w:top[F[c]],id:F[c],h:HD[F[c]],g:find(c),x:M?XL.subarray(F[c]*M,F[c]*M+M):null})}t.push(v)}T.push([...t,sec[i],false])}
 // how far did the old corners move, how many cracks
 let far=0,sum=0,cn=0;const uvMove=UV?UV.moved:0;for(let v=0;v<own.length;v++){const d=Math.hypot(L[v*3]-P0[v*3],L[v*3+1]-P0[v*3+1],L[v*3+2]-P0[v*3+2]);far=Math.max(far,d);sum+=d;cn++}
 let open=0;for(const q of E.values())if(q.length===1)open++;
 return{f:g.f,suit:g.suit,V,T,secs:g.secs,inv:g.inv,dir:g.dir,m:g.m,info:{before:g.T.filter(t=>!t[4]).length,after:T.length,corners:V.length,...st,openAfter:open,cracks:open-st.open*2**O.levels,uvFlipped:UV?UV.flipped:0,uvMovedMax:+(uvMove||0).toFixed(5),moved:+(sum/cn).toFixed(5),movedMax:+far.toFixed(5)}}}
function layout(F,cor,O){const D=4,id=new Map(),G=new Int32Array(F.length),pts=[];for(let c=0;c<F.length;c++){const k=F[c]+'|'+cor[c].map(x=>x.toFixed(6)).join();if(!id.has(k)){id.set(k,pts.length);pts.push(cor[c])}G[c]=id.get(k)}
 let n=pts.length,A=Float64Array.from(pts.flat()),g=[...G],E=edges(g),sharp=new Set();for(const[k,q]of E)if(q.length!==2)sharp.add(k);
 const area=(X,a,b,c,o)=>(X[b*D+o]-X[a*D+o])*(X[c*D+o+1]-X[a*D+o+1])-(X[c*D+o]-X[a*D+o])*(X[b*D+o+1]-X[a*D+o+1]);
 // mirrored layouts fold over at the middle of the body, flat ones have no area: both are borders
 for(const[k,q]of E)if(q.length===2){const x=q.map(c=>{const t=(c/3|0)*3;return area(A,g[t],g[t+1],g[t+2],0)});if(!(x[0]*x[1]>0)||Math.max(...x.map(Math.abs))/Math.min(...x.map(Math.abs))>12)sharp.add(k)}
 // a border point stays where it is, so neighbouring patches keep meeting at the same texels
 const fix=new Uint8Array(n);for(const k of sharp){fix[Math.floor(k/2097152)]=1;fix[k%2097152]=1}
 let rl=rules(g,n,new Set(),E),fx=fix;const lim=C=>{const o=limit(C,rl,D);for(let v=0;v<n;v++)if(fx[v])for(let d=0;d<D;d++)o[v*D+d]=C[v*D+d];return o};
 let C=Float64Array.from(A);for(let r=0;r<O.uvRounds;r++){const l=lim(C);for(let i=0;i<C.length;i++)C[i]+=.7*(A[i]-l[i])}
 let lin=A;for(let l=0;l<O.levels;l++){const mid=new Map();let m=n;for(const k of E.keys())mid.set(k,m++);const X=new Float64Array(m*D),Y=new Float64Array(m*D),f2=new Uint8Array(m);Y.set(lin);for(let v=0;v<n;v++){const nb=rl.nb[v];f2[v]=fx[v];const b=fx[v]||!nb.length?0:beta(nb.length);for(let d=0;d<D;d++){let t=0;if(b)for(const j of nb)t+=C[j*D+d];X[v*D+d]=C[v*D+d]*(1-nb.length*b)+b*t}}
  const ns=new Set();for(const[k,q]of E){const a=Math.floor(k/2097152),b=k%2097152,x=mid.get(k),sh=sharp.has(k);if(sh){f2[x]=1;ns.add(EK(a,x));ns.add(EK(b,x))}const o=sh?null:q.map(c=>g[(c/3|0)*3+(c%3+2)%3]);for(let d=0;d<D;d++){Y[x*D+d]=(lin[a*D+d]+lin[b*D+d])/2;X[x*D+d]=sh?Y[x*D+d]:.375*(C[a*D+d]+C[b*D+d])+.125*(C[o[0]*D+d]+C[o[1]*D+d])}}
  const h=[];for(let c=0;c<g.length;c+=3){const[a,b,e]=[g[c],g[c+1],g[c+2]],x=mid.get(EK(a,b)),y=mid.get(EK(b,e)),z=mid.get(EK(e,a));h.push(a,x,z,x,b,y,z,y,e,x,y,z)}g=h;n=m;C=X;lin=Y;fx=f2;sharp=ns;E=edges(g);rl=rules(g,n,new Set(),E)}
 let P=lim(C),flipped=0;// where a triangle would turn over in the picture, its corners go back to the linear place
 for(let pass=0;pass<4;pass++){let bad=0;for(let c=0;c<g.length;c+=3)for(const o of[0,2]){const p=area(lin,g[c],g[c+1],g[c+2],o),q=area(P,g[c],g[c+1],g[c+2],o);if(Math.abs(p)>1e-12&&q/p<.15){bad++;for(let k=0;k<3;k++)for(let d=0;d<D;d++)P[g[c+k]*D+d]=lin[g[c+k]*D+d]}}if(!pass)flipped=bad;if(!bad)break}
 let moved=0;for(let i=0;i<P.length;i++)moved=Math.max(moved,Math.abs(P[i]-lin[i]));return{cor:g.map(v=>[...P.slice(v*D,v*D+D)]),flipped,moved}}
module.exports={refine,weld,edges};
if(require.main===module){const S=require('./source.js');for(const a of process.argv.slice(2)){const[f,s]=a.split('/');const g=S.figure(f,s||undefined);for(const levels of[1,2])console.log(a,levels,JSON.stringify(refine(g,{levels}).info))}}
