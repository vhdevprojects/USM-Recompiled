// Secret Wars: Civil War suit (2023 game): raised silver goggles with pointed wings and dark inner rim, smaller lenses, nose bridge. Sources: refs/A.json
module.exports={web:{kind:'flat'},oldEyes:false,lens:{rim:.0036,depth:.0022,curve:.5,kind:'curved'},
// goggles are real parts (civil_war.parts/build.js): hard and smooth, below them only plain mask cloth
parts:(im,hard)=>{const J=require('./civil_war.parts/parts.json').rows;for(const l of['ring','ring_a','ring_b','glass_r','bridge'])for(let y=Math.floor(J[l][0]*im.h);y<Math.min(im.h,Math.ceil(J[l][1]*im.h));y++)for(let x=0;x<im.w;x++)hard(x,y,'smooth')},
paint:(T,old)=>{const{I,U}=T,{kpf,recol}=require('./_a.js')(T);return c=>{recol(c,{/* bare skin in the tone of the skin below the tears */'234,180,150':[212,148,116,.66],'#a4aab6':'#25272d'},()=>old.paint(c));}}};
