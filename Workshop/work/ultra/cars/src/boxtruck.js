'use strict';
// Box truck (boxtrucka): small cab-over lorry with a tall box. Read off the game's own model (metres, y = 0 is the road, z forward).
const G=require('../tools/geo.js'),K=require('../tools/kit.js');const{V,mix,clamp,smax,smin,ss,curve,poly,nets,refine,cut,thin,build,Out,rbox,sweep,tube}=G;const{add,sub,mul,norm}=V;
const cx=0,WF=[2.07,.43],WR=[-1.92,.43],TR=.43;
// ---------------- the cab: one smooth body -----------------
const face=curve([[.25,3.33],[.60,3.36],[1.0,3.375],[1.35,3.36],[1.45,3.335],[1.9,3.225],[2.35,3.07],[2.6,2.97]]),wid=curve([[.2,1.06],[.6,1.09],[1.0,1.115],[1.4,1.120],[1.7,1.105],[2.2,1.045],[2.6,.985]]);
const roof=curve([[1.4,2.545],[2.0,2.560],[2.6,2.555],[3.0,2.510],[3.3,2.40]]);
const f=(x,y,z)=>{x=Math.abs(x);const side=(x-wid(y)-.012*Math.exp(-Math.pow((y-1.30)/.05,2)))*.99,top=y-roof(z)+.050*x*x,fr=(z-face(y)+.055*x*x+.05*Math.pow(x,6))*.95,back=1.575-z;
 let d=smax(side,fr,.10);d=smax(d,top,.12);d=smax(d,back,.035);const bot=mix(.985,.33,ss(2.40,2.60,z));return smax(d,(bot-y)*.62,.02)};
const zy=g=>p=>g(p[2],p[1]),xy=g=>p=>g(p[0],p[1]);
const onZ=(x,y)=>{let z=3.7;for(let i=0;i<60;i++){const v=f(x,y,z);if(Math.abs(v)<1e-4)break;z-=v}return z},onX=(y,z)=>{let x=1.4;for(let i=0;i<60;i++){const v=f(x,y,z);if(Math.abs(v)<1e-4)break;x-=v}return x};
function cab(lod,g){const Q=[{h:.032,tol:.003,ang:9},{h:.05,tol:.008,ang:15},{h:.09,tol:.025,ang:32}][lod],b=lod?0:.005;let m=nets(f,[0,.15,1.4],[1.3,2.75,3.6],Q.h);
 const wF=poly([[1.86,2.355,.05],[2.875,2.355,.06],[3.015,1.93,.3],[3.035,1.395,.05],[2.74,1.395,.09],[2.52,1.675,.10],[1.86,1.675,.05]]),ws=poly([[-.955,2.375,.09],[.955,2.375,.09],[1.015,1.475,.08],[-1.015,1.475,.08]]);
 const arch=(z,y)=>Math.hypot(z-WF[0],y-WF[1])-.555;
 if(lod<2)refine(m,p=>{let s=Q.h*1.25;if(Math.abs(wF(p[2],p[1]))<.05&&p[0]>.7||p[2]>3.1)s=Q.h*.6;if(p[0]>.7&&Math.abs(arch(p[2],p[1]))<.08)s=Q.h*.6;return s},2);
 const sd=p=>p[0]>.75&&p[2]>1.7&&p[2]<3.2,fr=p=>p[2]>2.75&&p[1]>1.40;
 const glass=(gg,wh)=>{if(lod<2)cut(m,p=>gg(p)-.030,l=>l==='body'?'seal':null,wh);cut(m,gg,l=>l==='seal'||l==='body'?'glass':null,wh)};glass(zy(wF),p=>sd(p)&&Math.abs(p[0]-wid(p[1]))<.045);glass(xy(ws),p=>fr(p)&&p[2]>face(p[1])-.25);
 // wheel arch: a dark liner under a rounded lip
 if(lod<2)cut(m,p=>Math.max(arch(p[2],p[1])-.050,.40-p[1]),l=>l==='body'?'lip':null,p=>p[0]>.7&&p[1]<1.2);cut(m,zy(arch),()=>'hole',p=>p[0]>.62);cut(m,p=>Math.max(p[1]-.995,p[2]-2.5),()=>'hole',p=>p[1]<1.0&&p[2]<2.45);
 const gap=(gg,w,wh)=>{if(lod)return;cut(m,p=>gg(p)-w,l=>['body','lip'].includes(l)?l+'~':null,wh);cut(m,p=>gg(p)+w,l=>l.endsWith('~')?l.slice(0,-1):null,wh);for(let i=0;i<m.L.length;i++)if(m.L[i].endsWith('~'))m.L[i]='gap'};
 const dr=poly([[1.70,2.44,.05],[2.905,2.44,.09],[3.075,1.93,.4],[3.090,1.05,.06],[2.60,1.05,.25],[2.42,1.045,.02],[1.70,1.045,.05]]);gap(zy(dr),.0055,p=>p[0]>.8&&p[2]<3.2);
 // panel below the screen with its air slots, lamps, grille
 const cowl=poly([[-1.01,1.375,.04],[1.01,1.375,.04],[1.00,1.235,.04],[-1.00,1.235,.04]]),lamp=poly([[.70,1.005,.03],[1.3,1.005,0],[1.3,.700,0],[.665,.700,.03]]),gr=[poly([[-.60,.965,.025],[.60,.965,.025],[.59,.885,.025],[-.59,.885,.025]]),poly([[-.575,.845,.025],[.575,.845,.025],[.565,.765,.025],[-.565,.765,.025]])];const F=p=>p[2]>3.0;
 cut(m,xy(cowl),l=>l==='body'?'cowl':null,F);const L=p=>Math.max(lamp(p[0],p[1]),3.10-p[2]);if(lod<2)cut(m,p=>L(p)-.014,l=>/^(body|gap)$/.test(l)?'seal':null,p=>p[2]>3.0);cut(m,L,l=>/^(body|gap|seal)$/.test(l)?'lamp':null,p=>p[2]>3.05);if(lod<2){cut(m,p=>Math.abs(p[1]-.868)-.010,l=>l==='lamp'?'seal':null,F);cut(m,p=>Math.max(.955-p[0],.868-p[1]),l=>l==='lamp'?'ind':null,F);cut(m,p=>.868-p[1],l=>l==='lamp'?'lampd':null,F)}
 for(const q of gr)cut(m,xy(q),l=>l==='body'?'grille':null,p=>p[2]>3.2);
 // three dark ribs on the corner and the line above the bumper
 gap(p=>p[1]-.665,.005,p=>p[2]>2.6);
 m=thin(m,Q.tol,Q.ang,{maxLen:lod?1.2:.35});
 const S={body:{mat:'paint',d:0,b},lip:{mat:'paint',d:.012,b:.009},gap:{mat:'gap',d:-.013,b:0},seal:{mat:'dark',d:0,b:0},glass:{mat:'glass',d:-.012,b:0},hole:{drop:1,inn:[-.16,0,0],wallmat:'under'},cowl:{mat:'dark',d:-.006,b:0},lamp:{mat:lod?'lampfar':'lampglass',d:-.004,b:.002},lampd:{mat:'dark',d:-.02,b:0},ind:{mat:'amber',d:.002,b:.003},grille:{mat:'dark',d:lod>1?0:-.035,b:0}};build(m,S,g)}
const rot=(g,mat,c,s,r,k,ax)=>{const h=new Out();rbox(h,mat,[0,0,0],s,r,k);const[co,si]=[Math.cos(ax),Math.sin(ax)];const T=q=>[q[0]*co-q[1]*si,q[0]*si+q[1]*co,q[2]];g.merge(h,p=>add(T(p),c),T)};
// strips on the side of the box, for the scribbles
function pen(g,mat,pts,w,x){const c=[];const n=8;for(let i=0;i+1<pts.length;i++){const p0=pts[Math.max(0,i-1)],p1=pts[i],p2=pts[i+1],p3=pts[Math.min(pts.length-1,i+2)];for(let k=0;k<n;k++){const t=k/n,h=a=>.5*(2*p1[a]+(p2[a]-p0[a])*t+(2*p0[a]-5*p1[a]+4*p2[a]-p3[a])*t*t+(3*p1[a]-p0[a]-3*p2[a]+p3[a])*t*t*t);c.push([h(0),h(1)])}}c.push(pts[pts.length-1]);const P=[],N=[];c.forEach((p,i)=>{const a=c[Math.max(0,i-1)],b=c[Math.min(c.length-1,i+1)],l=Math.hypot(b[0]-a[0],b[1]-a[1])||1,q=w*(.35+.65*Math.sin(Math.PI*clamp(i/(c.length-1),.05,.95)))*.5;P.push([[x,p[1]+(b[0]-a[0])/l*q,p[0]-(b[1]-a[1])/l*q],[x,p[1]-(b[0]-a[0])/l*q,p[0]+(b[1]-a[1])/l*q]]);N.push([[1,0,0],[1,0,0]])});g.grid(mat,P,N)}
function box(g,lod){const x1=1.43,y0=.945,y1=3.99,z0=-3.52,z1=1.415,k=lod>1?1:lod?2:5,R=.13;const q=(mat,a,b,c,d,n)=>g.quad(mat,a,b,c,d,n,n,n,n);
 // smooth skins inside a frame of rounded profiles
 const X=x1-.012,yt=y1-R,yb=y0+.19;const X1=[1,0,0];q('box',[X,yb,z0+.07],[X,yt,z0+.07],[X,yt,z1-R],[X,yb,z1-R],X1);q('box',[0,y1-.012,z0+.05],[0,y1-.012,z1-R],[x1-R,y1-.012,z1-R],[x1-R,y1-.012,z0+.05],[0,1,0]);q('box',[0,y0,z1-.012],[x1-R,y0,z1-.012],[x1-R,yt,z1-.012],[0,yt,z1-.012],[0,0,1]);q('under',[0,y0,z0],[x1,y0,z0],[x1,y0,z1],[0,y0,z1],[0,-1,0]);
 const arc=(a0,a1)=>{const r=[];for(let i=0;i<=k;i++){const a=mix(a0,a1,i/k);r.push([Math.cos(a),Math.sin(a)])}return r};
 // long edges: roof side, front uprights, roof front; ball corner between them
 const rail=(P,N)=>g.grid('rail',P,N);const A=arc(0,Math.PI/2);rail([z0,z1-R].map(z=>A.map(c=>[x1-R+c[0]*R,y1-R+c[1]*R,z])),[0,1].map(()=>A.map(c=>[c[0],c[1],0])));rail([y0,y1-R].map(y=>A.map(c=>[x1-R+c[0]*R,y,z1-R+c[1]*R])),[0,1].map(()=>A.map(c=>[c[0],0,c[1]])));rail([0,x1-R].map(x=>A.map(c=>[x,y1-R+c[0]*R,z1-R+c[1]*R])),[0,1].map(()=>A.map(c=>[0,c[0],c[1]])));
 {const P=[],N=[];for(let i=0;i<=k;i++){const a=i/k*Math.PI/2,p=[],n=[];for(let j=0;j<=k;j++){const b=j/k*Math.PI/2,v=[Math.cos(a)*Math.cos(b),Math.sin(a),Math.cos(a)*Math.sin(b)];p.push([x1-R+v[0]*R,y1-R+v[1]*R,z1-R+v[2]*R]);n.push(v)}P.push(p);N.push(n)}rail(P,N)}
 if(lod<2){// edges of the profiles, lower rail, drip moulding with its dark joint
  const e=lod?1:2;rbox(g,'rail',[x1-.012,yt-.018,(z0+z1-R)/2],[.036,.045,z1-R-z0],.010,e);rbox(g,'gap',[x1-.013,yt-.050,(z0+z1-R)/2],[.012,.022,z1-R-z0-.02],.002,1);rbox(g,'rail',[x1-.012,(yb+yt)/2,z1-R-.012],[.036,yt-yb+.1,.045],.010,e);rbox(g,'gap',[x1-.013,(yb+yt)/2,z1-R-.045],[.012,yt-yb,.022],.002,1);
  rbox(g,'rail',[x1-.018,y0+.095,(z0+z1)/2-.02],[.060,.190,z1-z0-.10],.018,e);rbox(g,'gap',[x1+.0125,y0+.178,(z0+z1)/2-.02],[.004,.014,z1-z0-.16],.001,1);
  if(!lod){// rows of rivets, seams between the sheets
   for(let z=z0+.72;z<z1-.3;z+=.84){rbox(g,'gap',[X+.0005,(yb+yt)/2,z],[.004,yt-yb-.08,.007],.001,1)}for(let z=z0+.16;z<z1-.2;z+=.28)rivet(g,[x1+.012,y0+.045,z],[1,0,0],.011)}
  // marker lamps on the top edge and low on the rail
  for(const z of[z0+.35,(z0+z1)/2,z1-.35]){rbox(g,'amber',[x1+.016,y0+.110,z],[.018,.050,.11],.008,1)}}
 else q('rail',[x1,y0,z0],[x1,yb,z0],[x1,yb,z1-R],[x1,y0,z1-R],X1);
 // scribbles of the street, no words
 if(lod<2){const xx=X+.003;const s=[[[-3.05,1.95],[-3.2,2.05],[-3.32,1.96],[-3.27,1.8],[-3.18,1.62],[-3.13,1.55]],[[-3.0,2.13],[-2.92,1.95],[-2.86,1.75]],[[-3.02,1.80],[-2.86,2.0],[-2.70,2.14],[-2.5,2.08]],[[-2.72,2.1],[-2.72,1.8],[-2.62,1.95],[-2.60,1.78]],[[-2.05,2.10],[-1.94,2.0],[-1.92,1.75],[-1.86,1.62]],[[-1.62,1.35],[-1.60,1.62],[-1.44,1.84],[-1.36,1.70],[-1.48,1.60]],[[-1.2,2.18],[-1.05,2.02],[-.86,1.80],[-.70,1.92]],[[-1.1,2.05],[-.9,2.14],[-.72,2.12],[-.66,1.98],[-.84,1.96]],[[-.3,2.1],[-.05,2.16],[.12,2.05],[.22,1.85],[.42,1.6],[.6,1.45]],[[.45,1.84],[.62,1.98],[.78,1.94],[.74,1.80],[.88,1.78],[.98,1.98],[.9,2.08]],[[-3.1,1.36],[-2.98,1.52],[-2.86,1.40],[-2.98,1.30]],[[.98,1.24],[1.05,1.5],[1.14,1.6],[1.16,1.3]]];for(const p of s)pen(g,'scrib',p,.030,xx);const fill=(mat,pts,d)=>{const q=[],n=pts.length;for(let i=0;i<n;i++){const[p0,p1,p2,p3]=[-1,0,1,2].map(k=>pts[(i+k+n)%n]);for(let k=0;k<4;k++){const t=k/4,h=a=>.5*(2*p1[a]+(p2[a]-p0[a])*t+(2*p0[a]-5*p1[a]+4*p2[a]-p3[a])*t*t+(3*p1[a]-p0[a]-3*p2[a]+p3[a])*t*t*t);q.push([h(0),h(1)])}}K.flat(g,mat,q.map(p=>[xx-.0015+d,p[1],p[0]]),[1,0,0])};
  fill('scribfill',[[-2.52,1.45],[-2.44,1.68],[-2.24,1.80],[-2.02,1.74],[-1.84,1.64],[-2.0,1.52],[-2.12,1.30],[-2.36,1.26]],0);pen(g,'scrib',[[-2.12,1.28],[-2.40,1.26],[-2.53,1.48],[-2.42,1.72],[-2.2,1.80],[-1.98,1.74],[-1.82,1.63]],.022,xx);fill('scribfill',[[-1.45,1.44],[-1.2,1.70],[-.95,1.66],[-.62,1.60],[-.66,1.24],[-1.38,1.22]],0);fill('scribskin',[[-.6,1.72],[-.35,1.98],[-.1,2.1],[.14,1.98],[.2,1.72],[.34,1.42],[.2,1.22],[-.14,1.22],[-.30,1.5]],0);pen(g,'scrib',[[-.62,1.70],[-.36,1.98],[-.1,2.11],[.16,1.98],[.24,1.70],[.42,1.36],[.7,1.22],[.9,1.34],[.96,1.62]],.020,xx)}
 // back: frame, roller door in slats, lamps, stripes
 const zb=z0;q('dark',[0,y0,zb+.055],[0,y1-.14,zb+.055],[1.13,y1-.14,zb+.055],[1.13,y0,zb+.055],[0,0,-1]);
 const e=lod>1?1:lod?1:2;if(lod<2){rbox(g,'rail',[1.285,(y0+y1)/2-.06,zb+.030],[.285,y1-y0-.12,.105],.022,e);rbox(g,'rail',[0,y1-.075,zb+.030],[2.70,.150,.105],.022,e);const n=lod?1:9,h=(y1-.15-y0-.10)/n;for(let i=0;i<n;i++)rbox(g,'box',[0,y0+.10+h*(i+.5),zb+.045],[2.24,h-.010,.035],lod?.004:.012,1);rbox(g,'steel',[0,y0+.05,zb+.030],[2.24,.10,.070],.015,1)}else{q('rail',[1.13,y0,zb],[1.13,y1,zb],[x1,y1-.05,zb],[x1,y0,zb],[0,0,-1]);q('rail',[0,y1-.15,zb],[0,y1-.01,zb],[1.13,y1-.01,zb],[1.13,y1-.15,zb],[0,0,-1]);q('box',[0,y0,zb+.03],[0,y1-.15,zb+.03],[1.13,y1-.15,zb+.03],[1.13,y0,zb+.03],[0,0,-1])}
 for(const[y,h,mat]of[[3.58,.155,'amber'],[1.665,.37,'red'],[1.215,.185,'red']]){if(lod<2)rbox(g,'dark',[1.215,y,zb-.022],[.105,h+.03,.020],.008,1);rbox(g,mat,[1.215,y,zb-.034],[.080,h,.030],lod?.004:.010,1)}
 for(const x of[.76,.98])K.flat(g,'red2',[[x-.10,1.17],[x+.0,1.17],[x+.10,1.335],[x+.0,1.335]].map(p=>[p[0],p[1],zb+.0265-(lod>1?.03:0)]),[0,0,-1]);
 if(!lod){for(const y of[1.36,2.13,2.9,3.67])for(const x of[.12,.33,.54,.75,.96])rivet(g,[x,y,zb+.0275],[0,0,-1],.012);rbox(g,'dark',[0,1.16,zb+.018],[.32,.17,.035],.05,2);tube(g,'steel',[[0,1.14,zb-.012],[.11,1.14,zb-.012]],.014,7);for(const y of[1.05,2.3,3.5])rbox(g,'steel',[1.135,y,zb-.012],[.05,.14,.03],.008,1)}}
function rivet(g,c,n,r){const a=norm(V.cross(Math.abs(n[1])>.5?[1,0,0]:[0,1,0],n)),b=V.cross(n,a);const P=[],N=[];for(const[k,h]of[[1,0],[.7,.6],[0,.8]]){const p=[],m=[];for(let i=0;i<=5;i++){const t=i/5*2*Math.PI,d=add(mul(a,Math.cos(t)),mul(b,Math.sin(t)));p.push(add(c,add(mul(d,r*k),mul(n,r*h))));m.push(norm(add(mul(d,k),n)))}P.push(p);N.push(m)}g.grid('steel',P,N)}
function rest(g,lod){const e=lod?1:2;
 // front bumper: a curved bar with set-in pockets
 {const pr=lod>1?[[0,-.155,1],[0,.155,1],[-.14,.155,1],[-.14,-.155,1]]:[[-.030,-.158],[-.006,-.145],[.002,-.10],[.002,.10],[-.006,.142],[-.030,.156],[-.16,.156],[-.16,-.158]];const x=lod>1?[0,.7,1.1]:[0,.35,.7,.95,1.06,1.105];const Z=x=>3.565-.055*x*x-.05*Math.pow(x,8);const path=x.map(v=>[v,.49,Z(v)]);path.push([1.122,.49,3.20]);sweep(g,'paint',pr,path,{side:i=>{const v=path[i][0];return i===path.length-1?[1,0,0]:norm([.11*v+.4*Math.pow(v,7)+(i===path.length-2?.6:0),0,1])}});
  if(lod<2)for(const[a,b]of[[.36,.62],[.785,.925]]){const c=(a+b)/2;const h=new Out();rbox(h,'dark',[0,0,0],[b-a,.215,.03],.018,e);const t=-Math.atan(.11*c+.4*Math.pow(c,7));g.merge(h,p=>[c+p[0]*Math.cos(t)-p[2]*Math.sin(t)*-1*-1,.49+p[1],Z(c)-.010+p[2]*Math.cos(t)+p[0]*Math.sin(t)])}
  if(!lod)for(let i=0;i<3;i++)rbox(g,'gap',[1.094+.006*(i<2),.49,3.10+i*.062],[.030,.29,.020],.006,1)}
 // lamps: two bowls behind the glass; bars in the grille
 if(!lod)for(const x of[.775,.945]){const y=.782,z=onZ(x,y)-.045,P=[],N=[];for(const[k,h,s]of[[1,.030,1],[.9,.032,.2],[.82,.012,-1],[.5,-.002,-.5],[.01,.010,.05]]){const p=[],n=[];for(let i=0;i<18;i++){const t=i/18*2*Math.PI,c=Math.cos(t),q=Math.sin(t);p.push([x+c*.070*k,y+q*.058*k,z+h]);n.push(norm([c*s,q*s,1]))}P.push(p);N.push(n)}g.grid('chrome',P.slice(0,3),N.slice(0,3),false,true);g.grid('lamp',P.slice(2),N.slice(2),false,true)}
 if(!lod)for(const y of[.925,.805])sweep(g,'dark',[[.004,-.008],[.004,.008],[-.03,.008],[-.03,-.008]],[0,.3,.57].map(x=>[x,y,onZ(x,y)-.016]),{side:()=>[0,0,1]});
 if(!lod)for(const x of[.30,.68])rbox(g,'gap',[x,1.305,onZ(x,1.305)-.001],[.30,.030,.012],.006,1);
 // mirrors on their arms
 if(lod<2){for(const y of[2.33,1.86])tube(g,'dark',[[1.04,y+(y>2?.06:-.25),2.50],[1.17,y+(y>2?.05:-.14),2.51],[1.235,y,2.49]],.013,lod?4:6);rbox(g,'dark',[1.245,2.095,2.47],[.150,.455,.085],.030,lod?1:3);rbox(g,'mirror',[1.245,2.095,2.424],[.120,.405,.012],.006,1)}else rbox(g,'dark',[1.245,2.095,2.47],[.150,.455,.085],.01,1);
 if(!lod){const x=onX(1.52,1.93);rbox(g,'gap',[x-.002,1.525,1.935],[.014,.085,.250],.018,1);rbox(g,'paint',[x+.010,1.540,1.935],[.020,.030,.19],.009,2);tube(g,'dark',[[1.055,1.30,1.66],[1.115,1.31,1.66],[1.115,2.02,1.66],[1.05,2.03,1.66]],.012,6)}
 // step below the door, arch liner
 {const n=lod?8:18,P=[],N=[];for(const x of[1.05,.60]){const p=[],m=[];for(let i=0;i<=n;i++){const a=-.18+(Math.PI+.36)*i/n;p.push([x,WF[1]+Math.sin(a)*.557,WF[0]+Math.cos(a)*.557]);m.push([0,-Math.sin(a),-Math.cos(a)])}P.push(p);N.push(m)}g.grid('under',P,N);g.quad('under',[.60,.35,1.5],[.60,1.1,1.5],[.60,1.1,2.65],[.60,.35,2.65],[1,0,0],[1,0,0],[1,0,0],[1,0,0]);g.quad('under',[0,.42,1.4],[1.0,.42,1.4],[1.0,.36,3.3],[0,.36,3.3],[0,-1,0],[0,-1,0],[0,-1,0],[0,-1,0])}
 if(lod<2){rbox(g,'dark',[.93,.42,1.44],[.34,.05,.20],.015,1);
  // under the box: beams, ribbed side sheets, tank and battery box, mud flaps
  rbox(g,'under',[.42,.76,-.95],[.10,.20,5.0],.02,1);rbox(g,'under',[.72,.75,-.55],[.04,.40,4.35],.01,1);if(!lod){const P=[],N=[];for(let z=-1.38;z<1.5;z+=.145)for(const[dz,dx,n]of[[0,0,-.6],[.018,.026,-.6],[.075,.026,.6],[.093,0,.6]]){P.push([[.742+dx,.94,z+dz],[.742+dx,.56,z+dz]]);N.push([0,1].map(()=>norm([1,0,n])))}g.grid('dark',P,N)}
  if(!lod){rbox(g,'steel',[.95,.70,.55],[.36,.36,.95],.10,2);for(const z of[.25,.85])rbox(g,'dark',[.95,.70,z],[.375,.375,.045],.10,1);rbox(g,'dark',[.95,.72,-.45],[.34,.34,.55],.025,1);rbox(g,'rubber',[1.10,.52,-2.47],[.66,.62,.018],.006,1);rbox(g,'dark',[1.10,.90,-1.92],[.68,.03,1.05],.012,1)}
  else{rbox(g,'dark',[.95,.70,.3],[.36,.36,1.45],.05,1)}
  // rear guard: a beam on two legs
  rbox(g,'dark',[0,.475,-3.60],[2.24,.125,.125],.025,e);for(const x of[.93]){rot(g,'dark',[x,.72,-3.50],[.14,.50,.10],.02,1,0)}
  tube(g,'under',[[0,.43,WR[0]],[.75,.43,WR[0]]],.075,8);tube(g,'under',[[0,.43,WF[0]],[.85,.43,WF[0]]],.05,6)}
 else{g.quad('under',[.72,.5,-3.4],[.72,.95,-3.4],[.72,.95,1.5],[.72,.5,1.5],[1,0,0],[1,0,0],[1,0,0],[1,0,0]);rbox(g,'dark',[0,.475,-3.60],[2.24,.125,.125],.01,1)}
 // inside of the cab
 if(lod<2){const M='cabin',q=(a,b,c,d,n)=>g.quad(M,a,b,c,d,n,n,n,n);q([0,2.47,1.62],[.93,2.42,1.62],[.93,2.40,3.0],[0,2.45,3.0],[0,-1,0]);q([0,1.0,1.625],[1.05,1.0,1.625],[.98,2.45,1.625],[0,2.45,1.625],[0,0,1]);q([1.06,1.66,1.62],[1.06,1.0,1.62],[1.06,1.0,3.1],[1.06,1.40,3.1],[-1,0,0]);q([0,1.05,1.62],[1.06,1.05,1.62],[1.06,1.05,3.3],[0,1.05,3.3],[0,1,0]);rbox(g,'dash',[0,1.36,3.08],[2.0,.20,.36],.07,lod?1:2);K.seat(g,'seat',[.52,1.42,2.0],.60,{lod:1})}}
function single(o,lod){if(!lod){K.steering(o,[.52,1.56,2.70],.21);for(const x of[-.05,.78]){const yb=1.475;const a=[x,yb,onZ(Math.abs(x),yb)+.018],e=[x-.62,yb+.10,onZ(Math.abs(x-.62),yb+.10)+.010];tube(o,'dark',[a,e],.008,5)}
  rbox(o,'plate',[0,.72,-3.665],[.34,.17,.012],.006,1);K.text(o,'platetext','6B24K',.080,(u,v)=>[[u,.72+v,-3.6725],[0,0,-1]],{adv:5.6,w:1.05});rbox(o,'steel',[0,.63,-3.655],[.10,.08,.03],.01,1)}}
const make=(lod=0)=>{const o=new Out();cab(lod,o);box(o,lod);rest(o,lod);o.mirror();single(o,lod);return{out:o}};
const wheels=[['wheel_f_r',-.985,WF],['wheel_f_l',.985,WF],['wheel_r_r',-1.275,WR],['wheel_r_l',1.275,WR],['wheel_r_ri',-.925,WR],['wheel_r_li',.925,WR]];
const wh=lod=>K.wheel({r:TR,rr:.262,w:.30,kind:'truck',n:[24,16,10][lod],lod});
module.exports={name:'boxtruck',cx,ground:0,make,f,wheels,wheel:wh,wheelOf:(n,lod)=>wh(/i$/.test(n)?Math.min(2,lod+1):lod),keepPaint:true,mats:{paint:{c:[.387,.387,.378],k:0},box:{c:[.36,.351,.338],k:3},rail:{c:[.414,.414,.405],k:0},scrib:{c:[.10,.095,.10],k:3},scribfill:{c:[.27,.265,.27],k:3},scribskin:{c:[.36,.315,.29],k:3},red2:{c:[.36,.03,.025],k:3}},paintCol:[.76,.76,.75]};
