// Arachnid Rider (2020): narrow golden lenses, thin rim, two flat steps of colour. Horns are extra parts. Sources: refs/A.json
// the horns are smooth, without weave
module.exports={parts:(im,hard)=>{for(let i=0;i<im.w*im.h;i++)hard(i%im.w,i/im.w|0,'smooth')},web:{kind:'flat'},lens:{outline:'M.0220 .6370L.046 .6260L.076 .6330L.100 .6530L.1160 .6860L.090 .6780L.056 .6600Z',corners:[0,4],frame:.0040,frameTop:.0040,frameColor:'#0f0b14',inset:0,rim:.0006,depth:.0016,curve:.2,kind:'flat'}};
