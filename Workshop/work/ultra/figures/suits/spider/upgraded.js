// Upgraded suit (Far From Home, 2019): black instead of slate, hairline web, framed lenses with lids. Sources: refs/C.json
module.exports={oldEyes:false,area:false,web:{kind:'slight',width:.0016,grid:{head:16,headRing:.046}},lens:{rim:.0016,depth:.0014,curve:.35,kind:'curved',shutter:.30},
paint:require('./_lens.js')({'glass':'M2.4 62.9Q5.4 65.4 9.2 67.6Q9.6 64.8 7.9 62.9Q6.2 61.4 4.4 61.6Q3.0 62.0 2.4 62.9Z','frame':'M1.5 62.8Q4.4 66.0 7.6 67.9Q9.6 69.2 10.9 71.2Q11.4 65.2 9.2 62.1Q6.8 60.0 4.0 60.5Q2.2 61.2 1.5 62.8Z'},
// back without the large drawn shadow: it left two stray grey spots there
(T,old)=>c=>{const f=c.fill;if(c.zone==='torso'&&c.z<=0)c.fill=k=>f.call(c,typeof k==='string'?k.replace(/i$/,''):k);old.paint(c);c.fill=f})};
