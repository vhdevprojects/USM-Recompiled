// Last Stand Suit, version of Marvel's Spider-Man (2018): angular tear lenses, very thick black upper rim running up into a point, plain red mask. Source: refs/B.json
const B=require('./_b.js');
module.exports={oldEyes:false,web:{kind:'slight'},part:'leather',sign:{raise:1},lens:{rim:.0014,depth:.0018,curve:.2,kind:'mesh'},
// zips, studs, buckle and press buttons are metal
parts:(im,hard)=>{const d=im.data;for(let i=0;i<d.length;i+=4){const a=Math.max(d[i],d[i+1],d[i+2]),b=Math.min(d[i],d[i+1],d[i+2]);if(a>150&&a-b<46){const p=i>>2;hard(p%im.w,p/im.w|0,'metal')}}},
paint:(T,old)=>{const eye=B.eye(T,{le:['M.0245 .630L.037 .648L.060 .667L.0940 .6840L.0965 .654L.082 .631L.058 .620L.038 .621Z',[0,3]],fr:['M.0105 .630L.024 .656L.044 .680L.070 .699L.0980 .7280L.1050 .700L.106 .655L.089 .625L.058 .612L.031 .615Z',[0,4]],base:'#c92a2e',rim:'#101114',rimHi:'#4c505a',white:'#e4e7eaw',shade:'#adb5bfw'});
 return c=>{c.own=true;old.paint(c);if(!c.eye&&c.zone==='head'&&c.z>0&&c.y>.60&&T.F.lens(c.fu,c.y)<.018)c.fill('#c92a2e');eye(c)}}};
