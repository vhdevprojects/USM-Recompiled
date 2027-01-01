// Advanced Suit 2.0 (Marvel's Spider-Man 2, 2023): red panel tapering to a V with a white edge only at its lower end, pointed red hip wedges with white edge instead of a belt, outer arm red down to the glove, white forearm panel, wide web, small lenses with thick brow. Back not shown in the reference: kept simple after the old picture. Sources: refs/A.json
module.exports={tone:false,area:false,web:{kind:'slight',loose:1.7,width:.0028},sign:{raise:.8},lens:{outline:'mcu',scale:[.92,.84],move:[.003,0],frame:.0048,frameTop:.0110,tip:[.113,.716],inset:0,rim:.0013,depth:.0010,curve:.3,kind:'mesh'},
paint:T=>{const{I,U,F,ink,ss,px,um,V,eyes,poly}=T,{webnet,kpf,LA,ring,vs,both}=require('./_a.js')(T),R='#c4242c',B='#2f5490i',BD='#17294c',W='#eef0f3w',K='#0c0c10';
const f1=vs({fillM:['M0 43.6L1.0 43.4L1.6 42.2L1.4 41.0L2.6 39.2L3.1 36.6L2.6 32.8L1.4 28.6L0 25.4'],stroke:[['M1.1 41.8L6.4 45.4L10.4 46.6L15.6 45.4',[1.2,1.65,1.65,1.0]],['M1.4 40.8L7.0 43.0L11.8 42.4L15.6 38.2',[1.2,1.6,1.55,.4]],['M1.5 39.6L6.4 39.9L10.0 36.4L9.4 24.0L7.0 9.6',[1.2,1.6,1.6,1.25,.2]],['M1.6 38.2L4.5 37.4L6.4 33.6L5.9 23.4L4.2 11.8',[1.1,1.4,1.45,1.1,.2]]]});
const b1=vs({fillM:['M0 43.2L1.4 42.2L1.3 40.8L2.4 38.6L2.5 35.4L1.4 31.0L0 27.6'],stroke:[['M1.2 41.6L5.6 44.8L10.0 46.6L15.6 45.6',[1.1,1.35,1.35,.8]],['M1.4 40.2L6.2 41.6L11.0 41.0L14.0 36.4',[1.1,1.3,1.3,.3]],['M1.6 38.8L5.6 38.4L8.2 35.0L7.6 25.0',[1.1,1.3,1.25,.2]],['M1.6 37.4L3.8 35.6L4.8 31.6L4.2 23.0',[1.0,1.15,1.1,.2]]]});
// panel: half outline in cm. The part below y .13 gets the white edge
const pan=poly('M0 70L30 70L30 46.0L19.0 44.6L15.0 40.0L12.6 33.0L10.6 25.0L8.6 17.0L6.6 9.6L3.2 3.4L0 2.6'),hip=poly('M26 13.0L15.5 12.6L13.0 14.8L11.6 21.8L10.9 13.8L9.8 8.6L6.4 2.4L10.8 5.0L16.0 6.6L26 7.0');
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(B);ink(c,'#0a1228');const seamLine=(q,w=.0028)=>c.line(q,w,BD);let d=9;
 if(kpf(c)){c.fill(R);ink(c,'#4c0a10');c.drawWeb(-1,{w:.0028})}
 const arm=z==='arm',fin=z[0]==='f';
 if(z==='torso'){d=f||y>.485?pan(px(c),y):.455-y;const h=hip(um(c),y);
  c.shape(I(U(d,9)-.0062,y-.130-.2*Math.max(0,.05-ax),f?-1:1),W,{line:.0028});c.shape(I(h-.0056,y-.085),W,{line:.0028});
  c.shape(d,R);c.shape(h,R);webnet(c,{n:18,ring:.062},()=>{c.drawWeb(d,{w:.0028});c.drawWeb(h,{w:.0028})});c.line(d,.0036);c.line(h,.0036);
  // seams of the blue sides
  seamLine(I(Math.abs(um(c)-.150-.10*(y-.2)),d,y-.36,.12-y));seamLine(I(Math.abs(y-.235-.5*(um(c)-.15)),-(d-.010),y-.36,um(c)-.19))}
 if(arm||fin){const a=Math.abs(c.arm)*.045;d=arm?U(a-.058+.012*ss((ax-.2)/.12)+.004*Math.sin(ax*40),I(.610-ax,-1)):-1;if(arm&&ax<.17)d=U(d,-1);
  c.shape(d,R);if(arm)webnet(c,{n:18,ring:.062},()=>{if(ax<.34)c.drawWeb(d,{w:.0028})});if(ax>=.34)c.drawWeb(d,{w:.0028,arm:8,armRing:.056});c.line(d,.0036);
  if(arm){// white panel on the outer forearm, wider towards the back of the hand
   const w=I(a-.007-.024*ss((ax-.50)/.17),.455-ax,ax-.770);c.shape(w,W,{line:.0034});c.shape(I(ring(ax,.660,.0110),a-.060),'#1a1b21',{line:.0030})}
  if(fin)c.line(F.near(ax,y,c.z)[1],.0036)}
 // blue strap from the neck over the shoulder
 if(z==='torso'||arm&&ax<.2){const s=I(Math.abs(ax-.128-.10*Math.max(0,.47-y))-.0046,.385-y);if(ax>.03)c.shape(s,'#27477c',{line:.0030})}
 if(z==='torso'||arm&&ax<.215){const e=both(c,()=>f1(c.cu,y),()=>b1(c.bu,y));c.shape(e-.0024,K);c.shape(e,W)}
 if(z==='leg'){const b=LA(c)*.066;seamLine(I(Math.abs(b-.112-.012*Math.sin(y*9)),y+.02,-.86-y));seamLine(I(Math.abs(y+.44+.55*Math.abs(b-.10)),Math.abs(b-.10)-.050));seamLine(I(Math.abs(y+.40-.50*Math.abs(b-.10)),Math.abs(b-.10)-.040));
  if(y<-.93){// shoe: blue instep, red heel and side, white stripe, white sole edge
   const r=U(I(y+.985+.55*(c.z+.02),c.z-.045),I(y+1.060-.10*(c.z),-(c.z-.03)),I(.165-c.z,-9));c.shape(r-.0072,W,{line:.0030});c.shape(r,R,{line:.0030});c.shape(I(Math.abs(y+1.052-.30*(c.z-.06))-.0052,.055-c.z,c.z-.150),W,{line:.0026});c.shape(y+1.092,W,{line:.0032})}}
 if(kpf(c))eyes(c,{frame:.0048,inset:0,col:'#e6eaeew',shade:'#a9b8c8w'})}}};
