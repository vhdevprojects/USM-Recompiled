// Apunkalyptic suit (Spider-Man 2, 2023, official art): six pale glowing lenses, black leather sleeves and belt, charcoal trousers, grey-black boots. Jacket and hair are extra parts with their own picture. Sources: refs/A.json
module.exports={tone:false,web:{kind:'slight',width:.0021,color:'#24070a'},partTone:{on:true,value:1,saturation:1},partScale:4,parts:require('./_apunk_parts.js'),lens:{rim:.0026,depth:-.0,curve:.7,kind:'glow',glow:.3},
paint:(T,old)=>{const{I,U,F,ink,ss,px,um,V}=T,{recol,kpf,LA,AA,ring,rep,face,vs,lens}=require('./_a.js')(T),R='#b3222a',LE='#26262bi',Y='#fbdc8cw',YD='#d99f45w',K='#0e0d0f';
const au=V.shape({sym:true,fill:[V.smooth('M.0300 .6370L.040 .6180L.060 .6080L.083 .6120L.099 .6300L.1060 .6600L.096 .6740L.074 .6740L.049 .6590Z',[0,5])]});
return c=>{const z=c.zone,ax=c.ax,y=c.y;
 if(kpf(c)){const k=c.z>0,u=k?Math.abs(c.fu):.2;c.fill(R);ink(c,'#3a090d');c.drawWeb(-1,{w:.0021,color:'#24070a',head:16,headRing:.043});
  // dark V at the hair line under the hair part
  const v=k?.742+1.05*u-y:Math.abs(c.bu)-.040;c.shape(k?I(v,u-.060):I(v,.60-y),'#17120f');c.line(I(Math.abs(k?v:v),k?u-.060:.60-y),.0030,'#3b2a20');
  if(face(c)){const e1=au(c.fu,y),e2=9,e3=Math.hypot(u-.1120,y-.6060)-.0052,e=Math.min(e1,e2,e3),r=Math.min(e1-.0068,e2-.0046,e3-.0030);lens(c,e,r);c.shape(r-.0014,'#5c1015');c.shape(r,K);c.line(I(Math.abs(e1-.0044),rep(Math.atan2(y-.64,u-.068),.16)*.04-.0020),.0014,'#5a4d42');c.shape(e,YD);c.shape(e+.0024,Y);c.shape(Math.min(e1+.0110,e2+.0050),'#fff3c8w')}return}
 recol(c,{/* bare skin in the tone of the skin below the tears */'234,180,150':[212,148,116,.66],'112,72,46':LE,'#3a2114':'#0c0c0e','58,60,68':'#33353ci','92,60,40':'#3a3c43i','#6e4a32':'#5d616b','#5a463a':'#33353c','#241a16':'#141417','#c89a3':'#c9a45a'},()=>old.paint(c));
 // the upper leg ends of the old body emblem would look out between shirt and collar
 if(z==='torso'&&c.z>0){const d=I(.450-y,Math.abs(c.cu)-.075);if(d<.002){c.shape(d,R);c.drawWeb(d,{w:.0021,color:'#24070a'})}}
 if(z==='arm'&&ax<.46){c.sheen([.3,.75,.5],.88,'#565761');if(c.x>0){}for(const q of[.405,.440])c.shape(I(ring(ax,q,.0075),Math.abs(c.arm*.045+.01)-.12),'#4b4d56',{line:.0032})}
 if(z==='leg'&&y<-.80&&c.z>.02)c.shape(I(y+1.03-.20*Math.max(0,c.z-.10),.085-c.z),'#6b707b',{line:.0042})}}};
