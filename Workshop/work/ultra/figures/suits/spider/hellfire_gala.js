// Hellfire Gala 2022 (design sheet front and back): glowing red spider on the right shoulder, long white web lenses, red hands and feet with white shards. Sources: refs/A.json
module.exports={tone:false,web:{kind:'flat'},sign:{raise:0},lens:{rim:0,depth:0,curve:0,kind:'glow',glow:.8},
paint:T=>{const{I,U,F,ink,ss,px,um,V}=T,{kpf,LA,AA,ring,face,FI,as,vs,cells,lens}=require('./_a.js')(T),K='#17131fi',VI='#3c2560',R='#f0202e',R2='#fb3a42',DR='#7c0d1a',W='#fff6f4w';
const L=['M14.8 41.6L8.0 44.4L-1.0 48.6L-4.0 47.6L-8.6 43.0L-13.2 37.4L-15.4 27.0L-11.6 35.8L-7.0 40.4L-2.8 44.0L3.4 42.6L9.6 40.2Z','M14.4 40.4L6.8 41.0L-1.6 41.6L-7.6 36.6L-11.0 32.6L-10.2 26.0L-8.0 20.0L-8.4 27.6L-7.6 31.6L-2.6 37.4L4.8 38.0L14.0 38.4Z','M14.2 39.0L8.6 37.6L2.6 36.2L-2.6 28.6L-3.8 24.6L-1.2 15.4L1.6 8.8L.6 17.2L.4 24.6L3.8 31.8L8.8 34.6L14.4 37.2Z','M15.4 38.2L12.0 35.8L7.6 30.6L4.0 28.2L1.8 25.2L4.4 14.8L8.6 2.6L11.4 -9.6L12.6 -23.0L13.6 -9.4L11.8 5.4L8.6 16.8L7.6 24.0L11.6 28.0L15.2 35.0Z'];
const fr=as({fill:[...L.map(p=>V.smooth(p,[6,7]))]}),mit=as({fill:['M17.5 60L30 60L30 33L15.2 34.4L13.0 38.6L13.8 44L15.4 49Z']});
const au=V.shape({sym:true,fill:[V.smooth('M.0130 .560L.0150 .596L.0270 .628L.0480 .656L.0640 .690L.0700 .726L.0800 .758L.0960 .742L.1120 .706L.1170 .670L.1060 .634L.0780 .606L.0440 .588Z',[0,6])]});
const st=V.shape({sym:true,fill:['M.020 .748L.034 .776L.030 .744L.019 .714Z']});
// upper part of the lens: red cells between white struts, lower half stays plain white (design sheet)
const nz=V.shape({sym:true,fill:['M.0970 .7110L.0885 .7250L.0855 .7120Z','M.1045 .7040L.0850 .7070L.0775 .6860L.0880 .6795L.1030 .6930Z','M.1090 .6885L.0900 .6750L.0810 .6630L.0850 .6620L.1000 .6720L.1100 .6800Z','M.0745 .6790L.0650 .6745L.0610 .6660L.0690 .6690Z','M.0785 .6680L.0710 .6660L.0745 .6590Z','M.0660 .6600L.0480 .6540L.0400 .6390L.0560 .6490Z']});
return c=>{const z=c.zone,ax=c.ax,y=c.y,s=c.x,f=c.z>0;c.fill(K);ink(c,'#070509');
 // violet light on the black
 if(z!=='head'){c.sheen([-.7,.25,.55],.90,VI);c.sheen([.55,.1,-.75],.92,VI)}
 // red glow towards hands and feet
 if(z==='arm'){c.mix(DR,.95*ss((ax-.56)/.12));c.mix(R,ss((ax-.655)/.035))}if(z[0]==='f')c.fill(R);
 if(z==='leg'){c.mix(DR,.95*ss((-.76-y)/.15));c.mix(R,ss((-.925-y)/.035))}
 let d=9;const X=Math.sign(s||1);
 if(z==='torso'){const q=X*px(c);d=U(fr(q,y)+.0042*ss((.150-q)/.05),s>0?mit(q,y):9)}
 if(z==='leg'&&s>0)d=fr(s-.01*ss((-.02-y)/.05),y);
 if(z==='arm'&&s>0){const e=ax-.262-.085*Math.max(0,1-Math.abs(c.arm-.1)/1.3)+.012*Math.abs(c.arm);d=e}
 if(z!=='head'&&z[0]!=='f'){c.mix(DR,.75*ss((.013-d)/.012));c.mix('#b8141f',.9*ss((.005-d)/.005));c.shape(d,R);c.shape(d+.0055,R2+'w')}
 if(z[0]==='f'||z==='arm'&&ax>.675||z==='leg'&&y<-.945){const e=cells(c.x,c.y,c.z,z==='leg'?.050:.030);c.shape(e-.0015,W);const g=cells(c.x+3,c.y,c.z+1,z==='leg'?.085:.05);c.shape(g-.0011,W);if(z==='leg')c.shape(ring(y,-.948,.0022),W)}
 if(kpf(c)&&face(c)&&y>.53){const e=U(au(c.fu,y),st(c.fu,y));c.mix(DR,.9*ss((.026-e)/.02));c.mix(R,ss((.0085-e)/.006));lens(c,e,e-.0002);c.shape(e,W);c.shape(I(nz(c.fu,y),e),'#e01f2b')}}}};
