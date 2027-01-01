// The Spectacular Spider-Man, symbiote suit (2008): light grey-white spider and lenses, broad blue-grey light shapes on the black as in the series. Sources: refs/C.json
const F=require('../../suitart/kernel/basefigure_spider.js');
// long leaf: s across, t along, both from the middle; w half width, l half length
const leaf=(s,t,w,l)=>{const k=Math.max(0,1-(t/l)*(t/l));return Math.max(Math.abs(s)-w*Math.sqrt(k),Math.abs(t)-l)};
const light=c=>{const z=c.zone,ax=c.ax,y=c.y,f=c.z>0;
 if(z==='head')return y>.62?leaf(ax-.052-.10*Math.max(0,y-.72),y-.755,.017,.060)*(f?1:1):1;
 if(z==='torso'){if(f){const v=Math.abs(c.cu);return Math.min(leaf(v-.102+.10*(y-.16),y-.170,.012,.085))}
  const v=Math.abs(c.bu);return Math.min(leaf(v-.082-.12*(y-.28),y-.280,.017,.110),leaf(v-.030,y-.120,.010,.075))}
 if(z==='arm'){const a=c.arm*.045;return Math.min(leaf(a-.010,ax-.250,.017,.075),leaf(a+.004,ax-.420,.013,.080))}
 if(z==='leg'){const B=F.legA(c.ax,c.y,c.z)*.066;return Math.min(leaf(B-.080-.05*(y+.22),y+.215,.022,.150),leaf(B-.105,y+.490,.014,.040),leaf(B-.050,y+.700,.015,.130),leaf(B+.120,y+.690,.018,.110),leaf(B+.140,y+.220,.018,.120))}
 return 1};
module.exports={material:'skin',web:{kind:'flat'},tone:false,lens:{rim:0,depth:0,curve:.2,kind:'curved'},colors:{'#87878b':'#c6c8ce','#8f8f92':'#d3d5da'},
paint:(T,old)=>c=>{const g=c.fill;let done=0;c.fill=k=>{g.call(c,k);if(!done++){const d=light(c);c.shape(d,'#343a49');c.shape(d+.0055,'#454d60')}};old.paint(c);c.fill=g}};
