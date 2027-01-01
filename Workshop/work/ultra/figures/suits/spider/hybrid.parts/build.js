'use strict';
// Integrated Suit (Spider-Man: No Way Home, 2021): black shoulder plates with the gold leg of the emblem running out over them to a point.
// Reference: refs/pics/B/hybrid_game.jpg and hybrid_film.jpg (front; the back edge of the plates is not shown: same as the front edge)
const S=require('../_solid.js'),{add,mix}=S,g=S.P.garment('spider');
const M=14,N=12,axis=(s,x)=>[s*x,.445-(x-.18)*.118-.022,-.012-(x-.18)*.04];
for(const s of[-1,1]){const ok=v=>v.p[0]*s>.09&&v.p[0]*s<.40&&v.p[1]>.30,W=S.skinW(g,add(axis(s,.215),[0,1,0],.07),.035);
 // rows along the arm; each row goes over the arm from front to back and returns on the inside
 const row=k=>{const v=k/N,up=[],dn=[];for(let e=0;e<=M;e++){const u=e/M*2-1,q=Math.abs(u),half=v<.12?.98+.5*v:1.04-.10*v,x0=.142+.014*q,x1=.328-.062*q**1.3,x=x0+(x1-x0)*v,p=u*half,d=[0,Math.cos(p),Math.sin(p)],c=axis(s,x),h=g.ray(c,d,ok);
   const edge=Math.min(1,(1-q)/.16,v/.10,(1-v)/.10),lift=.0055+.0065*Math.max(0,edge)**.6;up.push({p:add(c,d,h+lift),uv:[e/M,.02+.90*v]});dn.unshift({p:add(c,d,h-.002),uv:[e/M,.97]})}return[...up,...dn]};
 S.solid(g,{name:'shoulder',layer:'plate',w:W,crease:34,polys:S.loft([...Array(N+1)].map((_,k)=>row(k)))})}
g.scaleOf={plate:1.6};
S.write(g,__dirname,c=>{const[u,v]=S.place(g,c,2048),t=v/.92,q=Math.abs(u-.60-.35*(1-S.ss(t/.60))),w=t<.70?.150-.030*t:Math.max(0,.129*(1-(t-.70)/.24)),d=q-w;
 if(v>.94||t<.115)return[10,10,13,60];
 if(d<-.030)return[240,190,88,150];if(d<0)return[214,146,46,150];if(d<.028)return[10,10,13,60];
 return Math.abs(d-.095)<.012||t>.93||u<.05||u>.95?[84,88,100,130]:[33,34,41,120]},{flat:false,size:2048});
