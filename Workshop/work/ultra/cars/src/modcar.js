'use strict';
// The city's common car (VCL_MODCAR): three noses x three tails, all meeting at the pillar behind the front door (z = -.18).
// Numbers read off the game's own model in the frame of its noses and tails (metres, z forward).
const G=require('../tools/geo.js'),K=require('../tools/kit.js'),DM=require('../tools/damage.js');const{V,mix,clamp,smax,smin,ss,curve,poly,nets,refine,cut,thin,build,Out,rbox,sweep,tube}=G;const{add,sub,mul,norm}=V;
const WF=[1.923,-.655],WR=[-1.262,-.655],TR=.432,JOIN=-.18;
const NOSE=[
 {deck:[[1.2,.20],[1.43,.145],[1.52,.117],[2.18,-.017],[2.61,-.15],[2.85,-.235]],edge:[[1.0,.13],[1.2,.115],[1.5,.07],[2.18,-.045],[2.61,-.165],[2.85,-.25]],face:[[-.9,2.75],[-.82,2.82],[-.69,2.955],[-.55,2.975],[-.42,2.970],[-.37,2.935],[-.20,2.80],[0,2.64]],bot:-.91,ws:[1.43,.145,-1.84,.13],
  win:[[-.176,.566,.02],[.369,.520,.3],[.534,.472,.12],[1.076,.160,.03],[1.076,.095,.03],[-.176,.148,.02]],wsp:[[-.60,.560,.05],[.60,.560,.05],[.705,.178,.05],[-.705,.178,.05]],door:[[1.466,.075,.05],[1.466,-.224,.10],[1.35,-.466,.12],[1.317,-.785,.05]],
  lamp:[[.69,-.192,.03],[1.2,-.192,.03],[1.2,-.372,.03],[.69,-.372,.03]],lampZ:2.44,grille:[[-.645,-.185,.02],[.645,-.185,.02],[.655,-.368,.03],[-.655,-.368,.03]],bump:-.385,slot:[[-.92,-.575,.03],[.92,-.575,.03],[.86,-.675,.04],[-.86,-.675,.04]],bars:5,chin:-.795,mirror:[1.035,.150,1.035],lid:[[.80,1.42],[.87,1.6],[.87,2.55],[.70,2.80],[.70,3.1]]},
 {deck:[[1.1,.22],[1.3,.195],[1.5,.17],[2.2,.03],[2.6,-.105],[2.85,-.215]],edge:[[1.0,.145],[1.2,.145],[1.5,.13],[2.2,-.005],[2.6,-.125],[2.85,-.23]],face:[[-1.05,2.66],[-.93,2.73],[-.69,2.83],[-.65,2.895],[-.45,2.905],[-.41,2.87],[-.36,2.845],[-.18,2.735],[0,2.6]],bot:-.98,ws:[1.25,.224,-1.74,.17],scoop:1,chrome:1,
  win:[[-.172,.566,.02],[.541,.474,.12],[.766,.32,.3],[.938,.135,.03],[-.172,.152,.02]],wsp:[[-.60,.560,.05],[.60,.560,.05],[.715,.205,.05],[-.715,.205,.05]],door:[[1.22,.010,.06],[1.38,-.235,.12],[1.24,-.48,.12],[1.205,-.785,.05]],
  lamp:[[.375,-.182,.03],[1.2,-.182,.03],[1.2,-.352,.03],[.375,-.352,.03]],lampZ:2.52,grille:[[-.34,-.185,.02],[.34,-.185,.02],[.345,-.360,.02],[-.345,-.360,.02]],bump:-.375,slot:[[-.96,-.575,.03],[.96,-.575,.03],[.93,-.665,.03],[-.93,-.665,.03]],bars:4,chin:-.855,mirror:[1.035,.105,.675],lid:[[.76,1.24],[.87,1.65],[.87,2.55],[.80,2.72],[.80,3.1]]},
 {deck:[[1.15,.215],[1.35,.186],[1.6,.155],[2.23,-.045],[2.5,-.235],[2.62,-.315],[2.72,-.335],[2.8,-.35]],edge:[[1.0,.13],[1.2,.115],[1.6,.075],[2.23,-.085],[2.5,-.262],[2.62,-.33],[2.8,-.36]],face:[[-.9,2.55],[-.83,2.61],[-.65,2.735],[-.60,2.755],[-.38,2.755],[-.33,2.735],[-.2,2.65]],bot:-.91,ws:[1.335,.200,-1.85,.15],
  win:[[-.172,.560,.02],[.369,.512,.3],[.534,.465,.12],[1.02,.195,.04],[.93,.065,.05],[-.172,.158,.02]],wsp:[[-.60,.560,.05],[.60,.560,.05],[.705,.195,.05],[-.705,.195,.05]],door:[[1.30,.040,.08],[1.44,-.12,.08],[1.375,-.50,.12],[1.330,-.785,.05]],
  lamp:null,pop:1,lampZ:2.3,grille:[[-.84,-.385,.04],[.84,-.385,.04],[.80,-.565,.05],[-.80,-.565,.05]],bump:-.345,slot:[[-.86,-.645,.02],[.86,-.645,.02],[.82,-.735,.03],[-.82,-.735,.03]],bars:2,chin:-.815,mirror:[1.05,.105,1.02],lid:[[.80,1.34],[.885,1.7],[.885,2.60],[.885,3.1]]}];
const TAIL=[
 {deck:[[-2.4,.12],[-2.12,.195],[-1.73,.228],[-1.39,.262],[-1,.27]],edge:[[-2.4,.05],[-2.1,.095],[-1.75,.130],[-1.4,.145],[-.6,.150]],roof:[[-2.6,-.5],[-1.5,.215],[-1.39,.276],[-1.1,.425],[-.786,.580],[-.6,.640],[-.407,.676]],face:[[-.85,-1.93],[-.776,-2.04],[-.66,-2.20],[-.50,-2.345],[-.40,-2.345],[-.09,-2.234],[.16,-2.13]],bot:-.87,
  win:[[-.41,.562,.02],[-.972,.372,.04],[-.976,.150,.03],[-.369,.150,.02]],rw:[[-.60,-.80,.04],[.60,-.80,.04],[.69,-1.335,.05],[-.69,-1.335,.05]],door:[[-.985,.14,.02],[-.993,-.20,.10],[-.865,-.45,.12],[-.810,-.785,.05]],
  lamps:[[[.665,.140,.03],[1.2,.125,.03],[1.2,-.072,.02],[.485,-.072,.03]]],amber:.865,panel:[[.485,-.108,.02],[1.03,-.108,.02],[1.03,-.485,.03],[.485,-.485,.03]],lampZ:-2.02,recess:[[-.465,-.10,.03],[.465,-.10,.03],[.465,-.455,.03],[-.465,-.455,.03]],plate:-.31,bump:-.50,band:[[-.95,-.555,.04],[.95,-.555,.04],[.90,-.665,.04],[-.90,-.665,.04]],lid:[[.805,-1.38],[.83,-1.75],[.965,-2.06],[.965,-2.7]],lidY:-.085,handle:.075},
 {deck:[[-2.4,.22],[-2.15,.262],[-1.95,.247],[-1.75,.250],[-1.4,.262],[-1,.27]],edge:[[-2.4,.10],[-2.1,.143],[-1.75,.150],[-1.4,.150],[-.6,.150]],roof:[[-2.7,-.2],[-1.95,.17],[-1.75,.262],[-1.42,.415],[-.96,.598],[-.7,.650],[-.407,.678]],face:[[-.8,-1.9],[-.7,-2.06],[-.6,-2.245],[-.47,-2.355],[-.25,-2.355],[-.20,-2.315],[-.05,-2.27],[.165,-2.19],[.27,-2.16]],bot:-.83,chrome:1,
  win:[[-.183,.559,.02],[-.814,.517,.06],[-1.069,.186,.05],[-1.04,.152,.03],[-.183,.152,.02]],rw:[[-.60,-.985,.04],[.60,-.985,.04],[.565,-1.68,.05],[-.565,-1.68,.05]],door:[[-1.06,.14,.03],[-1.06,-.06,.12],[-.93,-.34,.2],[-.83,-.55,.12],[-.81,-.785,.05]],
  lamps:[[[.485,.150,.03],[1.2,.135,.03],[1.2,-.022,.02],[.485,-.022,.03]],[[.850,-.048,.02],[1.2,-.048,.02],[1.2,-.180,.02],[.785,-.180,.03]]],amber:.87,lampZ:-2.08,recess:null,plate:-.115,bump:-.205,band:[[-.99,-.455,.04],[.99,-.455,.04],[.95,-.575,.04],[-.95,-.575,.04]],lid:[[.76,-1.72],[.80,-1.80],[.955,-2.06],[.955,-2.7]],lidY:-9,handle:.105},
 {deck:[[-2.4,.12],[-1.39,.20],[-1,.24]],edge:[[-2.4,.10],[-1.75,.145],[-1.4,.150],[-.6,.150]],roof:[[-2.2,.29],[-1.85,.375],[-1.6,.434],[-1.0,.572],[-.424,.676]],face:[[-.85,-1.72],[-.75,-1.88],[-.6,-2.215],[-.42,-2.235],[-.24,-2.21],[-.17,-2.10],[-.13,-2.065],[.31,-1.845],[.5,-1.75]],bot:-.86,wide:.17,
  win:[[-.269,.559,.02],[-.872,.470,.05],[-.986,.160,.03],[-.976,.150,.02],[-.269,.150,.02]],louvre:[[-1.303,.317,.02],[-.915,.452,.02],[-1.022,.150,.02],[-1.125,.140,.02]],rw:[[-.60,-.455,.04],[.60,-.455,.04],[.625,-1.56,.05],[-.625,-1.56,.05]],door:[[-.976,.14,.02],[-.976,-.20,.10],[-.870,-.45,.12],[-.820,-.785,.05]],
  lamps:[[[.67,.275,.04],[1.2,.275,.04],[1.2,-.100,.04],[.69,-.100,.05]]],amber:.86,lampZ:-1.86,recess:null,plate:-.035,bump:-.16,band:[[-.99,-.465,.04],[.99,-.465,.04],[.95,-.575,.04],[-.95,-.575,.04]],lid:null,lidY:-9,spoiler:1,handle:.040}];
const zy=g=>p=>g(p[2],p[1]),xy=g=>p=>g(p[0],p[1]),xz=g=>p=>g(p[0],p[2]);
const half=pts=>{const r=pts.map(p=>[p[0],p[1],.05]);return poly([...r,...r.slice().reverse().map(p=>[-p[0],p[1],.05])])};
module.exports=(n,t,opt={})=>{
const N=NOSE[n],B=TAIL[t];
const deckC=curve([...B.deck.filter(p=>p[0]<-.9),[0,.29],[.8,.25],...N.deck]),edgeC=curve([...B.edge,[0,.150],...N.edge]);
const roofC=curve([...B.roof,[JOIN,.690],[.3,.660],[.60,.600],[.9,.50],[1.4,.30]]);
const nose=curve(N.face),tail=curve(B.face);
const prof=curve([[-1.0,.945],[-.93,.958],[-.80,.976],[-.60,.994],[-.40,1.006],[-.20,1.010],[0,.976],[.08,.948],[.15,.915],[.3,.86]]);
const plan=curve([[-2.6,.93],[-2.35,.955],[-2.1,.985],[-1.2,1.0],[-.6,.985],[JOIN,.975],[.6,.985],[1.4,1.0],[2.1,1.005],[2.6,.985],[3.1,.93]]);
const botC=curve([[-2.5,B.bot],[-1.75,B.bot],[-1.3,-.93],[-.8,-.955],[1.45,-.955],[1.9,(N.bot-.955)/2],[2.35,N.bot],[3.1,N.bot]]);
const crease=z=>-.13-.0925*(z+.77);
function width(y,z){const df=Math.hypot(z-WF[0],(y-WF[1])*1.02),dr=Math.hypot(z-WR[0],(y-WR[1])*1.02);let w=prof(y)*plan(z);
 w+=.022*ss(.80,.47,df)*ss(.02,-.12,y)*ss(-1.02,-.80,y)+.050*ss(.86,.50,dr)*ss(.03,-.12,y)*ss(-1.02,-.80,y);
 const c=y-crease(z),k=ss(-1.10,-.15,z)*ss(1.50,.45,z);w+=k*(c>0?.014*Math.exp(-c/.12):.014*Math.exp(c/.085));return w}
function lower(x,y,z){const side=(x-width(y,z))*.98;let top=deckC(z)-(deckC(z)-edgeC(z))*Math.pow(x/.90,2.3);
 if(N.scoop)top+=.075*ss(.40,.30,x)*ss(1.32,1.355,z)*(1-ss(1.6,2.75,z));
 if(z>1.4)top-=.012*ss(.06,-.06,x-.60+.10*(z-1.4))*ss(1.4,1.7,z)*ss(2.7,2.3,z)*(N.scoop?0:1); // the two creases of the bonnet
 let d=smax((y-top)*.98,side,.075);
 const fr=(z-(nose(y)-.085*x*x-.04*Math.pow(x,6)))*.93,re=(tail(y)+.055*x*x+.05*Math.pow(x,8)-z)*.93;
 d=z>1.2?smax(d,fr,t<9?.06:.10):z<-1.2?smax(d,re,.05):d;
 return smax(d,botC(z)-y,.05)}
const wsZ=(x,y)=>N.ws[0]+N.ws[2]*(y-N.ws[1])-N.ws[3]*x*x;
function upper(x,y,z){const h=mix(.825-.375*(y-.13),.955-.08*y,B.wide?ss(-.75,-1.80,z):0)-(B.wide?.03*ss(.12,.0,y):0);const side=(x-h)*.93;const sl=(roofC(z+.01)-roofC(z-.01))*50;const top=(y-(roofC(z)-.045*Math.pow(x/.65,2.6)))/Math.sqrt(1+sl*sl*.8);
 let d=smax(side,top,B.wide?mix(.10,.30,ss(-.8,-1.8,z)):.10);d=smax(d,(z-wsZ(x,y))*.47,.06);if(B.wide)d=smax(d,(tail(y)+.055*x*x+.05*Math.pow(x,8)+.03*ss(.12,.0,y)-z)*.9,.05);return smax(d,-.02-y,0)}
const f=(x,y,z)=>{x=Math.abs(x);const a=lower(x,y,z);return y<-.03||z>1.8?a:smin(a,upper(x,y,z),.035)};
const onZ=(x,y,z0,dir)=>{let z=z0;for(let i=0;i<60;i++){const v=f(x,y,z);if(Math.abs(v)<1e-4)break;z-=dir*v}return z},onX=(y,z)=>{let x=1.15;for(let i=0;i<60;i++){const v=f(x,y,z);if(Math.abs(v)<1e-4)break;x-=v}return x};
function side(lod,sd,D,stage){
 const Q=[{h:.030,tol:.0030,ang:8},{h:.045,tol:.006,ang:13},{h:.07,tol:.020,ang:30}][lod],b=lod?0:.004;
 let m=nets(f,[0,-1.02,-2.5],[1.25,.80,3.05],Q.h);
 const wF=poly(N.win),wR=poly(B.win),wsP=poly(N.wsp),rwP=poly(B.rw);
 const aF=(z,y)=>Math.hypot(z-WF[0],y-WF[1])-.450,aR=(z,y)=>Math.hypot(z-WR[0],(y-WR[1])*.985)-.455,arch=(z,y)=>Math.min(aF(z,y),aR(z,y));
 if(lod<2)refine(m,p=>{let s=Q.h*1.2;if(p[1]>.05&&Math.min(Math.abs(wF(p[2],p[1])),Math.abs(wR(p[2],p[1])))<.05)s=Q.h*.6;if(p[2]>nose(p[1])-.25||p[2]<tail(p[1])+.2)s=Math.min(s,Q.h*.6);if(p[0]>.8&&Math.abs(arch(p[2],p[1])-.02)<.06)s=Math.min(s,Q.h*.6);if(p[0]>.8&&p[2]>-1&&p[2]<1.45&&Math.abs(p[1]-crease(p[2]))<.03)s=Math.min(s,Q.h*.5);return s},2);
 const up=p=>p[1]>.03&&p[0]>.45,plain=['body','gap'];
 const glass=(n,g,wh,chr)=>{if(chr&&lod<2)cut(m,p=>g(p)-.026,l=>l==='body'?'trim':null,wh);if(lod<2)cut(m,p=>g(p)-(chr?.013:.018),l=>l==='trim'||l==='body'?'seal':null,wh);cut(m,g,l=>['seal','trim','body'].includes(l)?'glass':null,wh)};
 glass('wf',zy(wF),up,N.chrome);glass('wr',zy(wR),up,N.chrome&&B.chrome);
 glass('ws',xy(wsP),p=>p[2]>.35&&p[1]>.12&&Math.abs(p[2]-wsZ(p[0],p[1]))<.05);glass('rw',xz(rwP),p=>p[2]<-.38&&p[1]>.22);
 if(B.louvre){const g=zy(poly(B.louvre));cut(m,g,l=>l==='body'?'grille':null,up)}
 // wheel arches
 const low=p=>p[0]>.5;if(lod<2)cut(m,p=>Math.max(arch(p[2],p[1])-.045,-.91-p[1]),l=>l==='body'?'lip':null,low);cut(m,p=>arch(p[2],p[1]),()=>'hole',p=>p[0]>.70&&p[1]<0);
 // sill below the doors
 cut(m,p=>Math.max(p[1]+.800,1.0*(-.86-p[2]),p[2]-1.50),l=>l==='body'?'sill':null,p=>p[0]>.6);if(!lod)cut(m,p=>Math.max(p[1]+.815,-.86-p[2],p[2]-1.50),l=>l==='sill'?'sill2':null,p=>p[0]>.6);
 const gap=(g,w,where,only=['body','lip','sill'])=>{if(lod)return;cut(m,p=>g(p)-w,l=>only.includes(l)?l+'~':null,where);cut(m,p=>g(p)+w,l=>l.endsWith('~')?l.slice(0,-1):null,where);for(let i=0;i<m.L.length;i++)if(m.L[i].endsWith('~'))m.L[i]='gap'};
 // doors with their window frames
 const lF=poly([[-.176,.13,.0],[-.176,-.785,.04],...N.door.slice().reverse(),[N.door[0][0]-.05,.13,.0]].map(p=>[p[0],p[1],p[2]||.004])),lR=poly([[-.176,.14,.004],[-.176,-.785,.04],...B.door.slice().reverse()]);
 const dF=(z,y)=>Math.max(Math.min(Math.max(lF(z,y),y-.128),wF(z,y)-.034),-.172-z),dR=(z,y)=>Math.max(Math.min(Math.max(lR(z,y),y-.128),wR(z,y)-.034),z+.180);
 const gd=p=>p[0]>.55&&p[1]>-.80;gap(zy(dF),.004,gd,['body','lip']);gap(zy(dR),.004,gd,['body','lip']);
 // bonnet, boot
 gap(xz((x,z)=>Math.max(half(N.lid)(x,z),0-1)),.004,p=>p[2]>1.05&&p[1]>N.bump+.02&&p[2]<nose(p[1])-.01&&p[1]>-.30);
 if(B.lid)gap(p=>Math.max(half(B.lid)(p[0],p[2]),B.lidY-p[1]),.004,p=>p[2]<-1.3&&p[1]>Math.max(B.bump+.03,B.lidY-.03)&&!(B.wide&&p[1]>.36));
 // front
 const face=p=>p[2]>N.lampZ-.02;const faceP=(g,w=0)=>p=>Math.max(g(p[0],p[1])-w,N.lampZ-w-p[2]+.10*Math.max(0,-.3-p[1]));
 if(N.lamp){const L=poly(N.lamp);cut(m,faceP(L,.014),l=>plain.includes(l)?'seal':null,face);cut(m,faceP(L),l=>l==='seal'?'lamp':null,face);cut(m,p=>p[2]-N.lampZ-.12+.35*(p[1]+.28),l=>l==='lamp'?'ind':null,face)}
 {const g=poly(N.grille);if(lod<2)cut(m,xy((x,y)=>g(x,y)-.016),l=>plain.includes(l)?'gring':null,p=>p[2]>2.5);cut(m,xy(g),l=>['body','gap','gring','seal'].includes(l)?'grille':null,p=>p[2]>2.5);const s=poly(N.slot);cut(m,xy(s),l=>l==='body'?'grille':null,p=>p[2]>2.4)}
 // lower lip: a raised edge in body colour and a black lip below it
 if(lod<2)cut(m,p=>Math.max(p[1]-(N.chin+.034),2.36-p[2]),l=>l==='body'?'edge':null,p=>p[2]>2.3&&p[1]<-.6);cut(m,p=>Math.max(p[1]-N.chin,2.33-p[2]),l=>/^(body|edge)$/.test(l)?'chin':null,p=>p[2]>2.28&&p[1]<-.6);
 const line=(y,za,zb)=>gap(p=>p[1]-y,.004,p=>p[2]>za&&p[2]<zb);
 line(N.bump,2.34,4);line(B.bump,-4,-1.70);
 // rear
 B.lamps.forEach((q,i)=>{const L=poly(q),wh=p=>p[2]<B.lampZ+.08,g=w=>p=>Math.max(L(p[0],p[1])-w,p[2]-(B.lampZ+w)-.0);cut(m,g(.012),l=>plain.includes(l)?'seal':null,wh);cut(m,g(0),l=>l==='seal'?(i?'ind':'tail'):null,wh);if(!i)cut(m,p=>B.amber-p[0],l=>l==='tail'?'ind':null,wh)});if(B.panel)gap(xy(poly(B.panel)),.004,p=>p[2]<-2.05);
 if(B.recess)cut(m,xy(poly(B.recess)),l=>plain.includes(l)?'recess':null,p=>p[2]<-2.05);
 cut(m,xy(poly(B.band)),l=>l==='body'?'bandd':null,p=>p[2]<-1.95);
 // the crease line lies exactly on corners of the mesh
 if(lod<2){cut(m,p=>Math.max(p[1]-crease(p[2]),-1.05-p[2],p[2]-1.5),l=>l==='body'?'low':null,p=>p[0]>.8);for(let i=0;i<m.L.length;i++)if(m.L[i]==='low')m.L[i]='body'}
 // dark band low on the side
 cut(m,p=>Math.max(Math.abs(p[1]+.675)-.070,-(aF(p[2],p[1])-.05),-(aR(p[2],p[1])-.05)),l=>l==='body'?'band':null,p=>p[0]>.6&&p[2]<2.2&&p[2]>-1.75);
 if(stage>2)for(const[l,g,q]of[['wf',wF,1],['wr',wR,-1]])if(q===sd||stage>3)cut(m,DM.shards(zy(g)),x=>x==='glass'?'gone':null,up);
 if(opt.police){// two blue stripes and the shield on the front door, as the game paints them
  const T=curve([[-2.2,.090],[-1.2,.062],[-.2,.056],[.6,.030],[1.4,-.004],[1.9,-.055],[2.5,-.170]]),only=l=>l==='body';
  cut(m,p=>Math.max(Math.abs(p[1]-T(p[2])+.030)-.030,-2.13-p[2],p[2]-2.42+.6*(p[1]+.1)),l=>only(l)?'blue':null,p=>p[0]>.72);
  cut(m,p=>p[1]+.672,l=>l==='band'?'blue':null);
  const q=(z,y)=>[(z-SH[0]),(y-SH[1])];const sh=k=>{const o=[[-.355,.215,.03],[-.30,.262,.05],[0,.290,.9],[.30,.262,.05],[.355,.215,.03],[.335,.02,.35],[.20,-.185,.35],[0,-.290,.03],[-.20,-.185,.35],[-.335,.02,.35]];return poly(o)};const O=sh();const I=poly([[-.215,.105,.02],[0,.135,.9],[.215,.105,.02],[.185,-.03,.3],[0,-.205,.02],[-.185,-.03,.3]]);
  const st=[];for(let i=0;i<10;i++){const a=i/10*2*Math.PI,k=i%2?.060:.150;st.push([Math.sin(a)*k,Math.cos(a)*k-.012,0])}const star=poly(st);const on=(g,w)=>p=>g(...q(p[2],p[1]))-w,wh=p=>p[0]>.7;
  cut(m,on(O,.007),l=>/^(body|band|blue|low)$/.test(l)?'shink':null,wh);cut(m,on(O,0),l=>l==='shink'?'shgold':null,wh);cut(m,on(O,-.020),l=>l==='shgold'?'shnavy':null,wh);cut(m,on(I,.014),l=>l==='shnavy'?'shgold':null,wh);cut(m,on(I,0),l=>l==='shgold'?'shblue':null,p=>wh(p)&&I(...q(p[2],p[1]))<.02);
  if(lod<2){cut(m,on(star,.006),l=>l==='shblue'?'shink':null,wh);cut(m,on(star,0),l=>l==='shink'?'shstar':null,p=>wh(p)&&star(...q(p[2],p[1]))<.02)}}
 DM.bendMesh(m,D);m=thin(m,D?Q.tol*1.3:Q.tol,D?Q.ang*1.4:Q.ang,{maxLen:lod?.9:.32});
 // doors are parts of their own
 for(let i=0;i<m.L.length;i++){const l=m.L[i];if(l==='gap'||l==='hole'||l.startsWith('sill'))continue;const c=[0,1,2].map(k=>(m.P[m.T[i*3]][k]+m.P[m.T[i*3+1]][k]+m.P[m.T[i*3+2]][k])/3);if(c[0]<.55||c[1]<-.79)continue;let u=c;if(D){const q=D(c);u=[c[0]-q[0],c[1]-q[1],c[2]-q[2]]}if(dF(u[2],u[1])<0)m.L[i]=l+'@df';else if(dR(u[2],u[1])<0)m.L[i]=l+'@dr'}
 const o=new Out();
 const S={body:{mat:'paint',d:0,b},gap:{mat:'gap',d:-.012,b:0},lip:{mat:'paint',d:.010,b:.008},hole:{drop:1,inn:[-.14,0,0],wallmat:'paint'},trim:{mat:'chrome',d:.004,b:.003},seal:{mat:'dark',d:-.001,b:0},glass:{mat:'glass',d:-.010,b:0},gone:{drop:1,nowall:1},edge:{mat:'paint',d:.016,b:.012},chin:{mat:'dark',d:.008,b:.004},blue:{mat:'pblue',d:.001,b:0},shink:{mat:'dark',d:.002,b:0},shgold:{mat:'pgold',d:.002,b:0},shnavy:{mat:'pnavy',d:.002,b:0},shblue:{mat:'pshield',d:.002,b:0},shstar:{mat:'pstar',d:.002,b:0},band:{mat:'dark',d:.004,b:lod?0:.004},lamp:{mat:'lampglass',d:-.004,b:.002},gring:{mat:'chrome',d:.008,b:.006},grille:{mat:'dark',d:-.045,b:0},ind:{mat:'amber',d:.001,b:.002},tail:{mat:'red',d:.001,b:.003},recess:{mat:'dark',d:-.030,b:0},bandd:{mat:'dark',d:-.022,b:0},sill:{mat:'gap',d:-.012,b:0},sill2:{mat:'paint',d:.012,b:.008}};
 if(lod){S.sill={mat:'paint',d:0,b:0};if(lod>1)S.lamp={mat:'lampfar',d:0,b:0};S.glass.d=lod>1?0:-.008;S.recess.d=S.bandd.d=lod>1?0:-.02;S.grille.d=lod>1?0:-.045}
 for(const k of Object.keys(S))for(const q of['df','dr'])S[k+'@'+q]={...S[k],part:q==='df'?'door_f':'door_r'};
 if(!lod)DM.lining(m,l=>/@d[fr]$/.test(l)?(l.endsWith('f')?'door_f':'door_r'):null,o);
 build(m,S,o);const g=new Out();extras(g,lod);DM.bendOut(g,D);o.merge(g);o.merge(DM.marks(m,DC,stage,sd,lod));return o}
const DC={fold:opt.fold,zf:nose(-.5),zr:tail(-.5),hw:1.0,yh:deckC(1.9),zh:1.95,lh:.62,xh:.85,yb:-.52,yr:.69,zm:-.5,wf:WF[0],wr:WR[0],yd:-.30,stars:[[0,2,[.35,.38,.95],.42,9],[1,2,[.75,.33,.3],.26,7],[-1,3,[.2,.42,-1.2],.40,8]]};
const SH=[.505,-.315];
// letters are written for each side on its own, so they never read backwards
const letters=opt.police?(lod,sd)=>{const g=new Out();if(lod>1)return g;g.part='door_f';const at=(u,v)=>{const z=SH[0]+u*sd,y=SH[1]+v,x=onX(y,z);return[[x+.0045,y,z],[1,.1,0]]};K.text(g,'white','POLICE',.074,(u,v)=>at(u,v+.198-.35*u*u),{adv:6.0,w:1.25});
 const along=(word,a,b)=>{const L=Math.hypot(b[0]-a[0],b[1]-a[1]),d=[(b[0]-a[0])/L,(b[1]-a[1])/L];K.text(g,'white',word,.044,(u,v)=>at((a[0]+b[0])/2+d[0]*u-d[1]*v,(a[1]+b[1])/2+d[1]*u+d[0]*v),{adv:5.6,w:1.1})};along('PROTECT',[-.262,.070],[-.070,-.205]);along('SERVE',[.085,-.185],[.255,.055]);return g}:null;
const make=(lod=0,stage=0)=>({out:DM.whole(side,single,DC,lod,stage,letters)});
function extras(g,lod){
 const zf=(x,y)=>onZ(x,y,3.05,1);
 // grille bars follow the nose
 if(lod<2){const gp=N.grille,y0=gp[0][1],y1=gp[2][1],w0=gp[1][0],w1=gp[2][0],nb=N.bars;const pr=lod?[[.008,-.008,1],[.008,.008,1],[-.03,.008,1],[-.03,-.008,1]]:[[.008,-.006],[.012,0],[.008,.007],[-.035,.012],[-.035,-.010],[.002,-.010]];for(let i=0;i<nb;i++){const y=mix(y0,y1,(i+1)/(nb+1)),w=mix(w0,w1,(i+1)/(nb+1))-.004;sweep(g,N.pop?'dark':'chrome',pr,[0,.25,.5,.75,1].map(k=>[w*k,y,zf(w*k,y)-(N.pop?.045:.028)]),{side:()=>[0,0,1]})}
  const s=N.slot;if(!lod)for(const k of[.5]){const y=mix(s[0][1],s[2][1],k),w=mix(s[1][0],s[2][0],k)-.01;sweep(g,'dark',[[.004,-.006],[.004,.006],[-.03,.008],[-.03,-.008]],[0,.3,.6,.8,1].map(q=>[w*q,y,zf(w*q,y)-.022]),{side:()=>[0,0,1]})}}
 // lamps: bowls behind clear glass
 const bowl=(c,r,n=[0,0,1],mat='lamp')=>{const a=norm(V.cross([0,1,0],n)),e=V.cross(n,a),P=[],M=[];const k=lod?10:20;for(const[q,h,s]of[[1,.018,1],[.93,.024,.4],[.86,.016,-1],[.70,-.004,-.8],[.45,.004,.5],[.001,.012,.05]]){const p=[],m=[];for(let i=0;i<k;i++){const t=i/k*2*Math.PI,d=add(mul(a,Math.cos(t)),mul(e,Math.sin(t)));p.push(add(add(c,mul(d,r*q)),mul(n,h)));m.push(norm(add(mul(d,s),n)))}P.push(p);M.push(m)}g.grid('chrome',P.slice(0,4),M.slice(0,4),false,true);g.grid(mat,P.slice(3),M.slice(3),false,true)};
 if(lod<2&&N.lamp){const y=(N.lamp[0][1]+N.lamp[2][1])/2,L=N.lamp;
  // dark tray behind the glass
  const P=[],M=[];const yt=L[0][1],yb=L[2][1];const xs=n===0?[.665,.78,.88,.935,.955]:[.35,.5,.65,.8,.90,.955];for(const x of xs){const q=Math.min(x,.985),z0=zf(q,yt),z1=zf(q,yb);P.push([[x,yt+.012,z0-.012],[x,yt-.004,z0-.075],[x,yb+.004,z1-.095],[x,yb-.012,z1-.012]]);M.push([[0,-1,.1],[0,.2,1],[0,.2,1],[0,1,.1]].map(norm))}g.grid('lampback',P,M);
  for(const[x,r]of n===0?[[.785,.072],[.915,.056]]:[[.47,.070],[.635,.070],[.89,.054]])bowl([x,y-.002,zf(x,y)-.050],r,norm([x>.85?.3:.06,.10,1]));}
 if(N.pop){// pop-up lamps
  const c=[.722],q=(x,y,z)=>{const u=z-2.23,v=y+.055;const top=(v-u*.19)*.98,fr=((z-2.545)+(y+.0)*.42)*.92;return smax(smax(top,fr,.035),smax(Math.abs(x-.722)-.142,-.40-y,0),.035)};const h=lod>1?.07:lod?.045:.022;
  const s=nets((x,y,z)=>q(x,y,z),[0,-.36,2.1],[.95,.1,2.7],h);if(lod<2){const L=poly([[.60,-.018,.02],[.844,-.018,.02],[.844,-.215,.02],[.60,-.215,.02]]);cut(s,p=>Math.max(L(p[0],p[1]),2.50-p[2]),l=>'pl',p=>p[2]>2.48)}else cut(s,p=>Math.max(Math.abs(p[0]-.722)-.12,Math.abs(p[1]+.09)-.075),l=>'pl',p=>p[2]>2.5);
  const w=thin(s,lod?.01:.001,lod?30:4,{maxLen:.5});build(w,{body:{mat:'paint',d:0,b:0},pl:lod>1?{mat:'lamp',d:0,b:0}:{mat:'lampglass',d:-.004,b:.002}},g);
  if(lod<2)for(const x of[.665,.782])bowl([x,-.112,2.545],.054,norm([0,.25,1]));
  if(lod<2)bowl([.70,-.475,zf(.70,-.475)-.038],.075,[0,0,1],'lamp')}
 // tail lamps: ribs of light
 if(!lod)B.lamps.forEach((L,i)=>{const y0=L[0][1],y1=L[2][1],ym=(y0+y1)/2,x0=Math.max(L[0][0],L[3][0])+.03-(t===0?.09:0);const w=L[1][0]>1.1?B.amber-.02:L[1][0]-.06;if(!i)for(const y of t<2?[ym]:[mix(y0,y1,.36),mix(y0,y1,.66)]){const pth=[0,.33,.66,1].map(k=>{const x=mix(x0+.02,w,k);return[x,y,onZ(x,y,-2.6,-1)-.001]});sweep(g,t===2&&y<ym?'reverse':'chrome',[[.004,-.005],[.004,.005],[-.02,.005],[-.02,-.005]],pth,{side:()=>[0,0,-1]})}});
 // mirror
 g.part='door_f';if(lod<2){const[x,y,z]=N.mirror;tube(g,'dark',[[x-.13,y-.045,z+.02],[x-.05,y-.03,z+.012],[x+.0,y-.02,z]],.018,lod?4:7);const rot=q=>[q[0]*.97-q[2]*.25,q[1],q[2]*.97+q[0]*.25];const mk=(mat,c,s,r,k)=>{const h=new Out();rbox(h,mat,c,s,r,k);g.merge(h,p=>add(rot(p),[x+.045,y,z]),n=>rot(n),'door_f')};mk('paint',[0,0,.008],[.175,.115,.095],.045,lod?1:3);mk('mirror',[0,0,-.041],[.140,.082,.012],.006,1)}g.part='body';
 if(B.louvre&&lod<2){const L=poly(B.louvre);for(let k=1;k<6;k++){const y=.14+k*.050;let a=1,b=-2;for(let z=-1.35;z<-.85;z+=.01)if(L(z,y)<-.004){a=Math.min(a,z);b=Math.max(b,z)}if(b>a+.03){const q=z=>[onX(y,z)-.014,y,z];sweep(g,'dark',[[.012,-.004],[.012,.004],[-.03,.012],[-.03,.004]],[q(a),q((a+b)/2),q(b)],{side:()=>[1,0,0]})}}}
 // handles
 if(!lod)for(const[z,y]of[[-.03,.085],[-.87,B.handle]]){const x=onX(y,z)+.001;g.part=z>-.18?'door_f':'door_r';tube(g,N.chrome?'chrome':'paint',[[x-.02,y,z-.085],[x+.012,y+.001,z-.075],[x+.020,y+.002,z-.04],[x+.020,y+.002,z+.04],[x+.012,y+.001,z+.075],[x-.02,y,z+.085]],.011,7);rbox(g,'gap',[x-.004,y,z],[.012,.030,.12],.005,1);g.part='body'}
 // arch liners, floor
 for(const w of[WF,WR]){const c=w===WF?.456:.462,nn=lod?8:20,P=[],M=[];for(const x of[1.0,.60]){const p=[],q=[];for(let i=0;i<=nn;i++){const a=-.36+(Math.PI+.72)*i/nn;p.push([x,w[1]+Math.sin(a)*c,w[0]+Math.cos(a)*c]);q.push([0,-Math.sin(a),-Math.cos(a)])}P.push(p);M.push(q)}g.grid('under',P,M);const e=[.60,w[1],w[0]];for(let i=0;i<nn;i++)K.flat(g,'under',[e,P[1][i],P[1][i+1]],[1,0,0])}
 const fl=(z0,z1,y)=>g.quad('under',[0,y,z0],[.9,y,z0],[.9,y,z1],[0,y,z1],[0,-1,0],[0,-1,0],[0,-1,0],[0,-1,0]);fl(-2.0,-1.7,B.bot+.03);fl(-.80,1.46,-.94);fl(2.38,2.62,N.bot+.03);
 if(lod<2){const M='cabin';const zs=lod?[-1.0,-.3,.4]:[-1.2,-.9,-.6,-.3,0,.3,.5],P=[],Nn=[];for(const z of zs){const p=[],q=[];for(const x of[0,.25,.45,.58]){p.push([x,roofC(z)-.05-.045*Math.pow(x/.65,2.6),z]);q.push([0,-1,0])}P.push(p);Nn.push(q)}if(!B.wide)g.grid(M,lod?P:P.slice(t?0:2),lod?Nn:Nn.slice(t?0:2));else g.grid(M,P.slice(lod?1:3),Nn.slice(lod?1:3));
  const I=[-1,0,0],U=[0,1,0];const q4=(a,b,c,d,n)=>g.quad(M,a,b,c,d,n,n,n,n);const zE=N.win[N.win.length-2][0]+.1;if(lod)q4([.80,.12,-1.15],[.80,.10,zE],[.80,-.6,zE],[.80,-.6,-1.15],I);q4([0,-.60,-1.15],[.85,-.60,-1.15],[.85,-.60,1.3],[0,-.60,1.3],U);
  const sh=B.wide?-1.75:-1.45;q4([0,.115,sh],[.80,.115,sh],[.80,.115,-.95],[0,.115,-.95],U);q4([0,.115,-.95],[.8,.115,-.95],[.8,-.6,-.95],[0,-.6,-.95],[0,0,1]);
  rbox(g,'dash',[0,-.005,n===1?.98:1.08],[1.60,.19,.40],.07,lod?1:2);
  K.seat(g,'seat',[0,-.42,t?-.62:-.45],1.45,{lod:1,bench:true,heads:[.42]});K.seat(g,'seat',[.40,-.35,.30],.58,{lod:1})}
 if(B.spoiler){const p=[0,.35,.6,.74,.86,.94].map(x=>[x,.425-.02*x*x-(x>.6?.36*(x-.6):0),-1.86+.045*x*x]);sweep(g,'paint',lod>1?[[-.07,.0,1],[.05,.02,1],[.05,-.02,1]]:[[.075,.002],[.070,.016],[-.02,.028],[-.09,.012],[-.09,-.008],[.02,-.022],[.070,-.012]],p,{side:()=>[0,0,-1],cap:true});if(lod<2)rbox(g,'red',[0,.43,-1.925],[.36,.016,.02],.005,1)}
}
function single(o,lod){o.part='body';if(opt.police)gear(o,lod);
 {// plate, badge
  const y=B.plate,n0=norm([0,(B.recess||t===1)?.15:.35,-1]);const zp=onZ(0,y,-2.6,-1)+(B.recess?.024:-.004);const a=Math.atan2(n0[1],-n0[2]);const pl=(u,v,d)=>[u,y+v*Math.cos(a)+d*Math.sin(a),zp+v*Math.sin(a)-d*Math.cos(a)];const h=new Out();rbox(h,'plate',[0,0,0],[.46,.185,.018],.012,1);o.merge(h,p=>pl(p[0],p[1],p[2]),n=>norm([n[0],n[1]*Math.cos(a)+n[2]*Math.sin(a),n[1]*Math.sin(a)-n[2]*Math.cos(a)]),'body',true);
  if(lod<2)K.text(o,'platetext',['K471T','D214K','T742E'][n]+(1+t),.072,(u,v)=>[pl(u,v,.0105),n0],{adv:5.6,w:1.05})}
 if(!lod){const y=(N.grille[0][1]+N.grille[2][1])/2+.012,z=onZ(0,N.pop?-.36:y,3.05,1);// wings of the grille: the game's own mark
  if(!N.pop){const fl=(pts,mat,d)=>K.flat(o,mat,pts.map(p=>[p[0],y+p[1],z+d]),[0,0,1]);fl([[-.115,.026],[-.05,.042],[0,.046],[.05,.042],[.115,.026],[.05,.026],[.03,-.03],[0,-.042],[-.03,-.03],[-.05,.026]],'chrome',.012);fl([[-.03,.018],[.03,.018],[.015,-.022],[0,-.030],[-.015,-.022]],'dark',.0135)}
  const yb=N.wsp[2][1]+.006;for(const x of[-.02,.46]){const a=[x,yb-.01,wsZ(Math.abs(x),yb-.01)+.018],e=[x-.40,yb+.055,wsZ(Math.abs(x-.4),yb+.055)+.012];tube(o,'dark',[a,e],.006,5)}
  K.steering(o,[.40,-.01,n===1?.70:.80],.18);rbox(o,'dark',[0,.50,.62],[.22,.06,.03],.02,2);
  if(N.scoop){for(let i=0;i<3;i++)rbox(o,'dark',[0,.205+.016*i,1.325],[.56,.007,.02],.003,1)}
  for(const s of[1])tube(o,'steel',[[s*.62,B.bot+.02,tail(B.bot+.05)+.10],[s*.62,B.bot+.02,tail(B.bot+.05)-.03]],.032,14)}
}
// light bar on the roof and two guards in front of the grille (vcl_modcar025)
function gear(o,lod){const y=.722,z=.045,k=lod?1:3;const lens=(mat,a,b)=>{const n=lod>1?2:5,P=[],N=[];const pr=[[-.155,-.055],[-.158,-.010],[-.115,.062],[-.06,.078],[.06,.078],[.115,.062],[.158,-.010],[.155,-.055]];for(const x of[a,a+(b-a)*.80,a+(b-a)*.93,b]){const e=x===b?.70:x===a+(b-a)*.93?.92:1;P.push(pr.map(q=>[x,y+q[1]*e,z+q[0]*e]));N.push(pr.map((q,i)=>norm([x===b?1.2*Math.sign(b):0,q[1]*2+.03,q[0]])))}o.grid(mat,P,N);const c=P[3].reduce(add).map(v=>v/8);K.flat(o,mat,P[3],[Math.sign(b),0,0])};
 lens('copred',-.255,-.67);lens('copblue',.255,.67);rbox(o,'steel',[0,y+.004,z],[.51,.145,.325],.03,k);if(lod<2){for(const s of[-1,1])for(const d of[-1,1])for(let i=0;i<3;i++)rbox(o,'gap',[s*(.09+i*.052),y-.012,z+d*.163],[.022,.085,.008],.003,1);rbox(o,'dark',[0,y-.066,z],[1.30,.026,.24],.010,1);for(const s of[-1,1])rbox(o,'dark',[s*.56,y-.078,z],[.07,.045,.20],.012,1);
  if(!lod)for(const s of[-1,1])for(const x of[.36,.52])tube(o,'chrome',[[s*x,y-.04,z],[s*x,y+.045,z]],.030,10)}
 for(const s of[-1,1]){const x=s*.472,p=[[2.90,-.231],[3.012,-.231],[3.135,-.52],[3.060,-.811],[2.90,-.811]];// upright with a bent front
  const Q=poly([...p].map(q=>[...q,lod?0:.022])).pts,w=.052,P=[],N=[];for(const[dx,k]of[[-w,.90],[-w+.012,1],[w-.012,1],[w,.90]]){P.push(Q.map(q=>[x+dx,(q[1]+.52)*k-.52,(q[0]-3.03)*k+3.03]));N.push(Q.map((q,i)=>{const a=Q[(i+Q.length-1)%Q.length],b=Q[(i+1)%Q.length];return norm([k<1?Math.sign(dx)*.9:0,-(b[0]-a[0]),b[1]-a[1]])}))}const ar=Q.reduce((a,q,i)=>{const b=Q[(i+1)%Q.length];return a+q[0]*b[1]-b[0]*q[1]},0);if(ar<0)for(const r of N)for(const n of r){n[1]*=-1;n[2]*=-1}o.grid('rubber',P,N,false,true);K.flat(o,'rubber',P[0],[-1,0,0]);K.flat(o,'rubber',P[3],[1,0,0])}}
const wheels=[['wheel_f_r',-.823,WF],['wheel_r_r',-.880,WR],['wheel_f_l',.817,WF],['wheel_r_l',.874,WR]];
const rims=(n+t)%2||opt.police?{kind:'steel'}:{kind:'five',spokes:6,wo:.56,wi:.40};
return{name:opt.police?'police':'mod'+n+t,join:JOIN,cx:0,ground:WF[1]-TR,make,f,wheels,paintCol:opt.police?[.88,.88,.88]:[.80,.80,.82],keepPaint:!!opt.police,mats:opt.police?{paint:{c:[.36,.36,.369],k:0,e:.10}}:undefined,wheel:lod=>K.wheel({r:TR,rr:.292,w:.27,...rims,n:[26,18,12][lod],lod})}};
