'use strict';const USM_ROOT=require('../../../root.js');
// Menu poses for the picture tools. const M=require('.../menuposes/loader.js');
// M.pose('spider/noir') or M.pose('venom/agent') -> {pose,yaw,pitch,out,skin,web,lines,prop,fits}; second argument = other pose name.
// Old tool (pose.js): m=Q.load(..); q=Q.posed(m,M.old(p),0). New look (figshot): use p.skin, frame 0.
const fs=require('fs'),path=require('path'),H=__dirname.replace(/\\/g,'/')+'/',J=JSON.parse(fs.readFileSync(H+'poses/poses.json','utf8'));
const OLD=(USM_ROOT+'work/suits/pose/d/');
exports.table=J;
exports.pose=(id,name)=>{const k=id.replace(/^spider\//,''),s=J.suits[k];if(!s)throw Error('no pose for '+id);const n=name||s.pose,p=J.poses[n];if(!p)throw Error('no pose '+n);const own=(s.out.match(/@(\w+)\.out$/)||[])[1],f=n+(own?'@'+own:'');return{pose:n,yaw:p.yaw,pitch:p.pitch,web:p.web,lines:p.lines||[],prop:p.prop,fits:s.fits,out:H+'poses/'+f+'.out',skin:H+'fig/data/m_'+f+'.skin'}};
// name for Q.posed(), which puts its own folder in front and ".out" behind
exports.old=p=>path.posix.relative(OLD,p.out).replace(/\.out$/,'');
