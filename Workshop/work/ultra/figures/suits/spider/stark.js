// Stark suit (Homecoming, 2017): hairline web, small framed lenses with lids that can close. Sources: refs/C.json
module.exports={oldEyes:false,web:{kind:'slight',width:.0016,grid:{head:16,headRing:.046}},lens:{rim:.0016,depth:.0014,curve:.35,kind:'curved',shutter:.35},
paint:require('./_lens.js')({'glass':'M3.0 63.4Q5.4 65.8 9.2 67.9Q9.8 65.6 8.6 63.8Q6.9 61.8 5.0 61.9Q3.6 62.2 3.0 63.4Z','frame':'M2.1 63.3Q4.6 66.6 7.8 68.3Q9.6 69.2 10.9 70.8Q11.4 65.6 9.6 62.9Q7.4 60.4 4.6 60.9Q2.8 61.6 2.1 63.3Z'},
// back without the large drawn shadow: it broke into stray blue spots there, and the back of the film suit is blue
(T,old)=>c=>{const f=c.fill;if(c.zone==='torso'&&c.z<=0)c.fill=k=>f.call(c,typeof k==='string'?k.replace(/i$/,''):k);old.paint(c);c.fill=f})};
