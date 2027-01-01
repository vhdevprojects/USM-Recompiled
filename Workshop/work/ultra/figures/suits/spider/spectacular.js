// The Spectacular Spider-Man (2008): large wide almond lens, pale cream, flat black rim, wide at the outer upper side, with a small wing point; small ring between the eyes where the web begins (it is in the series: refs/pics/C/spider_spectacular_4.jpg, spider_spectacular_black_2.jpg). Flat calm cloth. Sources: refs/C.json
const F=require('../../suitart/kernel/basefigure_spider.js');
// place on a smooth head: the eye piece of the mesh has small steep walls, where the plain face coordinate jumps (light slit at the lower inner corner)
const ss=t=>{t=Math.max(0,Math.min(1,t));return t*t*(3-2*t)};
const calm=c=>{let x=c.x,y=c.y,z=c.z;const cy=y-.655,cz=z-.05,r=Math.hypot(x,cy,cz)||1e-9,X=x*x/r/r,Y=cy/r,Z=cz/r,k=ss((Z-.3)/.3)*ss((Y+.6)/.2)*ss((.8-Y)/.25);if(k>0){const R=.108545+.057412*Z+Y*(.007327+.012025*Z+Y*(.012506+.04015*Z+Y*(.006055-.03632*Z-.011397*Y)))+X*(-.048563-.013463*Z+Y*(.007559+.001567*Z+.006562*Y)+.016801*X),q=1+k*(R/r-1);x*=q;y=.655+cy*q;z=.05+cz*q}return[F.face(x,z),y]};
module.exports={oldEyes:false,material:'skin',web:{kind:'flat'},lens:{rim:0,depth:0,curve:0,kind:'flat'},
paint:(T,old)=>{const S=d=>T.V.shape({sym:true,scale:.01,res:1200,fill:[d]});
 const fr=S('M1.0 63.6C2.6 66.6 4.6 68.9 7.0 69.6C8.5 70.0 9.8 70.0 11.3 70.9C11.6 67.6 11.3 64.4 10.0 62.1C8.6 59.8 6.2 59.1 4.0 60.0C2.6 60.7 1.5 62.2 1.0 63.6Z'),
  gl=S('M1.9 63.6C3.4 66.2 5.2 67.8 7.2 67.9C9.0 68.0 9.9 66.6 9.7 64.9C9.5 62.9 7.8 61.2 5.8 61.2C4.2 61.3 2.8 62.4 1.9 63.6Z');
 // back: round body with four short bent legs on each side (refs/pics/C/spider_spectacular_1.jpg)
 const rear=T.V.shape({sym:true,scale:.01,res:900,pad:.02,at:[0,.330],fillM:['M0 5.8C3.6 5.8 7.0 3.6 7.0 0C7.0 -3.7 3.6 -6.0 0 -6.0'],
  stroke:[['M4.2 4.2L6.6 6.0L6.2 8.2',[1.3,1.2,.7]],['M5.8 2.6L9.2 3.6L9.6 6.2',[1.3,1.2,.7]],['M6.0 -2.4L9.4 -3.2L9.8 -5.8',[1.3,1.2,.7]],['M4.4 -4.2L6.8 -6.2L6.4 -8.4',[1.3,1.2,.7]]]});
 return c=>{const back=c.zone==='torso'&&c.z<=0;let hide=back&&c.y>.22&&c.y<.45&&Math.abs(c.bu)<.12;const sh=c.shape;
  // the old lens and its frame are left out, the web, the red and the ring stay
  if(hide)c.shape=()=>{};else if(c.zone==='head'||c.eye)c.shape=(d,k)=>{if(k!==T.INK&&!/^#(d6d5b6|a3a28c)/.test(k))sh.call(c,d,k)};old.paint(c);delete c.shape;if(c.shape!==sh)c.shape=sh;
  if(hide){const e=rear(c.bu,c.y);c.shape(e-.0030,'#0b0b0e');c.shape(e,'#e52a22')}
  const y=c.y;if((c.zone==='head'||c.eye)&&y>.56&&!(c.z<.07&&c.ax<.05)){
   const[u,v]=calm(c),r=fr(u,v),e=gl(u,v);if(r<.02){c.own=true;c.shape(r,'#08080a');c.shape(e,'#dedcc6w');c.shape(Math.max(e,.0008-gl(Math.abs(u)+.0105,v+.0060)),'#b1aa9ew');T.lensAt(c,e,r)}}}}};
