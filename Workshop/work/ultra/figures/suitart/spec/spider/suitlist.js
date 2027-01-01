'use strict';
// The Spectacular Spider-Man (animated series, 2008), after reference pictures of the user: flat and calm, very wide thin web
// that starts at a small ring between the eyes, small cream eyes in a black pointed frame, angular chest spider whose legs
// end in double bars, round spider on the back. Painted from scratch.
const T=require('./sharedparts.js'),{V,INK,classicRed}=T,F=T.F;
const RED='#e52a22',BLUE='#3a5fb8',WEB='#3a0d0c';
const bug=o=>V.shape(Object.assign({sym:true,res:900,pad:.02},o));
const chest=bug({scale:.0128,at:[0,.400],fillM:['M0 1.7L.75 .9L.4 .15L.95 -1.2L.55 -3.1L0 -3.9'],
 stroke:[['M.3 .6L1.55 1.3',[.28,.28]],['M1.55 1.15L1.95 4.1',[.72,.72]],['M.3 .3L2.85 .85',[.28,.28]],['M2.85 .7L3.25 3.5',[.72,.72]],
  ['M.3 -.1L2.95 -.55',[.28,.28]],['M2.95 -.4L2.75 -3.2',[.72,.72]],['M.4 -.5L1.7 -1.25',[.28,.28]],['M1.7 -1.1L1.4 -4.2',[.72,.72]]]});
const rear=bug({scale:.01,at:[0,.335],fillM:['M0 5.6Q1.5 5.5 1.7 4.4Q6.4 3.2 6.6 -.9Q6.2 -5.9 0 -6.3'],
 stroke:[['M2.6 3.8L4.4 6.0L5.2 8.0',[.75,.7,.45]],['M4.8 2.6L7.6 4.4L9.0 6.0',[.75,.7,.45]],['M5.8 -2.2L8.4 -3.4L9.6 -5.2',[.75,.7,.45]],['M4.0 -4.6L5.8 -6.8L6.2 -8.8',[.75,.7,.45]]]});
// measured from the reference picture: leaf shape, pointed inside, round outside, broad black with a tip at the top outside
const EY=require('./eyes.js')({x0:.0125,y0:F.RING,kx:.000184,ky:.000122});
const frame=V.shape({sym:true,fill:[EY.frame]});
const lens=V.shape({sym:true,fill:[EY.lens]});
const SUITS=[{id:'spectacular',name:'Spectacular Suit',origin:'The Spectacular Spider-Man (2008)',price:20,order:345,shade:'mask',suitgroup:9,pose:0,paint(c){
 const h=c.zone==='head',y=c.y;c.fill(BLUE);
 const d=classicRed(c,{arm:.043,glove:.45,boot:-.62});c.shape(d,RED);
 c.drawWeb(d,h?{w:.0021,color:WEB,head:10,headRing:.062}:{w:.0025,color:WEB,torso:14,torsoRing:.078,arm:6,armRing:.062,leg:6,legRing:.088,fingRing:.034});
 c.line(d,.0036);
 if(c.zone==='torso'){if(c.z>0){const e=chest(c.cu,y);c.shape(e-.006,RED);c.shape(e,INK)}else{const e=rear(c.bu,y);c.shape(e-.0035,INK);c.shape(e,RED)}}
 if(h&&y>.56&&!(c.z<.07&&c.ax<.05)){
  const r=Math.hypot(c.fu,y-F.RING);if(c.z>.05){c.shape(r-.0062,RED);c.shape(Math.abs(r-.0052)-.0011,WEB)}
  c.shape(frame(c.fu,y),INK);const e=lens(c.fu,y);c.shape(e,'#d6d5b6w');c.shape(Math.max(e,.0008-lens(Math.abs(c.fu)+.001,y+.0085)),'#a3a28cw')}
}}];
// The black suit of the same series: no web, no frame around the eyes, grey spider across the whole chest whose legs are double
// bands. Traced from the reference picture (units: enlarged pixels from the middle of the spider, y up).
const GREY='#87878bw',BLACK='#29292d',poly=a=>'M'+a.map(p=>p.join(' ')).join('L')+'Z';
const BIG=[
 [[-4,108],[25,116],[38,138],[28,162],[56,128],[45,86],[66,60],[68,20],[48,0],[50,-30],[95,-65],[93,-160],[70,-260],[15,-350],[17,-255],[-4,-255]],
 [[62,70],[120,145],[167,105],[300,240],[285,258],[380,280],[530,283],[660,262],[798,225],[775,168],[650,215],[530,235],[380,238],[345,238],[167,70],[120,115],[66,46]],
 [[66,38],[120,94],[167,46],[350,213],[500,205],[640,182],[760,143],[740,80],[640,125],[500,168],[355,184],[167,14],[120,68],[66,22]],
 [[66,15],[105,25],[180,-60],[395,102],[650,-40],[655,-90],[395,60],[180,-95],[95,-2],[60,2]],
 [[58,-8],[88,-12],[178,-115],[395,27],[655,-122],[665,-185],[395,-18],[170,-150],[78,-40],[52,-28]]].map(poly);
const big=V.shape({sym:true,res:1400,pad:.02,scale:.000205,at:[0,.405],fill:BIG});
const EB=require('./eyes.js').trace([[333,340,1],[310,285],[270,232],[220,196],[165,183],[118,180],[90,162,1],[88,215],[98,270],[128,325],[170,365],[230,384],[290,372]],p=>[.0165+(333-p[0])*.00036,F.RING+.001+(340-p[1])*.00033]);
const lensB=V.shape({sym:true,fill:[EB]});
SUITS.push({id:'spectacular_black',name:'Spectacular Black Suit',origin:'The Spectacular Spider-Man (2008)',price:20,order:346,shade:'mask',suitgroup:9,pose:0,paint(c){
 const h=c.zone==='head',y=c.y;c.fill(BLACK);
 if(!h&&y>.31&&y<.48&&!/leg/.test(c.zone))c.shape(big(c.z>0?c.cu:c.bu,y),GREY);
 if(h&&y>.56&&!(c.z<.07&&c.ax<.05))c.shape(lensB(c.fu,y),'#8f8f92w');
}});
module.exports=SUITS;
