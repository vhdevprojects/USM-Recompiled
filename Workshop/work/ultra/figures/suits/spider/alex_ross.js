// Alex Ross concept for the 2002 film, after the sheet of the user (refs/alex_ross_from_user.png): red and black cloth with a soft sheen, black boots, red segmented cuffs, red oval on the hand, black lenses with white glints. Back not shown on his sheet: yoke and red spider taken over from refs/doomsday_from_user_3.jpg (same concept).
module.exports={tone:false,area:false,oldEyes:false,web:{kind:'flat',loose:1,width:.0019,color:'#0a0a0c'},sign:{raise:0},lens:{rim:.0009,depth:0,curve:.55,kind:'curved'},
paint:T=>{const{I,U,F,ink,ss,px,um,poly,V}=T,{webnet,kpf,LA,AA,ring,rep,face,vs,both,lens}=require('./_a.js')(T),S=require('./_ross.js')(T),R='#bd2227',RD='#5c0b10',K=[24,24,27,.22];

const legs=[['M1.2 41.2L4.4 42.8L6.4 44.8L5.9 48.8',[.7,.8,.6,.12]],['M1.2 41.8L2.9 42.9L3.5 44.3L3.4 47.2',[.65,.7,.55,.1]],['M1.4 39.6L4.6 38.4L6.7 36.5L5.9 31.0',[.7,.8,.6,.12]],['M1.4 38.4L3.2 36.8L3.9 34.9L2.8 29.8',[.65,.7,.55,.1]]];
const zf=vs({fillM:['M0 42.4L1.35 42.1L1.95 40.9L1.95 38.4L1.6 35.4L1.05 32.8L.45 31.3L0 31.1'],stroke:legs}),headPart=(u,y)=>Math.hypot(u/1.15,y-.4415)-.0125;
const au=V.shape({sym:true,fill:[V.smooth('M.0160 .6300L.030 .6130L.056 .6020L.083 .6080L.104 .6270L.1160 .6560L.1200 .7060L.106 .6890L.082 .6650L.048 .6470Z',[0,6])]});
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(K);ink(c,'#050506i');let d=9;
 if(kpf(c))d=-1;else d=S.red(c);

 // soft brushed light on the black cloth
 if(d>0&&z!=='head'){const w=.035*Math.sin(c.y*31+2*Math.sin(c.x*23))+.025*Math.sin(c.z*47+c.x*29),q=(a,b,e)=>(c.nx*a+c.ny*b+c.nz*e)/Math.hypot(a,b,e)+w;const hip=z==='torso'?ss((y-.16)/.06):1;c.mix('#4d4f58',hip*.32*ss((q(-.62,.30,.60)-.84)/.12));c.mix('#6d707b',hip*.5*ss((q(-.62,.30,.60)-.965)/.03));c.mix('#3a3c45',.9*ss((q(.78,.15,-.35)-.86)/.10))}
 c.shape(d,R);if(d<0){const q=(-.35*c.nx+.62*c.ny+.70*c.nz);c.mix('#dd4644',.55*ss((q-.90)/.07));c.mix('#7d1015',.5*ss((-(c.ny*.8+c.nz*.3)-.35)/.35))}
 if(kpf(c))c.drawWeb(d,{color:'#0a0a0c',head:12,headRing:.060});else if(z==='torso'||z==='arm'&&ax<.40)webnet(c,{n:18,ring:.060},()=>c.drawWeb(d,{color:'#0a0a0c'}));
 if(z==='torso'||z==='arm'&&ax<.40)c.line(d,.0026);
 // long soft bands of light along thigh, shin and arm, as brushed in the painting (cloth, no hard edge)
 if(d>0&&(z==='leg'||z==='arm')){const leg=z==='leg',a=leg?LA(c):c.arm,t=leg?y:-ax,g=(m,w)=>{let q=Math.abs(a-m);q=Math.min(q,Math.abs(q-6.2832));return Math.exp(-q*q/w/w)},l=(p,q,w)=>ss((t-p)/w)*ss((q-t)/w),r=.75+.25*Math.sin(t*60+3*Math.sin(a*5));
  const s=leg?Math.max(g(.75,.24)*l(-.44,-.04,.10),g(.95,.20)*l(-.96,-.54,.09),.55*g(2.35,.15)*l(-.40,-.10,.10),.55*g(2.2,.13)*l(-.90,-.58,.09)):Math.max(g(.55,.34)*l(-.44,-.29,.05),g(.45,.30)*l(-.545,-.455,.03),.5*g(-1.2,.25)*l(-.44,-.29,.05));c.mix('#70747f',.72*s*r)}
 // cuff: flared, long segments with light and dark seams
 if(z==='arm'){const a=c.arm*.045,g=S.cuff(c);c.shape(g-.0040,'#060607');c.shape(g,R);if(g<0){const s=.0118-S.seg(c);c.shape(I(.0118-s-.0062,g+.004),'#d5403c');c.line(I(.0118-s,g+.002),.0026,RD+'');c.line(I(Math.abs(.0118-s-.0030),g+.003),.0011,'#f2b9ae');c.line(I(Math.abs(ax-.5535),g),.0022,'#ef7a70');c.shape(I(.650-ax,g),'#861319')}}
 // red oval on the back of the hand
 if((z==='arm'||z[0]==='f')&&ax>.662&&c.ny>.05){const e=S.hand(c);c.shape(e,R,{line:.0034});c.shape(I(e+.007,-(Math.hypot((ax-.748)/.044,(c.z+.028)/.026)*.030-.024)),'#dd4644')}
 if(z==='leg')c.line(Math.abs(y+1.070),.0026,'#3a3c45');
 if(z==='torso'){const u=f?c.cu:c.bu,e=f?U(zf(u,y),headPart(u,y)):S.back(u,y);both(c,()=>e,()=>e);c.shape(e,f?'#0a0a0c':R);if(!f)c.shape(I(e+.010,-(Math.hypot(u-.012,y-.362)-.034)),'#8f151b')}
 if(face(c)&&kpf(c)){const u=Math.abs(c.fu),e=au(c.fu,y);lens(c,e,e-.0018);c.shape(e-.0018,'#1a0a0d');c.shape(e,'#09090c');c.shape(I(e+.0030,-(au(u-.0075,y+.0030)+.0030)),'#4a4552');c.shape(I(e+.0062,-(au(u-.0095,y+.0045)+.0062)),'#26242c');
  c.shape(I(Math.hypot((u-.0860)/1.35+(y-.655)*.25,(y-.6550)/.95)-.0074,e+.003),'#ffffffw');c.shape(I(Math.hypot((u-.0590)/1.2,y-.6290)-.0044,e+.003),'#ffffffw')}}}};
