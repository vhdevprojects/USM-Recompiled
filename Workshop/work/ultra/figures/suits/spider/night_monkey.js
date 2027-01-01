// Stealth Suit "Night Monkey" (Spider-Man: Far From Home, 2019): two small white mesh lenses at the bottom of a raised goggle frame (own part). Source: refs/B.json
module.exports={oldEyes:false,material:'cloth',web:{kind:'flat'},tone:false,
// goggles, clip and straps are real parts (night_monkey.parts/build.js): plastic and rubber without weave, only the belt buckle is metal
parts:(im,hard)=>{const d=im.data;for(let i=0;i<d.length;i+=4)if(d[i+3]>150)hard((i>>2)%im.w,(i>>2)/im.w|0,'metal');else if(d[i+3]>=104)hard((i>>2)%im.w,(i>>2)/im.w|0,'smooth')},colors:{'#e2ad86':'#d49474',/* bare fingers like the skin below the tears */'#43464e':'#303136','#4c515c':'#3f3f41','#353941':'#26272b','#4d515b':'#37383d','#5b616c':'#2e2f33'},lens:{rim:.0032,depth:.0030,curve:.2,kind:'mesh'},
paint:(T,old)=>{const{V,U,I,F,ink,um}=T,K='#43464ei',P='#4c515c',D='#2b2e35',G='#17181c',L='#77787b';
 const fr=V.shape({sym:true,fill:['M-.002 .622L-.002 .650'+'L.006 .650L-.002 .650Z',V.smooth('M-.004 .648L.018 .655L.040 .671L.072 .688L.098 .700L.1240 .722L.1285 .690L.123 .656L.108 .626L.086 .606L.058 .597L.034 .603L.016 .620L-.004 .628Z',[0,5,13])]}),
  le=V.shape({sym:true,fill:[V.smooth('M.0275 .632L.044 .621L.064 .619L.082 .629L.094 .648L.0985 .672L.078 .666L.052 .653Z',[0,5])]});
 return c=>{const z=c.zone,y=c.y,f=c.z>0;c.own=true;if(z!=='head'&&!c.eye){old.paint(c);if(z==='torso'&&f){const e=Math.hypot(c.cu-.052,(y-.398)*1.1)-.0135;c.shape(e,'#3a3e47',{line:.0032,lineColor:L})}return}
  c.fill('#303034');ink(c);const pad=(d,col=P)=>c.shape(d,col,{line:.0042}),nt=(d,w=.0026)=>c.line(d,w,L),q=Math.abs(f?c.fu:c.bu);
  /* glass and frame are real parts (night_monkey.parts/build.js): below them only plain mask cloth */}}};
