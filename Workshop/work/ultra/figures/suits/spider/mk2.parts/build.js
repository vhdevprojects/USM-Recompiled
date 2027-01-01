'use strict';
// Spider Armor MK II (The Amazing Spider-Man #656, 2011; game version of 2018): close stand-up collar, cut to a deep V in front, with a yellow edge.
// Reference: refs/pics/B/mk2_game.jpg, mk2_comic.jpg (back not shown: same height all round)
const S=require('../_solid.js'),g=S.P.garment('spider'),ss=S.ss;
S.collar(g,{layer:'collar',base:{rx:.076,rz:.080,z:-.004},top:{rx:.086,rz:a=>.086+.012*Math.max(0,Math.cos(a)),z:.012},y0:a=>.448-.020*Math.max(0,Math.cos(a))+.014*Math.max(0,-Math.cos(a)),y1:a=>.462+.080*Math.min(1,a/1.05)+.008*ss((a-1)/1),thick:.0055,n:48,neck:.45});
S.write(g,__dirname,c=>{const[,v]=S.place(g,c),q=v>.5?1-v:v;return q>.425?(v<.5?[236,182,34,190]:[150,108,16,150]):q>.405?[10,11,14,90]:v>.5?[20,21,25,90]:[62,68,80,120]},{flat:false});
