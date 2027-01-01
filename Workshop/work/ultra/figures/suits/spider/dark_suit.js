// Dark Suit (Marvel's Spider-Man, 2018): near black, narrow dark glass lenses with a red shine, red hourglass spider front and back, pads and plates. Sources: refs/A.json
module.exports={material:'leather',tone:false,sheen:.6,web:{kind:'flat'},sign:{raise:1.2},lens:{rim:.0016,depth:.0022,curve:.35,kind:'glass'},
paint:T=>{const{I,U,F,ink,ss,px,um,V,poly}=T,{kpf,LA,AA,ring,rep,face,vs,both,lens}=require('./_a.js')(T),K='#202125i',K2='#2f3138i',L='#5b606b',L2='#15161a',R='#d0202a',R2='#ff6258',R3='#8a1018';
const mk=(k,dy,b)=>{const p=s=>s.replace(/([ML])(-?[\d.]+) (-?[\d.]+)/g,(m,a,x,y)=>a+(x*k).toFixed(2)+' '+(+y+dy).toFixed(2));return[
 vs({fillM:[p('M0 43.2L2.2 40.6L2.4 39.2L0 38.2'),p('M0 33.6L2.2 33.2L3.6 31.6L3.0 27L1.4 20.0L.7 17.6L0 17.0')],stroke:[[p('M-1.2 34.6L4.4 40.0L6.6 43.4L3.6 47.4L2.4 48.4'),[1.5,1.75,1.7,1.4,.3]],[p('M-1.6 37.4L3.2 32.8L7.6 28.8L6.8 20.0L4.6 10.0'),[1.5,1.75,1.8,1.6,.3]]]}),
 vs({stroke:[[p('M0 36.0L4.5 40.2L6.4 43.4L3.6 46.8'),[.42]],[p('M0 35.9L3.3 33.0L7.5 29.0L6.7 20.4L5.2 12.6'),[.42]],[p('M0 31.8L3.4 31.4'),[.25]],[p('M0 31.6L.9 24L.4 18.6'),[.25]],[p('M0 40.2L1.5 39.6'),[.25]]]})]};
const[f1,f2]=mk(1.12,0),[b1,b2]=mk(.92,3.5);
const au=V.shape({sym:true,fill:[V.smooth('M.0200 .6320L.040 .6170L.066 .6140L.088 .6260L.102 .6500L.1080 .6820L.086 .6660L.054 .6480Z',[0,5])]});
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c,'#050506');c.sheen([.7,.4,.5],.90,'#3a3d45');c.sheen([-.8,.2,.4],.93,'#33363d');
 const ln=(q,w=.0022,col=L)=>{c.line(q,w,col)},pl=(d,col=K2)=>{c.shape(d,col);c.line(Math.abs(d+.0035),.0018,L);c.line(d,.0040,'#08080a')};
 if(z==='arm'){const a=c.arm*.045;pl(I(ax-.268-.012*Math.cos(c.arm*2),Math.abs(a+.008)-.082));ln(I(ring(ax,.236,0),Math.abs(a)-.06),.0020);
  pl(I(ring(ax,.565,.078),Math.abs(a)-.040+.10*Math.max(0,.55-ax)));ln(I(Math.abs(Math.abs(a)-.016),ring(ax,.565,.064)),.0020);pl(ring(ax,.668,.009));pl(I(ring(ax,.715,.024),Math.abs(a)-.024));for(const q of[-.10,.10])ln(I(Math.abs(a-q),I(.29-ax,ax-.47)),.0022,'#3c3f48')}
 if(z==='torso'){const u=um(c),q=f?c.cu:c.bu,v=Math.abs(q);if(y>.12)ln(I(Math.abs(v-.098-.22*Math.abs(y-.30)*.6),y-.47),.0024);ln(I(Math.abs(v-.135+.55*(y-.44)),I(.40-y,y-.50)),.0024);
  ln(I(Math.abs(y-.335+.30*(v-.12)),I(.10-v,v-.2)),.0024);
  // belt: front trusses, back a silver grey piece
  const b=ring(y,.088,.021);if(f)pl(b);else{c.shape(I(b,v-.112),'#4b4f59');c.line(I(b,v-.112),.004,'#08080a')}if(b<0&&(f||v<.110)){const t=rep(q+.0,.060);ln(I(Math.abs(t*1.35-.0205-(y-.088)),b+.004),.0034,f?L:'#2a2c33');}
  const e=both(c,f1,b1),e2=(f?f2:b2)(q,y);c.shape(e-.0032,'#070708');c.shape(e,R);c.shape(I(e+.0008,e2),R2);if(!f&&y<.30)c.mix(K,.0);c.line(I(Math.abs(e+.0010),e),.0014,R3)}
 if(z==='leg'){const b=LA(c)*.066,k=(b-.104);ln(I(Math.abs(k-.050-.03*Math.sin(y*9)),I(y+.05,-.50-y)),.0022);ln(I(Math.abs(k+.045+.03*Math.sin(y*8)),I(y+.05,-.50-y)),.0022);
  pl(I(ring(y,-.64-.02*Math.cos(k*30),.050),Math.abs(k)-.034));const B=Math.cos(LA(c)-1.57);if(B<-.1)pl(I(ring(y,-.72,.085),-.45-B>0?.02:-.02));ln(Math.abs(y+.945-.02*Math.cos(k*30)),.0028);ln(Math.abs(y+1.07),.0036,'#4a4e58')}
 if(kpf(c)){c.fill('#17181b');c.sheen([-.5,.6,.55],.92,'#2c2e35')}
 if(kpf(c)&&face(c)){const e=au(c.fu,y),r=e-.0044;lens(c,e,r);c.shape(r-.0016,'#3f424b');c.shape(r,'#08080a');c.shape(e,'#1b0407');c.mix('#4a0a10',.7*I(ss((.012+e)/.012),1)*(e<0?1:0));c.shape(I(e+.0020,-(au(Math.abs(c.fu)+.001,y+.0075)+.0020)),'#a81f27');c.shape(I(e+.003,Math.abs((c.fu>0?c.fu:-c.fu)-.074-(y-.64)*.6)-.0022),'#5c1016')}
 if(kpf(c)&&!c.eye){ln(I(Math.abs(Math.abs(c.fu)-.030-.25*Math.max(0,y-.70)),.70-y),.0020,'#34363d')}}}};
