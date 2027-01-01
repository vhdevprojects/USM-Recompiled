// Fewer triangles for figures far away, for shape.js. Runs in the page and in Node.js.
(function (K) {
'use strict';
// Fewer triangles: corners slide onto a neighbour (never to a new place), so picture places, bones, normals and face shapes stay those of the fine figure.
// Edges in the picture, between materials and at open borders only shorten along themselves. r: {V:[{p,n,o,t,w,x,id}],T:[[a,b,c,sec]]}
const dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]],cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
class Heap{constructor(){this.k=[];this.v=[]}push(k,v){const K=this.k,V=this.v;let i=K.length;K.push(k);V.push(v);while(i){const p=i-1>>1;if(K[p]<=k)break;K[i]=K[p];V[i]=V[p];i=p}K[i]=k;V[i]=v}pop(){const K=this.k,V=this.v,r=V[0],k=K.pop(),v=V.pop(),n=K.length;if(n){let i=0;for(;;){let c=2*i+1;if(c>=n)break;if(c+1<n&&K[c+1]<K[c])c++;if(K[c]>=k)break;K[i]=K[c];V[i]=V[c];i=c}K[i]=k;V[i]=v}return r}get n(){return this.k.length}}
// targets: falling list of triangle counts -> list of triangle lists
function reduce(r,targets){const V=r.V,T=r.T.filter(t=>!t[4]).map(t=>[...t]),n=1+V.reduce((m,v)=>Math.max(m,v.id),0),P=new Array(n),Q=new Float64Array(n*10),VT=Array.from({length:n},()=>[]),live=new Uint8Array(T.length).fill(1),id=V.map(v=>v.id);V.forEach(v=>{P[v.id]=v.p});
 let count=0;const plane=(q,N,d,w)=>{const[a,b,c]=N,o=q*10;Q[o]+=w*a*a;Q[o+1]+=w*a*b;Q[o+2]+=w*a*c;Q[o+3]+=w*a*d;Q[o+4]+=w*b*b;Q[o+5]+=w*b*c;Q[o+6]+=w*b*d;Q[o+7]+=w*c*c;Q[o+8]+=w*c*d;Q[o+9]+=w*d*d},cost=(q,p)=>{const[x,y,z]=p,o=q*10;return Q[o]*x*x+2*Q[o+1]*x*y+2*Q[o+2]*x*z+2*Q[o+3]*x+Q[o+4]*y*y+2*Q[o+5]*y*z+2*Q[o+6]*y+Q[o+7]*z*z+2*Q[o+8]*z+Q[o+9]};
 const EK=(a,b)=>a<b?a*2097152+b:b*2097152+a,E=new Map(),area=new Float64Array(n);
 T.forEach((t,i)=>{const[a,b,c]=[id[t[0]],id[t[1]],id[t[2]]];if(a===b||b===c||a===c){live[i]=0;return}count++;const N=cross(sub(P[b],P[a]),sub(P[c],P[a])),l=Math.hypot(...N);for(const q of[a,b,c]){VT[q].push(i);area[q]+=l/6}if(l>1e-14){const u=N.map(x=>x/l),d=-dot(u,P[a]);for(const q of[a,b,c])plane(q,u,d,l/6)}for(let k=0;k<3;k++){const e=EK(id[t[k]],id[t[(k+1)%3]]);(E.get(e)||E.set(e,[]).get(e)).push(i*3+k)}});
 // edges that must keep their line: open, between materials, seams of the picture
 for(const[e,L]of E){const f=c=>[T[c/3|0][c%3],T[c/3|0][(c%3+1)%3]];let hard=L.length!==2;if(!hard){const[a,b]=f(L[0]),[c,d]=f(L[1]);hard=T[L[0]/3|0][3]!==T[L[1]/3|0][3]||!(a===d&&b===c)}if(!hard)continue;const[a,b]=f(L[0]),A=P[id[a]],B=P[id[b]],D=sub(B,A),l=Math.hypot(...D);if(l<1e-9)continue;const n0=V[a].o||V[a].n,M=cross(D,n0),m=Math.hypot(...M);if(m<1e-12)continue;const u=M.map(x=>x/m),w=l*l*(L.length===1?3:.6);for(const q of[id[a],id[b]])plane(q,u,-dot(u,A),w)}
 // moves of the face shapes that differ between two neighbours, and bones
 const rep=new Int32Array(n).fill(-1);V.forEach((v,i)=>{if(rep[v.id]<0)rep[v.id]=i});const moves=new Uint8Array(n);if(r.M)V.forEach(v=>{if(v.x&&!moves[v.id])for(const y of v.x)if(y){moves[v.id]=1;break}});
 const extra=(a,b)=>{const x=V[rep[a]],y=V[rep[b]];let s=0;if(moves[a]||moves[b]){const f=x.x,g=y.x;let m=0;for(let k=3;k<f.length;k+=3){const u=f[k]-g[k],v=f[k+1]-g[k+1],w=f[k+2]-g[k+2];m=Math.max(m,u*u+v*v+w*w)}s+=.35*m}let d=0;for(const[b0,w]of x.w){const q=y.w.find(z=>z[0]===b0);d+=Math.abs(w-(q?q[1]:0))}s+=(.006*d)**2;const no=1-Math.max(-1,Math.min(1,dot(x.n,y.n)));s+=(.0035*no)**2;return s*(area[a]+1e-7)};
 const ver=new Int32Array(n),H=new Heap(),put=(a,b)=>{const c=Math.max(0,cost(a,P[b])+cost(b,P[b]))+extra(a,b);H.push(c+1e-12*Math.hypot(...sub(P[a],P[b])),[a,b,ver[a],ver[b]])};
 for(const e of E.keys()){const a=Math.floor(e/2097152),b=e%2097152;put(a,b);put(b,a)}
 const into=Int32Array.from({length:n},(_,i)=>i),out=[],snap=()=>out.push({T:T.filter((_,i)=>live[i]).map(t=>[...t]),into:into.slice()});let k=0;while(k<targets.length&&count<=targets[k]){snap();k++}
 const ring=a=>{const s=new Set();for(const t of VT[a])for(let q=0;q<3;q++)s.add(id[T[t][q]]);s.delete(a);return s};
 while(k<targets.length&&H.n){const[a,b,va,vb]=H.pop();if(ver[a]!==va||ver[b]!==vb||into[a]!==a||into[b]!==b)continue;
  const both=VT[a].filter(t=>T[t].slice(0,3).some(c=>id[c]===b));if(!both.length)continue;const map=new Map();let ok=true;for(const t of both){const ca=T[t].find((c,i)=>i<3&&id[c]===a),cb=T[t].find((c,i)=>i<3&&id[c]===b);if(map.has(ca)&&map.get(ca)!==cb){ok=false;break}map.set(ca,cb)}if(!ok)continue;
  const rest=VT[a].filter(t=>!both.includes(t));if(!rest.length)continue;
  // open border: only along itself
  const ra=ring(a),rb=ring(b);let open=false;for(const q of ra){let c=0;for(const t of VT[a])if(T[t].slice(0,3).some(x=>id[x]===q))c++;if(c===1)open=true}if(open&&both.length!==1)continue;if(!open&&both.length!==2)continue;
  let common=0;for(const q of ra)if(rb.has(q))common++;if(common!==both.length)continue;
  for(const t of rest){const x=T[t],c=x.find((c,i)=>i<3&&id[c]===a);if(!map.has(c)){ok=false;break}const p=x.slice(0,3).map(c=>P[id[c]]),q=x.slice(0,3).map(c=>id[c]===a?P[b]:P[id[c]]),N=cross(sub(p[1],p[0]),sub(p[2],p[0])),M=cross(sub(q[1],q[0]),sub(q[2],q[0])),ln=Math.hypot(...N),lm=Math.hypot(...M);if(lm<1e-12||dot(N,M)<.35*ln*lm){ok=false;break}
   /* no needles */const e=Math.max(...[0,1,2].map(i=>Math.hypot(...sub(q[i],q[(i+1)%3]))));if(lm/(e*e)<.02&&ln/(e*e)>lm/(e*e)){ok=false;break}}
  if(!ok)continue;
  for(const t of both){live[t]=0;count--;for(let i=0;i<3;i++){const q=id[T[t][i]];if(q!==a)VT[q]=VT[q].filter(x=>x!==t)}}for(const t of rest){for(let i=0;i<3;i++)if(id[T[t][i]]===a)T[t][i]=map.get(T[t][i]);VT[b].push(t)}VT[a]=[];into[a]=b;for(let i=0;i<10;i++)Q[b*10+i]+=Q[a*10+i];area[b]+=area[a];ver[a]++;ver[b]++;for(const q of ring(b)){put(b,q);put(q,b)}
  while(k<targets.length&&count<=targets[k]){snap();k++}}
 while(k<targets.length){snap();k++}
 // how far the fine surface lies from each step
 for(const s of out){const A=new Map();s.T.forEach(t=>{for(let i=0;i<3;i++){const q=id[t[i]];(A.get(q)||A.set(q,[]).get(q)).push(t)}});const d=[];for(let i=0;i<n;i++){if(!P[i]||!VT)continue;let q=i;while(s.into[q]!==q)q=s.into[q];if(q===i)continue;let e=9;const seen=new Set(A.get(q)||[]);for(const t of[...seen])for(let z=0;z<3;z++)for(const u of A.get(id[t[z]])||[])seen.add(u);for(const t of seen)e=Math.min(e,far(P[i],t.slice(0,3).map(c=>P[id[c]])));if(e<9)d.push(e)}d.sort((x,y)=>x-y);s.mean=d.length?d.reduce((a,x)=>a+x,0)/d.length:0;s.p99=d.length?d[d.length*.99|0]:0;s.max=d.length?d[d.length-1]:0}
 return out}
function far(p,[a,b,c]){const e=sub(b,a),f=sub(c,a),w=sub(p,a),aa=dot(e,e),dd=dot(f,f),ad=dot(e,f),x=dot(w,e),y=dot(w,f),D=aa*dd-ad*ad;if(D>1e-20){const u=(dd*x-ad*y)/D,v=(aa*y-ad*x)/D;if(u>=0&&v>=0&&u+v<=1)return Math.hypot(...[0,1,2].map(k=>w[k]-u*e[k]-v*f[k]))}let r=9;for(const[i,j]of[[a,b],[b,c],[c,a]]){const d=sub(j,i),s=Math.max(0,Math.min(1,dot(sub(p,i),d)/(dot(d,d)||1)));r=Math.min(r,Math.hypot(...[0,1,2].map(k=>p[k]-i[k]-s*d[k])))}return r}
K.reduce = reduce; if (typeof module !== "undefined" && typeof window === "undefined") module.exports = { reduce };
})(typeof window !== "undefined" ? window.KIT = window.KIT || {} : {});
