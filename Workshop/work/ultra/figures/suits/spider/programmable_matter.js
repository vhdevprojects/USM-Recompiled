// Programmable Matter Suit (Marvel's Spider-Man: Miles Morales, 2020): smoky angular glass in a glowing red frame, dark metal panels with straight glowing seams, glowing hands and feet. Source: refs/B.json
module.exports={oldEyes:false,material:'metal',web:{kind:'slight',loose:1.5,width:.0028,color:'#0d0e12'},sign:{raise:1},lens:{rim:.0022,depth:.0024,curve:.15,kind:'glass'},
paint:(T)=>{const{V,U,I,F,ink,front,back,em}=T,R='#ff4a3cw',D='#6a1216',K='#0f1014';
 const h=(x,y,z)=>{const s=Math.sin(x*127.1+y*311.7+z*74.7)*43758.5453;return s-Math.floor(s)};
 const zell=(X,y,Z,s,sy=1.5)=>{const a=X/s,b=y/s/sy,g=Z/s,i=Math.floor(a),j=Math.floor(b),k=Math.floor(g);let m=[9],P=[];for(let u=-1;u<2;u++)for(let v=-1;v<2;v++)for(let w=-1;w<2;w++){const p=i+u,q=j+v,r=k+w,x=p+h(p,q,r),yy=q+h(q,r,p+7),zq=r+h(r,p,q+3),d=(a-x)**2+(b-yy)**2+(g-zq)**2;P.push([d,x,yy,zq,h(p+5,q,r)]);if(d<m[0])m=P[P.length-1]}
  let e=9;for(const n of P)if(n!==m){const l=Math.hypot(n[1]-m[1],n[2]-m[2],n[3]-m[3]);e=Math.min(e,(n[0]-m[0])/(2*l))}return[e*s,m[4]]};
 const e1=V.shape({sym:true,scale:.01,at:[0,.432],pad:.02,fillM:['M0 2.4L1.5 1.9L2.4 .5L1.7 -1.2L0 -2.6'],stroke:[['M1.2 1.0L4.8 2.9L9.4 2.0',[1.7,2.0,.25]],['M1.7 .3L5.6 .8L6.6 -4.6',[1.6,1.8,.2]],['M1.3 -.5L3.7 -2.4L3.2 -9.0',[1.6,1.8,.2]],['M.6 -1.0L1.25 -5.0L.9 -12.0',[1.3,1.6,.15]]]}),e2=em('symb',.86,.40);
 const poly=p=>V.shape({sym:true,fill:[p]}),le=poly('M.0275 .640L.0350 .656L.074 .683L.0985 .691L.1035 .656L.094 .634L.070 .623L.046 .628Z'),fb=poly('M.0185 .639L.0285 .661L.0690 .690L.1070 .7005L.1120 .655L.1005 .628L.0710 .6135L.0380 .619Z'),hk=V.shape({sym:true,stroke:[['M.0705 .688L.0790 .706L.0765 .726',[.0062,.0052,.0032]]]}),fr=(u,y)=>U(fb(u,y),hk(u,y));
 return c=>{const z=c.zone,ax=c.ax,y=c.y,H=z==='head'||c.eye;c.fill('#46484fi');
  if(H){ink(c);c.drawWeb(-1,{w:.0028,color:K});if(y<.512){const t=zell(ax,y,c.z,.05);c.line(t[0],.0028,K)}
   if(c.z>.02&&y>.55){const u=Math.abs(c.fu),r=fr(u,y),e=le(u,y),closeup=U(r-.013,I(u-.030,Math.abs(y-.625)-.022));T.lensAt(c,e,fb(u,y));c.cover(closeup);c.drawWeb(closeup,{w:.0026,color:'#f0463aw'});c.shape(r-.0028,'#3d0c0e');c.shape(r,R);c.line(r+.0036,.0016,'#ffb09aw',r+.001);c.shape(e-.0014,'#2a0b0d');c.shape(e,'#8d929d');
    c.shape(I(e,y-.6405-.12*(u-.06)),'#a8777e');c.shape(I(e,.668+.25*(u-.06)-y),'#b9bfca');c.shape(I(e,Math.abs(y-.655-.9*(u-.070))-.0032),'#d9dde4w')}return}
  const t=zell(ax,y+.12,c.z+.02,.078),q=t[1];c.fill(q<.14?'#74767c':q<.34?'#54565d':q<.46?'#3d4356i':q<.7?'#36383fi':'#2a2b30i');ink(c,'#0a0b0e');
  // glowing seams above the waist and on the lower legs, black ones between
  const g=z==='arm'?1:z==='leg'?(y<-.50?1:0):y>.13?1:0;c.line(t[0],g?.0062:.0040,g?D:K);if(g)c.line(t[0],.0030,R);
  let d=9;if(z==='arm'){const k=((c.arm*3.2)%1+1)%1;d=.505+.018*(k<.5?1:-1)*.5-ax}if(z[0]==='f')d=-1;if(z==='leg'){const k=((F.legA(ax,y,c.z)*2.6)%1+1)%1;d=y+.845+.018*(k<.5?.5:-.5)}
  if(d<.05){const s=zell(ax,y,c.z,z==='leg'?.050:.044,1.2);if(d>0)c.line(s[0],.0026,R,d-.045);c.shape(d-.003,D);c.shape(d,s[1]<.35?'#ffb7a6w':s[1]<.75?'#ff9583w':'#ffa693w');c.line(s[0],.0042,'#d8231fw',d+.002)}
  if(z==='torso'){const f=c.z>0,e=f?front(c,e1):back(c,e2);c.shape(e-.0055,D);c.shape(e,R);if(f)c.shape(e+.0042,'#ffb49cw')}}}};
