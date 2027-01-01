// node first.js : once before the other tools here. The street people of the game and their poses -> data
const F=require('./fit.js'),A=require('./people.js'),W=require('./write.js'),{refine}=require('../../figures/tools/refine.js'),fs=require('fs');require('./low.js')();
const texF=(key,s)=>{const n=key+'-'+s.tex+(s.tint||[]).map(x=>x.toFixed(2)).join('_')+'.raw',p=W.D+n;if(!fs.existsSync(p)){let im;try{im=F.Q.texture(key,s.tex)}catch(e){}if(!im)im={w:4,h:4,data:new Uint8Array(64).fill(200)};const d=new Uint8Array(im.data);if(s.tint)for(let i=0;i<d.length;i++)if(i%4<3)d[i]=Math.min(255,d[i]*s.tint[i%4]/.706);W.raw(p,{w:im.w,h:im.h,data:d})}return p};
const solid=g=>{for(const t of g.T)if(g.secs[t[3]].solid)for(let k=0;k<3;k++)g.V[t[k]].t=[...g.secs[t[3]].point];return g};
const line=key=>s=>`${s.kind==='eye'?2:0} ${/noink/i.test(s.shade||'')?0:1} 0 0 ${texF(key,s)} - -`;
const old=(n,mesh,parts)=>{const L=F.load('CITY_ARENA',mesh),g={...solid(F.flat(L,parts)),inv:L.inv};console.log(n,W.write(n,g,line(L.key)));return g};
const m=old('old_man','PED_MALE',[0,1,3,4]),w=old('old_woman','PED_FEM',[3,1,0,6]);old('old_man2','PED_MALE',[0,2,5,4]);old('old_woman2','PED_FEM',[3,4,5]);old('old_man_far','PED_MALE',[6,7,9,10]);old('old_woman_far','PED_FEM',[10,7,8,13]);
for(const[g,s]of[[m,'male'],[w,'fem']])for(const a of['Walk','WalkF1','WalkF2','WalkM2','Idl'])W.skins(g,__dirname+`/../pose/d/ped_${s}_PEDTL_${a}.out`,s+'_'+a);
