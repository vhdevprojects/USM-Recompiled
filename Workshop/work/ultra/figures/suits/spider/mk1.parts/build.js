'use strict';const USM_ROOT=require('../../../../../../root.js');
// Spider Armor MK I: the picture of the old plates in four times the size, so that the drawn lines have no steps. Shape and places in the picture stay (parts.mesh of the game, its damage pictures fit on)
const fs=require('fs'),S=require('../_solid.js'),old=require((USM_ROOT+'work/suits3/peter/tools/sharedparts3d.js')).mk1();
fs.writeFileSync(__dirname+'/parts.dds',S.P.M.dds(old.g.texture(old.paint,4096),true));
const uv=n=>old.g.finish(n).pieces.flatMap(p=>p.V.map(v=>v.uv)),a=uv(1024).map(u=>u&&u.slice()),b=uv(4096);let m=0;a.forEach((u,i)=>{if(u)m=Math.max(m,Math.abs(u[0]-b[i][0]),Math.abs(u[1]-b[i][1]))});console.log('greatest shift in the picture',(m*1024).toFixed(2),'old pixels');
