// Spider-Man Noir (Spider-Man: Into the Spider-Verse, 2018): pure black, grey and white, two big round white goggles in a raised dark frame, grey web on the lower mask. Source: refs/B.json
// glass of the goggles carries this mark in the relief channel
const GL=(i,d)=>d[i+3]>=119&&d[i+3]<=125;
module.exports={oldEyes:false,web:{kind:'flat',width:.0018,color:'#6d6d70',loose:1.3},part:'cloth',tone:false,partTone:{on:true,value:1,saturation:1},lens:{rim:.0030,depth:.0010,curve:.45,kind:'curved'},
// buttons and buckle of coat and belt are metal
parts:(im,hard)=>{const d=im.data,W=im.w,H=im.h,m=new Uint8Array(W*H),big=W*H*.0012;for(let p=0,i=0;p<W*H;p++,i+=4){const a=Math.max(d[i],d[i+1],d[i+2]),b=Math.min(d[i],d[i+1],d[i+2]);m[p]=GL(i,d)?0:a>122&&a-b<46?1:0}
 // only small bright islands are metal; the scarf is one large island and stays cloth
 for(let p=0;p<W*H;p++)if(m[p]===1){const q=[p];m[p]=2;for(let k=0;k<q.length;k++){const x=q[k]%W,y=q[k]/W|0;for(const[u,v]of[[x-1,y],[x+1,y],[x,y-1],[x,y+1]])if(u>=0&&v>=0&&u<W&&v<H&&m[v*W+u]===1){m[v*W+u]=2;q.push(v*W+u)}}const t=q.length>big||q.length<6?0:3;if(q.length>40&&process.env.SHOWISLES)console.log('island',q.length,q[0]%W,q[0]/W|0,t);for(const k of q)m[k]=t}
 for(let p=0,i=0;p<W*H;p++,i+=4)if(m[p]===3)hard(p%W,p/W|0,'metal');else if(GL(i,d))hard(p%W,p/W|0,'smooth');else{const v=(d[i]+d[i+1]+d[i+2])/3,w=v>100?100+(v-100)*.25:v,g=w*Math.min(1.1,.55+.45*w/100);d[i]=g*.70;d[i+1]=g*.75;d[i+2]=g*.86}},
paint:(T)=>{const{V,U,I,F,ink,um}=T,INK='#060607';
 const X=.0500,Y=.6440;
 return c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0,ring=(v,q,w)=>Math.abs(v-q)-w;c.own=true;c.fill('#2e2e30i');ink(c,INK);
  if(z==='torso'){c.fill('#48484a');ink(c,INK);for(let k=0;k<9;k++)c.line(I(ring(c.pu,k*.018,0),y-.47),.0018,'#1f1f21')}
  if(z==='arm'&&ax>.60||z[0]==='f'){c.fill('#1c1c1ei');c.line(ring(ax,.715,0),.0034,INK);if(z==='arm')for(const q of[-.018,0,.018])c.line(I(Math.abs(c.arm*.045-q),I(.722-ax,ax-.775)),.0028,'#4b4b4e')}
  if(z==='leg'&&y<-.62){c.fill('#1c1c1ei');c.line(ring(y,-.62,0),.006,INK);if(f)for(let i=0;i<9;i++)c.line(I(ring(y,-.67-i*.034,0),Math.abs(F.legA(ax,y,c.z)-1.5)*.066-.018),.0030,'#58585b')}
  if(z==='head'||c.eye){c.fill('#39393b');ink(c,INK);const u=Math.abs(c.fu);
   if(f&&y<.62&&y>.52)c.drawWeb(y-.612,{w:.0018,color:'#6d6d70'});
   /* glass, rings and strap are real parts (noir.parts/build.js): below them only plain mask cloth */}}}};
