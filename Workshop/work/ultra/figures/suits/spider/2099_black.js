// Spider-Man 2099 (1992 design, game renders 2018 and 2023): skull spider with four fangs, open slits in a red marking, no back sign. Sources: refs/A.json
module.exports={tone:false,sheen:.55,web:{kind:'flat'},sign:{raise:.8},lens:{rim:.0012,depth:.0004,curve:0,kind:'flat'},
paint:T=>{const{I,U,F,ink,ss,px,um,V,poly}=T,{kpf,LA,AA,ring,face,vs,as,cells,both,lens}=require('./_a.js')(T),B='#2b3d96i',D='#1b2866',TE='#17507e',TL='#58b4d8',P='#6a5bb0',R='#e2322es',R2='#ff6a55';
const E=vs({fillM:['M0 45.6L2.4 45.4L3.5 43.6L3.0 40.6L1.1 38.2L1.5 36.8L2.7 35.4L2.1 33.8L2.9 32.2L1.7 30.6L.9 31.4L0 31.6','M1.6 31.8L3.7 30.2L4.4 28.4L3.8 28.0L3.5 24.0L2.4 10.0L1.4 23.0L1.9 28.2L.9 31.0'],cut:['M0 35.6L.95 34.1L.5 33.2L-.5 33.2L-.95 34.1Z'],
 stroke:[['M1.0 38.0L4.0 39.6L9.8 40.0L9.0 45.2L4.8 43.8L3.8 41.6',[1.5,1.7,1.4,1.3,1.2,1.0]],['M9.4 42.8L5.0 41.8',[1.0,.9]],['M1.9 34.0L6.6 33.0L5.9 30.4L5.7 24.6L6.0 19.6L4.9 14L3.0 4.2',[1.7,1.9,1.7,1.4,1.9,1.5,.1]],['M5.9 25.6L4.9 23.2L5.4 27.6',[.7,.2]]]});
const M=V.shape({sym:true,fill:['M.0130 .6440L.0420 .6640L.0740 .6980L.0830 .7130L.0800 .7280L.0910 .7180L.1060 .7520L.1130 .7360L.1240 .7300L.1300 .6900L.1240 .6520L.1130 .6180L.1090 .5930L.0990 .6000L.0880 .5800L.0800 .5930L.0400 .5960L.0230 .5330L.0145 .6260Z'],
 cut:['M.0175 .6430L.0470 .6570L.0900 .6740L.0890 .6540L.0780 .6330L.0470 .6320L.0230 .6380Z','M.1140 .7220L.1240 .7200L.1255 .7080L.1160 .7080Z','M.1130 .6700L.1240 .6740L.1220 .6600L.1110 .6560Z']});
const S=vs({fill:['M5.2 47.0L7.0 48.6L12 49.4L16 54L20 60L30 60L30 44.6L16.8 45.2L14.6 47.0L10.6 47.0Z']});
const PT=vs({fill:['M10.8 46.4L14.8 46.4L30 44.6L30 40.0L15.0 39.0L12.4 42.6Z']}),V0=V.shape({sym:true,fill:['M.0150 .6440L.0470 .6590L.0920 .6770L.0910 .6530L.0790 .6310L.0470 .6300L.0220 .6370Z']});
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(B);ink(c,'#0a0f2e');const closeup=c=>{const e=cells(c.x,c.y,c.z,.026);c.shape(e-.0011,TL)};
 const te=(d)=>{c.shape(d,TE);if(d<-.003)closeup(c);c.line(d,.0026,P)};
 if(z==='torso'){const u=um(c);c.line(I(Math.abs(u-.150-.05*Math.sin((y-.05)*7)),y-.36),.0026,P);if(!f)c.line(I(Math.abs(Math.abs(c.bu)-.06-.10*(y-.2)*(y-.2)),y-.44),.0026,D);
  if(f)te(I(PT(px(c),y),-S(px(c),y)));const d=f||y>.47?S(px(c),y):I(.474-y,.125-ax);c.shape(d,R,{line:.0042});const e=both(c,E);if(f){c.shape(e,R);c.line(I(Math.abs(c.cu),ring(y,.42,.034)),.0022,'#8f1a1a')}}
 if(z==='arm'){const a=c.arm*.045,s=Math.abs(a+.004);te(I(ring(a,.052,.021),ax-.36+.3*Math.abs(a-.05)));te(I(ring(a,.040,.012),I(.46-ax,ax-.62)));
  const u=((ax-.43)*9)%1,w=.046*(1-ss((ax-.19)/.16))+.013+(ax>.43&&ax<.66?.012*Math.max(0,1-(u<0?u+1:u)*1.6):0);const d=I(s-w,ax-.745+1.6*s);c.shape(d,R,{line:.0042});
  for(const q of[-.070,.085])c.line(I(Math.abs(a-q-.006*Math.sin(ax*22)),I(.24-ax,ax-.68)),.0022,P)}
 if(z==='leg'){const b=LA(c)*.066;te(I(Math.abs(b-.01)-.030*Math.sin(Math.PI*Math.max(0,Math.min(1,(-y-.20)/.36))),I(y+.20,-.56-y)));for(const q of[-.045,.085])c.line(I(Math.abs(b-q-.014*Math.sin(y*11)),-1.0-y),.0026,P);c.shape(y+1.094,'#b9242a',{line:.003})}
 if(kpf(c)){c.fill('#2b3d96');ink(c,'#0a0f2e')}
 if(kpf(c)&&face(c)){const e=M(c.fu,y);c.shape(e-.0028,'#0a0f2e');c.shape(e,R);c.shape(I(e+.0035,-(M(Math.abs(c.fu)+.002,y+.004)+.0035)),R2);const s=I(-e,V0(c.fu,y));lens(c,s,s-.004)}
};},
};
