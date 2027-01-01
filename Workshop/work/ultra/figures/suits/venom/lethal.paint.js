'use strict';
// Venom: Lethal Protector 1 (1993), Bagley: black with sharp bright blue comic lights, white spider and hand patches, ragged eyes with hooks on the upper edge.
const T=require('./symb_lib.js'),{hex}=T;
const K=[hex('#12141f'),hex('#07080c'),hex('#4c7cf0'),.06],W=[hex('#eef1f6'),hex('#aebadb'),hex('#ffffff'),.6];
const m=q=>-Math.min(T.classic()(q),q.arm>=0?T.patch(q):9);
const D={id:'lethal',claw:'#e2e6ee',edge:.004,fine:.55,gleam:1,base:q=>m(q)>0?W:K,border:m};
module.exports=(dir,size)=>T.run('venom',{...D,eyes:T.eyes('M1.4 3.6L3.6 9.6L7.4 14.2L10.4 16.0L10.2 19.6L13.8 17.8L17.6 19.4L18.2 23.0L21.0 20.4L27.0 22.0L23.2 16.8L25.4 13.2L20.0 12.0L19.4 8.2L14.4 8.6L10.8 4.8L6.2 4.6Z',{rim:.004})},dir,size);
