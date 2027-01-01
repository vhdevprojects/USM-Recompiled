// node idle.js <script> args   runs a script and all its children at the lowest priority
const os=require('os');os.setPriority(0,19);const r=require('child_process').spawnSync(process.execPath,process.argv.slice(2),{stdio:'inherit',windowsHide:true});process.exit(r.status);
