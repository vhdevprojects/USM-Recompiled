// Electrically Insulated Suit (2018 game): charcoal navy rubber, slim emblem of two linked diamonds, steel plates at upper arm and calf, metal stud at the temple. Sources: refs/A.json
module.exports={tone:false,web:{kind:'flat'},lens:{frame:.0048,inset:.002,rim:.0009,depth:.0005,curve:.55,kind:'mesh'},
paint:(T,old)=>{const{I,U}=T,{recol,kpf,vs,LA}=require('./_a.js')(T),B='#323d50';
const o1=vs({fill:['M0 49L6 44.2L5.2 37.6L0 31.6L-5.2 37.6L-6 44.2Z']}),o2=vs({fill:['M0 47.4L6.2 40.6L4 36.8L11 29L0 16L-11 29L-4 36.8L-6.2 40.6Z']});
const n1=vs({stroke:[['M0 46.6L5.0 42.6L-.9 38.6L-3.3 35.4L0 31.8L3.3 35.4L.9 38.6L-5.0 42.6L0 46.6',[.85,.85]]]}),n2=vs({stroke:[['M0 46.4L7.0 40.0L-1.0 32.6L-5.6 27.8L0 21.4L5.6 27.8L1.0 32.6L-7.0 40.0L0 46.4',[1.15,1.15]]],fill:['M0 35.4L1.5 33.6L1.1 30.6L0 29.0L-1.1 30.6L-1.5 33.6Z']});
return c=>{const leg=c.zone==='leg'&&c.y<-.60;recol(c,{'#435775':leg?'#51637c':B,'#8b9ebb':'#64748c','#3c4b63':'#93a1b4','#2c313c':'#1a1d24','#8f1b22':'#a01f27','#f0686a':'#dc4a4c'},()=>old.paint(c));
 if(c.zone==='torso'){const f=c.z>0,u=f?c.cu:c.bu;if(f&&o1(u,c.y)<0||!f&&o2(u,c.y)<0){c.fill(B);if(!f){const w=I(Math.abs(u)-.004-.10*Math.max(0,.17-c.y),-1);if(w<0)c.fill('#1d2430')}}const e=(f?n1:n2)(u,c.y);c.shape(e-.0022,'#12151c');c.shape(e,'#c9252ds');c.shape(e+.0032,'#ec5a58s')}
 if(kpf(c)&&c.ax>.06&&c.rs>.002){const r=Math.hypot(c.z-.105,c.y-.700)-.0115;c.shape(r,'#5a616d',{line:.0028});c.shape(r+.0035,'#b9c0ca')}}}};
