'use strict';
// One picture for the whole person: the mesh is cut into flat pieces (seen along x, y or z), packed into a square.
// Every texel knows its place on the body, so cloth patterns, folds and faces are painted in space and have no seams.
const{unit,cross,sub,dot,add}=require('./fit.js');
function atlas(g,size,dens){const key=p=>p.map(x=>Math.round(x*5000)).join(),n=g.T.length,E=new Map();
 const N=g.T.map(t=>{const[a,b,c]=t.slice(0,3).map(i=>g.V[i]);let q=cross(sub(b.p,a.p),sub(c.p,a.p));const m=add(add(a.n,b.n),c.n);if(dot(q,m)<0)q=q.map(x=>-x);const l=Math.hypot(...q);return l>1e-12?q.map(x=>x/l):unit(m)}),area=g.T.map(t=>{const[a,b,c]=t.slice(0,3).map(i=>g.V[i].p);return Math.hypot(...cross(sub(b,a),sub(c,a)))/2});
 g.T.forEach((t,i)=>{for(let k=0;k<3;k++){const a=key(g.V[t[k]].p),b=key(g.V[t[(k+1)%3]].p),q=a<b?a+'|'+b:b+'|'+a;if(!E.has(q))E.set(q,[]);E.get(q).push(i)}});
 const nb=g.T.map(()=>[]);for(const q of E.values())for(const a of q)for(const b of q)if(a!==b&&g.T[a][3]!==undefined&&g.group(g.T[a][3])===g.group(g.T[b][3])&&dot(N[a],N[b])>-.2)nb[a].push(b);
 let S=N.map(x=>[...x]);for(let r=0;r<3;r++)S=S.map((x,i)=>{let o=x.map(v=>v*area[i]*2);for(const j of nb[i])o=add(o,S[j].map(v=>v*area[j]));return unit(o)});
 const D=[[1,0,0],[-1,0,0],[0,1,0],[0,-1,0],[0,0,1],[0,0,-1]];const bias=[1,1,.92,.92,1.06,1.06];let lab=S.map((s,i)=>{let b=0,m=-9;D.forEach((d,k)=>{const v=(dot(s,d)+.4*dot(N[i],d))*bias[k];if(v>m){m=v;b=k}});return b});
 for(let r=0;r<4;r++)lab=lab.map((l,i)=>{const c=new Map([[l,1.4]]);for(const j of nb[i])if(dot(N[i],D[lab[j]])>.15)c.set(lab[j],(c.get(lab[j])||0)+1);return[...c].sort((a,b)=>b[1]-a[1])[0][0]});
 let ch,cs;const comp=()=>{ch=new Int32Array(n).fill(-1);cs=[];for(let i=0;i<n;i++){if(ch[i]>=0)continue;const q=[i],id=cs.length;ch[i]=id;for(let h=0;h<q.length;h++)for(const j of nb[q[h]])if(ch[j]<0&&lab[j]===lab[i]){ch[j]=id;q.push(j)}cs.push(q)}};comp();
 for(let r=0;r<6;r++){let ch2=0;for(const q of cs)if(q.length<6){const c=new Map();for(const i of q)for(const j of nb[i])if(ch[j]!==ch[i])c.set(lab[j],(c.get(lab[j])||0)+1);const b=[...c].sort((a,b)=>b[1]-a[1]).find(([l])=>q.every(i=>dot(N[i],D[l])>.05));if(b){for(const i of q)lab[i]=b[0];ch2++}}comp();if(!ch2)break}
 // flat pieces -> packed
 const flat=(p,l)=>l<2?[p[2]*(l?1:-1),-p[1]]:l<4?[p[0],p[2]*(l===2?1:-1)]:[p[0]*(l===4?1:-1),-p[1]];
 const box=cs.map((q,id)=>{let a=9e9,b=-9e9,c=9e9,d=-9e9;const k=dens(g,q);for(const i of q)for(let v=0;v<3;v++){const[x,y]=flat(g.V[g.T[i][v]].p,lab[i]);a=Math.min(a,x);b=Math.max(b,x);c=Math.min(c,y);d=Math.max(d,y)}return{id,a,c,w:b-a,h:d-c,k}});
 const pad=4;const pack=s=>{const L=box.map(b=>({b,w:Math.ceil(b.w*b.k*s)+pad*2,h:Math.ceil(b.h*b.k*s)+pad*2,r:false}));for(const l of L)if(l.h>l.w)[l.w,l.h,l.r]=[l.h,l.w,true];L.sort((x,y)=>y.h-x.h);const sky=new Int32Array(size);for(const l of L){let by=1e9,bx=0;for(let x=0;x+l.w<=size;x+=4){let y=0;for(let i=0;i<l.w;i+=2)if(sky[x+i]>y)y=sky[x+i];if(sky[x+l.w-1]>y)y=sky[x+l.w-1];if(y<by){by=y;bx=x}}if(by+l.h>size)return null;l.x=bx;l.y=by;for(let i=0;i<l.w;i++)sky[bx+i]=by+l.h}return L};
 let s=1,L=null;while(!(L=pack(s))){s*=.96;if(s<.05)throw Error('does not fit')}for(let u=s*1.03;u<3;u*=1.03){const q=pack(u);if(!q)break;L=q;s=u}
 const pl=[];for(const l of L)pl[l.b.id]=l;
 const V=[],T=[],map=new Map();g.T.forEach((t,i)=>{const l=pl[ch[i]],b=l.b,o=[];for(let v=0;v<3;v++){const k=t[v]+'|'+ch[i];if(!map.has(k)){const[x,y]=flat(g.V[t[v]].p,lab[i]);let u=(x-b.a)*b.k*s+pad,w=(y-b.c)*b.k*s+pad;if(l.r)[u,w]=[w,u];map.set(k,V.length);V.push({...g.V[t[v]],s:[(l.x+u)/size,(l.y+w)/size]})}o.push(map.get(k))}T.push([...o,t[3],false])});
 return{...g,V,T,info2:{pieces:cs.length,density:Math.round(s*dens.base)}}}
// texel -> place. mesh with s = place in the atlas, t = place in the picture of the game
function bake(g,size,paint){const im={w:size,h:size,data:new Uint8Array(size*size*4)},full=new Uint8Array(size*size);
 g.T.forEach(t=>{const v=t.slice(0,3).map(i=>g.V[i]),P=v.map(q=>[q.s[0]*size-.5,q.s[1]*size-.5]),A=(P[1][0]-P[0][0])*(P[2][1]-P[0][1])-(P[2][0]-P[0][0])*(P[1][1]-P[0][1]);if(Math.abs(A)<1e-9)return;
  const x0=Math.max(0,Math.floor(Math.min(...P.map(p=>p[0]))-1)),x1=Math.min(size-1,Math.ceil(Math.max(...P.map(p=>p[0]))+1)),y0=Math.max(0,Math.floor(Math.min(...P.map(p=>p[1]))-1)),y1=Math.min(size-1,Math.ceil(Math.max(...P.map(p=>p[1]))+1));
  for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){let a=((P[1][0]-x)*(P[2][1]-y)-(P[2][0]-x)*(P[1][1]-y))/A,b=((P[2][0]-x)*(P[0][1]-y)-(P[0][0]-x)*(P[2][1]-y))/A,c=1-a-b;const m=Math.min(a,b,c),e=-1.2/Math.sqrt(Math.abs(A));if(m<Math.min(e,-.02))continue;const o=y*size+x,q=m>=-1e-4?2:1;if(full[o]>q||full[o]===2)continue;full[o]=q;
   const mix=(k,n)=>{const r=[];for(let i=0;i<n;i++)r.push(v[0][k][i]*a+v[1][k][i]*b+v[2][k][i]*c);return r};const C=paint({p:mix('p',3),n:unit(mix('n',3)),t:mix('t',2),q:v[0].q?mix('q',3):null,sec:t[3]});im.data[o*4]=C[0];im.data[o*4+1]=C[1];im.data[o*4+2]=C[2];im.data[o*4+3]=C[3]===undefined?255:C[3]}});
 // edges run on into the gaps
 for(let r=0;r<6;r++){const add=[];for(let y=0;y<size;y++)for(let x=0;x<size;x++){const o=y*size+x;if(full[o])continue;for(const[i,j]of[[1,0],[-1,0],[0,1],[0,-1]]){const X=x+i,Y=y+j;if(X<0||Y<0||X>=size||Y>=size)continue;if(full[Y*size+X]){add.push([o,Y*size+X]);break}}}for(const[o,q]of add){full[o]=1;im.data.copyWithin(o*4,q*4,q*4+4)}}
 return im}
module.exports={atlas,bake};
