// Marvel Tokon look (2026): very large round-angular lenses, rim thin inside and below, thick at the outer top. Sources: refs/C.json
// without the black backing of the old, larger lens (it stood apart as a crescent) and without the light oval on the forehead (not in the reference)
module.exports={paint:(T,old)=>c=>{const f=c.shape;c.shape=(d,k,o)=>{if(c.zone==='head'&&(k==='#1c1c24'||k==='#ff6d7a'))return;return f.call(c,d,k,o)};old.paint(c);c.shape=f},
lens:{frameColor:'#1c1c25',outline:'M.0170 .6300L.0400 .6620L.0720 .6880L.1080 .7060L.1210 .6900L.1200 .6540L.1040 .6190L.0740 .5990L.0400 .6010Z',corners:[0,3],scale:[1,1],move:[0,0],frame:.0030,frameTop:.009,inset:0,rim:.0008,depth:.0006,curve:.25,kind:'curved'}};
