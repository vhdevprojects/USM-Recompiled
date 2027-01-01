// Anti-Venom (Marvel's Spider-Man 2, 2023): white symbiote, angular black eye frames, black band under the arms, hip wedges, dripping spider. Sources: refs/A.json
/* living mass at the tears is white like the suit */module.exports={lip:'#eef0f6',material:'symbiote',tone:false,sheen:.5,web:{kind:'flat'},sign:{raise:1},lens:{rim:.0018,depth:.0010,curve:.45,kind:'curved'},
paint:T=>{const{I,U,F,ink,ss,px,um,V,poly}=T,{kpf,LA,AA,ring,rep,face,vs,both,lens,h1}=require('./_a.js')(T),W='#e4e8eew',W2='#c3cbdaw',K='#131318',KG='#4a4b56';
const f1=vs({fillM:['M0 43.6L.7 43.8L1.3 45.2L1.2 43.2L1.9 42.0L1.4 40.6L2.6 38.0L2.65 35.8L2.4 33.0L1.75 34.4L1.2 32.8L.7 34.2L0 33.7',
 'M1.0 41.6L4.6 43.8L9.2 47.2L13.8 46.6L26 40.6L26 38.6L13.2 44.8L9.6 45.2L5.4 42.4L1.6 40.6',
 'M1.4 40.8L6.0 41.8L11.6 42.4L26 35.0L26 31.0L11.4 40.0L6.2 40.4L1.6 39.6',
 'M1.6 39.8L5.2 39.6L10.8 38.8L9.6 33.6L9.4 27.0L8.8 20.0L7.4 12.2L6.9 19.6L7.2 27.4L7.1 33.4L7.9 37.0L5.0 38.2L1.9 38.6',
 'M2.0 38.2L4.4 37.6L6.0 35.6L5.4 30.8L5.5 25.0L4.4 16.4L4.1 24.4L4.2 31.0L4.5 34.6L3.6 36.2L2.2 36.4']});
const b1=vs({fillM:['M0 44.6L1.5 43.8L2.0 42L1.6 40.4L2.8 37.4L2.7 32L1.6 26.4L0 24.6','M1.2 42.2L5.2 45.0L9.6 48.2L26 44.4L26 42.4L10.2 46.2L6.0 43.4L1.6 41.0','M1.6 40.8L6.4 42.2L12.6 41.6L26 35.8L26 33.0L12.4 39.8L6.8 40.6L1.8 39.4','M2.2 38.8L6.4 38.4L10.4 36.6L10.0 29L8.4 17.4L8.0 28.6L8.4 35.2L5.8 36.8L2.4 37.4','M2.4 36.8L5.0 35.2L6.4 32.4L5.9 26L4.8 16L4.5 26L4.8 31.4L3.8 33.6L2.4 34.8']});
const seit=poly('M20 60L23 60L22.6 46L19.2 41.6L18.0 39L16.2 35.2L15.0 31.0L30 31.0L30 60Z'.replace('Z','')); 
const au=V.shape({sym:true,fill:['M.0270 .6400L.0540 .6130L.0650 .6070L.0790 .6260L.0900 .6560L.0930 .6800L.0600 .6640Z']});
const fr=V.shape({sym:true,fill:['M.0070 .6410L.0440 .6000L.0650 .5700L.0760 .5840L.0960 .6130L.1125 .6540L.1175 .6940L.1120 .7400L.0900 .7120L.0560 .6860Z']});
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(W);ink(c,'#a3abbe');
 // organic lighter and darker areas
 const n=Math.sin(c.x*41+3*Math.sin(y*23))*Math.sin(y*37+2.2*Math.sin(c.z*31+c.x*19));if(!kpf(c))c.shape((.86-n)*.02,'#ffffffw');if(!kpf(c))c.shape((.90+n)*.02,W2);
 // shoulder band: one formula in space for torso and arm, so that it meets at the border
 const shoulderPart=U(I(ring(ax,.190-.10*Math.max(0,y-.47),.0190),.395-y),I(ax-.209,.150-ax,y-.415));
 let d=9;if(z==='torso'){const u=um(c);d=U(I(ring(u,.196,.030),I(.335-y-.02*Math.sin(u*60),y-.45)),shoulderPart);
  // hip wedge
  const q=u-.196,h=I(ring(y,.092,.017),I(-.112-q,q-.09)),h2=I(Math.hypot(Math.max(0,Math.abs(y-.02)-.03),q)-.060,y-.062);d=U(d,U(h,U(I(Math.abs(q+.108)-.012+.12*Math.max(0,.09-y),I(y-.105,.02-y)),h2)))}
 if(z==='arm'){const a=c.arm*.045,k=Math.PI*.045,s=k-Math.abs(a+.012);const w=.040+.007*Math.sin(ax*26)+.012*ss((.30-ax)/.08);d=U(I(s-w,ax-.655+.35*Math.max(0,s-.02)),shoulderPart)}
 // legs of the spider run on over the arm seam into the band
 if(z==='arm'&&ax<.200)d=U(d,c.z>0?f1(c.cu,y):b1(c.bu,y));
 if(z==='leg'){const b=LA(c)*.066,w=.050*(1-ss((-y-.02)/.16));d=I(Math.abs(b)-w,I(-.20-y,.09-ax));d=U(d,y+1.082-.012*Math.sin(b*60))}
 if(z==='torso'){const e=both(c,f1,b1);d=U(d,e)}
 if(z!=='head'){c.shape(d,K);if(d<-.004){c.sheen([.5,.5,.6],.86,KG);c.sheen([-.7,.2,.5],.92,'#33343d')}}
 if(kpf(c)&&face(c)){const e=au(c.fu,y),r=fr(c.fu,y),u=Math.abs(c.fu);lens(c,e,r);c.shape(r,K);c.shape(I(r+.0030,-(fr(u+.002,y+.0045)+.0030)),KG);c.shape(e,'#f4f6f9w');c.shape(I(e,-au(u+.002,y+.012)),'#c2cad6w')}}}};
