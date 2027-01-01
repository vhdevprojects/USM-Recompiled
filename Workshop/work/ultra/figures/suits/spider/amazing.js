// Film suit of 2012: red yoke and narrow strip to the crotch, blue high up the sides with fine horizontal ribs, spindly black spider with very long grooves, dark gold mirror lenses in a thin rim, red spiral on the forearm, no belt. Back not shown in the references: kept simple after the old picture. Sources: refs/A.json
module.exports={tone:false,area:false,web:{kind:'raised',width:.0024},sign:{raise:.4},lens:{scale:[1,1],move:[0,0],inset:.0008,frameTop:0,rim:.0010,depth:.0005,curve:.5,kind:'mirror'},
paint:T=>{const{I,U,F,ink,ss,px,um,V,poly}=T,{webnet,kpf,LA,rep,vs,both,face,lens}=require('./_a.js')(T),R='#b81f29',B='#28498ai',BD='#152750',K='#0b0b0e';
const f1=vs({fillM:['M0 43.8L.55 43.6L.8 42.6L.65 41.6L1.1 40.2L.9 38.4L0 35.4'],stroke:[['M.5 42.8L2.6 44.6L3.2 48.8',[.45,.6,.12]],['M.6 42.2L4.4 43.8L5.6 47.6',[.45,.6,.12]],['M.6 41.2L4.6 41.2L5.5 37.6L5.0 26.0L4.2 9.0',[.45,.62,.62,.5,.12]],['M.7 40.2L2.6 39.6L3.4 36.0L3.0 24.0L2.2 7.0',[.45,.6,.6,.5,.12]]]});
const b1=vs({fillM:['M0 47L1.5 46L2.2 43L1.7 38L.8 33L0 29'],stroke:[['M1.2 45.0L5.4 47.6L9.8 48.0',[1.0,1.2,.5]],['M1.4 43.6L5.4 44.4L7.6 41.4L7.4 34.0',[1.0,1.15,1.1,.2]],['M1.5 42.2L3.6 41.4L4.8 37.6L4.2 25.0',[1.0,1.1,1.05,.2]]]});
const pan=poly('M0 70L30 70L30 44.6L18.5 43.6L14.0 41.0L10.2 37.4L7.8 32.4L7.0 22.0L6.2 10.0L4.8 4.6L0 1.6');
const gl=V.shape({sym:true,pad:.02,res:1600,fill:[V.smooth('M.0205 .6370L.0420 .6580L.0720 .6770L.1040 .6905L.1085 .6830L.1060 .6660L.0940 .6455L.0730 .6325L.0440 .6300Z',[0,3])]}),fr=V.shape({sym:true,pad:.02,res:1600,fill:[V.smooth('M.0160 .6362L.0405 .6612L.0710 .6806L.1050 .6950L.1125 .6845L.1098 .6640L.0966 .6428L.0740 .6290L.0435 .6264Z',[0,3])]});
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0,w={w:.0024,color:'#141013'};c.fill(B);ink(c,'#0a1228');let d=9;const a=Math.abs(c.arm)*.045,arm=z==='arm',fin=z[0]==='f',leg=z==='leg';
 // fine ribs of the blue cloth, broken like a print
 if(z!=='head'){const u=arm||fin?c.arm*.045:leg?LA(c)*.066:um(c),v=arm||fin?ax:y;c.line(I(rep(v,.0105),rep(u+.011*(Math.floor(v/.0105)%2),.030)-.0125),.0024,BD)}
 if(kpf(c)){c.fill(R);ink(c,'#4c0a10');c.drawWeb(-1,{...w,head:18,headRing:.030})}
 if(z==='torso'){d=f?pan(px(c),y):.462-y;d=U(d,I(Math.abs(y-.052-.35*(um(c)-.13))-.011,.105-um(c),um(c)-.165));c.shape(d,R);webnet(c,{n:26,ring:.036},()=>c.drawWeb(d,w));c.line(d,.0034);
  c.line(I(Math.abs(um(c)-.135-.14*Math.abs(y-.22)),d>.01?-1:1,y-.37),.0026,BD)}
 if(arm){d=a-(.066-.050*ss((ax-.16)/.11));d=I(d,ax-.44);const s=I(rep(ax+c.arm/6.2832*.074,.074)-.0100,.40-ax,ax-.63);d=U(d,s,.615-ax);c.shape(d,R);if(ax<.30)webnet(c,{n:26,ring:.036},()=>c.drawWeb(d,w));else c.drawWeb(d,{...w,arm:10,armRing:.034});c.line(d,.0034)}
 if(fin){d=-.30-c.ny;d*=.03;c.shape(d,R);c.drawWeb(d,{...w,arm:10,armRing:.034});c.line(d,.0030);c.line(F.near(ax,y,c.z)[1],.0034)}
 if(leg){const b=LA(c)*.066,o=Math.abs(b-.103);d=I(o-.0125-.006*ss((-.3-y)/.3),y+.02);const st=y+.735-.9*Math.max(0,.055-Math.hypot(c.z-.09,0));d=U(d,st);c.shape(d,R);if(y<-.6)c.drawWeb(st,w);c.line(d,.0034);if(y<-1.0){c.shape(y+1.078-.10*Math.max(0,c.z-.06),'#a9b0bb',{line:.0034})}}
 if(z==='torso'){const e=both(c,()=>f?f1(c.cu,y):9,()=>9);c.shape(e,K);if(!f){const q=both(c,()=>9,()=>b1(c.bu,y));c.shape(q-.0024,K);c.shape(q,R)}}
 if(face(c)&&kpf(c)){const u=Math.abs(c.fu),e=gl(u,y),r=fr(u,y);if(r<.03){lens(c,e,r);c.shape(r,'#10131c');c.shape(e,'#54451d');c.shape(I(e+.0016,-(gl(u,y+.0075)+.0016)),'#b99a4c');c.shape(I(e+.0024,-(gl(u,y-.0060)+.0024)),'#3a2f14')}}}}};
