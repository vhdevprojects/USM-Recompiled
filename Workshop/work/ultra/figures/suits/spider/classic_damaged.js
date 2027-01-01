// Classic Suit damaged (2018): faded classic, long thin cracks from the upper chest to the belly, small torn white emblem, tears at thigh and knee, dirt. Sources: refs/A.json
const C=require('./classic.js');
module.exports={...C,sign:{...C.sign,front:{shape:'raimi',scale:.58,y:.415},back:{y:.335,shape:{fillM:['M0 4.6L2.2 4.2L4.0 2.4L4.6 0L4.0 -2.6L2.2 -4.4L0 -4.8'],stroke:[['M2.6 3.4L5.0 5.4L4.6 7.8',[1.1,1.0,.6]],['M3.6 1.8L6.8 2.8L7.6 5.0',[1.1,1.0,.6]],['M3.8 -1.4L6.8 -2.0L7.8 -4.2',[1.1,1.0,.6]],['M2.8 -3.4L5.2 -5.4L5.0 -8.0',[1.1,1.0,.6]]]}},color:'#d9d6cfw',backColor:'#a52422'},
paint:(T,old)=>{const{I,ss}=T,{LA,as,recol}=require('./_a.js')(T),K=require('../../suitart/spider/suitlist.js').find(s=>s.id==='classic');
const vo=as({stroke:[['M-5.4 47.4L-3.2 44.6L-.6 42.8L.8 40.4L.2 38.4',[.25,.75,1.1,.8,.2]],['M-13.6 43.4L-11.0 40.6L-7.6 39.2L-5.0 35.4L-1.4 33.8L2.6 31.6',[.2,.7,1.15,1.0,.8,.15]],['M-7.6 39.2L-6.6 42.0',[.7,.1]],['M-6.0 27.6L-4.2 24.6L-.6 23.0L1.6 19.8L5.6 18.2',[.15,.7,.95,.7,.12]],['M12.8 27L14.8 24.4',[.2,.7,.1]]]}),
hi=as({stroke:[['M11.8 37.6L14.6 36.0L16.6 36.4',[.2,1.3,.2]],['M-4 24L-6.6 21.6L-7.2 19',[.12,.6,.1]]]}),bL=as({stroke:[['M4.6 -21.6L7.2 -23.6L10.8 -24.2',[.2,1.7,.25]],['M5.6 -45.0L8.6 -46.6L12.6 -46.0',[.2,1.9,.3]],['M9.4 -31L10.6 -35',[.1,.6,.1]]]}),bR=as({stroke:[['M10.4 -27L12.0 -31.6',[.12,.7,.1]],['M6.4 -60L8.6 -63.4',[.12,.7,.1]]]}),
aL=as({stroke:[['M36 -1L39.4 1.4L43 1.8',[.15,1.1,.15]]]}),aR=as({stroke:[['M27 1.6L30 .2L32.4 -1.6',[.15,.9,.15]]]});
return c=>{const bk=c.zone==='torso'&&c.z<0;K.paint(c);const z=c.zone,y=c.y,L=c.x>=0;let t=9;
 const sy=bk&&c.sg<.0005&&c.sg!==undefined;// faded: blue to a dusty mid blue, red to brick
 const[r,g,b]=c.col;if(!c.eye&&!sy){if(b>r*1.25)c.mix('#1d3c70',.70);else if(r>g*2)c.mix('#a3231f',.42);else if(bk&&r+g+b<70&&c.ax>.012&&y<.44)c.mix('#1b3a68',.75)}
 if(z==='torso')t=(c.z>0?vo:hi)(c.z>0?c.cu:c.bu,y);if(z==='arm')t=(L?aL:aR)(c.ax,c.arm*.045);if(z==='leg')t=(L?bL:bR)(LA(c)*.066,y);
 const m=.5+.5*Math.sin(c.x*31+2*Math.sin(y*17))*Math.sin(y*23+c.z*29);if(t>.004&&!c.eye)c.mix('#5c4d40',.08+.20*m*m*m);
 if(t<9&&!c.eye){c.shape(t-.0022,'#3a1210');c.shape(t,'#c08a6a');c.shape(t+.0028,'#d8a684')}}}};
