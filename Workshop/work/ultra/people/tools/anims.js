// length, way of the hips, way of the feet on the ground: how fast must the person walk so that the feet do not slide?
const fs=require('fs'),D=__dirname+'/../pose/d/';
for(const f of fs.readdirSync(D).filter(x=>x.endsWith('.out'))){const b=fs.readFileSync(D+f),n=b.readUInt32LE(0),c=b.readUInt32LE(4),s=b.readFloatLE(12),P=(i,k)=>[12,13,14].map(q=>b.readFloatLE(16+(i*n+k)*64+q*4));
 const h0=P(0,0),h1=P(c-1,0);let v=[],lo=9;for(const t of[16,20])for(let i=0;i<c;i++)lo=Math.min(lo,P(i,t)[1]);const dt=s/(c-1);
 for(const t of[16,20])for(let i=1;i<c;i++){const p=P(i,t),q=P(i-1,t);if(p[1]<lo+.03&&q[1]<lo+.03)v.push(-(p[2]-q[2])/dt)}v.sort((a,b)=>a-b);const med=v[v.length>>1];
 console.log(f.padEnd(34),'s',s.toFixed(2),'hips',h0.map((x,i)=>(h1[i]-x).toFixed(2)).join(' '),'foot speed on ground',med===undefined?'-':med.toFixed(2),'range',v.length?v[0].toFixed(2)+'..'+v[v.length-1].toFixed(2):'','low',lo.toFixed(2))}
