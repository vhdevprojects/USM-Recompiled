// King in Black Suit (Marvel's Spider-Man 2, 2023): tall upright oval lenses without a sharp inner corner, thin red rim with a horn to the temple. Source: refs/B.json
const B=require('./_b.js');
module.exports={oldEyes:false,material:'symbiote',web:{kind:'slight',loose:1},sign:{raise:1},lens:{rim:.0022,depth:.0010,curve:.5,kind:'mesh'},
paint:(T,old)=>{const R='#e0302a',eye=B.eye(T,{le:['M.0300 .634L.0330 .656L.045 .676L.070 .694L.1060 .7030L.1120 .672L.110 .640L.094 .616L.066 .605L.042 .612Z',[4]],fr:['M.0220 .632L.0245 .660L.038 .683L.066 .702L.095 .716L.1080 .7420L.1210 .700L.1200 .634L.101 .608L.066 .596L.036 .604Z',[5]],
  base:'#363a48i',web:{w:.0030,color:R},rim:R,rimHi:'#ff6a5c',white:'#e8ebedw',shade:'#aeb6bfw',shadeH:.013});return c=>{c.own=true;old.paint(c);eye(c)}}};
