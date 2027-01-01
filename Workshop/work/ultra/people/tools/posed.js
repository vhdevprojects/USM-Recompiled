'use strict';
// Shoulders and upper arms are shaped where they are seen: with hanging arms. Every corner goes into the resting pose of the
// game, is moved there by a smooth field and is calculated back. Cloth, skin and strap move alike, so nothing pokes through.
const fs=require('fs'),{smooth,sub,add,mul,dot,len}=require('./fit.js'),C={};
const pose=s=>{if(C[s])return C[s];const b=fs.readFileSync(__dirname+'/../data/'+s+'_Idl.skin'),n=b.readUInt32LE(0),M=[];for(let k=0;k<n;k++){const m=[];for(let i=0;i<12;i++)m.push(b.readFloatLE(16+(4*n+k)*48+i*4));M.push(m)}return C[s]=M};
const app=(m,p)=>[0,1,2].map(q=>m[q*4]*p[0]+m[q*4+1]*p[1]+m[q*4+2]*p[2]+m[q*4+3]);
function inv(m,p){const d=[p[0]-m[3],p[1]-m[7],p[2]-m[11]],[a,b,c,,e,f,g,,i,j,k]=m,D=a*(f*k-g*j)-b*(e*k-g*i)+c*(e*j-f*i);return[(d[0]*(f*k-g*j)-b*(d[1]*k-g*d[2])+c*(d[1]*j-f*d[2]))/D,(a*(d[1]*k-g*d[2])-d[0]*(e*k-g*i)+c*(e*d[2]-d[1]*i))/D,(a*(f*d[2]-d[1]*j)-b*(e*d[2]-d[1]*i)+d[0]*(e*j-f*i))/D]}
module.exports=function(g){const o=g.o,M=pose(o.woman?'fem':'male'),j=g.joints,S={drop:o.woman?.036:.030,arm:o.woman?.74:.82,...(o.slope||{})},J=[[6,7,8],[10,11,12]].map(a=>[app(M[a[0]],j[a[0]]),app(M[a[1]],j[a[1]])]);
 for(const v of g.V){const wa=[[6,7],[10,11]].map(a=>v.w.reduce((s,x)=>s+(a.includes(x[0])?x[1]:0),0));if(v.p[1]<.2&&wa[0]+wa[1]===0||v.p[1]>.70)continue;const m=new Array(12).fill(0);for(const[k,w]of v.w)for(let i=0;i<12;i++)m[i]+=w*M[k][i];let p=app(m,v.p);const q=[...p];
  J.forEach(([A,B],i)=>{const w=wa[i];if(w<=0)return;const d=sub(B,A),L=len(d),u=mul(d,1/L),t=dot(sub(p,A),u),c=add(A,mul(u,Math.max(-.01,t))),r=sub(p,c),k=1-(1-S.arm)*(1-smooth(L*.75,L*1.35,t))*w;p=add(c,mul(r,k))});
  const i=p[0]<0?0:1,A=J[i][0],x=Math.abs(p[0]),X=Math.abs(A[0]);p[1]-=S.drop*smooth(X*.28,X*1.12,x)*smooth(A[1]-.10,A[1]+.035,p[1]);
  if(len(sub(p,q))>1e-6)v.p=inv(m,p)}};
