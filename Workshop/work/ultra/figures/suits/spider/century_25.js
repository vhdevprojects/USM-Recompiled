// 25th Century suit (Spider-Man 2, 2023, official art): glowing cyan lenses in silver rims behind glass, chin guard, round collar light, light lines with a small diamond, wine red trousers. Sources: refs/A.json
module.exports={material:'leather',tone:false,web:{kind:'flat'},partTone:{on:true,value:.95,saturation:.8},lens:{rim:.0030,depth:.0016,curve:.45,kind:'glow',glow:.75},
paint:(T,old)=>{const{I,U,F,ink,ss,px,um,V,poly}=T,{recol,kpf,LA,AA,ring,rep,face,vs,both,lens}=require('./_a.js')(T),C='#6fe8f0w',CD='#0f5a66',G='#8d929b',GL='#c9ced6',GK='#4b4f58',R='#b01c33',RL='#d8405a',W='#4a1826i',K='#1c1d22';
const glow=(c,e)=>{c.shape(e-.0050,'#0c1013');c.shape(e-.0026,CD);c.shape(e,C);c.shape(e+.0024,'#dffcffw')};
const pl=poly('M0 47.6L9.0 48L16.4 45.2L15.6 35.0L13.4 29.6L7.0 27.0L0 25.4'),br=V.shape({sym:true,scale:.01,res:900,fill:['M1.4 44.6L8.6 45.8L15.0 43.6L14.2 38.6L8.2 36.0L4.4 37.6L2.6 41.0Z']}),un=V.shape({sym:true,scale:.01,res:900,fill:['M4.6 35.0L8.6 34.0L13.6 36.2L12.2 31.0L7.2 28.6L4.2 30.4Z']});
const li=vs({fillM:['M0 39.6L1.15 37.8L0 35.4'],stroke:[['M1.6 41.6L4.2 38.0L8.0 36.2L13.2 38.2',[.42]],['M1.4 34.6L3.6 36.4L5.8 34.6',[.36]],['M1.6 33.0L3.4 30.6L3.2 27.0',[.42]],['M5.0 33.6L8.8 32.6L12.8 34.4',[.36]]]}),rd=vs({stroke:[['M2.6 35.6L3.6 34.2L3.0 32.4',[.4]],['M2.4 40.2L3.6 38.2',[.4]]]});
const au=V.shape({sym:true,fill:[V.smooth('M.0230 .6330L.038 .6150L.060 .6080L.083 .6160L.098 .6380L.1030 .6760L.090 .6830L.067 .6740L.042 .6560Z',[0,5])]});
const ri=V.shape({sym:true,fill:[V.smooth('M.0110 .6310L.030 .6050L.060 .5960L.091 .6050L.110 .6330L.1160 .6880L.095 .6970L.065 .6890L.031 .6660Z',[0,5])]});
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;
 if(!kpf(c))recol(c,{'104,62,58':'#4a1826','#c41f2b':R,'#2c1614':'#1d0910','#f0626a':RL,'66,69,80':K+'i'},()=>old.paint(c));
 if(z==='arm'&&ax<.60&&ax>.17){const a=c.arm*.045;c.fill('#a11a30i');ink(c,'#2c060d');c.drawWeb(-1,{w:.0022,color:'#3a0811',arm:8,armRing:.052});if(c.x<0||ax>.50){const g=I(.455-ax,Math.abs(a)-.2);if(ax>.455){c.shape(-1,'#26272d');c.line(rep(ax,.0145),.0034,'#5a5e69');glow(c,I(Math.abs(a+.034)-.0050,ring(ax,.53,.050)))}}}
 if(z==='torso'){const u=f?c.cu:c.bu;if(f){const d=pl(px(c),y);c.shape(d,G,{line:.0058});if(d<0){c.sheen([-.3,.7,.6],.80,GL);const b=br(px(c),y),n=un(px(c),y);for(const e of[b,n]){c.shape(e,'#a3a8b1',{line:.0036});c.shape(I(e+.004,-(e===b?br(px(c),y+.006):un(px(c),y+.006))-.004),GL)}}
   c.shape(rd(u,y)-.0014,K);c.shape(rd(u,y),RL);const e=both(c,li);glow(c,e);
   const r=Math.hypot(u,(y-.440)*.95)+.004;c.shape(r-.0275,K,{line:.003});c.shape(r-.0245,GK);glow(c,r-.0185);c.shape(r-.0125,'#8ea6b0');c.shape(I(r-.0125,-(Math.hypot(u+.004,y-.436)-.0125)),'#e4f4f8w')}
  // belt with cyan buckle
  const b=ring(y,.075,.024);c.shape(b,K,{line:.004});c.line(I(rep(y,.0105),b+.003),.0026,'#5a5e69');if(f){c.shape(I(Math.abs(u)-.040,ring(y,.075,.021)),GK,{line:.004});glow(c,I(Math.abs(u)-.022,ring(y,.075,.0095)));glow(c,Math.hypot(Math.abs(u)-.060,y-.075)-.0045)}}
 if(kpf(c)){const u=c.z>0?Math.abs(c.fu):.2,k=.565-y+.05*Math.max(0,.07-u);
  // grey upper mask and red lower face, seen through the glass; black seal around the face and chin guard
  c.fill(c.z>.09?'#7e858f':'#565b65');if(c.z>.095){const m=y-.634+.85*Math.max(0,u-.012)-.0;c.shape(I(m,-(.0-u)*0-1),'#b3202f');c.shape(I(m,u-.105),'#b3202f');c.drawWeb(I(m,u-.105),{w:.0018,color:'#4a0b13',head:16,headRing:.03});c.line(I(Math.abs(m),u-.105),.0030,'#2b2e35');
   for(const q of[.020,.052])c.line(I(Math.abs(u-q-.22*Math.max(0,y-.70)),.688-y),.0024,'#4a4f59')}
  const s=I(Math.abs(c.z-.098-.03*Math.max(0,.62-y)*4)-.012,y-.79);c.shape(s,'#17181c');c.line(Math.abs(s+.003),.0018,'#5d626c');c.shape(I(y-.565,.485-y,c.z<.095?-1:1),'#17181c');
  if(c.z>.095){const j=U(I(y-.553+.30*Math.max(0,u-.030)*0,-(u-.110)*0-1),I(u-.12,y-.553));if(c.z>.02){c.shape(I(j,.50-y),'#1b1c21');c.line(Math.abs(y-.553-.018*ss((.036-u)/.012)),.0050,'#0b0b0d');c.shape(I(ring(y,.543+.018*ss((.036-u)/.012),.0055),u-.105),'#8d929b');c.line(I(Math.abs(u-.036-.3*(.54-y)),y-.545,.50-y),.0026,'#6a6f79')}}
  const ear=Math.hypot(c.z-.093,(y-.640)*.8)-.030;if(ax>.075){c.shape(ear,'#17181c',{line:.003});c.shape(ear+.011,GK);glow(c,ear+.022)}
  if(face(c)&&y>.53){const e=au(c.fu,y),r=ri(c.fu,y);lens(c,e,r);c.shape(r-.0022,'#33373f');c.shape(r,'#a9afb8');c.shape(I(r+.002,-(ri(u+.001,y+.005)+.002)),'#e2e6ebw');c.shape(e-.0022,'#1c5560');c.mix('#5fe3ee',0);c.shape(e,'#86f0f6w');c.shape(e+.0070,'#c2fbfdw');c.shape(I(e,-au(u+.002,y+.010)),'#43c3d2w')}
  // glass: two hard highlights over everything
  if(c.z>.095){c.shape(I(Math.hypot((c.fu+.045)/.030,(y-.752)/.013)*.013-.013),'#ffffffw');c.shape(I(Math.abs(c.fu+.100+.35*(y-.62))-.0032,ring(y,.655,.032)),'#dff3f8w')}}}}};
