// Fluro Suit (2024): black, thin yellow green lines, black mirror visor. Sources: refs/A.json
// the visor is a glass of its own (fluro.parts/build.js)
module.exports={tone:false,parts:(im,hard)=>{const d=im.data;for(let i=3,p=0;i<d.length;i+=4,p++)if(d[i]>=119&&d[i]<=125&&(p/im.w|0)>im.h*.70)hard(p%im.w,p/im.w|0,'smooth')},web:{kind:'flat'},sign:{raise:0},
paint:(T,old)=>{const{recol}=require('./_a.js')(T);return c=>recol(c,{'64,67,78':[40,42,49,.24],'84,88,102':[50,52,60,.30],'#3a3d47':'#2a2c33i','#33363f':'#17181di','#7a8090':'#555b68','#5c6414':'#20240a'},()=>old.paint(c))}};
