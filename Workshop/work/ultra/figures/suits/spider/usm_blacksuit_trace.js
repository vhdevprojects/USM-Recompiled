'use strict';
// node suits/spider/usm_blacksuit_trace.js : white spider and lenses of the game's own model (they are pieces of the mesh there) as smooth closed lines -> usm_blacksuit_lines.json
const S=require('../../tools/source.js'),fs=require('fs'),g=S.figure('usm_blacksuit'),key=p=>p.map(x=>Math.round(x*2000)).join(),E=new Map(),P={},N={};
for(const t of g.T){if(!/white/.test(g.secs[t[3]].mat))continue;const k=t.slice(0,3).map(i=>{const q=key(g.V[i].p);P[q]=g.V[i].p;N[q]=g.V[i].o||g.V[i].n;return q});for(let i=0;i<3;i++){const a=k[i],b=k[(i+1)%3];if(E.has(b+'|'+a))E.delete(b+'|'+a);else E.set(a+'|'+b,[a,b])}}
const nx=new Map(),out={body:[],eye:[]};for(const[a,b]of E.values())(nx.get(a)||nx.set(a,[]).get(a)).push(b);
while(nx.size){let a=[...nx.keys()][0];const L=[a];for(;;){const n=nx.get(a);if(!n)break;const b=n.pop();if(!n.length)nx.delete(a);if(b===L[0])break;L.push(b);a=b}if(L.length<6)continue;const q=L.map(k=>P[k]),head=q[0][1]>.55;
 // corners sharper than 50 degrees stay (tips of the legs), all others become a curve (Catmull-Rom)
 const n=q.length,at=i=>q[(i+n)%n],d=(a,b)=>{const v=[0,1,2].map(k=>b[k]-a[k]),l=Math.hypot(...v)||1;return v.map(x=>x/l)},sharp=q.map((p,i)=>{const a=d(at(i-1),p),b=d(p,at(i+1));return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]<.64});
 const o=[];for(let i=0;i<n;i++){const p1=at(i),p2=at(i+1),len=Math.hypot(...p1.map((x,k)=>x-p2[k])),t1=sharp[i]?p2.map((x,k)=>(x-p1[k])):at(i+1).map((x,k)=>(x-at(i-1)[k])/2),t2=sharp[(i+1)%n]?p2.map((x,k)=>(x-p1[k])):at(i+2).map((x,k)=>(x-p1[k])/2),lim=t=>{const l=Math.hypot(...t);return l>len?t.map(x=>x*len/l):t},T1=lim(t1),T2=lim(t2);for(let s=0;s<4;s++){const t=s/4,h1=2*t**3-3*t*t+1,h2=t**3-2*t*t+t,h3=1-h1,h4=t**3-t*t;o.push(p1.map((x,k)=>+(x*h1+T1[k]*h2+p2[k]*h3+T2[k]*h4).toFixed(5)))}}
 out[head?'eye':'body'].push(o)}
fs.writeFileSync(__dirname+'/usm_blacksuit_lines.json',JSON.stringify(out));console.log(out.body.map(l=>l.length),out.eye.map(l=>l.length));
