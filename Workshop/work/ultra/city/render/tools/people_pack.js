'use strict';
// node people_pack.js : the 17 passers-by of work\ultra\people -> people.bin (corners, bones, compressed pictures). Reads only.
const fs=require('fs'),path=require('path'),P=path.join(__dirname,'../../../people/'),D=P+'data/',out=path.join(__dirname,'../people.bin');
const A=require(P+'tools/people.js'),K=require(P+'tools/paint.js'),F=fs.readFileSync(P+'walk/figures.txt','utf8').trim().split(/\r?\n/).map(s=>s.trim());
const IR=[[78,52,34],[104,92,54],[92,122,142]],parts=[];const w=b=>parts.push(b),u=(...a)=>{const b=Buffer.alloc(a.length*4);a.forEach((x,i)=>b.writeUInt32LE(x>>>0,i*4));w(b)};
const raw=f=>{const b=fs.readFileSync(D+f);return{w:b.readUInt32LE(0),h:b.readUInt32LE(4),data:b.subarray(8)}};
const halve=im=>{const W=im.w>>1,H=im.h>>1,d=new Uint8Array(W*H*4),s=im.data,q=im.w*4;for(let y=0;y<H;y++)for(let x=0;x<W;x++)for(let c=0;c<4;c++){const o=y*2*q+x*8+c;d[(y*W+x)*4+c]=(s[o]+s[o+4]+s[o+q]+s[o+q+4]+2)>>2}return{w:W,h:H,data:d}};
const major=im=>{const W=im.w>>1,H=im.h>>1,d=new Uint8Array(W*H*4),s=im.data,q=im.w*4;for(let y=0;y<H;y++)for(let x=0;x<W;x++){const o=y*2*q+x*8,v=[s[o],s[o+4],s[o+q],s[o+q+4]];let b=v[0],n=0;for(const a of v){const c=v.filter(z=>z===a).length;if(c>n)n=c,b=a}d[(y*W+x)*4]=b}return{w:W,h:H,data:d}};
const p565=(r,g,b)=>(Math.max(0,Math.min(31,Math.round(r*31/255)))<<11)|(Math.max(0,Math.min(63,Math.round(g*63/255)))<<5)|Math.max(0,Math.min(31,Math.round(b*31/255)));
const u565=c=>[(c>>11)*255/31,(c>>5&63)*255/63,(c&31)*255/31];
function bc1(im){const W=im.w,H=im.h,bw=Math.max(1,W>>2),bh=Math.max(1,H>>2),o=Buffer.alloc(bw*bh*8),px=new Float64Array(48),ix=new Uint8Array(16);
 for(let by=0;by<bh;by++)for(let bx=0;bx<bw;bx++){let m=[0,0,0];for(let i=0;i<16;i++){const x=Math.min(W-1,bx*4+(i&3)),y=Math.min(H-1,by*4+(i>>2)),q=(y*W+x)*4;for(let c=0;c<3;c++)m[c]+=px[i*3+c]=im.data[q+c]}m=m.map(v=>v/16);
  let xx=0,xy=0,xz=0,yy=0,yz=0,zz=0;for(let i=0;i<16;i++){const a=px[i*3]-m[0],b=px[i*3+1]-m[1],c=px[i*3+2]-m[2];xx+=a*a;xy+=a*b;xz+=a*c;yy+=b*b;yz+=b*c;zz+=c*c}
  let d=[.6,.6,.5];for(let k=0;k<5;k++){const a=[xx*d[0]+xy*d[1]+xz*d[2],xy*d[0]+yy*d[1]+yz*d[2],xz*d[0]+yz*d[1]+zz*d[2]],l=Math.hypot(...a);if(l<1e-6)break;d=a.map(v=>v/l)}
  let lo=1e9,hi=-1e9;for(let i=0;i<16;i++){const t=(px[i*3]-m[0])*d[0]+(px[i*3+1]-m[1])*d[1]+(px[i*3+2]-m[2])*d[2];lo=Math.min(lo,t);hi=Math.max(hi,t)}
  const e=(hi-lo)/32;let a=m.map((v,c)=>v+d[c]*(hi-e)),b=m.map((v,c)=>v+d[c]*(lo+e)),best=1e18,B0=0,B1=0,BI=new Uint8Array(16);
  for(let k=0;k<3;k++){let c0=p565(...a),c1=p565(...b);if(c0<c1){[c0,c1]=[c1,c0];[a,b]=[b,a]}const q0=u565(c0),q1=u565(c1);let err=0,aa=0,ab=0,bb=0;const ra=[0,0,0],rb=[0,0,0];
   for(let i=0;i<16;i++){let bd=1e18,bj=0;for(let j=0;j<4;j++){const s=[1,0,2/3,1/3][j];let dd=0;for(let c=0;c<3;c++){const v=q0[c]*s+q1[c]*(1-s)-px[i*3+c];dd+=v*v}if(dd<bd)bd=dd,bj=j}if(c0===c1)bj=0;ix[i]=bj;err+=bd;const s=[1,0,2/3,1/3][bj];aa+=s*s;ab+=s*(1-s);bb+=(1-s)*(1-s);for(let c=0;c<3;c++)ra[c]+=s*px[i*3+c],rb[c]+=(1-s)*px[i*3+c]}
   if(err<best){best=err;B0=c0;B1=c1;BI.set(ix)}const D=aa*bb-ab*ab;if(Math.abs(D)<1e-6||err<8)break;a=ra.map((v,c)=>(v*bb-rb[c]*ab)/D);b=rb.map((v,c)=>(v*aa-ra[c]*ab)/D)}
  const q=(by*bw+bx)*8;o.writeUInt16LE(B0,q);o.writeUInt16LE(B1,q+2);let bits=0;for(let i=0;i<16;i++)bits|=BI[i]<<(i*2);o.writeUInt32LE(bits>>>0,q+4)}return o}
// one channel; exact: the ends are 0 and 255, eight steps in between
function bc4(im,ch,exact){const W=im.w,H=im.h,bw=Math.max(1,W>>2),bh=Math.max(1,H>>2),o=Buffer.alloc(bw*bh*8);for(let by=0;by<bh;by++)for(let bx=0;bx<bw;bx++){const v=[];for(let i=0;i<16;i++)v.push(im.data[(Math.min(H-1,by*4+(i>>2))*W+Math.min(W-1,bx*4+(i&3)))*4+ch]);const q=(by*bw+bx)*8;let hi=exact?255:Math.max(...v),lo=exact?0:Math.min(...v),bits=0n;o[q]=hi;o[q+1]=lo;if(hi>lo)v.forEach((a,i)=>{const k=Math.round((hi-a)/(hi-lo)*7);bits|=BigInt(k===0?0:k===7?1:k+1)<<BigInt(i*3)});for(let i=0;i<6;i++)o[q+2+i]=Number(bits>>BigInt(i*8)&255n)}return o}
const mips=(im,down)=>{const l=[im];while(im.w>4&&im.h>4)l.push(im=down(im));return l},put=(l,fmt,enc)=>{const b=l.map(enc);u(fmt,l[0].w,l[0].h,l.length,b.reduce((s,x)=>s+x.length,0));b.forEach(w)};
const oct=(x,y,z)=>{const s=Math.abs(x)+Math.abs(y)+Math.abs(z)||1;x/=s;y/=s;if(z<0){const a=(1-Math.abs(y))*(x>=0?1:-1),b=(1-Math.abs(x))*(y>=0?1:-1);x=a;y=b}return[Math.round(x*32767),Math.round(y*32767)]};
w(Buffer.from('UPPL'));u(1,F.length);let all=0;
for(const n of F){const nb=Buffer.alloc(16);nb.write(n);w(nb);u(A[n].woman?1:0);
 for(const l of['near','mid','far']){const b=fs.readFileSync(D+n+'_a_'+l+'.ufig'),nv=b.readUInt32LE(8),ni=b.readUInt32LE(12),o0=b.readUInt32LE(20),vs=b.readUInt32LE(24),V=Buffer.alloc(nv*40),I=Buffer.alloc(ni*4),eye=new Uint8Array(nv),io=o0+nv*vs;for(const s of fs.readFileSync(D+n+'_a_'+l+'.mat','utf8').split('\n')){const m=s.match(/^draw (\d+) (\d+) (\d+)/);if(m&&m[3]==='2')for(let i=+m[1];i<+m[1]+ +m[2];i++)eye[b.readUInt32LE(io+i*4)]=1}
  for(let i=0;i<nv;i++){const s=o0+i*vs,q=i*40;b.copy(V,q,s,s+12);b.copy(V,q+12,s+24,s+32);V.writeUInt32LE(0xffffffff,q+20);const[a,c]=oct(b.readFloatLE(s+12),b.readFloatLE(s+16),b.readFloatLE(s+20));V.writeInt16LE(a,q+24);V.writeInt16LE(c,q+26);V.writeUInt32LE(eye[i],q+28);b.copy(V,q+32,s+40,s+44);const g=[0,1,2,3].map(k=>Math.round(b.readFloatLE(s+44+k*4)*255));g[g.indexOf(Math.max(...g))]+=255-g.reduce((x,y)=>x+y,0);g.forEach((x,k)=>V[q+36+k]=x)}
  for(let i=0;i<ni;i+=3){I.writeUInt32LE(b.readUInt32LE(io+i*4),i*4);I.writeUInt32LE(b.readUInt32LE(io+i*4+8),i*4+4);I.writeUInt32LE(b.readUInt32LE(io+i*4+4),i*4+8)}u(nv,ni);w(V);w(I)}
 const place=im=>({w:im.w,h:im.h,data:im.data}),toPlace=im=>{for(let i=0;i<im.w*im.h;i++)im.data[i*4]=Math.round(Math.round(im.data[i*4]/36)*255/7);return im};
 put(mips(raw(n+'_n.raw'),halve),1,bc1);put(mips(toPlace(raw(n+'_i.raw')),major),4,i=>bc4(i,0,true));const hasP=fs.existsSync(D+n+'_p.raw');if(hasP)put(mips(raw(n+'_p.raw'),halve),5,i=>{const a=bc4(i,0),b=bc4(i,1),o=Buffer.alloc(a.length*2);for(let k=0;k<a.length;k+=8){a.copy(o,k*2,k,k+8);b.copy(o,k*2+8,k,k+8)}return o});else u(0,0,0,0,0);
 put(mips(raw(n+'_fn.raw'),halve),1,bc1);put(mips(toPlace(raw(n+'_fi.raw')),major),4,i=>bc4(i,0,true));for(const e of IR){const im=K.eyeOf({iris:e},A[n]);put(mips({w:im.w,h:im.h,data:im.data},halve),1,bc1)}
 console.log(n,(parts.reduce((s,x)=>s+x.length,0)/1048576).toFixed(1)+' MB')}
for(const s of['male_Walk','fem_Walk','male_Idl','fem_Idl']){const b=fs.readFileSync(D+s+'.skin');u(b.length);w(b)}
fs.writeFileSync(out,Buffer.concat(parts));
