// Black and Gold suit (No Way Home, 2021): black with metallic circuits, wide gold web, small gold spider, medium gold spider on the back, small lenses in a thick black shutter frame, black hands. Sources: refs/A.json
module.exports={tone:false,sheen:.5,web:{kind:'raised',width:.0034,height:.0011,gloss:.8},sign:{raise:1.2},lens:{rim:.0034,depth:.0026,curve:.45,kind:'curved'},
paint:T=>{const{I,U,F,ink,ss,px,um,V,poly}=T,{webnet,kpf,LA,AA,ring,rep,face,vs,both,lens,h1}=require('./_a.js')(T),K='#1d1c1f',G='#d9b04a',GH='#ffe69a',GD='#7a5a1c',C='#4c443c',C2='#5f626d';
const s1=o=>vs({fillM:['M0 3.5L.8 3.2L.95 2.2L.5 1.5L1.0 .8L1.3 -.6L.9 -2.4L0 -3.2'],stroke:[['M.7 1.6L1.9 2.5L1.7 3.8L2.4 4.6',[.42,.42,.42,.2]],['M.9 1.0L2.8 1.7L3.0 3.0',[.42,.42,.2]],['M1.1 .1L2.8 -.4L3.0 -2.0',[.42,.42,.2]],['M1.0 -.8L1.9 -1.6L1.7 -3.2L2.3 -4.2',[.42,.42,.42,.2]]]},{at:[0,o[1]],scale:.01*o[0]});
const f1=s1([.92,.415]),b1=vs({stroke:[['M0 41.8L1.3 40.8L1.4 39.4L.8 38.4L1.7 37.0L1.9 34.8L1.1 32.2L0 31.0',[.42]],['M1.0 39.2L3.0 41.4L3.0 44.6L4.4 46.2',[.5,.5,.45,.12]],['M1.2 38.4L4.6 39.6L5.6 42.8',[.5,.5,.12]],['M1.7 36.6L4.6 35.6L5.6 31.6L5.0 28.6',[.5,.5,.45,.12]],['M1.7 34.8L3.2 32.6L3.0 28.6L4.0 25.8',[.5,.5,.45,.12]]]});
const au=V.shape({sym:true,fill:[V.smooth('M.0220 .6360L.036 .6200L.058 .6130L.080 .6190L.095 .6360L.1010 .6680L.088 .6760L.066 .6700L.041 .6560Z',[0,5])]});
const fr=V.shape({sym:true,fill:[V.smooth('M.0120 .6360L.029 .6110L.057 .6010L.087 .6070L.106 .6300L.1160 .6960L.092 .6910L.062 .6810L.032 .6620Z',[0,5])]});
// printed circuit: every cell gets straight tracks with a pad
const cir=(u,v,s)=>{const i=Math.floor(u/s),j=Math.floor(v/s),x=u/s-i,y=v/s-j,r=h1(i,j,3,1),q=h1(i,j,5,2);let d;if(r<.30)d=Math.min(Math.max(Math.abs(x-.5),.0),Math.max(Math.abs(y-.35),x-.5));else if(r<.55)d=Math.min(Math.max(Math.abs(x-.25),y-.7),Math.max(Math.abs(y-.7),.25-x));else if(r<.78)d=Math.min(Math.abs(x-.3),Math.abs(x-.62)+(y>q?0:.2));else d=Math.hypot(x-.5,y-.5)-.10;return d*s};
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c,'#070708');
 const wb={head:12,headRing:.056,torso:20,torsoRing:.062,arm:8,armRing:.070,leg:8,legRing:.092};
 let u=0,v=y;if(z==='torso')u=f?c.cu:c.bu;else if(z==='arm'){u=c.arm*.045;v=ax}else if(z==='leg')u=LA(c)*.066;else if(z==='head')u=c.z>0?c.fu:c.bu;
 const plan=z==='head'?!c.eye:z==='torso'?1:z==='arm'?ax<.47||ax<.66:z==='leg'?y>-.60||y>-.95:0;
 if(plan){c.line(cir(u,v*.8,.0215),.0017,C);c.line(I(cir(v*.9+4,u*.9+2,.034),-.0+(h1(Math.floor(u/.06),Math.floor(v/.08),1,3)-.42)*.05),.0019,C2)}
 // thin cables that run across arms, flanks and thighs
 const kab=(q,w)=>c.line(I(q,w),.0021,'#a9aeb9');
 if(z==='arm')for(const q of[.27,.30,.33,.41])kab(Math.abs(ax-q-.016*Math.sin(c.arm*1.7+q*50)),Math.sin(c.arm*1.0+q*70)*.05-.012);
 if(z==='leg')for(const q of[-.10,-.17,-.26,-.35,-.44])kab(Math.abs(y-q-.020*Math.sin(LA(c)*1.6+q*37)),Math.sin(LA(c)+q*50)*.06-.014);
 const gold=(q,w)=>{c.line(q,w+.0022,'#0a0a0b');c.line(q,w,G);c.line(q+.0006,w*.35,GH)};
 let d=9;if(kpf(c))d=-1;else if(z==='torso')d=f?U(px(c)-.108+.10*Math.max(0,.30-y)*0,.405-y):.44-y;else if(z==='arm')d=ax-.225-.03*Math.cos(c.arm);else if(z==='leg')d=y+.615;
 if(z==='torso')d=I(d,.098+.30*Math.max(0,px(c)-.02)-.02-y);if(z==='torso'&&f)d=I(d,.075+.22*px(c)-y);
 if(z[0]!=='f'){const go=()=>c.drawWeb(d,{color:G,w:.0034,...wb});z==='torso'||z==='arm'?webnet(c,{n:20,ring:.062},go):go()}
 if(z==='torso'){if(f){gold(I(Math.abs(px(c)-.108),I(.150-y,y-.405)),.0036);gold(Math.abs(y-.072-.24*px(c)),.0040);gold(I(Math.abs(y-.052-.24*px(c)),px(c)-.06),.0026)}else gold(Math.abs(y-.094),.0034);
  const e=both(c,f1,b1);if(f){c.shape(e-.0030,'#0b0a0b');c.shape(e,G);c.shape(e+.0026,GH)}else{c.shape(e-.0026,'#0b0a0b');c.shape(e,G);c.shape(e+.0014,GH)}}
 if(z==='arm'){const a=c.arm*.045;gold(Math.abs(ax-.385-.010*Math.cos(c.arm)),.0042);
  // patterned forearm, on his right arm the sling device of bronze plates
  const e=ring(ax,.565,.082);if(c.x>0){c.shape(e,'#6e5026',{line:.0040});if(e<0){c.sheen([.4,.7,.5],.80,'#c0934a');for(let k=0;k<4;k++)c.line(I(Math.abs(ax-.50-k*.040-.35*Math.abs(a)*.6),e),.0044,'#2a1c0c');c.line(I(ring(Math.abs(a),.034,0),e+.012),.0030,GH);for(const q of[.52,.56,.60])c.shape(Math.hypot(ax-q,a)-.0042,GH+'w')}}
  else{gold(I(Math.abs(Math.abs(a)-.030-.012*Math.sin(ax*40)),e),.0026);gold(I(Math.abs(rep(a+.35*ax,.045)-.006),e+.01),.0018)}
  gold(I(Math.abs(Math.abs(a-.02)-.055+.45*(ax-.20)),I(.17-ax,ax-.285)),.0030)}
 if(z==='leg'){gold(Math.abs(y+.615),.0044);gold(Math.abs(y+.640),.0026);c.line(Math.abs(y+1.075),.0050,'#0a0a0b')}
 if(z[0]==='f'){c.sheen([.4,.6,.5],.88,'#3a3a40')}
 if(kpf(c)&&face(c)){const e=au(c.fu,y),r=fr(c.fu,y);lens(c,e,r);c.shape(r,'#0b0b0d');c.shape(I(r+.0024,-(fr(Math.abs(c.fu)+.001,y+.004)+.0024)),'#3b3b42');c.shape(e-.0030,'#26262b');c.shape(e-.0008,'#050506');c.shape(e,'#f1f2f0w');c.shape(I(e,-au(Math.abs(c.fu)+.001,y+.009)),'#bfc3c6w')}}}};
