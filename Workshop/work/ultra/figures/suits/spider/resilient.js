// Resilient (Marvel's Spider-Man, 2018, Gabriele Dell'Otto): dark steel blue satin suit, dark red mask, shoulders, gloves and boots with thin pale web, thin white double-line spider with diamond body, white pointed cuffs, small fixed brow lenses. Sources: refs/C.json
module.exports={area:false,tone:false,material:'metal',web:{kind:'slight',width:.0021,color:'#d9b99c',grid:{head:16,headRing:.050,torso:20,torsoRing:.050,arm:8,armRing:.042,leg:8,legRing:.060}},sign:{raise:1},lens:{outline:'M.0260 .6290L.0560 .6480L.0960 .6700L.0990 .6560L.0800 .6380L.0520 .6260Z',corners:[0,2,3],scale:[1,1],move:[0,0],frame:.0035,frameTop:.011,frameColor:'#0b0b0e',inset:0,color:'#eceff4w',shade:'#9fb0c4w',rim:.0014,depth:.0022,curve:.25,kind:'curved'},
paint:T=>{const{I,U,F,ink,eyes,ss,px,um,poly,hand}=T,{kpf,LA,AA,ring,vs,both}=require('./_a.js')(T),B='#42515f',BD='#1f2a35',R='#96202a',N='#d9b99c',W='#e9ecf2w';
const red=poly('M0 80L40 80L40 44.6L17.0 44.6L10.6 46.0L6.4 45.8L6.4 40.6L2.6 37.8L0 38.6'),redB=poly('M0 80L40 80L40 44.6L17.0 44.6L12 44.6L6 42.8L0 37');
const dbl=vs({stroke:[['M1.4 36.4L5.0 40.4L5.0 44.4L10.4 44.6L16.6 43.2L22 42.4L27 42.0',[1.6,2.2,2.3,2.3,2.2,2.0,.4]],['M1.4 34.8L6.0 30.6L10.4 26.4L11.6 23.6',[1.6,2.2,2.2,.3]]]}),dB=vs({stroke:[['M1.4 38L6.0 41.6L12 43.4L17 43.2L22 42.4L27 42.0',[1.6,2.2,2.2,2.2,2.0,.4]],['M1.4 36.2L6.6 32L10.6 26.4L11.0 22',[1.6,2.2,2.2,.3]]]}),
hub=vs({fillM:['M0 37.0L.7 38.6L1.5 38.2L1.1 37.0L2.6 35.6L0 32.8']}),dia=vs({fillM:['M0 31.6L2.1 27.6L0 20.0']}),hB=vs({fillM:['M0 39.6L1.6 38.6L2.8 36.8L0 33.6']}),dBk=vs({fillM:['M0 32.4L2.2 28L0 18']}),
wa=vs({fill:['M10.8 14.4L8.6 8.0L4.4 3.4L7.4 8.8Z','M12.6 11.6L10.8 5.6L8.2 2.4L10.2 6.4Z']});
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(B);let d=kpf(c)?-1:9;const cut=(q,w=.0024)=>c.line(q,w,BD);
 const cuff=(g)=>{c.shape(g-.0170,'#0c1016');c.shape(g-.0145,W)};
 if(z==='torso')d=f?red(px(c),y):redB(px(c),y);
 if(z==='arm'){const a=Math.abs(c.arm+.15),top=I(ax-.335+.10*a,Math.abs(c.arm)*.05-.075);d=top;const g=.505+.085*(1-Math.abs(Math.cos(c.arm+.15)))-.035-ax;cuff(g);d=U(d,g)}if(z[0]==='f')d=-1;
 if(z==='leg'){const b=LA(c);d=y+.755-.100*Math.abs(Math.cos((b-1.5)/2))**4+.030;cuff(d)}
 if(z==='torso'||z==='arm'&&ax<.34){c.shape(d-.0028,'#0c1016')}
 c.shape(d,R);c.drawWeb(d,{w:.0021,color:N});
 if(z==='torso'){const v=um(c);if(f){cut(I(Math.abs(Math.abs(c.cu)-.060-.03*Math.sin(y*14)),I(y-.24,.09-y)));cut(I(Math.abs(y-.292+.25*Math.abs(c.cu)),.02-Math.abs(c.cu),Math.abs(c.cu)-.11));c.shape(I(wa(c.cu,y)-.0024,-1),'#0c1016');c.shape(wa(c.cu,y),W)}else{cut(I(Math.abs(c.bu),y-.30))}cut(I(Math.abs(v-.165),I(y-.34,.10-y)));
  const e=both(c,(u,q)=>U(dbl(px(c),q),hub(u,q),dia(u,q)),(u,q)=>U(dB(px(c),q),hB(u,q),dBk(u,q))),l=f?dbl(px(c),y):dB(px(c),y),h=f?U(hub(c.cu,y),dia(c.cu,y)):U(hB(c.bu,y),dBk(c.bu,y));c.shape(e-.0028,'#0c1016');c.shape(e,W);c.shape(I(l+.0072,.004-h),BD)}
 if(z==='arm'&&ax<.27){const l=f?dbl(ax,y):dB(ax,y),k=AA(c)-.080;c.shape(I(l-.0028,k),'#0c1016');c.shape(I(l,k),W);c.shape(I(l+.0072,k),BD)}
 if(z==='arm')cut(I(Math.abs(c.arm*.045-.03),I(.34-ax,ax-.45)));if(z==='leg'){const b=LA(c)*.066;cut(I(Math.abs(b-.055-.02*Math.sin(y*10)),I(y+.03,-.66-y)))}
 eyes(c,{inset:0,col:W})}}};
