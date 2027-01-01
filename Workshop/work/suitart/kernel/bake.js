'use strict';
// Bakes into the UV area. bake(tris,size,ctx,suit,{wrap}) ; tris=[{p:[3],n:[3],uv:[3],eye}]
function bake(tris,N,ctx,suit,o={}){const col=new Uint8Array(N*N*4),own=new Uint8Array(N*N);
 for(const pass of[0,1])for(const t of tris){const uv=t.uv.map(u=>[u[0]*N,u[1]*N]),p=t.p,n=t.n;const X=uv.map(u=>u[0]),Y=uv.map(u=>u[1]);const d=(X[1]-X[0])*(Y[2]-Y[0])-(X[2]-X[0])*(Y[1]-Y[0]);if(Math.abs(d)<1e-9)continue;
  const e=[0,1,2].map(k=>p[1][k]-p[0][k]),f=[0,1,2].map(k=>p[2][k]-p[0][k]);const A=Math.hypot(e[1]*f[2]-e[2]*f[1],e[2]*f[0]-e[0]*f[2],e[0]*f[1]-e[1]*f[0]);const px=Math.sqrt(A/Math.abs(d))||1e-3;
  const m=pass?1.5:0;// second pass: a narrow hem outside the triangle, the painting goes on there
  for(let y=Math.floor(Math.min(...Y)-m);y<=Math.max(...Y)+m;y++)for(let x=Math.floor(Math.min(...X)-m);x<=Math.max(...X)+m;x++){const qx=((x%N)+N)%N,qy=((y%N)+N)%N;if(!o.wrap&&(qx!==x||qy!==y))continue;const i=qy*N+qx;if(own[i])continue;
   const a=x+.5,b=y+.5;let B=((a-X[0])*(Y[2]-Y[0])-(X[2]-X[0])*(b-Y[0]))/d,G=((X[1]-X[0])*(b-Y[0])-(a-X[0])*(Y[1]-Y[0]))/d,C=1-B-G;
   if(!pass){if(B<-1e-6||G<-1e-6||C<-1e-6)continue}else{const l=[Math.hypot(X[2]-X[1],Y[2]-Y[1]),Math.hypot(X[2]-X[0],Y[2]-Y[0]),Math.hypot(X[1]-X[0],Y[1]-Y[0])].map(L=>Math.abs(d)/(L||1));if(C*l[0]<-m||B*l[1]<-m||G*l[2]<-m)continue}
   const v=[0,1,2].map(k=>C*p[0][k]+B*p[1][k]+G*p[2][k]);let w=[0,1,2].map(k=>C*n[0][k]+B*n[1][k]+G*n[2][k]);const L=Math.hypot(...w)||1;
   ctx.set(v[0],v[1],v[2],w[0]/L,w[1]/L,w[2]/L,px,!!t.eye);suit.paint(ctx);const c=ctx.col;col[i*4]=c[0]+.5;col[i*4+1]=c[1]+.5;col[i*4+2]=c[2]+.5;col[i*4+3]=c[3]*255+.5;own[i]=pass+1;}}
 // fill the rest of the area with the nearest colour, so that the mip levels stay clean
 let q=[];for(let i=0;i<N*N;i++)if(own[i])q.push(i);while(q.length){const r=[];for(const i of q){const x=i%N,y=i/N|0;for(const[a,b]of[[1,0],[-1,0],[0,1],[0,-1]]){const u=x+a,v=y+b;if(u<0||v<0||u>=N||v>=N)continue;const j=v*N+u;if(own[j])continue;own[j]=3;col[j*4]=col[i*4];col[j*4+1]=col[i*4+1];col[j*4+2]=col[i*4+2];col[j*4+3]=col[i*4+3];r.push(j)}}q=r}
 return{w:N,h:N,data:col}}
module.exports={bake};
