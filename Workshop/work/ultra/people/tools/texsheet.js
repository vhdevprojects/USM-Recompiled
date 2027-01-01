const USM_ROOT=require('../../../../root.js');// contact sheet of textures: node texsheet.js out.png cell figure:tex ...
const P=require((USM_ROOT+'work/people/tools/ped.js')),{Q,L,R}=P,FG=Q.FG;
Object.assign(FG.FIG,{pm:['CITY_ARENA','PED_MALE'],gm:['CITY_GMU_MAN','GMU_MAN'],gw:['CITY_GMU_WOMAN','GMU_WOMAN'],gb:['CITY_GMU_BUSINESSMAN','GMU_BUSINESSMAN'],gj:['CITY_GMU_JOGGER_FEM','GMU_JOGGER_FEM'],gsf:['CITY_GMU_STUDENT_FEMALE','GMU_student_female'],gsm:['CITY_GMU_STUDENT_MALE','GMU_student_male']});
const[,,out,cs,...a]=process.argv,C=+cs,ims=a.map(x=>{const[f,t]=x.split(':');let i=null;try{i=Q.texture(f,t)}catch(e){}console.log(x,i?i.w+'x'+i.h:'missing');return i}).filter(Boolean);
const n=Math.ceil(Math.sqrt(ims.length)),m=Math.ceil(ims.length/n),o=new Uint8Array(n*C*m*C*4).fill(255);
ims.forEach((im,k)=>{const x0=k%n*C,y0=(k/n|0)*C,s=Math.max(im.w,im.h)/C;for(let y=0;y<C;y++)for(let x=0;x<C;x++){const X=x*s|0,Y=y*s|0;if(X<im.w&&Y<im.h)for(let c=0;c<3;c++)o[((y0+y)*n*C+x0+x)*4+c]=im.data[(Y*im.w+X)*4+c]}});
require('fs').writeFileSync(out,L.encodePNG({w:n*C,h:m*C,data:o}));
