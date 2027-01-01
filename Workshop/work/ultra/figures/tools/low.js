'use strict';
// Rules of work\ultra\PC-RULES.md: lowest priority (children inherit it) and waiting while measurements run. Use: require('./low.js')() before every heavy step.
const os=require('os'),fs=require('fs'),Q=__dirname+'/../../QUIET';
// announced windows, local time: [from, to]; new ones are added here or by the file QUIET
const WIN=[['2026-12-28T08:23:00','2026-12-28T08:37:00']];
const quiet=()=>fs.existsSync(Q)||WIN.some(([a,b])=>{const n=Date.now();return n>=+new Date(a)&&n<+new Date(b)});
const low=()=>{try{os.setPriority(0,os.constants.priority.PRIORITY_LOW)}catch(e){}};
low();
module.exports=()=>{low();if(!quiet())return;process.stderr.write('quiet time (PC-RULES.md): waiting\n');const a=new Int32Array(new SharedArrayBuffer(4));while(quiet())Atomics.wait(a,0,0,5000);process.stderr.write('going on\n')};
