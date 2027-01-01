// node tools/paths.js <list> <keys> [seconds] [name,name...]   shot list -> camera keys for the viewer (city.exe "size ..." "@keys" "film name fps kbit")
// One shot per line:  name  eye x y z  target x y z  fov  hour  side  [rain wet]     fov vertical in degrees, side 1 or -1; # starts a remark
// Every shot goes slowly through the three views of the photo mode: the chosen one, 15 percent closer, 10 degrees around the target and a little higher.
// Two keys .01 s apart are a cut: the viewer blends nothing across it and lets light and reflections settle first.
const fs=require('fs'),[,,A,B,S,N]=process.argv;if(!B){console.log('node tools/paths.js <list> <keys> [seconds] [names]');process.exit(1)}
const sec=+(S||9),want=N?new Set(N.split(',')):null;if(!(sec>=1)){console.log('seconds: at least 1');process.exit(1)}
const mix=(a,b,k)=>a+(b-a)*k,ease=k=>k*k*(3-2*k);let t=0,out=[],made=[],bad=0;
fs.readFileSync(A,'utf8').split(/\r?\n/).forEach((l,no)=>{l=l.replace(/#.*/,'').trim();if(!l)return;const w=l.split(/\s+/),v=w.slice(1).map(Number);
 if(v.length<9||v.some(x=>!isFinite(x))||v[6]<=1||v[6]>=170){console.log('line',no+1,'not understood');bad++;return}if(want&&!want.has(w[0]))return;
 const e=v.slice(0,3),g=v.slice(3,6),[fov,hour,side,rain=0,wet=0]=v.slice(6),d=e.map((x,i)=>x-g[i]),len=Math.hypot(...d);if(len<.1){console.log('line',no+1,'eye and target are the same');bad++;return}
 // around the target, so the distance does not dip on the way from one view to the next
 const at=k=>{const near=k<.5?mix(1,.85,ease(k*2)):mix(.85,1,ease(k*2-1)),turn=k<.5?0:ease(k*2-1),a=10*Math.PI/180*turn*side,c=Math.cos(a),s=Math.sin(a);return[g[0]+(d[0]*c+d[2]*s)*near,g[1]+d[1]*near+Math.max(1,len*.06)*turn,g[2]+(-d[0]*s+d[2]*c)*near]};
 const n=Math.max(8,Math.round(sec*2));for(let i=0;i<=n;i++){const p=at(i/n);out.push('key '+[t+sec*i/n,...p,...g,fov,hour,rain,wet].map(x=>x.toFixed(3)).join(' ')+';')}made.push(`${w[0]} ${t.toFixed(2)}..${(t+sec).toFixed(2)} s`);t+=sec+.01});
if(want)for(const x of want)if(!made.some(m=>m.startsWith(x+' '))){console.log('no shot named',x);bad++}
if(!out.length){console.log('nothing to do');process.exit(1)}fs.writeFileSync(B,out.join('\n')+'\n');console.log(made.join('\n'));process.exit(bad?1:0);
