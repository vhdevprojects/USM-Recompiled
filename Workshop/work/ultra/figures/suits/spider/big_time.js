// Big Time Suit: neutral black, one flat green tone without a ring, straight-edged legs of even width with gaps to the body, separate heart-shaped head. Sources: refs/A.json
module.exports={tone:false,web:{kind:'flat'},sign:{raise:0},lens:{frameColor:'#08080a',scale:[1.04,1.06],frame:.0042,inset:.0012,rim:.0004,depth:.0008,curve:.3,kind:'glow',glow:.55,color:'#4fe07aw',shade:'#2fb35aw'},
paint:T=>{const{I,U,ink,px,join,eyes}=T,{vs,kpf,LA}=require('./_a.js')(T),B='#2b2e35',G='#4fe07aw',W=[1.75,1.75];
const body=y=>['M0 '+(39.8+y)+'L2.0 '+(40.9+y)+'L3.6 '+(39.6+y)+'L6.0 '+(37.4+y)+'L3.4 '+(36.6+y)+'L2.4 '+(34.6+y)+'L0 '+(33.4+y),'M0 '+(42.6+y)+'L1.3 '+(43.6+y)+'L2.2 '+(42.9+y)+'L1.5 '+(41.8+y)+'L0 '+(40.9+y)];
const fr=vs({fillM:body(0),stroke:[['M3.6 42.4L7.6 43.0L8.6 47.0L12.4 49.6',W],['M6.8 40.0L12.8 43.6L22 43.4',W],['M5.6 34.9L11.4 31.4L11.9 24.6',W],['M3.6 33.0L7.6 28.6L7.4 16.2L8.8 9.4L8.6 2.0L10.0 -6.0L11.4 -17.5',[1.75,1.75,1.75,1.75,1.75,1.9,2.0]]]});
const bk=vs({fillM:body(-4),stroke:[['M3.6 38.4L7.4 39.4L9.6 46.4',W],['M6.8 36.0L12.4 41.2L22 41.2',W],['M5.6 31.0L10.6 28.6L10.6 17.0',W],['M3.6 29.2L6.4 25.6L6.2 14.0',W]]});
return c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(B);ink(c);let d=9;
 // fine cloth structure and dark seams
 if(z!=='head'&&z[0]!=='f'){const v=Math.sin(c.y*1500)*Math.sin((c.ax+c.z)*1500);if(v>.55&&c.ls>0)c.mix('#2c2f36',.45)}
 if(z==='torso'){c.line(I(Math.abs(y-.075)-.016,9)>8?9:Math.abs(Math.abs(y-.075)-.016),.0026,'#0c0d10')}
 if(z==='torso'||z==='leg'&&y>-.4){if(c.z>0){const k=z==='leg'?1:Math.max(0,Math.min(1,(.21-y)/.17));d=fr(ax*k+px(c)*(1-k),y)}else if(y>.1)d=bk(px(c),y)}
 if(z==='arm'){const t=Math.max(0,Math.min(1,(ax-.165)/.11)),s=Math.abs(Math.abs(c.arm)-1.46+.80*t)*.045;d=U(join(c,(c.z>0?fr:bk)(ax,y),I(s-.0088,ax-.35+s*.4)),I(Math.abs(Math.abs(c.arm)-1.5)*.034-.0075,I(.52-ax,ax-.70)));
  const p=I(Math.abs(ax-.205)-.030,Math.abs(c.arm-1.5)*.045-.045);if(p<0&&d>.004){const h=Math.abs(((ax*120)%1+1)%1-.5)+Math.abs(((c.arm*5.4)%1+1)%1-.5);if(h>.62)c.fill('#34373e')}}
 if(z==='leg'){if(y<-1.02&&c.z>.05)d=U(d,I(Math.abs(ax-.205-(c.z-.05)*.05)-.012,I(.10-c.z,c.z-.20)));const a=LA(c)*.066;c.line(I(Math.abs(Math.abs(a-.10)-.030-.02*Math.sin(y*7)),y+.45,-.80-y),.0026,'#0c0d10')}
 c.shape(d-.0026,'#0a0b0d');c.shape(d,G);
 eyes(c,{frame:.004,frameCol:'#08080a',inset:.001,col:G,shade:'#2fb35aw'})}}};
