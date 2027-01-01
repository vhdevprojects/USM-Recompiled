// Jacket and trousers of the Fly N' Fresh suit in full resolution: broad flat white spider, few large shapes, blue violet trousers. Used by fly.js. Units: old pixels (1024 wide), jacket 428 per metre, middle at 87.5 (front) and 599.5 (back).
'use strict';
const seg=(x,y,a,b)=>{const X=b[0]-a[0],Y=b[1]-a[1],t=Math.max(0,Math.min(1,((x-a[0])*X+(y-a[1])*Y)/(X*X+Y*Y||1)));return[Math.hypot(x-a[0]-X*t,y-a[1]-Y*t),t]};
const poly=P=>(x,y)=>{let d=1e9,s=1;for(let i=0,j=P.length-1;i<P.length;j=i++){d=Math.min(d,seg(x,y,P[i],P[j])[0]);const a=P[i],b=P[j];if((a[1]>y)!==(b[1]>y)&&x<(b[0]-a[0])*(y-a[1])/(b[1]-a[1])+a[0])s=-s}return s*d};
// bar of even width with square ends
const bar=(P,w)=>{const L=[],R=[];P.forEach((p,i)=>{const a=P[Math.max(0,i-1)],b=P[Math.min(P.length-1,i+1)];let n=[-(b[1]-a[1]),b[0]-a[0]],l=Math.hypot(...n);n=n.map(v=>v/l);let k=1;if(i&&i<P.length-1){const u=[p[0]-a[0],p[1]-a[1]],m=Math.hypot(...u);k=1/Math.max(.55,Math.abs((-u[1]*n[0]+u[0]*n[1])/m))}L.push([p[0]+n[0]*w*k,p[1]+n[1]*w*k]);R.unshift([p[0]-n[0]*w*k,p[1]-n[1]*w*k])});return poly([...L,...R])};
const body=poly([[0,-24],[6,-19],[8.5,-10],[6,-3],[11,7],[10,20],[5,33],[0,42],[-5,33],[-10,20],[-11,7],[-6,-3],[-8.5,-10],[-6,-19]]),legs=[[[4,-12],[18,-29],[22,-66]],[[5,-7],[34,-22],[47,-60]],[[6,3],[34,10],[43,56]],[[5,12],[19,31],[21,92]]].map(p=>bar(p,4.2));
const spider=(x,y)=>{x=Math.abs(x);let d=body(x,y);for(const l of legs)d=Math.min(d,l(x,y));return d};
const zick=(P,w)=>(x,y)=>{let d=1e9;for(let i=1;i<P.length;i++)d=Math.min(d,seg(x,y,P[i-1],P[i])[0]);return d-w};
const ring=n=>(r,w)=>{const P=[...Array(n)].map((_,i)=>[Math.cos(i*6.283/n+.3)*r,Math.sin(i*6.283/n+.3)*r]),f=poly(P);return(x,y)=>Math.abs(f(x,y))-w};
const F={hexa:ring(6)(9,2),penta:ring(5)(9,2.1),tri:poly([[-9,7],[10,4],[-2,-9]]),zick:zick([[-13,-5],[-6,4],[0,-6],[6,5],[13,-4]],2.1),welle:zick([[-13,2],[-9,-5],[-3,-6],[0,0],[3,6],[9,5],[13,-2]],2.7),spotOne:poly([[-11,-4],[-2,-8],[2,-3],[10,-6],[12,2],[4,3],[3,8],[-5,4],[-10,6]])};
const C={o:[240,132,40],y:[238,204,64],l:[176,214,70],c:[96,208,220],w:[226,230,238],p:[238,112,160]};
// shape, x, y, size, turn, colour
const J=[['spotOne',14,452,1.1,.2,'o'],['hexa',160,470,1.1,0,'y'],['tri',148,560,1.3,.4,'l'],['zick',30,585,1.1,-.3,'c'],['spotOne',138,600,1.1,.5,'o'],['welle',18,520,1,.9,'y'],['zick',163,520,.9,1.2,'w'],
 ['spotOne',526,455,1.1,.2,'o'],['hexa',674,468,1.1,0,'y'],['tri',540,580,1.3,1.4,'l'],['zick',668,584,1.1,-.3,'c'],['welle',528,520,1,.9,'y'],
 // sleeves
 ['spotOne',60,700,1.5,.4,'o'],['hexa',110,722,1.3,0,'y'],['zick',30,735,1.3,.2,'w'],['welle',140,690,1.1,.5,'c'],['spotOne',372,700,1.4,-.4,'y'],['zick',420,728,1.4,.2,'w'],['penta',455,702,1.3,0,'o'],['welle',345,730,1.1,.3,'l'],
 ['welle',560,706,1.4,.4,'y'],['hexa',610,725,1.3,0,'o'],['zick',655,695,1.2,.2,'c'],['spotOne',884,702,1.4,-.4,'o'],['zick',935,726,1.4,.2,'w'],['penta',968,702,1.3,0,'l']];
const H=[['penta',44,250,1.7,0,'o'],['welle',70,130,1.7,.9,'l'],['zick',30,330,1.7,1.1,'w'],['hexa',206,196,1.7,0,'w'],['spotOne',186,320,1.9,.5,'o'],['zick',160,90,1.6,.7,'l'],['welle',215,275,1.5,.2,'c'],
 ['penta',560,150,1.7,0,'w'],['spotOne',556,290,1.9,.5,'o'],['zick',705,130,1.7,.9,'l'],['hexa',726,290,1.7,0,'w'],['welle',690,210,1.7,.6,'y'],['zick',540,370,1.4,.1,'c']];
const D=[];for(let i=0;i<46;i++){const h=n=>{const v=Math.sin(i*127.1+n*311.7)*43758.5;return v-Math.floor(v)};D.push([h(1)*250+(i%2?512:0),h(2)*400,1.2+h(3)*1.1,['w','p','l','c'][i%4]])}
module.exports=im=>{const S=im.w/1024,W=im.w,P=im.data,bl=(o,k,a)=>{if(a>0)for(let i=0;i<3;i++)P[o+i]+=(k[i]-P[o+i])*Math.min(1,a)},A=d=>.5-d*S;
 /* alpha is the relief (dark = ink): old spider and old shapes out, folds and seams stay */const mode=(y0,y1)=>{const c=new Uint32Array(256);for(let j=y0*S|0;j<y1*S;j+=3)for(let i=0;i<W;i+=3)c[P[(j*W+i)*4+3]]++;return c.indexOf(Math.max(...c))},m1=mode(5,410),m2=mode(426,618);
 const lay=(o,L,x,y)=>{for(const[n,X,Y,z,t,c]of L){const u=(x-X)/z,v=(y-Y)/z;if(u*u+v*v>330)continue;const p=u*Math.cos(t)+v*Math.sin(t),q=-u*Math.sin(t)+v*Math.cos(t),d=F[n](p,q)*z;bl(o,[38,34,72],A(d-.8));bl(o,C[c],A(d))}};
 for(let j=0;j<im.h;j++){const y=(j+.5)/S;if(y>762)break;for(let i=0;i<W;i++){const x=(i+.5)/S,o=(j*W+i)*4,r=P[o],g=P[o+1],b=P[o+2];
  if(y<413){// cloth folds and seams of the old picture stay as darker lines
   const f=Math.max(0,Math.min(1,(98-g)/12))*(Math.abs(r-b)<34&&r<118?1:0);P[o+3]=Math.min(P[o+3],m1);P[o]=86-26*f;P[o+1]=64-22*f;P[o+2]=182-60*f;for(const[X,Y,q,c]of D)if(Math.abs(x-X)<4&&Math.abs(y-Y)<4)bl(o,C[c],A(Math.hypot(x-X,y-Y)-q));lay(o,H,x,y)}
  else if(y>=422.5&&y<622.5||y>=656&&y<758.5&&(x>19.5&&x<473.5||x>531.5&&x<985.5)){const seam=y>650&&(x<512?[159,334]:[671,846]).some(q=>Math.abs(x-q)<.9);P[o+3]=seam?Math.min(P[o+3],m2):m2;P[o]=78;P[o+1]=126;P[o+2]=192;if(seam){P[o]=50;P[o+1]=78;P[o+2]=130}
   if(y<623&&(x<340||x>512&&x<852)){const d=spider(x-(x<512?87.5:599.5),(y-506)*.98);lay(o,J,x,y);bl(o,[44,66,112],A(d-1.0));bl(o,[232,233,236],A(d));P[o+3]=Math.max(40,m2-60*Math.max(0,Math.min(1,A(Math.abs(d)-.8))));if(x<340){const z=Math.abs(x-87.5);if(z<1.5&&y<560)bl(o,(y*.5|0)%2?[70,76,92]:[150,156,170],A(z-1.1))}}else lay(o,J,x,y)}}}};
