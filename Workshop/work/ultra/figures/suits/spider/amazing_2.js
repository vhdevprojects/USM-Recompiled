// Film suit of 2014: gunmetal web and spider with relief running over all red parts, red yoke, broad strip and full belt, navy, very large white lenses in a bevelled black frame. Back not shown: kept simple after the old picture. Sources: refs/A.json
module.exports={tone:false,area:false,web:{kind:'raised',width:.0030,color:'#3c4048'},sign:{raise:1},lens:{frame:.0070,frameTop:.0050,inset:.002,rim:.0018,depth:.0012,curve:.6,kind:'mesh'},
paint:T=>{const{I,U,F,ink,ss,px,um,V,eyes,poly}=T,{webnet,kpf,ring,vs,both}=require('./_a.js')(T),R='#c3222c',B='#24357ci',K='#0b0b0e';
const f1=vs({fillM:['M0 42.8L1.0 42.6L1.5 41.4L1.3 40.2L2.2 38.7L2.5 36.6L1.9 33.2L0 28.0'],stroke:[['M1.0 41.8L4.0 44.6L6.2 44.4L7.0 47.4',[.8,1.0,.9,.12]],['M1.2 41.0L5.4 42.5L8.6 41.6L10.0 44.2',[.8,1.0,.9,.12]],['M1.4 39.9L5.6 39.7L7.6 36.6L7.4 24.6',[.8,1.05,1.0,.12]],['M1.6 38.6L3.9 37.2L5.1 33.6L4.7 21.6',[.8,1.0,1.0,.12]]]});
const b1=vs({fillM:['M0 43.4L1.4 42.4L1.3 41.0L2.5 38.8L2.6 35.6L1.5 31.0L0 27.0'],stroke:[['M1.2 41.8L5.6 45.2L9.6 45.2L11.6 47.8',[1.1,1.3,1.2,.2]],['M1.4 40.4L6.2 42.0L10.2 40.2L11.8 36.4',[1.1,1.3,1.2,.2]],['M1.6 39.0L5.6 38.6L8.0 35.2L7.6 22.0',[1.1,1.3,1.25,.2]],['M1.6 37.6L3.8 35.8L4.9 31.8L4.4 18.0',[1.0,1.15,1.1,.2]]]});
const pan=poly('M0 70L30 70L30 44.6L20 43.2L16.0 40.4L12.4 36.4L9.8 31.4L8.6 25.0L8.2 9.0L0 9.0');
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0,w={w:.0030,color:'#3c4048'};c.fill(B);ink(c,'#080d20');let d=9;const a=Math.abs(c.arm)*.045;
 if(kpf(c)){c.fill(R);ink(c,'#4c0a10');c.drawWeb(-1,w)}
 if(z==='torso'){d=U(f?pan(px(c),y):.462-y,ring(y,.090,.034));c.shape(d,R);webnet(c,{n:20,ring:.050},()=>c.drawWeb(d,w));c.line(d,.0036)}
 if(z==='arm'){d=U(I(a-(.066-.046*ss((ax-.16)/.16)),ax-.46),.425-ax);c.shape(d,R);if(ax<.34)webnet(c,{n:20,ring:.050},()=>c.drawWeb(d,w));else c.drawWeb(d,{...w,arm:10,armRing:.046});c.line(d,.0036)}
 if(z[0]==='f'){d=-1;c.shape(d,R);c.drawWeb(d,{...w,arm:10,armRing:.046});c.line(F.near(ax,y,c.z)[1],.0036)}
 if(z==='leg'){d=y+.700;c.shape(d,R);c.drawWeb(d,w);c.line(d,.0036)}
 if(z==='torso'){const e=both(c,()=>f1(c.cu,y),()=>b1(c.bu,y));if(f||y>.47){c.shape(e-.0022,K);c.shape(e,'#4a4f59');c.line(I(Math.abs(e+.0020),e),.0013,'#98a1ae')}else{c.shape(e-.0022,K);c.shape(e,R)}}
 if(kpf(c))eyes(c,{frame:.0070,frameTop:.0050,inset:.002,col:'#eef1f5w',shade:'#b4bfd0w'})}}};
