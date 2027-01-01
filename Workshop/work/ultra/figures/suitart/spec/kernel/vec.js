'use strict';
// 2D vector shapes as distance fields. Paths in SVG notation (M L H V Q C Z, lower case too), y UPWARDS.
function flat(d,step=10){const tk=d.match(/[a-zA-Z]|-?\d*\.?\d+(?:e-?\d+)?/g),out=[];let i=0,cur=null,x=0,y=0,c='',sx=0,sy=0;const n=()=>+tk[i++];
 while(i<tk.length){if(/[a-zA-Z]/.test(tk[i]))c=tk[i++];const r=c===c.toLowerCase(),bx=r?x:0,by=r?y:0;
  switch(c.toUpperCase()){case'M':x=bx+n();y=by+n();sx=x;sy=y;cur={p:[[x,y]],z:false};out.push(cur);c=r?'l':'L';break;
   case'L':x=bx+n();y=by+n();cur.p.push([x,y]);break;case'H':x=bx+n();cur.p.push([x,y]);break;case'V':y=by+n();cur.p.push([x,y]);break;
   case'Q':{const a=bx+n(),b=by+n(),e=bx+n(),f=by+n();for(let k=1;k<=step;k++){const t=k/step,s=1-t;cur.p.push([s*s*x+2*s*t*a+t*t*e,s*s*y+2*s*t*b+t*t*f])}x=e;y=f;break;}
   case'C':{const a=bx+n(),b=by+n(),e=bx+n(),f=by+n(),g=bx+n(),h=by+n();for(let k=1;k<=step;k++){const t=k/step,s=1-t;cur.p.push([s*s*s*x+3*s*s*t*a+3*s*t*t*e+t*t*t*g,s*s*s*y+3*s*s*t*b+3*s*t*t*f+t*t*t*h])}x=g;y=h;break;}
   case'Z':cur.z=true;x=sx;y=sy;break;default:throw Error('path '+c);}}
 return out;}
const seg=(px,py,a,b)=>{const x=b[0]-a[0],y=b[1]-a[1],l=x*x+y*y;let t=l?((px-a[0])*x+(py-a[1])*y)/l:0;t=t<0?0:t>1?1:t;return[Math.hypot(px-a[0]-t*x,py-a[1]-t*y),t];};
function polySd(p){return(x,y)=>{let d=1e9,s=1;for(let i=0,j=p.length-1;i<p.length;j=i++){const q=seg(x,y,p[i],p[j])[0];if(q<d)d=q;const a=p[i],b=p[j];if((a[1]>y)!==(b[1]>y)&&x<(b[0]-a[0])*(y-a[1])/(b[1]-a[1])+a[0])s=-s;}return s*d;};}
// Stroke of changing width: w=[start,...,end]
function strokeSd(p,w){const L=[0];for(let i=1;i<p.length;i++)L.push(L[i-1]+Math.hypot(p[i][0]-p[i-1][0],p[i][1]-p[i-1][1]));const T=L[L.length-1]||1;const ww=t=>{const k=t*(w.length-1),i=Math.min(w.length-2,Math.floor(k));return w.length<2?w[0]:w[i]+(w[i+1]-w[i])*(k-i)};
 return(x,y)=>{let d=1e9;for(let i=1;i<p.length;i++){const[q,t]=seg(x,y,p[i-1],p[i]);const e=q-ww((L[i-1]+t*(L[i]-L[i-1]))/T)/2;if(e<d)d=e;}return d;};}
// Shape: shape({fill:['path',..], cut:[..], stroke:[['path',[widths]],..], sym:true, scale, at:[x,y]}) -> sd(x,y) (rasterized, fast)
function shape(o){const S=o.scale||1,A=o.at||[0,0],T=p=>p.map(q=>[q[0]*S+A[0],q[1]*S+A[1]]),fs=[],cs=[];let bb=[1e9,1e9,-1e9,-1e9];const grow=(p,e)=>p.forEach(q=>{bb[0]=Math.min(bb[0],q[0]-e);bb[1]=Math.min(bb[1],q[1]-e);bb[2]=Math.max(bb[2],q[0]+e);bb[3]=Math.max(bb[3],q[1]+e)});
 for(const d of o.fill||[])for(const s of flat(d)){const p=T(s.p);grow(p,0);fs.push(polySd(p));}
 for(const d of o.fillM||[])for(const s of flat(d)){const p=T(s.p.concat(s.p.slice().reverse().map(q=>[-q[0],q[1]])));grow(p,0);fs.push(polySd(p));}
 for(const[d,w]of o.stroke||[])for(const s of flat(d)){const p=T(s.p),v=w.map(x=>x*S);grow(p,Math.max(...v)/2);fs.push(strokeSd(p,v));}
 for(const d of o.cut||[])for(const s of flat(d))cs.push(polySd(T(s.p)));for(const[d,w]of o.cutStroke||[])for(const s of flat(d))cs.push(strokeSd(T(s.p),w.map(x=>x*S)));
 const raw=(x,y)=>{let d=1e9;for(const f of fs)d=Math.min(d,f(x,y));for(const f of cs)d=Math.max(d,-f(x,y));return d;};
 const pad=o.pad||.03;if(o.sym){bb[2]=Math.max(Math.abs(bb[0]),Math.abs(bb[2]));bb[0]=0;}else bb[0]-=pad;bb[1]-=pad;bb[2]+=pad;bb[3]+=pad;
 const N=o.res||640,h=Math.max(bb[2]-bb[0],bb[3]-bb[1])/N,W=Math.ceil((bb[2]-bb[0])/h)+2,H=Math.ceil((bb[3]-bb[1])/h)+2,g=new Float32Array(W*H);let ready=false;
 const r2=o.sym?(x,y)=>Math.min(raw(x,y),raw(-x,y)):raw;const fill=()=>{ready=true;for(let j=0;j<H;j++)for(let i=0;i<W;i++)g[j*W+i]=r2(bb[0]+i*h,bb[1]+j*h)};// drawn on first use
 return(x,y)=>{if(!ready)fill();if(o.sym)x=Math.abs(x);let e=0,cx=x,cy=y;const X1=bb[0]+(W-1.01)*h,Y1=bb[1]+(H-1.01)*h;if(x<bb[0])cx=bb[0];else if(x>X1)cx=X1;if(y<bb[1])cy=bb[1];else if(y>Y1)cy=Y1;if(cx!==x||cy!==y)e=Math.hypot(x-cx,y-cy);
  const u=(cx-bb[0])/h,v=(cy-bb[1])/h,i=u|0,j=v|0,a=u-i,b=v-j,k=j*W+i;return e+(g[k]*(1-a)+g[k+1]*a)*(1-b)+(g[k+W]*(1-a)+g[k+W+1]*a)*b;};}
// polygon -> smooth curve; points listed in keep stay corners
function smooth(d,keep=[]){let p=flat(d)[0].p.map((q,i)=>({q,k:keep.includes(i)}));for(let r=0;r<4;r++){const o=[];p.forEach((a,i)=>{const b=p[(i+1)%p.length],m=t=>a.q.map((v,j)=>v+(b.q[j]-v)*t);if(a.k)o.push(a);else o.push({q:m(.25)});if(!b.k)o.push({q:m(.75)})});p=o}return'M'+p.map(a=>a.q.map(v=>v.toFixed(6)).join(' ')).join('L')+'Z'}
module.exports={smooth,flat,polySd,strokeSd,shape};
