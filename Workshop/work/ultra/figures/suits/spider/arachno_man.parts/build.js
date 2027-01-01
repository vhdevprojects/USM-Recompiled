'use strict';
// Arachnoman: the two round green eyes of the game's own model as domed glass on the hood. Own model: middle x 4.1, y 68.1 cm, radius 4.1 to 5 cm, on a head that is 15 % taller; here the same share of the face.
const S=require('../_solid.js'),g=S.P.garment('spider'),N=48,X=.0510,Y=.6520,ring=r=>[...Array(N)].map((_,i)=>{const t=i/N*2*Math.PI;return[X+r*Math.cos(t),Y+r*1.04*Math.sin(t)]});
S.glass(g,{inn:ring(.0440),spot:S.spotOf(g),lift:.0010,bulge:.0215,rings:9});
S.write(g,__dirname,c=>{const[x,y]=S.disc(g,c),q=Math.hypot(x,y/1.04);if(q>.90)return[8,20,12,122];const h=Math.hypot(x+.34,y-.40);/* light spot, bright upper half and dark lower half as in the game */return h<.17?[190,250,212,122]:y>.10-.10*x*x?[24,176,86,122]:y>-.42-.10*x*x?[16,132,64,122]:[10,96,48,122]},{flat:false,size:1024});
