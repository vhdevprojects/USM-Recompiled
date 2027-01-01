'use strict';
// Taxi (vcl_checkercab): old round American cab. All numbers read off the game's own model (metres, middle of the car = 0, z forward).
const G=require('../tools/geo.js'),K=require('../tools/kit.js'),DM=require('../tools/damage.js');const{V,mix,clamp,smax,smin,ss,curve,poly,nets,refine,cut,thin,build,Out,lathe,rbox,sweep,tube,circle}=G;const{add,sub,mul,norm,dot}=V;
const cx=.0985,WF=[1.96,-.596],WR=[-1.359,-.596],TR=.385;
// lines from the side
const bonnet=curve([[1.0,.262],[1.45,.262],[2.05,.258],[2.42,.238],[2.60,.212],[2.72,.165],[2.80,.10]]),bEdge=curve([[1.2,.175],[1.6,.160],[2.1,.095],[2.5,.035],[2.8,-.01]]),inner=curve([[1.1,.955],[1.5,.90],[2.0,.80],[2.5,.70],[2.85,.655]]);
const fend=curve([[-2.5,.085],[-2.3,.108],[-1.8,.135],[-1.0,.160],[0,.168],[1.4,.168],[2.4,.168],[2.85,.170]]);
const deck=curve([[-2.5,.10],[-2.36,.135],[-2.24,.160],[-1.8,.188],[-1.2,.222],[0,.25],[1.2,.25]]);
const roofC=curve([[-1.4,.36],[-1.2,.52],[-1.0,.665],[-.86,.745],[-.6,.785],[-.2,.810],[.2,.818],[.6,.812],[.95,.795],[1.15,.75],[1.4,.66]]);
// half width by height (sides of the lower body), a soft bulge, tucked in below
const sideW=curve([[-.95,.98],[-.78,1.045],[-.62,1.085],[-.40,1.103],[-.15,1.102],[.03,1.090],[.10,1.078],[.17,1.050],[.3,1.0]]);
const plan=curve([[-2.5,1.0],[-2.3,1.025],[-1.6,1.045],[-.6,1.05],[.6,1.05],[1.8,1.045],[2.5,1.03],[2.9,1.0]]);
function lower(x,y,z){
 const w=sideW(y)*plan(z)/1.05;const side=(x-w)*.99;
 // bonnet: a dome between two fenders like long blades
 const inn=inner(z),u=clamp(x/inn,0,1.3),front=ss(.9,1.5,z);
 const dome=mix(deck(z)-.045*Math.pow(x/1.0,2.4),bonnet(z)-(bonnet(z)-bEdge(z))*Math.pow(u,2.3),front);
 const nose=z-(2.715-.05*x*x*.6+.02*ss(.2,-.2,y));
 const zr=-(z+2.345-.035*x*x+.0*y);
 let core=smax(y-dome,smax(side,nose,.05),.055);core=smax(core,zr,.07);
 // fender blade: from the windscreen to the lamp, rear one lower and shorter
 const tip=2.80-.085*ss(.12,.02,y)*0;const brow=z-(2.735+.075*ss(-.02,.15,y));
 const bl=smax(smax(y-fend(z),side,.045),smax((inn-x)*.96,brow,.02),.028);
 const blade=z>.9?smax(bl,.9-z,.2):9;
 // rear shoulder
 let rs=z<1.2?smax(smax(y-fend(z),side,.05),smax(.80-x,zr,.04),.08):9;
 let d=smin(core,Math.min(blade,rs),.045);
 return smax(d,-.735-y+.0*z,.06)}
const wsZ=(x,y)=>1.418-.62*(y-.25)-.145*x*x-.05*Math.pow(x,6);
const rsZ=(x,y)=>-1.30+.70*(y-.20)+.09*x*x+.06*Math.pow(x,6);
function upper(x,y,z){const zf=(z-wsZ(x,y))*.84,zb=(rsZ(x,y)-z)*.80;const half=1.035-.155*ss(.05,.75,y)-.06*(y-.17)*.6-.03*ss(.4,-1.2,z)*0;const side=(x-half)*.98;const top=(y-(roofC(z)-.065*Math.pow(x/.9,2.6)))*.98;
 return smax(smax(smax(side,top,.17),zf,.09),smax(zb,-.05-y,.0),.13)}
const f=(x,y,z)=>{x=Math.abs(x);const a=lower(x,y,z);if(y<-.05||z>1.7||z<-1.7)return a;return smin(a,upper(x,y,z),.03)};
const zy=(g)=>p=>g(p[2],p[1]),xy=g=>p=>g(p[0],p[1]),xz=g=>p=>g(p[0],p[2]);
function side(lod,sd,D,stage){
 const Q=[{h:.030,tol:.0030,ang:8,wn:40},{h:.045,tol:.006,ang:13,wn:24},{h:.07,tol:.020,ang:30,wn:12}][lod];const b=lod?0:.005;
 let m=nets(f,[0,-.85,-2.5],[1.25,.95,2.95],Q.h);
 // -------- outlines -----------
 const front=p=>p[2]>.9,rear=p=>p[2]<-.9,top=p=>p[1]>-.5;
 // side windows with real pillars
 const wF=poly([[.262,.225,.03],[.262,.675,.045],[.905,.672,.07],[1.135,.222,.035]]),wR=poly([[.165,.225,.03],[.165,.672,.045],[-.395,.640,.09],[-.735,.222,.05]]);
 const ws=poly([[-1,.262,0],[-1,.700,0],[.80,.688,.09],[.895,.236,.07],[.5,.272,.5],[-.5,.272,.5]].map(p=>[p[0],p[1],p[2]]));
 const wsf=(x,y)=>Math.max(poly2(x,y),0);function poly2(x,y){return 0}
 const wsP=poly([[-.80,.685,.09],[.80,.685,.09],[.892,.242,.08],[.45,.304,.9],[-.45,.304,.9],[-.892,.242,.08]]);
 const rwP=poly([[-.745,.600,.14],[.745,.600,.14],[.83,.262,.09],[-.83,.262,.09]]);
 const at=(m0,g,name,where)=>cut(m0,g,name,where);
 const nr=l=>l==='body'?1:null;
 // finer mesh where lines run
 const lines=[zy(wF),zy(wR)];
 if(lod<2)refine(m,p=>{const d=Math.min(p[2]>.2||p[1]>.2?9:9,Math.abs(wF(p[2],p[1])),Math.abs(wR(p[2],p[1])));const e=p[2]>2.55?.016:9;const wh=Math.min(...[WF,WR].map(w=>Math.abs(Math.hypot(p[2]-w[0],p[1]-w[1])-.43)));let s=Q.h*1.2;if(p[1]>.15&&d<.06)s=Q.h*.6;if(p[2]>2.6)s=Math.min(s,Q.h*.5);if(wh<.05&&p[0]>.8)s=Math.min(s,Q.h*.6);if(p[2]<-2.2)s=Math.min(s,Q.h*.7);if(p[2]>1&&p[1]>-.1&&Math.abs(p[0]-inner(p[2]))<.07)s=Math.min(s,Q.h*.5);return s},2);
 const ring=(g,w)=>p=>g(p)-w;
 // glass, its rubber and the chrome strip around it
 const up=l=>l==='body',seal=.016,chr=.030;
 for(const[n,g,wh]of[['wf',zy(wF),p=>p[1]>.1&&p[0]>.5],['wr',zy(wR),p=>p[1]>.1&&p[0]>.5],['ws',xy(wsP),p=>p[2]>.95&&p[1]>.2&&p[2]<wsZ(p[0],p[1])+.03&&upper(...p)<.004],['rw',xy(rwP),p=>p[2]<-.75&&p[1]>.2]]){if(lod<2)cut(m,ring(g,chr),l=>l==='body'?'trim':null,wh);if(!lod)cut(m,ring(g,seal),l=>l==='trim'?'seal':null,wh);cut(m,g,l=>l==='seal'||l==='trim'||l==='body'?'glass':null,wh)}
 // wheel arches with a rounded lip band
 const aF=(z,y)=>Math.hypot((z-WF[0])/1.0,(y-WF[1])/.985)-.432,aR=(z,y)=>{const u=(z-WR[0]),v=(y-WR[1]);return Math.hypot(u,v*1.13)-.436};const arch=(z,y)=>Math.min(aF(z,y),aR(z,y));
 const low=p=>p[0]>.5;if(lod<2)cut(m,p=>Math.max(arch(p[2],p[1])-.075,-.70-p[1]),l=>l==='body'?'lip':null,low);cut(m,p=>arch(p[2],p[1]),()=>'hole',p=>p[0]>.72&&p[1]<0);
 // black band along the side, in two chrome lines
 const bandT=curve([[-2.4,.010],[-1,.050],[0,.056],[2.8,.056]]),bandB=curve([[-2.4,-.102],[-1,-.075],[0,-.068],[2.8,-.066]]);const sideOnly=p=>p[0]>.9;const endz=p=>Math.max(p[2]-2.695,-2.29-p[2]);
 if(lod<2)cut(m,p=>Math.max(p[1]-bandT(p[2])-.013,endz(p)),l=>l==='body'?'line':null,p=>sideOnly(p)&&p[1]>bandB(p[2])-.03),0;
 cut(m,p=>Math.max(p[1]-bandT(p[2]),endz(p)),l=>l==='body'||l==='line'?'band':null,p=>sideOnly(p));
 cut(m,p=>p[1]-bandB(p[2])+.013,l=>l==='band'?'line2':null,sideOnly);cut(m,p=>p[1]-bandB(p[2])+.013*1.999,l=>l==='line2'?'body':null,sideOnly);
 // panel gaps
 const dF=poly([[.176,.60,.02],[.176,-.655,.05],[1.03,-.655,.10],[1.36,-.30,.12],[1.262,.16,.04],[1.262,.60,.02]].map(p=>[p[0],p[1],p[2]]),.03),dR=poly([[.176,.60,.02],[.176,-.655,.05],[-.70,-.655,.12],[-.965,-.30,.14],[-.965,.60,.02]]);
 const gap=(g,w=.0045,where,only=['body','band','line2','line','lip'])=>{if(lod)return;cut(m,p=>g(p)-w,l=>only.includes(l)?l+'~':null,where);cut(m,p=>g(p)+w,l=>l.endsWith('~')?l.slice(0,-1):null,where);for(let i=0;i<m.L.length;i++)if(m.L[i].endsWith('~'))m.L[i]='gap'};
 gap(zy(dF),.0045,p=>p[0]>.8&&p[1]<.185);gap(zy(dR),.0045,p=>p[0]>.8&&p[1]<.185);
 // bonnet and boot lid
 gap(p=>Math.max(p[0]-(inner(p[2])-.012),1.36-p[2]+.10*p[0]*p[0]),.0045,p=>p[2]>1.0&&p[1]>-.12&&p[2]<2.66);
 const lid=poly([[-.78,-1.42,.05],[.78,-1.42,.05],[.93,-2.2,.03],[.93,-2.6,0],[-.93,-2.6,0],[-.93,-2.2,.03]]);gap(xz(lid),.0045,p=>p[2]<-1.2&&p[1]>-.02&&p[2]>-2.38);
 // front: lamp housings, indicators, grille
 const lamp=poly([[.715,.118,.045],[1.012,.118,.045],[1.012,-.040,.045],[.715,-.040,.045]]),ind=poly([[.745,-.098,.03],[1.025,-.098,.03],[1.025,-.178,.03],[.76,-.178,.03]]),face=p=>p[2]>2.55;
 cut(m,xy((x,y)=>lamp(x,y)-.020),l=>['body','band','line','line2','gap'].includes(l)?'lampring':null,face);cut(m,xy(lamp),l=>l==='lampring'?'lamp':null,face);
 if(lod<2)cut(m,xy((x,y)=>ind(x,y)-.013),l=>['body','band','line','line2','gap'].includes(l)?'indring':null,face);cut(m,xy(ind),l=>['indring','body','band'].includes(l)?'ind':null,face);
 const gr=poly([[-.655,-.115,.04],[.655,-.115,.04],[.70,-.395,.03],[-.70,-.395,.03]]);cut(m,xy(gr),l=>['body','gap'].includes(l)?'grille':null,p=>p[2]>2.4);
 // rear: lamps like fins, plate field
 const tl=poly([[.955,.058,.025],[1.07,.058,.03],[1.12,-.395,.03],[.985,-.395,.03]]);cut(m,p=>Math.max(tl(Math.min(p[0],1.045),p[1])-.012,p[2]+2.278),l=>l!=='hole'?'tlring':null,p=>p[2]<-2);cut(m,p=>Math.max(tl(Math.min(p[0],1.045),p[1]),p[2]+2.290),l=>l==='tlring'?'tail':null,p=>p[2]<-2);
 const pf=poly([[-.60,-.085,.125],[.60,-.085,.125],[.60,-.345,.125],[-.60,-.345,.125]]);cut(m,xy(pf),l=>l==='body'?'field':null,p=>p[2]<-2.2);
 // under edge: dark sill
 cut(m,p=>p[1]+.700,l=>['body','lip','gap'].includes(l)?'sill':null);
 if(stage>2)for(const[g,q]of[[wF,1],[wR,-1]])if(q===sd||stage>3)cut(m,DM.shards(zy(g)),x=>x==='glass'?'gone':null,p=>p[1]>.1&&p[0]>.5);
 if(stage===5){cut(m,p=>Math.max(2.44-p[2],p[1]-.045+.02*Math.sin(p[0]*9)),l=>/^(body|band|line|line2|lip)$/.test(l)?l+'@front':null);cut(m,p=>Math.max(lid(p[0],p[2]),-.02-p[1]),l=>l==='body'?'body@trunk':null,p=>p[2]<-1.2&&p[2]>-2.42);cut(m,p=>Math.max(p[0]-(inner(p[2])-.012),1.36-p[2]+.10*p[0]*p[0],-.10-p[1]),l=>l==='body'?'body@hood':null,p=>p[2]>1.0&&p[1]>-.2);cut(m,DM.patch,l=>/^body/.test(l)?l.replace('body','burnt'):null)}
 DM.bendMesh(m,D);m=thin(m,D?Q.tol*(stage>4?3:1.6):Q.tol,D?Q.ang*(stage>4?2.2:1.7):Q.ang,{maxLen:lod?.9:.32});
 if(stage===5)for(let i=0;i<m.L.length;i++){const l=m.L[i];if(l==='gap'||l==='hole'||l==='sill'||l.includes('@'))continue;const c=[0,1,2].map(k=>(m.P[m.T[i*3]][k]+m.P[m.T[i*3+1]][k]+m.P[m.T[i*3+2]][k])/3),q=D(c),u=[c[0]-q[0],c[1]-q[1],c[2]-q[2]];const[x,y,z]=u;let w=null;if(/^(lamp|lampring|ind|indring|grille)$/.test(l))w='front';else if(l==='glass'&&z>.95&&y>.2&&x<.86)w='windscreen';else if(l==='glass'&&z<-.75)w='rearscreen';else if(x>.75&&y>-.66&&dF(z,Math.min(y,.18))<0&&(y<.19||wF(z,y)<.05&&x>.8))w='door_f';else if(x>.75&&y>-.66&&dR(z,Math.min(y,.18))<0&&(y<.19||wR(z,y)<.05&&x>.8))w='door_r';else if(z>1.30&&z<2.66&&y>-.12&&x<inner(z)-.012&&z>1.36+.1*x*x)w='hood';else if(z<-1.2&&z>-2.38&&y>-.02&&lid(x,z)<0)w='trunk';if(w)m.L[i]=l+'@'+w}
 const o=new Out();
 const S={body:{mat:'paint',d:0,b},band:{mat:'black',d:.001,b:0},line:{mat:'chrome',d:.005,b:.003},line2:{mat:'chrome',d:.005,b:.003},gap:{mat:'gap',d:-.012,b:0},lip:{mat:'paint',d:.012,b:.010},hole:{drop:1,inn:[-.085,0,0],wallmat:'paint'},trim:{mat:'chrome',d:.004,b:.003},seal:{mat:'dark',d:.001,b:0},glass:{mat:'glass',d:-.012,b:0},gone:{drop:1,nowall:1},lampring:{mat:'chrome',d:.010,b:.008},lamp:{mat:'dark',d:-.03,b:0},indring:{mat:'chrome',d:.006,b:.005},ind:{mat:'amber',d:.002,b:.002},grille:{mat:'dark',d:-.045,b:0},tlring:{mat:'chrome',d:.006,b:.005},tail:{mat:'red',d:.004,b:.003},field:{mat:'paint',d:-.010,b:0},sill:{mat:'dark',d:-.004,b:0}};
 if(lod){S.lamp={mat:'lamp',d:lod>1?0:-.005,b:0};S.glass.d=lod>1?0:-.008;S.grille.d=lod>1?0:-.02}
 if(stage===5){S.burnt={...S.body,mat:'scorch'};S.body={...S.body};for(const l of new Set(m.L)){const[a,w]=l.split('@');if(w)S[l]={...S[a],part:w}}DM.lining(m,l=>/@(door_|hood|trunk|front)/.test(l)&&!/glass|gone/.test(l)?l.split('@')[1]:null,o,.05)}
 build(m,S,o);
 const g=new Out();g.part='body';extras(g,lod,m);
 DM.bendOut(g,D);o.merge(g);o.merge(DM.marks(m,DC,stage,sd,lod));return o}
const DC={zf:2.72,zr:-2.35,hw:1.10,yh:.26,zh:1.95,lh:.66,xh:.80,yb:-.35,yr:.81,zm:0,wf:WF[0],wr:WR[0],yd:-.22,stars:[[0,2,[.40,.50,1.25],.36,9],[1,2,[.95,.45,.6],.24,7],[-1,3,[.25,.45,-1.15],.34,8]]};
// loose pieces of the burnt car, as the game splits it
const piece=(c,mat,part)=>{const[x,y,z]=c;if(part!=='body')return null;if(/^sign/.test(mat)||mat==='dark'&&y>.79&&z>.4&&z<.8)return'sign';if(mat==='crack')return z>.8?'windscreen':'rearscreen';if(/^(chrome|rubber|plate|platetext|lamp|lampline)$/.test(mat)&&z<-1.85&&y<-.40)return'rear';if(z>2.40&&y<.05&&!/^(under|dark)$/.test(mat)||z>2.55&&y<.1)return'front';if(/^(gold|emblue)$/.test(mat))return'hood';return null};
// what lies under the bonnet once it is gone
function engine(o,lod){if(lod>1)return;const k=lod?1:2;o.part='body';rbox(o,'soot',[0,-.22,1.95],[.62,.40,.80],.06,k);rbox(o,'char',[0,.01,1.98],[.40,.10,.62],.05,k);for(const s of[-1,1])rbox(o,'soot',[s*.36,-.08,1.95],[.14,.16,.66],.04,k);rbox(o,'char',[0,-.25,2.42],[1.15,.48,.09],.02,1);const P=[],N=[];for(const[t,r]of[[0,.26],[.03,.26],[.03,.05]]){const p=[],n=[];for(let i=0;i<14;i++){const a=i/14*2*Math.PI;p.push([Math.cos(a)*r,-.2+Math.sin(a)*r,2.33+t]);n.push(t&&r<.2?[0,0,1]:[Math.cos(a),Math.sin(a),.3])}P.push(p);N.push(n)}o.grid('soot',P,N,false,true);rbox(o,'char',[.62,-.12,2.1],[.22,.22,.32],.03,1);o.quad('char',[-1,-.05,1.28],[1,-.05,1.28],[1,-.65,1.30],[-1,-.65,1.30],[0,0,1],[0,0,1],[0,0,1],[0,0,1])}
const make=(lod=0,stage=0)=>{let o=DM.whole(side,single,DC,lod,stage);if(stage===5){engine(o,lod);o=DM.burn(DM.regroup(o,piece))}return{out:o}};
const onZ=(x,y,z0,dir)=>{let z=z0;for(let i=0;i<40;i++){const v=f(x,y,z);if(Math.abs(v)<1e-4)break;z-=dir*v}return z};
function extras(g,lod,m){
 // bumpers: one thick bar bent around the corners
 const bump=(z0,dir,back,half)=>{const p=[];const n=lod?5:8,R=.15;const zf=x=>z0-dir*.035*Math.pow(x/half,2);p.push([0,0,zf(0)]);for(const x of lod>1?[half-R]:[.4,.75,half-R])p.push([x,0,zf(x)]);for(let i=1;i<=n;i++){const a=i/n*Math.PI/2;p.push([half-R+Math.sin(a)*R,0,zf(half-R)-dir*(1-Math.cos(a))*R])}p.push([half-.006,0,back]);return p};
 const prof=lod>1?[[.0,-.125,1],[.0,.125,1],[-.08,.125,1],[-.08,-.125,1]]:[[-.050,-.132],[-.012,-.128],[.004,-.110],[.008,-.06],[.002,-.028,1],[-.010,-.020,1],[-.010,.020,1],[.002,.028,1],[.008,.06],[.004,.110],[-.012,.126],[-.050,.130]];
 const yb=-.545;for(const[z0,d,bk]of[[2.885,1,2.44],[-2.485,-1,-1.90]]){const path=bump(z0,d,bk,1.128).map(p=>[p[0],yb,p[2]]);const side=i=>{const a=path[Math.max(0,i-1)],b=path[Math.min(path.length-1,i+1)],t=norm(sub(b,a));return d>0?[t[2]*-1,0,t[0]]:[t[2],0,-t[0]]};if(path[0][0]===0){}sweep(g,'chrome',prof,path,{ring:true,cap:false,side:i=>i===0?[0,0,d]:side(i)});if(lod<2){const e=path[path.length-1];G.V;K.flat(g,'chrome',prof.map(q=>[e[0]+q[0],yb+q[1],e[2]]),[0,0,-d])}}
 for(const z of[2.905,-2.505])rbox(g,'rubber',[.62,yb,z+(z>0?-.012:.012)],[.085,.29,.06],.02,lod?1:2);
 // grille: frame and bars
 const zg=2.745;const zAt=x=>zg-.03*x*x;if(lod<2){const fr=[[-.0001,-.098],[.66,-.098],[.675,-.112],[.722,-.385],[.708,-.402],[0,-.402]].map((p,i)=>[Math.max(0,p[0]),p[1],zAt(p[0])]);sweep(g,'chrome',lod?[[-.012,-.02,1],[-.012,.03,1],[.012,.03,1],[.012,-.02,1]]:[[-.014,-.03],[-.014,.022],[-.006,.032],[.006,.032],[.014,.022],[.014,-.03]],fr,{up:[0,0,1],side:(i)=>[[0,1,0],[.2,1,0],[1,.4,0],[1,-.2,0],[.6,-1,0],[0,-1,0]][i].reduce((a,x,k)=>(a[k]=x,a),[0,0,0]).map((x,_,q)=>x/Math.hypot(...q))});
  const nb=lod?3:5;for(let i=0;i<nb;i++){const y=-.098-(i+1)*(.304/(nb+1)),w=.665+.05*(i+1)/(nb+1);sweep(g,'chrome',lod?[[.012,-.012,1],[.012,.012,1],[-.02,.012,1],[-.02,-.012,1]]:[[.016,-.006],[.018,.002],[.012,.012],[-.03,.018],[-.03,-.014],[.006,-.013]],[[0,y,zAt(0)-.012],[w*.5,y,zAt(w*.5)-.012],[w,y,zAt(w)-.012]],{side:()=>[0,0,1]})}
  if(!lod)for(const x of[.22,.44])rbox(g,'chrome',[x,-.25,zAt(x)-.016],[.012,.28,.022],.004,1)}
 // head lamps: bowl, glass, chrome ring (one large rounded lamp each side)
 if(!lod){const c=[.8635,.039],pr=poly([[-.1385,.069,.042],[.1385,.069,.042],[.1385,-.069,.042],[-.1385,-.069,.042]]).pts.slice().reverse();const face=z=>q=>[c[0]+q[0]*1,c[1]+q[1],0];const zf=(x,y)=>onZ(x,y,2.76,1);const rings=(k,dz,mat,nz)=>pr.map(q=>{const x=c[0]+q[0]*k,y=c[1]+q[1]*k;return[x,y,zf(c[0],c[1])-(y-c[1])*-.62*1+dz]});
  const P=[],N=[];for(const[k,dz]of[[1.02,-.018],[.86,.006],[.62,.020],[.34,.028],[.001,.031]]){P.push(rings(k,dz));N.push(pr.map(q=>norm([q[0]*k*1.6,q[1]*k*1.6-.45*0,1])))}g.grid('lamp',P,N,false,true);
  const R=[],M=[];for(const[k,dz]of[[.80,.0125],[.78,.0165],[.74,.0165],[.72,.0135]]){R.push(rings(k,dz));M.push(pr.map(()=>[0,0,1]))}g.grid('lampline',R,M,false,true)}
 // mirror on a chrome arm
 if(lod<2){tube(g,'chrome',[[1.035,.20,1.16],[1.10,.235,1.15],[1.155,.262,1.145]],.013,lod?4:7);const h=lod?1:3;rbox(g,'paint',[1.20,.275,1.135],[.20,.115,.07],.032,h);rbox(g,'mirror',[1.20,.275,1.10],[.168,.085,.012],.005,1)}
 // door handles, wipers, badge, arch liners
 if(!lod){for(const z of[-.665,.42]){const x=1.079*1;tube(g,'chrome',[[x-.02,.115,z-.115],[x+.014,.118,z-.105],[x+.022,.119,z-.06],[x+.022,.119,z+.05],[x+.014,.118,z+.095],[x-.02,.115,z+.105]],.0105,7);rbox(g,'gap',[x-.004,.114,z],[.012,.034,.15],.005,1)}}
 for(const w of[WF,WR]){const n=lod?8:18,P=[],N=[];for(const x of[1.05,.56]){const p=[],q=[];const ky=w===WF?.985:1/1.13;for(let i=0;i<=n;i++){const a=-.30+(Math.PI+.6)*i/n;p.push([x,w[1]+Math.sin(a)*.440*ky,w[0]+Math.cos(a)*.440]);q.push([0,-Math.sin(a),-Math.cos(a)])}P.push(p);N.push(q)}g.grid('under',P,N);const c=[.56,w[1],w[0]];for(let i=0;i<n;i++)K.flat(g,'under',[c,P[1][i],P[1][i+1]],[1,0,0])}
 // floor
 const fl=(z0,z1,y)=>g.quad('under',[0,y,z0],[1.0,y,z0],[1.0,y,z1],[0,y,z1],[0,-1,0],[0,-1,0],[0,-1,0],[0,-1,0]);const dq=[];fl(-2.3,-1.82,-.62);fl(-.90,1.50,-.725);fl(2.42,2.7,-.62);
 if(lod<2){// cabin: what is seen through the glass
  const M='cabin';const roof=[];const P=[],N=[];const zs=lod?[-1.0,-.3,.5,.98]:[-1.02,-.8,-.5,0,.5,.8,1.0];for(const z of zs){const p=[],q=[];for(const x of[0,.3,.6,.78]){p.push([x,roofC(z)-.055-.07*Math.pow(x/.9,2.6),z]);q.push([0,-1,0])}P.push(p);N.push(q)}g.grid(M,P,N);
  // inner side below the windows, back shelf, dashboard
  g.quad(M,[.955,.205,-1.2],[.955,.205,1.25],[.93,-.45,1.25],[.93,-.45,-1.2],[-1,0,0],[-1,0,0],[-1,0,0],[-1,0,0]);g.quad(M,[1.0,.20,-.9],[1.0,.20,1.15],[.955,.20,1.15],[.955,.20,-.9],[0,1,0],[0,1,0],[0,1,0],[0,1,0]);g.quad(M,[0,.17,-1.36],[.92,.17,-1.36],[.92,.17,-.92],[0,.17,-.92],[0,1,0],[0,1,0],[0,1,0],[0,1,0]);g.quad(M,[0,-.45,-1.2],[.95,-.45,-1.2],[.95,-.45,1.3],[0,-.45,1.3],[0,1,0],[0,1,0],[0,1,0],[0,1,0]);g.quad(M,[0,.17,-.92],[.98,.17,-.92],[.98,-.45,-1.0],[0,-.45,-1.0],[0,0,1],[0,0,1],[0,0,1],[0,0,1]);
  rbox(g,'dash',[0,.105,1.15],[1.86,.17,.42],.06,lod?1:2);
  // pillars from inside
  const pil=(a,b,w)=>{g.quad(M,[a[0]-.03,a[1],a[2]-w],[b[0]-.03,b[1],b[2]-w],[b[0]-.03,b[1],b[2]+w],[a[0]-.03,a[1],a[2]+w],[-1,0,0],[-1,0,0],[-1,0,0],[-1,0,0])};pil([.99,.2,.213],[.875,.665,.213],.05);
  K.seat(g,'seat',[.0,-.20,-.52],1.72,{lod:1,bench:true,heads:[.45]});if(!lod||1)K.seat(g,'seat',[.46,-.20,.50],.72,{lod:1})}}
function single(o,lod){o.part='body';
 // roof sign
 const z=.565,y0=.795;const wB=.285,wT=.215,d0=.075,d1=.045,h=.175;if(lod<2){rbox(o,'dark',[0,y0+.012,z],[.60,.035,.17],.012,1)}
 const sec=(y,w,d)=>[[-w,y,z-d],[w,y,z-d],[w,y,z+d],[-w,y,z+d]];const r=lod?1:2;const P=[],N=[];const c4=poly([[-wB,-d0,.03],[wB,-d0,.03],[wB,d0,.03],[-wB,d0,.03]]).pts;const rr=lod>1?[[-wB,-d0],[wB,-d0],[wB,d0],[-wB,d0]]:c4;const L=[[0,1],[.82,.80],[.94,.765],[1,.70],[1,.001]];for(const[t,k]of lod>1?[[0,1],[1,.75],[1,.001]]:L){P.push(rr.map(q=>[q[0]*(t<1&&t>0||t===0?mix(1,.77,t):k),y0+t*h,z+q[1]*(t===1?k*.75:mix(1,.58,t))]));N.push(rr.map(q=>t===1?[0,1,0]:norm([q[0]/wB*(Math.abs(q[0])>wB-.035?1:0),t>.9?1:.28,q[1]/d0])))}o.grid('sign',P,N,false,true);
 if(lod<2)for(const s of[1,-1]){const n=norm([0,.28,s]);const pl=(u,v)=>{const y=y0+.083+v,t=(y-y0)/h,zz=z+s*(d0*mix(1,.58,t)+.004);return[[-u*s,y,zz],n]};const q=[[-.205,-.055],[.205,-.055],[.185,.058],[-.185,.058]].map(p=>pl(...p));K.flat(o,'signface',q.map(x=>[x[0][0],x[0][1],x[0][2]-s*.001]),n);K.text(o,'signtext','TAXI',.078,(u,v)=>{const[p,nn]=pl(u,v);return[[p[0],p[1],p[2]+s*.002],nn]},{adv:6.0,w:1.35})}
 // plates
 for(const[y,zz,s]of[[-.215,-2.345,-1]]){const zp=zz-.0;rbox(o,'plate',[0,y,zp-.006],[.50,.165,.022],.012,lod?1:2);if(lod<2)K.text(o,'platetext','2T97',.085,(u,v)=>[[u,y+v,zp-.0185],[0,0,-1]],{adv:5.8,w:1.1})}
 if(lod<2){rbox(o,'plate',[0,-.545,2.884],[.44,.15,.02],.012,1);if(lod<2)K.text(o,'platetext','2T97',.08,(u,v)=>[[-u,-.545+v,2.8955],[0,0,1]],{adv:5.8,w:1.1})}
 // the crown on the nose, as on the game's own cab: dark outline, silver middle, a gold wing on each side, blue foot
 if(lod<2){const zb=(x,y)=>onZ(Math.abs(x),y,2.95,1),N0=[0,.12,1],P0=(x,y,d)=>[x,.055+y,zb(x,.055+y)+d];const pl=(mat,pts,d,k=1)=>{const c=[pts.reduce((a,p)=>a+p[0],0)/pts.length,pts.reduce((a,p)=>a+p[1],0)/pts.length];const q=pts.map(p=>P0(...p,d)),w=pts.map(p=>P0(p[0]+(p[0]-c[0])*.035,p[1]+(p[1]-c[1])*.035,-.004));const n=norm(N0);for(let i=0;i<q.length;i++){const j=(i+1)%q.length,m=norm([pts[i][0]+pts[j][0]-2*c[0],pts[i][1]+pts[j][1]-2*c[1],.03]);o.grid(mat,[[q[i],q[j]],[w[i],w[j]]],[[m,m],[m,m]])}
   // filled from the middle point
   K.flat(o,mat,q,n)};const mir=p=>[...p,...p.slice().reverse().filter(v=>v[0]!==0).map(v=>[-v[0],v[1]])];
  pl('dark',mir([[0,.082],[.030,.074],[.045,.050],[.072,.042],[.090,.020],[.128,.006],[.140,-.022],[.136,-.066]]),.010);
  pl('emblue',mir([[0,-.034],[.110,-.040],[.112,-.056]]),.016);
  pl('chrome',mir([[0,.062],[.011,.044],[.026,.026],[.031,.004],[.026,-.014],[.013,-.024]]),.020);
  for(const s of[1,-1])pl('gold',[[.040,.022],[.060,.020],[.082,-.002],[.112,-.012],[.108,-.030],[.044,-.027]].map(p=>[p[0]*s,p[1]]),.015)
  // wipers, inner mirror, steering wheel
  for(const x of[-.10,.50]){const a=[x,.268,wsZ(Math.abs(x),.268)+.022],e=[x-.40,.330,wsZ(Math.abs(x-.4),.330)+.014];tube(o,'dark',[a,e],.006,5);const m2=mul(add(a,e),.5);tube(o,'dark',[add(m2,[.17,-.030,.012]),add(m2,[-.21,.034,.0])],.005,4)}
  K.steering(o,[.44,.14,.86]);rbox(o,'dark',[0,.63,.98],[.24,.065,.03],.02,2)}else if(lod===1){}
}
const wheels=[['wheel_f_r',-.8285,WF],['wheel_r_r',-.8285,WR],['wheel_f_l',1.0265,WF],['wheel_r_l',1.0265,WR]];
module.exports={name:'taxi',cx,ground:WF[1]-TR,make,f,wheels,wheel:lod=>K.wheel({r:TR,rr:.247,w:.265,kind:'steel',n:[24,18,12][lod],lod,white:false}),wheelX:.14};
