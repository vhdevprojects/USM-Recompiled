'use strict';
// Eye from two outlines: glass GL and frame FR (corners stay sharp where two curves meet; units cm across the face and height). The frame stays below 11.7 across the face: beyond it the crease of the temple stretches it.
// lens2({glass,frame,color,shade,rim,tip}) wraps the paint of a costume; needs oldEyes:false. tip = {path,color}: a second colour on the point of the frame.
module.exports=(o,own)=>(T,old)=>{const S=d=>T.V.shape({sym:true,scale:.01,res:1200,fill:[d]}),gl=S(o.glass),fr=S(o.frame),tp=o.tip&&S(o.tip.path),p=own?own(T,old):c=>old.paint(c);
 return c=>{p(c);const y=c.y;if((c.zone==='head'||c.eye)&&c.z>.02&&y>.56&&y<.76&&!(c.z<.07&&c.ax<.05)){const r=fr(c.fu,y);if(r>.02)return;const e=gl(c.fu,y);c.own=true;c.shape(r,o.rim||'#0b0b0e');if(tp)c.shape(Math.max(tp(c.fu,y),r+.0008,.0010-e),o.tip.color);c.shape(e,o.color||'#eef3f8w');c.shape(Math.max(e,.0008-gl(Math.abs(c.fu)+.0012,y+.0080)),o.shade||'#aebbcdw');T.lensAt(c,e,r)}}};
