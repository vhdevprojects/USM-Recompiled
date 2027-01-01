// Wrestling outfit of the 2005 game: exactly the body of the standard suit, same red and blue, same lenses with brow line and ticks; no web, no spider. Painted with the painter of the standard suit, without its lines and symbols.
const STD=require('./standard.js'),{paint,...SET}=STD;
// the back spider of the standard suit is part of its red (y .280 to .456, belt ends at .138, collar begins at .488): between belt and collar the red is not painted at all, so that no raised outline of it stays either
const no=()=>{};
module.exports={...SET,web:{kind:'flat',loose:1.3,width:.0028},paint:T=>{const p=paint({...T,front:()=>9});return c=>{const b=c.zone==='torso'&&c.z<.02&&c.y>.150&&c.y<.472&&c.ax<.125;c.drawWeb=no;if(b){c.shape=no;c.line=no}else{delete c.shape;delete c.line}p(c)}}};
