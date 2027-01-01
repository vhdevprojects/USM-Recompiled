// node liberty.js : openusm-main\src\modern\liberty_data.inc -> render\liberty.bin (own model of the mod, no game data)
// n, then per section: name 16, number of corners, of indices, corners (p uv n as float, shade), indices
const fs=require('fs'),t=fs.readFileSync(__dirname+'/../../../../../../Remastered/mod/src/modern/liberty_data.inc','utf8');
const part=a=>{const i=t.indexOf(a);return t.slice(t.indexOf('{',i),t.indexOf('};',i)+1)};
const names=[...part('MATERIAL_NAMES[]').matchAll(/"([^"]+)"/g)].map(m=>m[1]);
const S=[...part('SECTIONS[]').matchAll(/\{(\d+), (\d+), (\d+), (\d+), (\d+)\}/g)].map(m=>m.slice(1).map(Number));
const O=[...part('OBJECTS[]').matchAll(/\{"([^"]+)", \{([^}]*)\}, ([\d.]+)f, \{[^}]*\}, [\d.]+f, (\d+), (\d+)\}/g)].map(m=>({n:m[1],o:m[2].split(',').map(parseFloat),s:+m[3],f:+m[4],c:+m[5]}));
const D=Uint32Array.from(part('DATA[]').match(/0x[0-9a-fA-F]+|\b\d+\b/g),Number);
const out=[];const u=a=>{const b=Buffer.alloc(a.length*4);a.forEach((x,i)=>b.writeUInt32LE(x>>>0,i*4));out.push(b)};let n=0;for(const o of O)n+=o.c;u([n]);let tri=0,flip=0,keep=0;const s16=x=>x<<16>>16;
for(const o of O)for(let k=o.f;k<o.f+o.c;k++){const[m,v0,nv,i0,ni]=S[k];const nm=Buffer.alloc(16);nm.write(names[m]);out.push(nm);u([nv,ni]);tri+=ni/3;const b=Buffer.alloc(nv*36);
 for(let i=0;i<nv;i++){const w=[0,1,2,3].map(j=>D[v0+i*4+j]|0);const f=[s16(w[0])*o.s+o.o[0],(w[0]>>16)*o.s+o.o[1],s16(w[1])*o.s+o.o[2],(w[1]>>16)/256,s16(w[2])/256];for(const j of[0,1,2])f.push((w[3]<<(22-j*10)>>22)/511);f.forEach((x,j)=>b.writeFloatLE(x,i*36+j*4));b.writeUInt32LE((0xff000000|(w[2]>>>16&255)*0x10101)>>>0,i*36+32)}
 out.push(b);const q=[];for(let i=0;i<ni;i++)q.push(D[i0+(i>>1)]>>>(i&1?16:0)&0xffff);
 // corners in the order of this renderer: seen from outside the cross product points inwards or outwards as in the city (sign F), told by the normals
 const g=(i,j)=>b.readFloatLE(q[i]*36+j*4);for(let i=0;i<ni;i+=3){const e=[0,1,2].map(j=>g(i+1,j)-g(i,j)),h=[0,1,2].map(j=>g(i+2,j)-g(i,j)),c=[e[1]*h[2]-e[2]*h[1],e[2]*h[0]-e[0]*h[2],e[0]*h[1]-e[1]*h[0]];let s=0;for(let k=0;k<3;k++)for(let j=0;j<3;j++)s+=c[j]*g(i+k,5+j);if(s<0){flip++;[q[i+1],q[i+2]]=[q[i+2],q[i+1]]}else keep++}u(q)}
fs.writeFileSync(__dirname+'/../liberty.bin',Buffer.concat(out));console.log(names.length,'materials',S.length,'sections',O.map(o=>o.n+' '+o.c).join(', '),D.length,'words',tri,'triangles, turned',flip,'kept',keep);
