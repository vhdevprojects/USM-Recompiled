'use strict';const USM_ROOT=require('../../../../root.js');
if(require.main===module)require('./low.js')();
// node suit.js <id,id | venom/id | carnage/id> [2048 = quick draft | 4096] : ONE command per costume: paint, export, four pictures today -> new in out/final_<id>_*.png
const{execFileSync:x}=require('child_process'),fs=require('fs'),P=require('path'),B=require('./bakesuit.js'),O={cwd:__dirname,stdio:'inherit'},D=__dirname+'/../data/',G=(USM_ROOT+'test-game/mods/suits/');
for(const a of process.argv[2].split(',')){require('./low.js')();const[f,i]=a.includes('/')?a.split('/'):['spider',a],out=P.resolve(__dirname,'../baked',f,i)+'/';
 if(process.env.SHOTS){/* SHOTS=1: painted pictures stay, only mesh and the four pictures are made again */}
 else if(f==='spider')B.run(i,+process.argv[3]||4096);
 else{/* own painter suits/<figure>/<id>.paint.js (exports a function (outDir,size)), otherwise the picture of today with the new material */fs.mkdirSync(out,{recursive:true});const p=P.resolve(__dirname,'../suits',f,i+'.paint.js');if(fs.existsSync(p))require(p)(out,+process.argv[3]||4096);for(const k of['body','eye','mouth'])if(!fs.existsSync(out+k+'.dds')&&fs.existsSync(G+a+'/'+k+'.dds'))fs.copyFileSync(G+a+'/'+k+'.dds',out+k+'.dds')}
 /* costumes with a model of their own: today = that model, without a costume */{const m=f==='spider'&&(require('./newsuits.js')[i]||{}).model;if(!m||!fs.existsSync(D+m+'_old.ufig'))x('node',['export.js',m||f+'/'+i],{...O,env:{...process.env,OLDONLY:'1'},stdio:'ignore'})}x('node',['export.js',f+'/'+i+'+'],{...O,stdio:'ignore'});x('node',['one.js',f+'/'+i],O);
 if(!process.env.KEEP){/* only the big temporary pictures of this very costume; others may be working beside */const E=i.replace(/[^\w]/g,'.'),R=new RegExp('^(new-)?'+f+'-(.*-)?'+E+'(\\d\\.\\d\\d|-|_old|_new|_l\\d|\\.raw)');for(const q of fs.readdirSync(D))if(R.test(q)&&(q.endsWith('.raw')||/_new_l1\./.test(q)||process.env.CLEAN))fs.rmSync(D+q,{force:true})}}
