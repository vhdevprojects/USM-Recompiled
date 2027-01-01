'use strict';
const fs=require('fs'),path=require('path'),zlib=require('zlib');
const ROOT=path.resolve(__dirname,'..');
const GAME=path.resolve(ROOT,'../../test-game');
const TOOLS=path.resolve(ROOT,'../../tools');
// ---- pack parsing -------------------------------------------------------
// header(0x2C): 5*u32 versions, flags, directory_offset, base(=data start) ...
// at directory_offset: 16-byte mash header, resource_directory (0x2BC), arrays.
function packTextures(buf){
  const u32=o=>buf.readUInt32LE(o),u16=o=>buf.readUInt16LE(o);
  const dir=u32(0x18),base=u32(0x1c),m=dir+16;
  const al=(p,n)=>{const r=(p-dir)%n;return r?p+n-r:p;};
  const vec=i=>({n:u16(m+i*8+4),shared:buf[m+i*8+6]});
  for(let i=0;i<3;i++) if(vec(i).shared) throw Error('shared vector '+i);
  let p=al(m+0x2BC,8);
  p=al(p,4)+4*vec(0).n; p=al(p,4);
  p=al(p,8)+16*vec(1).n; p=al(p,4);
  p=al(p,8);
  const out=[];
  for(let i=0;i<vec(2).n;i++,p+=12){
    const t=u32(p+4); if((t&255)!==1) throw Error('bad tex type '+(t&255));
    out.push({hash:u32(p)>>>0,size:t>>>8,off:base+u32(p+8)});
  }
  return out;
}
function loadDict(){
  const d=new Map();
  for(const l of fs.readFileSync(path.join(GAME,'data/packs/pc/string_hash_dictionary.txt'),'latin1').split(/\r?\n/)){
    const m=/^0x([0-9a-f]{8})\t(.+)$/i.exec(l); if(m) d.set(parseInt(m[1],16)>>>0,m[2]);
  }
  return d;
}
const toHash=s=>{let r=0;for(const c of s.toLowerCase()) r=(c.charCodeAt(0)+Math.imul(33,r))>>>0;return r;};
// ---- PNG ----------------------------------------------------------------
const CRC=(()=>{const t=new Int32Array(256);for(let n=0;n<256;n++){let c=n;for(let k=0;k<8;k++)c=c&1?0xedb88320^(c>>>1):c>>>1;t[n]=c;}return t;})();
const crc=b=>{let c=-1;for(let i=0;i<b.length;i++)c=CRC[(c^b[i])&255]^(c>>>8);return(c^-1)>>>0;};
function chunk(t,d){const b=Buffer.alloc(12+d.length);b.writeUInt32BE(d.length,0);b.write(t,4,'latin1');d.copy(b,8);b.writeUInt32BE(crc(b.subarray(4,8+d.length)),8+d.length);return b;}
function encodePNG(im,ch=4,level=3){ // im:{w,h,data RGBA}
  const {w,h,data}=im,raw=Buffer.alloc(h*(w*ch+1));
  for(let y=0;y<h;y++){let o=y*(w*ch+1);raw[o++]=0;let s=y*w*4;
    if(ch===4){raw.set(data.subarray(s,s+w*4),o);}
    else for(let x=0;x<w;x++,s+=4){raw[o++]=data[s];raw[o++]=data[s+1];raw[o++]=data[s+2];}}
  const ih=Buffer.alloc(13);ih.writeUInt32BE(w,0);ih.writeUInt32BE(h,4);ih[8]=8;ih[9]=ch===4?6:2;
  return Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',ih),chunk('IDAT',zlib.deflateSync(raw,{level})),chunk('IEND',Buffer.alloc(0))]);
}
function decodePNG(b){
  let p=8,w,h,ct,bd,id=[],plte,trns;
  while(p<b.length){const n=b.readUInt32BE(p),t=b.toString('latin1',p+4,p+8),d=b.subarray(p+8,p+8+n);p+=12+n;
    if(t==='IHDR'){w=d.readUInt32BE(0);h=d.readUInt32BE(4);bd=d[8];ct=d[9];if(bd!==8||d[12])throw Error('png depth/interlace');}
    else if(t==='IDAT')id.push(d);else if(t==='PLTE')plte=d;else if(t==='tRNS')trns=d;else if(t==='IEND')break;}
  const ch={0:1,2:3,3:1,4:2,6:4}[ct],r=zlib.inflateSync(Buffer.concat(id)),st=w*ch,out=new Uint8Array(w*h*4);
  let prev=new Uint8Array(st),o=0;
  for(let y=0;y<h;y++){const f=r[o++],l=r.subarray(o,o+st);o+=st;
    for(let i=0;i<st;i++){const a=i>=ch?l[i-ch]:0,u=prev[i],c=i>=ch?prev[i-ch]:0;let v=0;
      if(f===1)v=a;else if(f===2)v=u;else if(f===3)v=(a+u)>>1;else if(f===4){const q=a+u-c,pa=Math.abs(q-a),pb=Math.abs(q-u),pc=Math.abs(q-c);v=pa<=pb&&pa<=pc?a:pb<=pc?u:c;}
      l[i]=(l[i]+v)&255;}
    prev=l;let q=y*w*4;
    for(let x=0;x<w;x++,q+=4){const s=x*ch;
      if(ct===6){out[q]=l[s];out[q+1]=l[s+1];out[q+2]=l[s+2];out[q+3]=l[s+3];}
      else if(ct===2){out[q]=l[s];out[q+1]=l[s+1];out[q+2]=l[s+2];out[q+3]=255;}
      else if(ct===3){const k=l[s]*3;out[q]=plte[k];out[q+1]=plte[k+1];out[q+2]=plte[k+2];out[q+3]=trns&&l[s]<trns.length?trns[l[s]]:255;}
      else{out[q]=out[q+1]=out[q+2]=l[s];out[q+3]=ct===4?l[s+1]:255;}}}
  return{w,h,data:out};
}
// ---- DDS ----------------------------------------------------------------
function ddsInfo(b){
  const u=o=>b.readUInt32LE(o),magic=b.toString('latin1',0,4);
  const i={magic,h:u(12),w:u(16),mips:Math.max(1,u(28)),pf:u(80),four:u(84),bpp:u(88),rm:u(92),gm:u(96),bm:u(100),am:u(104),caps2:u(112),data:128};
  i.cube=(i.caps2&0xFE00)!==0;
  if(i.pf&4) i.fmt=b.toString('latin1',84,88);
  else if(i.bpp===32) i.fmt=i.am?'A8R8G8B8':'X8R8G8B8';
  else if(i.bpp===24) i.fmt='R8G8B8';
  else if(i.bpp===16) i.fmt=i.gm===0x7e0?'R5G6B5':i.am===0x8000?'A1R5G5B5':i.am===0xf000?'A4R4G4B4':'16?';
  else if(i.bpp===8) i.fmt=i.pf===0x20000?'L8':i.pf===2?'A8':i.pf===0x20001?'L8A':'P8';
  else i.fmt='?'+i.bpp;
  if(magic==='DDSM'){i.npal=b.readUInt16LE(128);i.palNames=[];
    // palette names (32 bytes each: u32 hash + char[28]) start at 0x88
    for(let k=0;k<i.npal;k++){const o=0x88+32*k;i.palNames.push({hash:u(o)>>>0,name:b.toString('latin1',o+4,o+32).replace(/\0.*$/s,'')});}
    i.palOff=((0x88+32*i.npal)+127)&~127; i.data=i.palOff+1024*i.npal;
  } else if(i.fmt==='P8'){i.npal=1;i.palOff=128;i.data=128+1024;}
  return i;
}
function decodeDDS(b,pal=0){
  const i=ddsInfo(b),{w,h}=i,out=new Uint8Array(w*h*4);let p=i.data;
  if(/^DXT/.test(i.fmt)){
    const d1=i.fmt==='DXT1',c=new Uint8Array(16),A=new Uint8Array(8);
    const bw=Math.max(1,(w+3)>>2),bh=Math.max(1,(h+3)>>2);
    for(let by=0;by<bh;by++)for(let bx=0;bx<bw;bx++){
      let ab=null;if(!d1){ab=p;p+=8;}
      const c0=b.readUInt16LE(p),c1=b.readUInt16LE(p+2),bits=b.readUInt32LE(p+4);p+=8;
      const e=(v,o)=>{const r=v>>11,g=(v>>5)&63,l=v&31;c[o]=(r<<3)|(r>>2);c[o+1]=(g<<2)|(g>>4);c[o+2]=(l<<3)|(l>>2);c[o+3]=255;};
      e(c0,0);e(c1,4);
      if(!d1||c0>c1)for(let k=0;k<3;k++){c[8+k]=(2*c[k]+c[4+k])/3;c[12+k]=(c[k]+2*c[4+k])/3;}
      else for(let k=0;k<3;k++){c[8+k]=(c[k]+c[4+k])>>1;c[12+k]=0;}
      c[11]=255;c[15]=(!d1||c0>c1)?255:0;
      let lo=0,hi=0;
      if(ab!==null&&(i.fmt==='DXT5'||i.fmt==='DXT4')){A[0]=b[ab];A[1]=b[ab+1];
        if(A[0]>A[1])for(let k=1;k<7;k++)A[k+1]=((7-k)*A[0]+k*A[1])/7;else{for(let k=1;k<5;k++)A[k+1]=((5-k)*A[0]+k*A[1])/5;A[6]=0;A[7]=255;}
        lo=b.readUIntLE(ab+2,3);hi=b.readUIntLE(ab+5,3);}
      for(let k=0;k<16;k++){const x=bx*4+(k&3),y=by*4+(k>>2);if(x>=w||y>=h)continue;
        const q=(y*w+x)*4,s=((bits>>>(2*k))&3)*4;out[q]=c[s];out[q+1]=c[s+1];out[q+2]=c[s+2];
        if(ab===null)out[q+3]=c[s+3];
        else if(i.fmt==='DXT5'||i.fmt==='DXT4')out[q+3]=A[(k<8?lo>>(3*k):hi>>(3*(k-8)))&7];
        else out[q+3]=((b[ab+(k>>1)]>>((k&1)*4))&15)*17;}}
    return{w,h,data:out};}
  for(let k=0,q=0;k<w*h;k++,q+=4){let r,g,l,a=255;
    switch(i.fmt){
      case'A8R8G8B8':case'X8R8G8B8':l=b[p];g=b[p+1];r=b[p+2];if(i.am)a=b[p+3];p+=4;break;
      case'R8G8B8':l=b[p];g=b[p+1];r=b[p+2];p+=3;break;
      case'R5G6B5':{const v=b.readUInt16LE(p);p+=2;r=(v>>11)*255/31;g=((v>>5)&63)*255/63;l=(v&31)*255/31;break;}
      case'A1R5G5B5':{const v=b.readUInt16LE(p);p+=2;r=((v>>10)&31)*255/31;g=((v>>5)&31)*255/31;l=(v&31)*255/31;a=(v>>15)*255;break;}
      case'A4R4G4B4':{const v=b.readUInt16LE(p);p+=2;r=((v>>8)&15)*17;g=((v>>4)&15)*17;l=(v&15)*17;a=(v>>12)*17;break;}
      case'L8':r=g=l=b[p++];break;
      case'A8':r=g=l=255;a=b[p++];break;
      case'L8A':r=g=l=a=b[p++];break;
      case'P8':{const e=i.palOff+1024*pal+b[p++]*4;r=b[e];g=b[e+1];l=b[e+2];a=b[e+3];break;}
      default:throw Error('fmt '+i.fmt);}
    out[q]=r;out[q+1]=g;out[q+2]=l;out[q+3]=a;}
  return{w,h,data:out};
}
module.exports={ROOT,GAME,TOOLS,packTextures,loadDict,toHash,encodePNG,decodePNG,ddsInfo,decodeDDS};
