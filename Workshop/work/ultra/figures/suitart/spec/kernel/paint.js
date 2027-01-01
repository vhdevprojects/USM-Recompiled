'use strict';
// Painting tool: a costume is {id,name,...,paint(c)}. paint is called for every pixel of the surface; all distances in units of the figure.
const V=require('./vec.js');
// Colour '#rrggbb' + optional i (ink: large black comic areas) or w (always stays bright: white, neon) or s (large bright areas)
const hex=h=>{if(Array.isArray(h))return h;const c=[1,3,5].map(i=>parseInt(h.slice(i,i+2),16));const m=h[7];c[3]=m==='i'?0:m==='w'?1:m==='s'?.82:.5;return c};const cache=new Map(),H=h=>{let c=cache.get(h);if(!c)cache.set(h,c=hex(h));return c};
// general colour step: comic blue less violet, slate becomes neutral black. Only plain cloth colours, never light or glowing ones
const TC=new Map(),toned=c=>{let q=TC.get(c);if(q)return q;if(TC.size>2e6)TC.clear();q=c.slice();const[R,G,B]=c,M=Math.max(R,G,B),m=Math.min(R,G,B),s=M?(M-m)/M:0;if(B===M&&M>m){let h=240+60*(R-G)/(M-m),v=M,S=s;if(s>.45&&h>221&&h<250&&c[3]!==1){h=Math.max(226,h-6);v*=.92}else if(s>.10&&s<=.45&&h>195&&h<255&&M<115){S*=.35;v*=.80}else{TC.set(c,q);return q}const C=v*S,x=v-C,k=h/60,X=C*(1-Math.abs(k%2-1)),t=k<4?[0,X,C]:k<5?[X,0,C]:[C,0,X];for(let i=0;i<3;i++)q[i]=t[i]+x}TC.set(c,q);return q};
class Ctx{constructor(F,opt){this.F=F;this.col=[0,0,0,.5];this.mask={};this.opt=opt||{};}
 set(x,y,z,nx,ny,nz,px,eye){this.x=x;this.y=y;this.z=z;this.ax=Math.abs(x);this.nx=nx;this.ny=ny;this.nz=nz;this.px=px;this.eye=eye;this._w=null;this._z=null;this._f=null;this._c=null;this._b=null;this._a=null;this.ws=9;this.es=9;this.ls=9;this.own=false;this.sg=undefined;this.rs=9;return this}
 get zone(){return this._z||(this._z=this.F.zone(this.x,this.y,this.z))}
 get fu(){return this._f===null?(this._f=this.F.face(this.x,this.z)):this._f}      // Face: length along the curve
 get arm(){return this._a===null?(this._a=this.F.armA(this.ax,this.y,this.z)):this._a}   // angle around the arm
 get cu(){return this._c===null?(this._c=this.F.chest(this.x,this.z)):this._c}     // chest
 get pu(){const k=Math.max(0,Math.min(1,(this.y-.42)/.05));return Math.abs(this.z>0?this.cu:this.bu)*(1-k)+this.ax*k}  // Chest/back, straight towards the shoulder
 get bu(){return this._b===null?(this._b=this.F.back(this.x,this.z)):this._b}      // back
 mix(c,a){if(a<=0)return;c=H(this.swap?this.sw(c):c);if(this.tone)c=toned(c);if(a>1)a=1;const k=this.col;k[0]+=(c[0]-k[0])*a;k[1]+=(c[1]-k[1])*a;k[2]+=(c[2]-k[2])*a;k[3]+=((c[3]===undefined?.5:c[3])-k[3])*a}
 /* web lines are kept as an exact distance (metres to the edge of the line), later shapes cover them */
 cover(d){if(this.ws<9&&-d>this.ws)this.ws=-d}
 sw(c){if(typeof c!=='string')return c;const n=this.swap[c]||this.swap[c.slice(0,7)];return n?n.length>7?n:n+c.slice(7):c}
 fill(c){this.ws=9;c=H(this.swap?this.sw(c):c);if(this.tone)c=toned(c);this.col[0]=c[0];this.col[1]=c[1];this.col[2]=c[2];this.col[3]=c[3]===undefined?.5:c[3]}
 cov(d){return .5-d/this.px}
 // Area with an optional outline (centred on the edge)
 shape(d,c,o){if(c&&d===this.sg&&(this.sgB?this.signCB:this.signC))c=this.sgB?this.signCB:this.signC;if(c){this.cover(d);/* bright places of the face are lenses, when the costume draws them itself */if(!this.own&&d<this.ls&&typeof c==='string'&&c[7]==='w'&&this.y>.56&&this.zone==='head'&&this.z>.02)this.ls=d;this.mix(c,this.cov(d))}if(o&&o.line)this.line(d,o.line,o.lineColor||'#0a0a0c')}
 line(d,w,c='#0a0a0c',clip){const px=this.px;let a=Math.min(1,w/px,.5-(Math.abs(d)-w/2)/px);if(clip!==undefined)a=Math.min(a,this.cov(clip));else this.cover(Math.abs(d)-w/2);this.mix(c,a)}
 // Distance to the nearest web line (continuous in 3D, so no jump at UV seams)
 web(o){o=o||{};if(this.loose&&this.loose!==1){const l=this.loose,z=this.zone,e=(v,q)=>Math.max(q,Math.round(v/l/q)*q);o={...o};/* wider mesh, line count stays symmetrical */if(z==='head'){o.head=e(o.head||20,4);o.headRing=(o.headRing||.034)*l}else if(z==='torso'){o.torso=e(o.torso||32,2);o.torsoRing=(o.torsoRing||.036)*l}else if(z==='arm'){o.arm=e(o.arm||10,2);o.armRing=(o.armRing||.033)*l}else if(z==='leg'){o.leg=e(o.leg||12,2);o.legRing=(o.legRing||.045)*l}else o.fingRing=(o.fingRing||.022)*l}if(this.grid)o={...o,...this.grid};const k=o.key||'std';if(this._w&&this._w.k===k)return this._w.d;const z=o.zone||this.zone,F=this.F,f=z.startsWith('finger')?F.finger[+z[6]]:F.web[z];const x=this.ax,y=this.y,q=this.z,e=.0006,p=f(x,y,q,o);
  const s=this.x<0?-1:1,nx=this.nx*s,ny=this.ny,nz=this.nz;const w=v=>v-Math.round(v);
  const g=[f(x+e,y,q,o),f(x-e,y,q,o),f(x,y+e,q,o),f(x,y-e,q,o),f(x,y,q+e,o),f(x,y,q-e,o)];const r=[0,0];
  for(let i=0;i<2;i++){let a=w(g[0][i]-g[1][i])/(2*e),b=w(g[2][i]-g[3][i])/(2*e),c=w(g[4][i]-g[5][i])/(2*e);const n=a*nx+b*ny+c*nz;a-=n*nx;b-=n*ny;c-=n*nz;const G=Math.hypot(a,b,c);r[i]=Math.abs(w(p[i]))/Math.max(4,G);/* no small closed rings where the ring pattern turns round at the back of the head */if(i&&z==='head'&&q<.03&&y>.6&&G<9)r[1]=1}
  /* the lines of the foot end at the last ring before the tip of the toes: no star there (toeStar:true brings it back) */if(z==='leg'&&q>.12&&y<-1&&!o.toeStar&&p[1]>Math.floor(.285/(o.legRing||.045))+50){r[0]=1;if(p[1]>Math.floor(.285/(o.legRing||.045))+50.5)r[1]=1}
  if(z==='head'&&p[1]<1){const k=Math.round(p[0]);if(k&1||p[1]<.55&&k&3)r[0]=1}if(F.seam&&!o.noseam)r[1]=Math.min(r[1],F.seam(x,y,q));
  const kk=o.round===undefined?.0035:o.round,h=Math.max(0,kk-Math.abs(r[0]-r[1]))/kk;const d=Math.min(r[0],r[1])-h*h*kk/4;this._w={k,d};this.sd=r[0]<=r[1]?((p[0]-Math.round(p[0])>=0)!==(this.x<0)?1:0):(p[1]-Math.round(p[1])>=0?1:0);{const v=(p[0]-Math.round(p[0])>=0)!==(this.x<0),q=p[1]-Math.round(p[1])>=0;this.kn=v!==q&&Math.abs(r[0]-r[1])<.0042&&d<.0075}return d}
 // Draw the web inside clip (<0); core = bright middle of the line
 drawWeb(clip,o){o=o||{};if(clip>this.px*2)return;const col=o.core?'core':o.color||'#0a0a0c';if(this.count)this.count.set(col,(this.count.get(col)||0)+1);if(this.main===col){const w=this.webW||(o.core?.0028:o.w||.0034),e=Math.max(this.web(o)-w/2,clip);if(e<this.ws)this.ws=e;this.wsum=(this.wsum||0)+w;this.wn=(this.wn||0)+1;return}const d=this.web(o),w=o.w||.0034,px=this.px,cc=this.cov(clip);const a=(W)=>Math.min(1,W/px,.5-(d-W/2)/px);this.mix(o.color||'#0a0a0c',Math.min(cc,a(w)));if(o.core)this.mix(o.coreColor,Math.min(cc,a(o.core)))}
 // painted comic shine: the part whose surface faces the direction dir
 sheen(dir,lo,c,clip){const l=Math.hypot(...dir),q=(this.nx*dir[0]+this.ny*dir[1]+this.nz*dir[2])/l;let a=(q-lo)/.02+.5;if(clip!==undefined)a=Math.min(a,this.cov(clip));this.mix(c,a)}
}
const U=Math.min,I=Math.max;
module.exports={toned,Ctx,V,U,I,sub:(a,b)=>Math.max(a,-b),hex};
