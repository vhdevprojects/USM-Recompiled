// Fear Itself suit (game render 2018 after the 2011 comic): dark glass with glowing cyan web, hexagon cloth on flanks and legs, bronze gauntlets with gems. Sources: refs/A.json
module.exports={tone:false,sheen:1,web:{kind:'flat'},sign:{raise:.8},lens:{rim:.0016,depth:.0016,curve:.4,kind:'curved'},
paint:T=>{const{I,U,F,ink,ss,px,um,V,poly}=T,{webnet,kpf,LA,AA,ring,rep,face,vs,both,lens}=require('./_a.js')(T),K='#0f3440',H='#22222bi',C='#a9f6ffw',C2='#2fb7cfs',BR='#8c7c62s',BD='#4b3f30',BL='#c9b993s';
const sp=vs({fillM:['M0 41.6L.8 41.0L1.0 39.8L.6 39.2L1.0 38.0L.9 36.2L0 34.0'],stroke:[['M.6 40.2L2.6 41.4L3.0 43.6',[.55,.6,.1]],['M.8 39.4L3.4 40.2L5.0 42.2',[.55,.6,.1]],['M.8 38.6L3.6 37.8L4.6 35.0',[.55,.6,.1]],['M.7 38.0L2.2 36.4L2.4 32.6',[.55,.6,.1]]]});
const spb=vs({fillM:['M0 36.2L.5 35.7L.6 34.8L.5 34L0 32.6'],stroke:[['M.3 35.2L1.4 36.2L1.3 36.9',[.3,.3,.05]],['M.4 34.8L1.7 34.8',[.3,.05]],['M.4 34.3L1.3 33.4L1.1 32.4',[.3,.3,.05]]]});
const pan=poly('M0 70L30 70L30 47.2L17.4 46.2L14.0 41.6L11.6 36L9.8 27L9.4 18.6L10.0 14.0L30 14.0L30 7.6L10 6.6L0 5.2'),bk=poly('M0 70L30 70L30 45L16.4 43.6L13.0 36L10.8 26L10.0 17L10.4 14L30 14L30 7.6L0 7.0');
const au=V.shape({sym:true,fill:[V.smooth('M.0170 .634L.031 .619L.056 .612L.081 .618L.099 .636L.106 .660L.106 .684L.090 .672L.064 .657L.038 .645Z',[0,6])]});
const br=V.shape({sym:true,fill:[V.smooth('M.0100 .6330L.024 .6120L.054 .6040L.086 .6100L.107 .6330L.1145 .6600L.1190 .7060L.0980 .6880L.0660 .6680L.0340 .6560Z',[0,6])]});
return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;c.fill(H);let d=9,g=9;const hex=(u,v)=>{const s=.0125,a=u/s,b=v/s,q=Math.min(rep(a+b,1),rep(a-b,1))*s;c.line(q,.0022,'#4a4b59')};
 if(kpf(c))d=-1;else if(z==='torso')d=f?pan(px(c),y):bk(px(c),y);
 else if(z==='arm')d=U(I(Math.abs(c.arm*.045)-.040,ax-.50),.66-ax);else if(z[0]==='f')d=-1;else if(z==='leg')d=y+.60-.045*Math.abs(Math.sin(LA(c)))+.02*Math.cos(LA(c));
 if(d>0){if(z==='torso')hex(f?c.cu:c.bu,y);else if(z==='arm')hex(c.arm*.045,ax);else hex(LA(c)*.066,y);ink(c,'#0a0a0e')}
 c.shape(d,K);if(d<0){c.sheen([.55,.45,.6],.86,'#1f7f8c');c.sheen([-.8,.1,.4],.90,'#176070');ink(c,'#061318')}
 const wb={head:16,headRing:.049,torso:22,torsoRing:.054,arm:8,armRing:.060,leg:8,legRing:.082};
 if(z[0]!=='f'){const go=()=>{c.drawWeb(d,{color:C2,w:.0058,...wb});c.drawWeb(d,{color:C,w:.0022,...wb})};z==='torso'||z==='arm'&&ax<.45?webnet(c,{n:24,ring:.056},go):go()}else{const n=F.near(ax,y,c.z)[1];c.line(rep(n,.026),.0040,C2);c.line(rep(n,.026),.0016,C)}
 // bright contours
 const li=(q,w=.0034)=>{c.line(q,w+.0030,C2);c.line(q,w,C)};
 if(z[0]!=='f')li(Math.abs(d));
 if(z==='torso'&&d>0){const u=um(c);for(const q of[.345,.275,.205])li(I(Math.abs(y-q-.05*(u-.12)),I(.085-u,u-.215)),.0026)}
 if(z==='leg'){const b=LA(c)*.066;if(y>-.60){li(I(Math.abs(b-.118+.012*Math.sin(y*9)),y-.075),.0032);li(I(Math.abs(b+.035+.10*ss((y+.33)/.30)*.35),I(y-.02,-.36-y)),.0030)}}
 if(z==='torso'&&f)li(I(Math.abs(y-.012-.10*Math.max(0,px(c)-.02)),px(c)-.075),.0030);
 // gauntlet: plates, gem, three blades on the outer side
 if(z==='arm'){const a=c.arm*.045,e=ring(ax,.575,.092+.012*Math.cos(c.arm));c.shape(e-.003,'#120e0a');c.shape(e,BR,{line:.004});if(e<0){c.sheen([.4,.6,.6],.82,BL);
   c.shape(I(ring(ax,.555,.052),Math.abs(a+.050)-.017+.10*Math.abs(ax-.555)),BD,{line:.003});c.line(I(Math.abs(Math.abs(a-.004)-.030-.10*Math.abs(ax-.54)),ring(ax,.575,.080)),.0036,BD);c.line(ring(ax,.655,.001),.0034,BD);c.line(ring(ax,.497,.001),.0034,BD);
   for(const q of[-.022,0,.022])c.shape(I(Math.abs(a+.050-q*.0)-.004,ring(ax,.555+q,.007)),BL);
   for(const[p,q,r]of[[.535,.018,.0185],[.625,.012,.0095]]){const D=Math.hypot(ax-p,a-q);c.shape(D-r-.0055,BD,{line:.0026});c.line(Math.abs(D-r-.0028),.0018,BL);c.shape(D-r,'#7ee3ef');c.shape(D-r*.78,'#fbffffw')}}}
 if(z==='torso'){const u=f?c.cu:c.bu;if(f){const e=both(c,sp);c.mix('#2fc4d8',.75*ss((.014-e)/.012));c.shape(e-.0022,C);c.shape(e,'#0a1216')}else{const q=y-.345,R=Math.hypot(u,q),a=Math.atan2(q,u);
   c.shape(R-.050,'#07141a');const cg=Math.abs(R-.040-.0045*(ss((Math.cos(a*12)+.35)/.5)));li(cg,.0030);li(Math.abs(R-.024),.0022);c.line(I(rep(a,Math.PI/4)*R,I(.024-R,R-.034)),.0026,C);const e=spb(u,y);c.shape(e,C)}}
 if(kpf(c)&&face(c)){const e=au(c.fu,y),b=br(c.fu,y),u=Math.abs(c.fu);lens(c,e,b);c.shape(b,'#0a0d12',{line:.002,lineColor:'#0a0d12'});c.shape(e,'#f6eeeew');c.shape(I(e,-(au(u+.003,y+.013))),'#cfc4c8w')}}}};
