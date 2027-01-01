'use strict';
// Closed mask for hosts whose symbiote has no mouth (Agent Venom, Space Knight). Not a costume. Used by <id>.parts/build.js.
// One smooth head surface. The body skin below it is taken out (covers in parts.mesh). Mouth and eyes are sections of their own that covers cannot take out: they stay inside, because the lower part of the mask follows the jaw bone.
const P=require('../../../../suitparts/tools/parts.js'),fs=require('fs'),HEAD=6,JAW=7;
// height, front, back, half width (metres, figure in the rest pose): forehead, brow, cheek, chin
const PRO=[[1.668,.235,.185,.020],[1.655,.300,.130,.075],[1.63,.355,.070,.130],[1.60,.402,.020,.170],[1.56,.437,-.030,.200],[1.52,.457,-.070,.221],[1.48,.466,-.095,.232],[1.44,.470,-.100,.241],[1.40,.474,-.090,.250],[1.36,.474,-.070,.250],[1.32,.468,-.045,.242],[1.28,.460,-.010,.228],[1.24,.450,.030,.208],[1.20,.440,.070,.184],[1.16,.428,.110,.156],[1.12,.420,.150,.134],[1.09,.410,.175,.112],[1.06,.370,.215,.064]];
const at=(y,k)=>{let i=0;while(i<PRO.length-2&&PRO[i+1][0]>y)i++;const a=PRO[i],b=PRO[i+1],t=(a[0]-y)/(a[0]-b[0]),q=PRO[Math.max(0,i-1)],r=PRO[Math.min(PRO.length-1,i+2)],m=(b[k]-q[k])/2,n=(r[k]-a[k])/2,t2=t*t,t3=t2*t;return(2*t3-3*t2+1)*a[k]+(t3-2*t2+t)*m+(-2*t3+3*t2)*b[k]+(t3-t2)*n};
const ss=(a,b,x)=>{const t=Math.max(0,Math.min(1,(x-a)/(b-a)));return t*t*(3-2*t)},gs=(x,w)=>Math.exp(-(x/w)*(x/w));
// relief(s,y): height added on the front (s = half of the face, 0 = middle)
module.exports=(dir,{paint,relief=()=>0,size=1024})=>{const g=P.garment('venom'),rows=60,cols=84,cx=.005,top=1.668,bot=1.06;
 const row=r=>{const t=r/(rows-1),q=.5-.5*Math.cos(Math.PI*t);return top+(bot-top)*(t*.45+q*.55)};
 const pt=(r,c,o)=>{const y=row(r),a=c/cols*2*Math.PI,S=Math.sin(a),C=Math.cos(a),f=at(y,1),b=at(y,2),w=at(y,3),m=(f+b)/2,d=(f-b)/2,e=.86,x=w*Math.sign(S)*Math.pow(Math.abs(S),e),z=m+d*Math.sign(C)*Math.pow(Math.abs(C),e),k=C>0?relief(Math.abs(x),y)*ss(0,.35,C):0;const k2=1-o/Math.max(.03,w);return[cx+x*k2*(1+k*.5),y,m+(z-m)*k2+k]};
 const wt=p=>{const t=ss(1.36,1.16,p[1])*ss(.0,.17,p[2]);return t<.004?[[HEAD,1]]:t>.996?[[JAW,1]]:[[HEAD,1-t],[JAW,t]]};
 g.sheet({name:'mask',layer:'mask',rows,cols,at:(r,c)=>({p:pt(r,c,0),w:wt(pt(r,c,0))}),inward:(r,c)=>pt(r,c,.012)});
 // ends: closed by a small lid each
 const lid=(r,up)=>{const Q={name:'lid',layer:'mask',V:[],T:[]},m=[0,0,0];for(let c=0;c<cols;c++){const p=pt(r,c,0);p.forEach((x,i)=>m[i]+=x/cols);Q.V.push({p,w:wt(p),g:'o',n:[0,up?1:-1,0]})}m[1]+=up?.004:-.004;Q.V.push({p:m,w:wt(m),g:'o',n:[0,up?1:-1,0]});for(let c=0;c<cols;c++){const t=[c,(c+1)%cols,cols];Q.T.push(up===(g.sign>0)?t:[t[1],t[0],t[2]])}g.parts.push(Q)};lid(0,true);lid(rows-1,false);
 const W=(v,b)=>v.w.reduce((s,w)=>s+(w[0]===b?w[1]:0),0),inside=p=>{const y=p[1];if(y>top||y<bot)return false;const f=at(y,1),b=at(y,2),w=at(y,3),m=(f+b)/2,d=(f-b)/2;return Math.hypot((p[0]-cx)/w,(p[2]-m)/d)<.97};
 g.hide(v=>W(v,JAW)>.25||W(v,HEAD)>.5&&(v.p[2]>.12||inside(v.p)));
 g.write(dir,{size});fs.writeFileSync(dir+'/parts.dds',P.M.dds(g.texture(q=>paint({...q,s:Math.abs(q.x-cx),y:q.y}),size),true));require('../../../../suitparts/tools/read.js')(dir+'/parts.mesh')};
Object.assign(module.exports,{ss,gs});
