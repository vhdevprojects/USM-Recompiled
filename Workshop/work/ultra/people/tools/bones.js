const USM_ROOT=require('../../../../root.js');const P=require((USM_ROOT+'work/people/tools/ped.js')),{K}=P,FG=P.Q.FG;
const pr=(p,n)=>{FG.FIG.x=[p,n];const g=FG.load('x');console.log(n,g.bones.length);console.log(g.bones.map((b,i)=>i+':'+b.map(x=>x.toFixed(2)).join(' ')).join(' | '))};
pr('CITY_ARENA','PED_MALE');pr('CITY_ARENA','PED_FEM');pr('CITY_GMU_MAN','GMU_MAN');pr('CITY_GMU_WOMAN','GMU_WOMAN');
for(const p of ['STREET_VENDER','STUDENT_FEMALE','STUDENT_MALE']){const q=K.parse('CITY_GMU_'+p);console.log(p,q.tl.meshfile.map(m=>K.nm(m.h)+' '+m.size))}
