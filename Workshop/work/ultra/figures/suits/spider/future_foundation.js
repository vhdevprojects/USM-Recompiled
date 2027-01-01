// Future Foundation Suit: white, black flanks from the armpit to the hip, black lower arms and outer legs with white chevrons, slim angular spider running into the black, one glossy black glass per eye. Sources: refs/A.json
module.exports={tone:false,web:{kind:'flat'},sign:{raise:0},lens:{frame:.001,inset:.002,color:'#0b0c10',shade:'#0b0c10',rim:.0003,depth:0,curve:.8,kind:'glass'},
paint:T=>{const{I,U,ink,px,um,F,eyes,poly,ss}=T,{vs,kpf,LA}=require('./_a.js')(T),W='#d9dce2s',K='#17181ei';
const w=[1.35,1.45,1.45,1.3],sp=vs({fillM:['M0 42.0L1.5 41.6L1.9 40.0L2.5 38.6L2.4 36.8L1.5 34.8L0 32.6'],stroke:[['M1.4 40.8L4.6 43.8L4.6 46.8L8.0 48.6',w],['M1.8 39.8L8.6 41.8L15.0 45.2L20.6 42.6',w],['M2.0 38.4L8.6 36.6L13.2 40.6L17 39.4',w],['M1.8 37.0L5.6 33.4L8.0 27.6L13.6 22.4',w]]});
const fl=vs({fill:['M30 40.5L14.4 40.5L12.2 36.0L12.6 30.0L10.6 24.0L10.2 17.0L12.0 9.0L14.6 1.0L15.2 -8L30 -8Z']});
return c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(W);ink(c,'#8b91a0');let d=9;const u=um(c);
 if(z==='torso')d=fl(u,y);
 if(z==='leg'){const a=LA(c);d=I(Math.abs(a-1.05)-(.86+.12*Math.sin(y*6+1)),-9)*.066;if(y<-1.0)d=U(d,I(.118-c.z,-1.02-y+.9))}
 if(z==='arm')d=I((Math.PI-Math.abs(c.arm)-1.25-.22*Math.sin(ax*16))*.045,.19-ax);
 c.shape(d,K,{line:.003});
 if(z==='torso'){c.shape(sp(px(c),y),'#101116');for(const q of[.085,.215,.30])c.line(I(Math.abs(y-q+.42*Math.abs(u-.185)),d+.003),.0072,W)}
 if(z==='leg'){const a=LA(c);for(const q of[-.15,-.36,-.60,-.84])c.line(I(Math.abs(y-q+.075*Math.abs(a-1.05)),d+.003),.0078,W)}
 if(z==='arm')for(const q of[.30,.43,.57])c.line(I(Math.abs(ax-q-.030*(Math.PI-Math.abs(c.arm))),d+.003),.0072,W);
 if(z[0]==='f')c.shape(.052-F.near(ax,y,c.z)[1],K,{line:.003});
 // moulded seams
 if(z==='torso'&&c.z>0)c.line(I(Math.abs(y-.115-.5*Math.abs(c.pu)),Math.abs(c.pu)-.055),.0020,'#9aa0ae');
 eyes(c,{frame:.001,inset:.0,col:'#0b0c10',shade:'#0b0c10'});if(c.eye||kpf(c)&&c.z>.08){const q=F.lens(Math.abs(c.fu)+.007,y+.015)+.010,e=F.lens(c.fu,y)+.009;c.shape(I(e,-q),'#5d6a80w')}}}};
