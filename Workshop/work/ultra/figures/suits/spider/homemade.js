// Homemade Suit (Homecoming, 2017): two round tube goggles with shutter blades, washed blue, fingerless gloves, web shooters. Sources: refs/A.json
module.exports={tone:false,/* bare skin in the tone of the skin below the tears */colors:{'#dba482':'#d49474'},web:{kind:'flat'},lens:{rim:.0042,depth:.0034,curve:.25,kind:'flat',glow:.25},partScale:2,oldEyes:false,
// the spider is hand printed: sharp but ragged edge, thin dry spots inside
// goggles (all rows below the vest, hood and cuff, see homemade.parts/parts.json) are hard and smooth and keep their colours
parts:(im,hard)=>{const{w,h,data:D}=im,G0=Math.round(h*require('./homemade.parts/parts.json').rows.cuff[1]),n=(x,y)=>{const f=(a,b)=>{const q=Math.sin(a*127.1+b*311.7)*43758.5453;return q-Math.floor(q)},X=Math.floor(x),Y=Math.floor(y),u=x-X,v=y-Y,s=u*u*(3-2*u),t=v*v*(3-2*v);return(f(X,Y)*(1-s)+f(X+1,Y)*s)*(1-t)+(f(X,Y+1)*(1-s)+f(X+1,Y+1)*s)*t};for(let i=0;i<w*h;i++){const k=i*4,x=i%w,y=i/w|0;if(y>=G0){hard(x,y,'smooth');continue}const r=D[k],g=D[k+1],b=D[k+2];if(r>105||Math.max(g,b)>70)continue;const e=58+34*(n(x/5,y/5)-.5)+22*(n(x/13,y/13)-.5),a=Math.max(0,Math.min(1,(e-r)/9+.5)),dry=n(x/3,y/9)>.86?1.7:1;D[k]=(22*dry)*a+Math.max(r,104)*(1-a);D[k+1]=(20*dry)*a+Math.max(g,20)*(1-a);D[k+2]=(24*dry)*a+Math.max(b,24)*(1-a)}},
paint:T=>{const{I,U,F,ink,INK}=T,{kpf,LA,AA,VB,ring,rep,FI,face,lens}=require('./_a.js')(T),R='#c22c30i',B=[116,134,154,.30],B2='#46586ei',K='#2a2b31i',S='#a4abb4',SK='#dba482',N='#16171b';
return c=>{const z=c.zone,ax=c.ax,y=c.y;c.fill(B);ink(c,'#2b3947i');
 if(kpf(c)){c.fill('#c22c30');ink(c,'#3a0a0c');
  /* rings, glass and lugs are real parts (homemade.parts/build.js): below them only plain mask cloth */}
 if(z==='torso'){c.line(Math.abs(y-.06),.004,B2)}
 if(z==='arm'){const g=.672-ax;for(const q of[.24,.31,.43,.47])c.line(I(Math.abs(ax-q-.012*Math.sin(c.arm*1.6+q*40)),Math.abs(Math.sin(c.arm*1.1+q*50))*.05-.030),.0036,B2);
  c.shape(ring(ax,.566,.010),B2,{line:.003});c.shape(g,K,{line:.004});
  // web shooter: plates, clasp and red parts on the inner side
  const s=c.arm*.045,w=ring(ax,.625,.040);c.shape(w,S,{line:.0050});if(w<0){c.shape(ring(ax,.598,.0035),'#4a4e57');c.shape(ring(ax,.652,.0035),'#4a4e57');c.line(I(rep(s+.004,.0205),ring(ax,.625,.021)),.0026,'#33363d');c.shape(I(rep(s,.041)-.0045,ring(ax,.625,.012)),'#a3282c',{line:.0022});c.shape(I(rep(s+.0205,.041)-.0038,ring(ax,.625,.015)),'#e3e7ec',{line:.0018})}}
 if(z[0]==='f'){const n=FI(c),t=z[6]==='0';c.fill(SK);ink(c,'#7a3f30');c.shape(n-(t?.034:.040),K,{line:.0045});if(n<(t?.03:.036))c.shape(I(ring(n,.022,.013),c.ny*.02-.004),'#a8262b',{line:.0024})}
 if(z==='leg'){for(const q of[-.12,-.30,-.42,-.55])c.line(I(Math.abs(y-q-.02*Math.sin(LA(c)*1.7+q*30)),Math.abs(Math.sin(LA(c)*.9+q*40))*.07-.036),.0040,B2);
  const k=y+.625;c.shape(k,R,{line:.0055});if(k<0){ink(c);c.line(I(rep(LA(c)*.060,.0125),y+.70),.0024,'#7c191d');c.shape(ring(y,-.655,.030),'#d2383ai',{line:.0050});c.line(I(rep(LA(c)*.060,.0125),ring(y,-.655,.028)),.0024,'#8a1e22')}
  const b=y+.955-.16*Math.max(0,c.z-.01);c.shape(b,'#a01d22i',{line:.0055});if(b<0)c.line(Math.abs(b+.022),.0024,'#5c1013');c.shape(y+1.078,'#24252b',{line:.0048})}}}};
