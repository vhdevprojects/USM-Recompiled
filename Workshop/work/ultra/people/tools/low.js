'use strict';
// PC-RULES.md: lowest priority, and wait while the quiet window (work\ultra\QUIET) is there. Use: require('./low.js')() before every heavy step.
const os=require('os'),fs=require('fs'),Q=__dirname+'/../../QUIET';
module.exports=()=>{try{os.setPriority(0,os.constants.priority.PRIORITY_LOW)}catch(e){}if(!fs.existsSync(Q))return;process.stderr.write('quiet window: waiting\n');const a=new Int32Array(new SharedArrayBuffer(4));while(fs.existsSync(Q))Atomics.wait(a,0,0,5000);process.stderr.write('going on\n')};
