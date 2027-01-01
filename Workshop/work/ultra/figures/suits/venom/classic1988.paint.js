'use strict';
// Venom, Amazing Spider-Man 300 (1988), McFarlane: pure black with blue light lines, white spider with banded legs, white patch on the hands, smooth pointed eyes.
const T=require('./symb_lib.js'),{hex}=T;
const K=[hex('#101117'),hex('#07070a'),hex('#5f86cc'),.05],W=[hex('#eef1f6'),hex('#b4bfd4'),hex('#ffffff'),.6];
const m=q=>-Math.min(T.classic()(q),q.arm>=0?T.patch(q):9);
const D={id:'classic1988',claw:'#d9dde6',edge:.003,fine:.12,gleam:.5,base:q=>m(q)>0?W:K,border:m};
module.exports=(dir,size)=>T.run('venom',{...D,eyes:T.eyes('M2.2 4.4Q5.0 11.6 11.0 16.4Q17.0 20.6 25.0 22.4Q24.0 14.6 17.6 8.6Q10.6 3.4 2.2 4.4Z',{rim:.004})},dir,size);
