'use strict';
if(require.main===module)require('./low.js')();
// node one.js id... : four pictures (head, chest, whole, back), today -> new, of corrected costumes
const S=require('./shots.js'),NW=require('./newsuits.js');for(const n of process.argv.slice(2)){/* own model of the game as "Today" */{const w=n.replace('spider/',''),m=NW[w]&&NW[w].model;if(m)for(const e of['.ufig','.mat'])require('fs').copyFileSync(S.D+m+'_old'+e,S.D+'spider-'+w+'_old'+e)}const f=n.includes('/')?n.split('/')[0]:'spider',i=n.split('/').pop();for(const[c,k,y]of[['head','close_head'],['chest','close_chest'],[null,'idle'],[null,'back',205]])S.pair(f+'-'+i,{pose:S.PO[f].idle,yaw:y,cut:c,rt:'New',file:`final_${f==='spider'?'':f+'_'}${i}_${k}.png`})}
S.job.forEach((l,i)=>{S.job[i]=l.replace(/^(view 1280 \S+ \S+ \S+ .*?\/[a-z]+-[a-z_0-9]+?)_l2/,'$1_new_l2')});S.go();
