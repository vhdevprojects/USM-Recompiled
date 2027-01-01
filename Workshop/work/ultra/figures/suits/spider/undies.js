// Undies (Marvel's Spider-Man, 2018): medium angular separate lenses, thin mask web. Sources: refs/C.json
module.exports={oldEyes:false,material:'skin',web:{kind:'slight',width:.0024,grid:{head:16,headRing:.046}},lens:{rim:.0010,depth:.0008,curve:.3,kind:'curved'},
paint:require('./_lens.js')({'glass':'M2.3 63.4Q5.6 65.6 9.4 68.9Q9.8 65.2 7.8 63.0Q5.8 61.6 4.0 62.2Q3.0 62.6 2.3 63.4Z','frame':'M1.3 63.2Q5.0 66.8 7.8 68.4Q9.8 69.6 11.2 71.6Q11.8 65.6 9.4 62.4Q6.8 60.2 3.8 61.2Q2.2 61.8 1.3 63.2Z'},
// bare skin in the tone of Peter's face and of the skin below the tears (212/148/116); material skin: no cloth folds and no weave
(T,old)=>c=>{const f=c.fill,h=c.shape;c.fill=k=>f.call(c,Array.isArray(k)&&k[0]===234?[212,148,116,k[3]]:k);c.shape=(d,k,o)=>h.call(c,d,k==='#b8685a'?'#a5594a':k==='#efc9b4'?'#dfae92':k,o);old.paint(c);c.fill=f;c.shape=h})};
