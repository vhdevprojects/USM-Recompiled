'use strict';
const fs=require('fs'),D=__dirname.replace(/\\/g,'/')+'/../data/';
const raw=(f,im)=>{const h=Buffer.alloc(8);h.writeUInt32LE(im.w,0);h.writeUInt32LE(im.h,4);fs.writeFileSync(f,Buffer.concat([h,Buffer.from(im.data.buffer,im.data.byteOffset,im.data.byteLength)]))};
// format UFIG 1 (figures\FORMAT.md). line(sec) -> "kind shade base cut texture area web"; use: 't' or 's' = which texture place
function write(name,g,line,use='t'){const L=[],I=[];g.secs.forEach((s,i)=>{const t=g.T.filter(t=>t[3]===i&&!t[4]);if(!t.length)return;const l=line(s,i),last=L[L.length-1];if(last&&last.l===l&&last.p===s.part)last.n+=t.length*3;else L.push({a:I.length,n:t.length*3,l,p:s.part});for(const x of t)I.push(x[0],x[1],x[2])});
 const nv=g.V.length,b=Buffer.alloc(32+nv*76+I.length*4);b.write('UFIG',0,'latin1');b.writeUInt32LE(1,4);b.writeUInt32LE(nv,8);b.writeUInt32LE(I.length,12);b.writeUInt32LE(g.inv.length,16);b.writeUInt32LE(32,20);b.writeUInt32LE(76,24);
 g.V.forEach((v,i)=>{let o=32+i*76;const f=(...a)=>{for(const x of a){b.writeFloatLE(x,o);o+=4}};f(...v.p,...v.n,...v[use],-1,-1);for(let k=0;k<4;k++)b[o+k]=v.w[k]?v.w[k][0]:0;o+=4;for(let k=0;k<4;k++)f(v.w[k]?v.w[k][1]:0);f(...(v.o||v.n),v.h===undefined?9:v.h)});
 I.forEach((x,i)=>b.writeUInt32LE(x,32+nv*76+i*4));fs.writeFileSync(D+name+'.ufig',b);fs.writeFileSync(D+name+'.mat',L.map(l=>`draw ${l.a} ${l.n} ${l.l}`).join('\n')+'\n');/* sets of blocks to look at: <name>_A, <name>_B */for(const q in g.show||{}){const f=D+name+'_'+q;try{fs.unlinkSync(f+'.ufig')}catch(e){}fs.linkSync(D+name+'.ufig',f+'.ufig');fs.writeFileSync(f+'.mat',L.filter(l=>g.show[q].includes(l.p)).map(l=>`draw ${l.a} ${l.n} ${l.l}`).join('\n')+'\n')}return{v:nv,t:I.length/3}}
// pose\d\*.out of the game's own code -> rest pose to pose, 3 rows per bone
function skins(g,out,name,map){const b=fs.readFileSync(out),n=b.readUInt32LE(0),c=b.readUInt32LE(4),F=[];for(let f=0;f<c;f++){const o=[];for(let k=0;k<n;k++){const m=[];for(let i=0;i<16;i++)m.push(b.readFloatLE(16+(f*n+k)*64+i*4));o.push(m)}F.push(o)}save(g,map?map(F,b.readFloatLE(12)):F,name);return{frames:c,sec:b.readFloatLE(12)}}
function save(g,F,name){const nb=g.inv.length,o=Buffer.alloc(16+F.length*nb*48);o.writeUInt32LE(nb,0);o.writeUInt32LE(F.length,4);F.forEach((B,f)=>{for(let k=0;k<nb;k++){const I=g.inv[k],m=B[k];for(let q=0;q<3;q++)for(let r=0;r<4;r++){const v=r<3?I.R[r][0]*m[q]+I.R[r][1]*m[4+q]+I.R[r][2]*m[8+q]:I.t[0]*m[q]+I.t[1]*m[4+q]+I.t[2]*m[8+q]+m[12+q];o.writeFloatLE(v,16+(f*nb+k)*48+q*16+r*4)}}});fs.writeFileSync(D+name+'.skin',o)}
module.exports={write,raw,skins,save,D};

const show=require('./more.js').show,plain=write;module.exports.write=(n,g,...a)=>plain(n,Object.assign(g,{show:show[n.replace(/_(old|new).*/,'')]}),...a);
