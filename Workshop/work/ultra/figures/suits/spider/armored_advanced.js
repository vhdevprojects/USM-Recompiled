// Armored Advanced Suit (2020): narrow lenses in a red frame that runs into a long point, glossy white plates. Sources: refs/A.json
module.exports={oldEyes:false,web:{kind:'slight',loose:1.3},lens:{rim:.0014,depth:.0008,curve:.5,kind:'curved'},
paint:(T,old)=>{const{V}=T,{lens,kpf}=require('./_a.js')(T),S=(p,k)=>V.shape({sym:true,pad:.02,res:1600,fill:[V.smooth(p,k)]});
const e1=S('M.0190 .6370L.040 .6235L.070 .6230L.098 .6410L.1120 .6760L.080 .6660L.048 .6530Z',[0,4]),r1=S('M.0140 .6370L.036 .6160L.072 .6135L.104 .6330L.1165 .7080L.084 .6850L.046 .6630Z',[0,4]);
return c=>{old.paint(c);if((c.eye||kpf(c)&&c.z>.05)&&c.y>.57){const u=Math.abs(c.fu),e=e1(u,c.y),r=r1(u,c.y);lens(c,e,r);c.shape(r,'#c92328',{line:.0036});c.line(Math.abs(e),.0030,'#5c1015');c.shape(e,'#f1f3f5w')}
 else if(c.rs>.001&&Math.min(...c.col.slice(0,3))>185){const q=(-.42*c.nx+.62*c.ny+.66*c.nz);if(q>.955)c.mix('#ffffff',Math.min(1,(q-.955)/.01))}}}};
