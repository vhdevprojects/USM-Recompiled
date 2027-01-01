// Shared shapes of alex_ross and doomsday (both come from the same concept): red area, back spider, cuffs, hand. Source: refs/alex_ross_from_user.png, refs/doomsday_from_user_3.jpg
module.exports=T=>{const{I,U,px,poly}=T,{rep,vs}=require('./_a.js')(T);
const vo=poly('M0 70L30 70L30 43.0L19.4 39.8L16.6 38.2L14.4 36.6L12.6 34.4L10.6 32.2L6.0 25.4L0 15.0'),hi=poly('M0 70L30 70L30 35.0L20.4 37.6L12.4 41.6L5.4 44.6L0 46.6');
const zb=vs({stroke:[['M4.2 38.4L6.6 41.7L2.8 45.0',[1.1,1.25,.15]],['M4.6 36.4L8.8 37.9L11.2 42.4',[1.1,1.25,.15]],['M4.6 34.2L11.0 33.0L10.0 28.6',[1.1,1.25,.15]],['M4.0 31.6L7.0 28.9L4.5 23.8',[1.1,1.25,.15]]]});
return{
 red:c=>{const z=c.zone,f=c.z>0;if(z==='torso')return f?vo(px(c),c.y):hi(px(c),c.y);if(z==='arm')return c.ax-.272+.050*(1-Math.cos(c.arm))*.7-.020*Math.max(0,1-Math.abs(c.arm)*1.6);return 9},
 back:(u,y)=>U(zb(u,y),Math.hypot(u/1.02,y-.3500)-.0500),
 cuff:c=>c.zone==='arm'?I(.548-c.ax,c.ax-.662):9,seg:c=>.0118-rep(c.arm*.045+.0118,.0236),
 hand:c=>(c.zone==='arm'||c.zone[0]==='f')&&c.ax>.662&&c.ny>.05?Math.hypot((c.ax-.742)/.044,(c.z+.022)/.026)*.030-.030:9}};
