const USM_ROOT=require('../../../root.js');// Makes for every base figure: original textures as PNG, UV mesh per texture, model as OBJ. Use: node basemodels.js
const K=require((USM_ROOT+'work/carnage/tools/pk.js')),L=K.L,fs=require('fs');
const OUT=(USM_ROOT+'work/suits/basemodels/');
const FIG={spider:['ULTIMATE_SPIDERMAN','ULTIMATE_SPIDERMAN'],venom:['VENOM','VENOM'],carnage:['CH_VWR_CARNAGE','CARNAGE'],blacksuit:['USM_BLACKSUIT_COSTUME','USM_BLACKSUIT']};
const G=K.parse('GAME');
const COL=[[255,64,64],[64,200,64],[80,120,255],[230,200,0],[230,0,230],[0,210,210],[255,140,0],[150,90,255],[120,255,120],[255,150,190]];
for(const f in FIG){const [p,n]=FIG[f],q=K.parse(p),dir=OUT+f+'/';fs.mkdirSync(dir,{recursive:true});
 const e=q.tl.meshfile.find(m=>K.nm(m.h).toUpperCase()===n),b=q.b.subarray(e.off,e.off+e.size),u=k=>b.readUInt32LE(k),fl=k=>b.readFloatLE(k),str=k=>b.subarray(k+4,k+32).toString('latin1').split('\0')[0];
 const tex=name=>{for(const o of [q,G]){const r=o.tl.tex.find(r=>K.nm(r.h).toLowerCase()===name.toLowerCase());if(r)return Buffer.from(o.b.subarray(r.off,r.off+r.size))}};
 const uv={},done={};let lod=0;const obj=['mtllib '+f+'.mtl'],mtl=[];let base=1;
 for(let i=0;i<u(8);i++){if(u(0x20+i*12)>>>24!==2)continue;const m=u(0x24+i*12);
  for(let s=0;s<u(m+8);s++){const row=u(m+12)+s*8,so=u(row+4),mat=u(row)||0;
   let mo=u(so);// pointer to the name of a material or to a material
   let mname=str(mo>0&&mo<b.length?mo:u(row));
   let mm=0;for(let j=0;j<u(8);j++)if(u(0x20+j*12)>>>24===1&&str(u(0x28+j*12))===mname)mm=u(0x24+j*12);
   if(!mm){console.log('no material',f,s,mname);continue;}
   const tn=str(u(mm+0x18)),shader=str(u(mm+4)),st=u(so+0x48),vc=u(so+0x38),vo=u(so+0x3c),ic=u(so+0x2c),io=u(so+0x30);
   const P=[];for(let v=0;v<vc;v++){const a=vo+v*st;P.push([fl(a),fl(a+4),fl(a+8),fl(a+12),fl(a+16),fl(a+20),fl(a+24),fl(a+28)])}
   const T=[];const type=u(so+0x28);for(let k=0;k+2<ic;k++){const x=b.readUInt16LE(io+k*2),y=b.readUInt16LE(io+k*2+2),z=b.readUInt16LE(io+k*2+4);if(x!==y&&y!==z&&x!==z)T.push(k&1?[y,x,z]:[x,y,z])}
   let a0=9,a1=9,b0=-9,b1=-9;for(const v of P){a0=Math.min(a0,v[6]);b0=Math.max(b0,v[6]);a1=Math.min(a1,v[7]);b1=Math.max(b1,v[7])}
   if(lod<3)console.log(f,'LOD',lod,'s',s,mname,shader,tn,'prim',type,'verts',vc,'tris',T.length,'uv',[a0,b0,a1,b1].map(x=>x.toFixed(3)).join(' '));
   if(lod===0){(uv[tn]=uv[tn]||[]).push({P,T,s,mname});obj.push('g s'+s+'_'+mname.replace(/ /g,'_'),'usemtl '+tn);mtl.push(tn);
    for(const v of P)obj.push('v '+v.slice(0,3).map(x=>x.toFixed(5)).join(' '),'vn '+v.slice(3,6).map(x=>x.toFixed(4)).join(' '),'vt '+v[6].toFixed(5)+' '+(1-v[7]).toFixed(5));
    for(const t of T)obj.push('f '+t.map(x=>{x+=base;return x+'/'+x+'/'+x}).join(' '));base+=vc;}
   if(!done[tn]){done[tn]=1;const d=tex(tn);if(d){try{const im=L.decodeDDS(d);fs.writeFileSync(dir+tn+'.png',L.encodePNG(im))}catch(x){console.log(tn,x.message)}}}
   const sn=str(u(mm+0x20));if(!done[sn]){done[sn]=1;const d=tex(sn);if(d){fs.writeFileSync(dir+sn+'.dds',d);const im=L.decodeDDS(d);fs.writeFileSync(dir+sn+'.png',L.encodePNG(im))}}
  }lod++;}
 fs.writeFileSync(dir+f+'.obj',obj.join('\n'));fs.writeFileSync(dir+f+'.mtl',[...new Set(mtl)].map(t=>'newmtl '+t+'\nKd 1 1 1\nmap_Kd '+t+'.png').join('\n'));
 for(const tn in uv){let im;try{im=L.decodePNG(fs.readFileSync(dir+tn+'.png'))}catch(x){continue}
  const W=1024,H=Math.max(256,Math.round(W*im.h/im.w)),o=new Uint8Array(W*H*4);for(let y=0;y<H;y++)for(let x=0;x<W;x++){const s=((y*im.h/H|0)*im.w+(x*im.w/W|0))*4,d=(y*W+x)*4;for(let c=0;c<3;c++)o[d+c]=im.data[s+c]*.6;o[d+3]=255}
  for(const g of uv[tn]){const c=COL[g.s%10];const L2=(p,r)=>{const n=Math.max(1,Math.ceil(Math.max(Math.abs(p[6]-r[6])*W,Math.abs(p[7]-r[7])*H)));if(n>4000)return;for(let i=0;i<=n;i++){let x=(p[6]+(r[6]-p[6])*i/n),y=(p[7]+(r[7]-p[7])*i/n);x=Math.floor((x-Math.floor(x))*W);y=Math.floor((y-Math.floor(y))*H);const d=(y*W+x)*4;o[d]=c[0];o[d+1]=c[1];o[d+2]=c[2]}};
   for(const t of g.T){L2(g.P[t[0]],g.P[t[1]]);L2(g.P[t[1]],g.P[t[2]]);L2(g.P[t[2]],g.P[t[0]])}}
  fs.writeFileSync(dir+'uv_'+tn+'.png',L.encodePNG({w:W,h:H,data:o}))}
}
