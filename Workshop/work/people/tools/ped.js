'use strict';const USM_ROOT=require('../../../root.js');
// Draws figures from any pack in a pose. fig: [pack, mesh, skeleton file, variant]
const fs=require('fs'),Q=require((USM_ROOT+'work/suits/tools/pose.js')),{R,L,K,FG}=Q;const D=(USM_ROOT+'work/people/pose/d/');
const F={ped_male:['CITY_ARENA','PED_MALE','ped_male'],ped_fem:['CITY_ARENA','PED_FEM','ped_fem'],spider:['ULTIMATE_SPIDERMAN','ULTIMATE_SPIDERMAN','ULTIMATE_SPIDERMAN'],gman:['CITY_GMU_MAN','GMU_MAN','GMU_MNS'],gwoman:['CITY_GMU_WOMAN','GMU_WOMAN','GMU_WMS']};
const VAR={gman:[[0,1,2,3,4]],gwoman:[[0]],ped_male:[[0,1,3,4],[0,2,5,4]],ped_fem:[[3,1,0,6],[3,2,5,4],[3,2,0,4]]};
const cache={};
function load(f,variant=0){const key=f+variant;if(cache[key])return cache[key];const[p,n]=F[f];FG.FIG[f]=[p,n];const g=FG.load(f);const q=K.parse(p),e=q.tl.meshfile.find(m=>K.nm(m.h).toUpperCase()===n),b=q.b.subarray(e.off,e.off+e.size),u=k=>b.readUInt32LE(k),fl=k=>b.readFloatLE(k);
 let m;for(let i=0;i<u(8);i++)if(u(0x20+i*12)>>>24===2){m=u(0x24+i*12);break}
 const inv=[];for(let k=0;k<u(m+16);k++){const a=u(m+20)+k*64,M=(r,c)=>fl(a+r*16+c*4),RR=[0,1,2].map(r=>[0,1,2].map(c=>M(c,r)));inv.push({R:RR,t:[0,1,2].map(c=>-(M(3,0)*RR[0][c]+M(3,1)*RR[1][c]+M(3,2)*RR[2][c]))})}
 const P=[],N=[],UV=[],W=[],tris=[],secs=[];(VAR[f]||[[variant]])[VAR[f]?variant:0].flatMap(k=>g.lods[k].secs).forEach((s,i)=>{const o=W.length;secs.push({...(s.m||{}),mat:s.mat});for(const v of s.V){P.push(...v.p);N.push(...v.n);UV.push(...v.t);W.push(v.w)}for(const t of s.T)tris.push([o+t[0],o+t[1],o+t[2],i])});
 return cache[key]={f,lods:g.lods.length,n:W.length,P:Float32Array.from(P),N:Float32Array.from(N),UV:Float32Array.from(UV),W,tris,secs,inv,bones:g.bones}}
// One frame of an .out as a list of 4x4 (row vectors)
function frame(file,fr){const b=fs.readFileSync(file),n=b.readUInt32LE(0),c=b.readUInt32LE(4);fr=Math.max(0,Math.min(c-1,fr));const o=[];for(let k=0;k<n;k++){const m=[];for(let i=0;i<16;i++)m.push(b.readFloatLE(16+(fr*n+k)*64+i*4));o.push(m)}o.count=c;o.sec=b.readFloatLE(12);return o}
const mul=(p,A)=>[0,1,2].map(c=>p[0]*A.R[0][c]+p[1]*A.R[1][c]+p[2]*A.R[2][c]);
function skin(m,B){const S=m.inv.map((I,k)=>B[k]&&({R:[0,1,2].map(r=>[0,1,2].map(c=>I.R[r][0]*B[k][c]+I.R[r][1]*B[k][4+c]+I.R[r][2]*B[k][8+c])),t:[0,1,2].map(c=>I.t[0]*B[k][c]+I.t[1]*B[k][4+c]+I.t[2]*B[k][8+c]+B[k][12+c])}));
 const P=new Float32Array(m.n*3),N=new Float32Array(m.n*3);for(let v=0;v<m.n;v++){const p=m.P.slice(v*3,v*3+3),q=m.N.slice(v*3,v*3+3),a=[0,0,0],d=[0,0,0];for(const[k,w]of m.W[v]){const A=S[k];if(!A)continue;const x=mul(p,A),y=mul(q,A);for(let c=0;c<3;c++){a[c]+=w*(x[c]+A.t[c]);d[c]+=w*y[c]}}const l=Math.hypot(...d)||1;P.set(a,v*3);N.set(d.map(x=>x/l),v*3)}return{P,N}}
const PAL=[[86,120,170],[70,66,80],[205,160,130],[150,90,70],[210,205,190],[90,130,90]],T=PAL.map(c=>({w:1,h:1,data:Uint8Array.from([...c,255])}));
const tcache={};function tex(m,i){const s=m.secs[i],k=m.f+s.tex;if(!(k in tcache)){let t=null;try{t=Q.texture(m.f,s.tex)}catch(e){}tcache[k]=t}return tcache[k]||T[i%6]}
function shot(m,B,o={}){const posed=skin(m,B);return R.view(m,{posed,tex:i=>tex(m,i),yaw:o.yaw||0,pitch:o.pitch||-6,w:o.w||150,h:o.h||230,ss:2,line:1.5,cy:o.cy===undefined?0:o.cy,cx:o.cx||0,zoom:o.zoom||.4,bg:o.bg})}
const png=(f,im)=>fs.writeFileSync(f,L.encodePNG(im));
module.exports={F,load,frame,skin,shot,png,R,L,K,D,Q};
if(require.main===module){// node ped.js out.png figure variant anim[,anim] frames [yaw]
 const[,,out,f,va,an,nf='8',yaw='20']=process.argv;const m=load(f,+va);const rows=an.split(',').map(a=>{const r=[];const c=frame(D+f+'_'+a+'.out',0);for(let i=0;i<+nf;i++)r.push(shot(m,frame(D+f+'_'+a+'.out',Math.round(i*(c.count-1)/(+nf-1))),{yaw:+yaw}));console.log(a,c.count,'pictures',c.sec.toFixed(2)+'s');return r});png(out,R.sheet(rows))}
