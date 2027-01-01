'use strict';
if(require.main===module)require('./low.js')();
// node headviews.js <id> : close head, front and three-quarter, today -> new (after KEEP=1 node suit.js <id>)
const S=require('./shots.js'),fs=require('fs');S.TOP.spider.head=p=>p[5]>.55&&Math.abs(p[4])<.2;for(const i of process.argv.slice(2))for(const[k,y]of[['front',-8],['threequarter',48]])S.pair('spider-'+i,{pose:S.PO.spider.idle,yaw:y,cut:'head',rt:'New',file:`final_${i}_head_${k}.png`});
S.job.forEach((l,i)=>{S.job[i]=l.replace(/^(view 1280 \S+ \S+ \S+ .*?\/[a-z]+-[a-z_0-9]+?)_l2/,'$1_new_l2')});S.go();
