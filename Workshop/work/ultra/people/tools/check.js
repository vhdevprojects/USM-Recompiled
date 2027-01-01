const F=require('./fit.js'),A=require('./people.js');
for(const k in A){const g=F.fit(A[k]);const lo=[9,9,9],hi=[-9,-9,-9];g.V.forEach(v=>v.p.forEach((x,i)=>{lo[i]=Math.min(lo[i],x);hi[i]=Math.max(hi[i],x)}));console.log(k,'V',g.V.length,'T',g.T.length,lo.map(x=>x.toFixed(2)),hi.map(x=>x.toFixed(2)),'nan',g.V.some(v=>v.p.some(isNaN)));
 const m=new Map();g.T.forEach(t=>{const s=g.secs[t[3]],n=s.mat+' | '+s.tex+' | '+s.shader+' | '+(s.tint||[]).map(x=>x.toFixed(2))+' | '+(s.point||[]).map(x=>x.toFixed(2))+' | '+s.shade;m.set(n,(m.get(n)||0)+1)});for(const[n,c]of m)console.log('  ',c,n)}
