'use strict';
// node pics.js out.png W H "fig pose frame yaw pitch cx cy zoom look[ text]" ... : figures side by side
const{execFileSync}=require('child_process'),fs=require('fs'),D=__dirname.replace(/\\/g,'/')+'/../data/';
function shot(out,w,h,L,cols){cols=cols||L.length;const rows=Math.ceil(L.length/cols),j=[`maps ${D}soft.raw ${D}ink.raw`,`img ${out} ${w*cols} ${h*rows}`];L.forEach((l,i)=>{const[f,p,fr,y,pi,cx,cy,z,lk,...t]=l.split(' '),X=i%cols*w,Y=(i/cols|0)*h;j.push(`view ${X} ${Y} ${w} ${h} ${D+f} ${lk||1} 0 ${y} ${pi} ${cx} ${cy} ${z} ${D+p}.skin ${fr}`);if(t.length)j.push(`text ${X+12} ${Y+10} 22 ${t.join(' ')}`)});j.push('end');require('./low.js')();const J=D+'job'+process.pid+'.txt';fs.writeFileSync(J,j.join('\n')+'\n');console.log(execFileSync(__dirname+'/figshot.exe',[J,__dirname+'/figshot.hlsl'],{encoding:'utf8'}));fs.unlinkSync(J)}
module.exports={shot,D};
if(require.main===module){const[,,o,w,h,c,...L]=process.argv;shot(o,+w,+h,L,+c)}
