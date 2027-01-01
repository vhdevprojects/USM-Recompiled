'use strict';const USM_ROOT=require('../../../../root.js');
// Takes a civilian of the missions (GMU_*, finer model of the game itself) and fits it onto the skeleton of the people in
// the streets (ped_male / ped_fem, 21 bones): same joints, same height, same origin. Result: plain mesh as in figures\tools\source.js
const P=require((USM_ROOT+'work/people/tools/ped.js')),{Q}=P,FG=Q.FG;
const sub=(a,b)=>a.map((x,i)=>x-b[i]),add=(a,b)=>a.map((x,i)=>x+b[i]),mul=(a,k)=>a.map(x=>x*k),dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],len=a=>Math.hypot(...a),unit=a=>mul(a,1/(len(a)||1)),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const smooth=(a,b,x)=>{x=Math.max(0,Math.min(1,(x-a)/(b-a)));return x*x*(3-2*x)};
// bones of the finer skeletons: spine up to the head, arms (clavicle, upper, fore, hand, fingers first..last, forearm twist), legs
const SK={mns:{spine:[0,1,2,3],neck:4,head:[5,6],arm:[{c:7,u:8,f:9,h:10,fi:[11,26],tw:[27,28]},{c:29,u:30,f:31,h:32,fi:[33,48],tw:[49,50]}],leg:[[51,52,53,54],[55,56,57,58]]},
 wms:{spine:[0,1,2,3,4],neck:5,head:[6,7],arm:[{c:8,u:9,f:10,h:11,fi:[12,27],tw:[28,29]},{c:30,u:31,f:32,h:33,fi:[34,49],tw:[50,51]}],leg:[[52,53,54,55],[56,57,58,59]]}};
const PED={arm:[[5,6,7,8],[9,10,11,12]],leg:[[13,14,15,16],[17,18,19,20]]};
function inverse(b,m,n){const o=[],fl=k=>b.readFloatLE(k);for(let k=0;k<n;k++){const a=m+k*64,M=(r,c)=>fl(a+r*16+c*4),RR=[0,1,2].map(r=>[0,1,2].map(c=>M(c,r)));o.push({R:RR,t:[0,1,2].map(c=>-(M(3,0)*RR[0][c]+M(3,1)*RR[1][c]+M(3,2)*RR[2][c]))})}return o}
function load(pack,mesh){const k='f_'+pack+mesh;FG.FIG[k]=[pack,mesh];const g=FG.load(k),q=P.K.parse(pack),e=q.tl.meshfile.find(m=>P.K.nm(m.h).toUpperCase()===mesh),b=q.b.subarray(e.off,e.off+e.size),u=x=>b.readUInt32LE(x);let m;for(let i=0;i<u(8);i++)if(u(0x20+i*12)>>>24===2){m=u(0x24+i*12);break}return{g,key:k,inv:inverse(b,u(m+20),u(m+16))}}
// parts -> {V:[{p,n,t,s,w}],T:[[a,b,c,sec]],secs}
function flat(L,parts){const V=[],T=[],secs=[];for(const i of parts)for(const s of L.g.lods[i].secs){const o=V.length;for(const v of s.V)V.push({p:[...v.p],n:[...v.n],t:[...v.t],s:[0,0],w:v.w.map(x=>[...x])});for(const t of s.T)T.push([o+t[0],o+t[1],o+t[2],secs.length,false]);secs.push({mat:s.mat,tex:(s.m||{}).tex,shade:(s.m||{}).shade,tint:(s.m||{}).tint,point:(s.m||{}).point,solid:/solid/i.test((s.m||{}).shader||''),shader:(s.m||{}).shader,kind:/eye|teeth/i.test(s.mat)&&/eye_/i.test((s.m||{}).tex||'')?'eye':'plain',index:secs.length,part:i})}return{V,T,secs}}
// rotation that turns direction a into b
function turn(a,b){a=unit(a);b=unit(b);const v=cross(a,b),c=dot(a,b),k=1/(1+c);return p=>{const x=cross(v,p);return add(add(p,x),mul(cross(v,x),k))}}
// piece from joint S-E to s-e: turned, stretched along the bone, thickness by k
function piece(S,E,s,e,k=1){const T=turn(sub(E,S),sub(e,s)),l=len(sub(e,s))/len(sub(E,S)),d=unit(sub(e,s));return[p=>{const q=T(sub(p,S)),h=dot(q,d);return add(s,add(mul(d,h*l),mul(sub(q,mul(d,h)),k)))},T]}
function fit(o){const L=load(o.pack,o.mesh),D=load('CITY_ARENA',o.woman?'PED_FEM':'PED_MALE'),J=L.g.bones,j=D.g.bones,sk=SK[o.sk],g=flat(L,o.parts),nb=J.length;
 const X=[],to=[];// per old bone: how a point moves, which new bone(s) hold it
 const id=[p=>p,p=>p];
 // spine: heights of the joints, piecewise; the old spine may stand further forward
 const hs=[[-2,-2,0,0],...sk.spine.map(b=>[J[b][1]]),[J[sk.neck][1]],[J[sk.head[0]][1]]];
 const top=o.top||Math.max(...g.V.map(v=>v.p[1]));const HR=[...J[sk.head[0]]],cy=J[sk.arm[0].c][1];/* some civilians have the head joint down in the neck: take the place where the street people have theirs */if(HR[1]-cy<.05)HR[1]=cy+(o.headRef||.066);const Y=[[-1.2,-1.2],[0,0],[cy,j[5][1]],[HR[1],j[4][1]+(o.headY||0)]];
 const warp=y=>{for(let i=0;i+1<Y.length;i++)if(y<=Y[i+1][0]||i+2===Y.length){const[a,b]=[Y[i],Y[i+1]];return a[1]+(y-a[0])*(b[1]-a[1])/(b[0]-a[0])}};
 const neckZ=(o.neckZ===undefined?j[3][2]-J[sk.neck][2]:o.neckZ),W=o.wide||1;const sp=[p=>[p[0]*W,warp(p[1]),p[2]+neckZ*smooth(J[sk.spine[1]][1],J[sk.neck][1],p[1])],p=>p];
 for(const b of sk.spine){X[b]=sp;to[b]=b===0?()=>[[0,1]]:p=>{const c=smooth(j[2][1]-.09,j[2][1]+.05,warp(p[1])),a=smooth(-.02,.12,warp(p[1]));return[[0,(1-a)*(1-c)],[1,a*(1-c)],[2,c]]}}
 X[sk.neck]=sp;to[sk.neck]=()=>[[3,1]];
 const hk=o.head||1,HS=[...HR],hs1=[HS[0],warp(HS[1]),HS[2]+neckZ];for(let b=sk.head[0];b<=sk.head[1];b++){X[b]=[p=>add(hs1,mul(sub(p,HS),hk)),p=>p];to[b]=()=>[[4,1]]}
 sk.arm.forEach((a,i)=>{const q=PED.arm[i],k=o.arm||1;X[a.c]=sp;to[a.c]=()=>[[q[0],1]];const U=piece(J[a.u],J[a.f],j[q[1]],j[q[2]],k),F=piece(J[a.f],J[a.h],j[q[2]],j[q[3]],k),hd=o.hand||1,H=[p=>add(j[q[3]],mul(sub(p,J[a.h]),hd)),p=>p];X[a.u]=U;to[a.u]=()=>[[q[1],1]];for(const b of[a.f,...a.tw]){X[b]=F;to[b]=()=>[[q[2],1]]}X[a.h]=H;to[a.h]=()=>[[q[3],1]];for(let b=a.fi[0];b<=a.fi[1];b++){X[b]=H;to[b]=()=>[[q[3],1]]}});
 sk.leg.forEach((l,i)=>{const q=PED.leg[i],k=o.leg||1,fl=J[l[2]],A=piece(J[l[0]],J[l[1]],j[q[0]],j[q[1]],k),B=piece(J[l[1]],J[l[2]],j[q[1]],j[q[2]],k);X[l[0]]=A;to[l[0]]=()=>[[q[0],1]];X[l[1]]=B;to[l[1]]=()=>[[q[1],1]];const fk=o.foot||1;/* the soles stay on the ground of the old figure */
  const low=o.sole;X[l[2]]=[p=>{const d=sub(p,fl);return[j[q[2]][0]+d[0]*fk,low+(p[1]-o.oldSole)*(j[q[2]][1]-low)/(fl[1]-o.oldSole),j[q[2]][2]+d[2]*fk]},p=>p];to[l[2]]=()=>[[q[2],1]];X[l[3]]=X[l[2]];to[l[3]]=()=>[[q[3],1]]});
 // relaxed fingers: a hand of the street skeleton is one piece, the bend is built in
 const C=o.curl===undefined?1:o.curl;const bend=new Array(nb).fill(null);for(const a of sk.arm){const side=Math.sign(J[a.h][0]),ch=[];let f=[];for(let b=a.fi[0];b<=a.fi[1];b++){f.push(b)}
  // chains: a new finger begins where the next joint is nearer to the hand than the last one
  let cur=[];const dist=b=>len(sub(J[b],J[a.h]));for(const b of f){if(cur.length&&(cur.length===3||dist(b)<dist(cur[cur.length-1]))){ch.push(cur);cur=[]}cur.push(b)}if(cur.length)ch.push(cur);
  const main=ch.filter(c=>c.length>2&&Math.abs(unit(sub(J[c[2]],J[c[0]]))[2])<=.6),mid=main.length?unit(main.map(c=>unit(sub(J[c[2]],J[c[0]]))).reduce(add)):[1,0,0];
  ch.forEach((c,n)=>{if(c.length<3)return;const dir=unit(sub(J[c[2]],J[c[0]])),thumb=Math.abs(dir[2])>.6&&n===0;const ax=unit(cross(dir,[0,-1,0]));let prev=null;{const a0=Math.atan2(dir[2],Math.abs(dir[0])),a1=Math.atan2(mid[2],Math.abs(mid[0])),B=J[c[0]],an=(a1-a0)*(thumb?.42:(o.adduct||0))*-Math.sign(dir[0])*1,c0=Math.cos(an),s0=Math.sin(an),rot=v=>[v[0]*c0+v[2]*s0,v[1],-v[0]*s0+v[2]*c0];prev=[p=>add(B,rot(sub(p,B))),rot]}c.forEach((b,m)=>{const ang=C*(thumb?[.10,.15,.2]:[.30,.42,.34])[m]*(thumb?1:1+.10*(n-1));const c0=Math.cos(ang),s0=Math.sin(ang),rot=v=>add(add(mul(v,c0),mul(cross(ax,v),s0)),mul(ax,dot(ax,v)*(1-c0))),B=J[b],own=[p=>add(B,rot(sub(p,B))),rot],pr=prev;bend[b]=pr?[p=>pr[0](own[0](p)),v=>pr[1](own[1](v))]:own;prev=bend[b]})})}
 for(const v of g.V){let p=[0,0,0],n=[0,0,0],ws=new Map(),s=0;for(const[b,w]of v.w){let q=v.p,m=v.n;if(bend[b]){q=bend[b][0](q);m=bend[b][1](m)}const x=X[b]||id;const a=x[0](q),c=x[1](m);for(let i=0;i<3;i++){p[i]+=w*a[i];n[i]+=w*c[i]}for(const[t,z]of(to[b]||(()=>[[0,1]]))(v.p))if(z>0)ws.set(t,(ws.get(t)||0)+z*w);s+=w}
  v.q=v.p;v.p=mul(p,1/s);v.n=unit(n);v.w=[...ws].map(([b,w])=>[b,w/s]).sort((a,b)=>b[1]-a[1]).slice(0,4)}
 return{f:o.name,suit:undefined,...g,inv:D.inv,m:{inv:D.inv},joints:j,key:L.key}}
module.exports={fit,load,flat,P,Q,FG,sub,add,mul,dot,len,unit,cross,smooth};
