// Helpers for corrections on top of an existing painter (not a costume). eye(): own lens and rim; webs(): changes the web drawing of the old painter for one call
exports.eye=(T,o)=>{const S=(p)=>Array.isArray(p)?T.V.shape({sym:true,fill:[T.V.smooth(p[0],p[1]||[])],stroke:p[2]||[]}):null,le=S(o.le),fr=S(o.fr),I=T.I;
 return c=>{if(!(c.zone==='head'||c.eye))return;const y=c.y,u=Math.abs(c.fu);if(o.base&&(c.eye||o.cover&&c.z>.0&&T.F.lens(c.fu,y)<o.cover)){c.fill(o.base);if(o.web)c.drawWeb(-1,o.web)}
  if(!(c.z>0&&y>.545))return;const e=le(u,y),r=fr?fr(u,y):e-o.wide;c.ls=9;c.rs=9;T.lensAt(c,e,r);if(o.before)o.before(c,e,r,u,y);
  c.shape(r-.0020,o.edge||'#0a0a0c');c.shape(r,o.rim);if(o.rimHi)c.line(r+.0034,.0017,o.rimHi,I(r+.002,o.rimHiFrom===undefined?.648-y+.25*(u-.06):o.rimHiFrom-y));
  if(o.ring)c.shape(e-o.ring[0],o.ring[1]);c.shape(e-.0010,o.inner||'#0a0a0c');c.shape(e,o.white);if(o.shade)c.shape(I(e,-le(u+.001,y+(o.shadeH||.009))),o.shade);if(o.after)o.after(c,e,r,u,y)}};
exports.webs=(c,fn,run)=>{const P=Object.getPrototypeOf(c);c.drawWeb=(d,q)=>{const n=fn(d,q||{});if(n)for(const[a,b]of n)P.drawWeb.call(c,a,b)};try{run()}finally{delete c.drawWeb}};
exports.shapes=(c,fn,run)=>{const P=Object.getPrototypeOf(c);c.shape=(d,col,q)=>P.shape.call(c,fn(d,col),col,q);try{run()}finally{delete c.shape}};
