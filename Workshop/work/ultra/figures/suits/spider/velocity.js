// Velocity (Marvel's Spider-Man, 2018, Adi Granov): lacquered near-black armour, smooth red helmet with narrow turquoise slits, red caps and plates, long red and turquoise lines from the spider down to the knees. Sources: refs/C.json
module.exports={area:false,oldBreaks:true,tone:false,material:'metal',web:{kind:'flat'},sign:{raise:.8},lens:{outline:'M.0230 .6380L.0480 .6430L.0780 .6580L.1080 .6790L.1020 .6660L.0780 .6440L.0520 .6320L.0340 .6300Z',corners:[0,3],scale:[1,1],move:[0,0],turn:6,frame:.0030,frameTop:.004,frameColor:'#2a070b',inset:0,color:'#a8f6ecw',shade:'#4fc9c0w',rim:.0012,depth:.0024,curve:.2,kind:'mirror'},
paint:T=>{const{I,U,F,ink,eyes,ss,px,um,poly}=T,{kpf,LA,AA,ring,vs,both}=require('./_a.js')(T),K='#1c222c',R='#a81d2a',RD='#5a0d16',C='#46e2d4w';
const hub=vs({fillM:['M0 43.2L1.5 43.0L2.4 41.4L2.4 38.2L1.6 36.8L0 36.6'],fill:['M-1.3 35.6L1.3 35.6L1.7 31.4L.7 31.8L0 30.8L-.7 31.8L-1.7 31.4Z']}),
legs=vs({stroke:[['M2.2 42.2L6.0 44.6L8.2 49.6L12.4 47.6',[.7,1.0,1.0,.3]],['M2.4 41.0L7.4 42.6L11.0 46.0L14.8 42.8',[.7,1.0,1.1,.3]],['M2.4 39.4L7.4 40.6L12.0 38.6L11.8 30L12.4 21L11.0 11L12.4 2L12.4 -4',[.7,1.0,1.1,.8,.75,.75,.75,.75]],['M2.2 37.6L5.6 37.4L7.6 34.6L7.8 24L7.4 13L8.6 3L9.4 -4',[.6,.9,1.0,.75,.75,.75,.75]]]}),
red=vs({stroke:[['M3 40.8L7.6 41.6L11.6 42.6L14.6 41.0',[1.2,1.8,2.6,.5]],['M3.0 38.4L6.6 39.0L9.6 37.0L9.8 27L9.9 17L9.2 11L10.6 2L11 -5',[1.0,1.6,2.4,2.4,2.4,2.2,2.2,2.2]]]}),
top=poly('M0 80L40 80L40 45L15 44.0L11.6 49.4L8.8 51.4L6.6 46.4L3.0 44.6L0 45'),
bh=vs({fillM:['M0 48L2.4 47L2.8 43L1.8 40L2.8 36L2.2 29L0 21']}),bl=vs({stroke:[['M2.4 44.6L7.4 47L12.8 44.6L15.2 41',[1,1.4,1.3,.4]],['M2.4 41.6L7.4 42L11.8 38.0L12.0 28L12.6 18L11.4 9L12.6 0',[1,1.3,1.2,.8,.75,.75,.75]],['M2.4 36.6L5.4 36L7.4 32L7.6 22L6.8 12L8.4 0',[.9,1.1,1,.75,.75,.75]]]});
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);const sh=(d,col,k='#07080a')=>{c.shape(d-.0026,k);c.shape(d,col)},lit=(d,w=0)=>{c.shape(d-.0028,'#0b3a3c');c.shape(d,C);c.shape(d+.0026,'#d4fffaw')},seam=(q,w=.0026)=>c.line(q,w,RD);
 if(kpf(c)){c.fill(R);const u=Math.abs(c.fu);if(c.z>.03){seam(I(Math.abs(u-.046-.4*Math.max(0,.60-y)),y-.585));seam(I(Math.abs(u-.034-.30*Math.max(0,y-.70)),.69-y));seam(I(Math.abs(y-.566+.15*u),u-.045))}seam(I(Math.abs(c.z-.01-.2*(y-.6)),y-.72));if(y<.515)sh(y-.512,K)}
 if(z==='torso'){const t=top(px(c),y);sh(t,R);if(f){seam(I(Math.abs(y-.480+.5*ax),t));sh(red(px(c),y),R)}else sh(vsR(c),R);const e=both(c,(u,q)=>U(hub(u,q),legs(px(c),q)),(u,q)=>U(bh(u,q),bl(px(c),q)));lit(e);
  const v=um(c);seam(I(Math.abs(v-.178),I(y-.36,.10-y)),.0022);c.line(I(Math.abs(y-.075+.25*(v-.1)),.13-v),.0022,'#07080a')}
 if(z==='arm'){const a=c.arm*.045,cap=ax-.315+.55*Math.max(0,Math.abs(a+.005)-.020);sh(cap,R);seam(I(Math.abs(cap+.022),-1));lit(I(Math.abs(a-.034-.06*Math.sin((ax-.30)*9))-.0024,I(.250-ax,ax-.470)));
  const g=I(Math.abs(a+.004)-.036-.012*Math.sin((ax-.47)*14),I(.475-ax,ax-.705));sh(g,R);seam(I(Math.abs(a+.004),g+.008));lit(I(Math.abs(a-.030)-.0020,I(.505-ax,ax-.665)));seam(I(Math.abs(ax-.415-.3*Math.abs(a)),-1),.0022)}
 if(z[0]==='f')c.line(ring(F.near(ax,y,c.z)[1],.030,0),.0026,'#0a0c10');
 if(z==='leg'){const b=LA(c),B=b*.066,m=B-.040-.030*ss((-y-.20)/.25),t=I(y-.06,-.415-y);const w=.0165*(1-ss((-y-.34)/.08)),d=I(Math.abs(m)-w,t);sh(d,R);lit(I(Math.abs(Math.abs(m)-w-.0045)-.0020,t));
  const pl=I(Math.abs(B+.010+.10*Math.sin((y+.18)*6)*.2)-.030*Math.sqrt(Math.max(0,1-Math.pow((y+.27)/.15,2))),ring(y,-.27,.15));sh(I(pl,-(Math.abs(m)-w-.010)),R);
  c.line(Math.abs(y+.49+.03*Math.cos(b-1.5)),.0026,'#07080a');const k=I(Math.abs(B+.012)-.030-.010*Math.sin((y+.60)*9),I(y+.60,-1.03-y));sh(k,R);seam(I(Math.abs(B+.012),k+.010));lit(I(Math.abs(B-.030)-.0018,I(y+.68,-.92-y)));sh(I(y+1.075,-9),R);const ft=I(y+1.0+.5*Math.max(0,.05-c.z),Math.abs(ax-.20)-.018);sh(ft,R)}
 eyes(c,{inset:0,col:'#a8f6ecw'})};
 function vsR(c){return red(px(c),c.y)}}};
