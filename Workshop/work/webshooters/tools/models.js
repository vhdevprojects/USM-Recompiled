'use strict';// The web shooters. Every one: () -> Model. Colours are drawn flat with ink lines, as the costumes of the mod
const B=require('./build.js'),{arm,Model,lerp,D,add,sub,dot,cross,norm}=B;
const INK=[16,17,22,120],st=(x,a,b)=>{const t=Math.max(0,Math.min(1,(x-a)/(b-a)));return t*t*(3-2*t)},mixc=(a,b,k)=>a.map((x,i)=>lerp(x,b[i],k)),k=(c,f,s)=>[Math.min(255,c[0]*f),Math.min(255,c[1]*f),Math.min(255,c[2]*f),s===undefined?c[3]:s];
const edge=(u,v,w,h,px)=>Math.min(u*w,(1-u)*w,v*h,(1-v)*h)<px;                 // ink along the border of an area
const metal=(c,v)=>v<.16?k(c,1.28):v<.24?k(c,1.55,210):v>.80?k(c,.62):c;         // three flat tones across a part
// more points in long faces, so that a shell can follow a thick sleeve; every edge is judged alone, so no gaps appear
function finer(G,L){for(const q of G.M)for(let k=0;k<4;k++){const mid=new Map(),T=[],m=(a,b)=>{const A=q.V[a],B2=q.V[b];if(Math.hypot(...sub(A.p,B2.p))<=(A.p[1]>.092&&B2.p[1]>.092?.009:L))return-1;const y=a<b?a+'_'+b:b+'_'+a;if(!mid.has(y)){mid.set(y,q.V.length);q.V.push({...A,p:A.p.map((x,i)=>(x+B2.p[i])/2),t:A.t.map((x,i)=>(x+B2.t[i])/2)})}return mid.get(y)};
 for(const[a,b,c]of q.T){const x=m(a,b),y=m(b,c),z=m(c,a),n=(x>=0)+(y>=0)+(z>=0);if(!n)T.push([a,b,c]);else if(n===3)T.push([a,x,z],[x,b,y],[z,y,c],[x,y,z]);else if(n===1){if(x>=0)T.push([a,x,c],[x,b,c]);else if(y>=0)T.push([a,b,y],[a,y,c]);else T.push([a,b,z],[z,b,c])}else if(x<0)T.push([a,b,y],[a,y,z],[z,y,c]);else if(y<0)T.push([a,x,z],[x,b,c],[x,c,z]);else T.push([x,b,y],[a,x,y],[a,y,c])}
 if(T.length===q.T.length)break;q.T=T}return G}
const M={};
const side=(s,t)=>{const A=arm();let a=0,b=85;for(let i=0;i<20;i++){const m=(a+b)/2;if(A.rad(s,m)*Math.sin(m*D)<Math.abs(t))a=m;else b=m}return a*Math.sign(t)};// angle at which a point of the skin lies t beside the middle

// --- 1. The model of the game itself (cutscene pack S02_IGC2): two half shells, trigger with a round pad
M.game={name:'Ultimate',from:'Ultimate Spider-Man (2005), cutscene of mission 2 (itm_web_shooter)',make(o={}){const G=require('./game_model.js').load();if(!o.bare)for(const q of G.M)q.T=q.T.filter(f=>f.every(j=>q.V[j].p[1]<.0935));/* without glove only: the bar into the palm */finer(G,o.step||.02);const m=new Model('game',256),A=arm(),t=G.tex,sc=o.scale||1.05;
 // the picture of the game (64 x 32), drawn sharper: smooth enlargement, then steps of tone and the dark joints as ink
 const at=(u,v,c)=>{const x=u*t.w-.5,y=v*t.h-.5,x0=Math.floor(x),y0=Math.floor(y),f=x-x0,g=y-y0,q=(a,b)=>t.data[(((b%t.h)+t.h)%t.h*t.w+((a%t.w)+t.w)%t.w)*4+c];return lerp(lerp(q(x0,y0),q(x0+1,y0),f),lerp(q(x0,y0+1),q(x0+1,y0+1),f),g)};
 const a=m.mat(248,124,(u,v)=>{const U=u*1.04-.02,c=[0,1,2].map(i=>at(U,v,i)),l=(c[0]+c[1]+c[2])/3;if(l<92)return INK;const s=l>186?1.12:l>158?.98:l>128?.84:.62;return[170*s,172*s,184*s,190]});
 // Bore and trigger follow the arm of the figure: the shell never lies below the skin, the button rests on the palm
 const fit=(r,n)=>Math.max(n,Math.min(n+.004,r))/r;const map=p=>{const s=p[1]-.0928-.007,x=-(p[0]-.031)*sc,y=p[2]*sc;if(p[1]>.0935){const k=st(s,-.004,.03),c=lerp(.031*sc,A.rad(s,0)+.0045-A0,k)-lerp(0,lerp(.031*sc,.022,st(s,.055,.078)),k)*1;return A.loc(s,lerp(x,x+c-(k?0:0),k),y)}
  const q=add(add(A.O,A.pl,x),A.th,y),r=Math.hypot(x,y),a=Math.atan2(y,x)/D,inner=Math.hypot(p[0]-.031,p[2])<.0297,rr2=Math.hypot(p[0]-.031,p[2]),need=(A.rad(s,a)+(inner?.0012:.0042+Math.max(0,Math.min(.0045,(rr2-.032)*.45))))/r;return r>.02?A.loc(s,x*need,y*need):A.loc(s,x,y)},A0=0;
 G.M.forEach((q,i)=>{const id=q.V.map(v=>{const s=v.p[1]-.0928-.007,h=st(s,-.004,.03);return m.vert(map(v.p),(v.t[0]+.02)/1.04,v.t[1],a,'x',h>0?h:0,false)});
  // smooth where the faces meet flat, hard at the edges: group by the direction of the face
  for(const f of q.T){const P=f.map(j=>m.V[id[j]]),n=norm(cross(sub(P[1].p,P[0].p),sub(P[2].p,P[0].p)));if(!isFinite(n[0])||Math.hypot(...cross(sub(P[1].p,P[0].p),sub(P[2].p,P[0].p)))<1e-10)continue;const O3=f.map(j=>q.V[j].p),n0=norm(cross(sub(O3[1],O3[0]),sub(O3[2],O3[0]))),c=O3[0].map((x,z)=>(x+O3[1][z]+O3[2][z])/3),ra=norm([c[0]-.031,0,c[2]]),d=dot(n0,ra),g=i+(Math.abs(n0[1])>.7?(n0[1]>0?'a':'b'):Math.abs(d)>.6?(Math.hypot(c[0]-.031,c[2])>.0325?'o':'i'):'s'+Math.round(Math.atan2(n0[2],n0[0])*2));
   const r=P.map(v=>{const w=m.vert(v.p,v.uv[0],v.uv[1],a,g,v.w,false);m.V[w].inner=g.endsWith('i');return w});m.T.push(r)}});
 // the mapping keeps the hand of the prop: turn all faces if it does not
 let sgn=0;for(const f of m.T){const g=m.V[f[0]].g;if(!g.endsWith('o'))continue;const P=f.map(j=>m.V[j].p),n=cross(sub(P[1],P[0]),sub(P[2],P[0]));sgn+=dot(n,sub(P[0],A.O))-dot(n,A.ax)*dot(sub(P[0],A.O),A.ax)}if(sgn<0)for(const f of m.T)[f[1],f[2]]=[f[2],f[1]];
 for(const v of m.V)v.emb=v.inner?"rim":false;const used=new Set(m.T.flat()),re=new Map(),V=[];[...used].forEach(j=>{re.set(j,V.length);V.push(m.V[j])});m.V=V;m.T=m.T.map(f=>f.map(j=>re.get(j)));return m}};
// spoon or bar from the cuff into the palm
function trigger(m,mt,{s0,h0,s1=.078,h1=.004,half=.0045,wide=.0045,th=.0018,n=6}){const A=arm(),P=[];for(let i=0;i<=n;i++){const x=i/n,s=lerp(s0,s1,x),h=lerp(h0,h1,st(x,0,.65))+.003*Math.sin(Math.PI*x);P.push({p:palm(s,PRESS[1]*st(x,.1,.9),h),w:st(s,-.006,.032),half:lerp(half,wide,st(x,.55,.85)),th})}m.strip(mt,P,A.pl);return P}
// paint of a lever: ink only along its edges, no lines across at the joints of the pieces
const lever=(m,c)=>m.mat(64,6,u=>{const f=Math.floor(u*4)%4,x=(u*4)%1;return f===1||f===3?k(c,.45):x<.13||x>.87?INK:x<.36?k(c,1.32):x>.70?k(c,.74):c});
const RAIMI_WIRES_OVER_GLOVE=true;
const PRESS=[.070,-.004],palm=(s,t,h)=>arm().at(s,side(s,t),h);
// a simple lever with a round button, for models whose lever is not known: our addition, only on bare hands
function press(m,bar,pad,sd,{s0,h0,half=.0026,wide=.0030,r=.0072,th=.0010,lift=.0010}){const A=arm(),P=[],n=7;for(let i=0;i<=n;i++){const x=i/n,s=lerp(s0,PRESS[0]-r*.6,x);P.push({p:palm(s,PRESS[1]*st(x,.1,.9),lerp(h0,.0030,st(x,0,.6))),w:st(s,-.006,.032),half:lerp(half,wide,x),th})}m.strip(bar,P,A.pl);contact(m,pad,sd,r,lift+.0034)}
// flat round contact lying in the palm
function contact(m,pad,sd,r,h){const A=arm(),q=palm(PRESS[0],PRESS[1],0);m.lathe(sd,add(q,A.dir(0),-.0012),A.dir(0),[[r,0],[r,h],[r*.88,h+.0010]],{n:14,cap:pad,w:1})}
// --- 2. The classic of the comics: tapered grey-blue cuff, long flat covers of the cartridges, lever with a spoon in the palm
M.classic={name:'Classic',from:'cuff of the comics (after a panel shown by The Direct, issue not known)',make(o0={}){const bare=!!o0.bare,m=new Model('classic',256),A=arm(),G=[122,146,168,180],P=[142,168,190,190],W=[226,230,234,150];
 const cuff=m.mat(200,44,(u,v)=>{if(v<.05||v>.95)return INK;return v<.12?k(G,1.35):v>.86?k(G,.66):(v>.17&&v<.20)?k(G,.5):G}),rim=m.mat(60,8,(u,v)=>v<.35?INK:W),side=m.mat(16,16,()=>k(G,.55)),
 plate=m.mat(64,30,(u,v)=>{if(edge(u,v,64,30,1.6))return INK;if(v<.22&&Math.abs(Math.hypot((u-.5)*64,(v-.13)*30)-2.2)<.8)return INK;if(u<.12)return k(P,1.3);if(Math.abs(u-.80)<.02)return k(P,.6);return u>.82?k(P,.74):P}),
 dots=m.mat(40,40,(u,v)=>{const r=Math.hypot(u-.5,v-.5);if(r>.44)return INK;if(Math.abs(r-.31)<.03)return INK;if(Math.abs(u-.5)<.045&&r<.22)return INK;return r>.36?k(P,.8):k(P,1.12)}),
 bar=m.mat(40,20,(u,v)=>edge(u,v,40,20,1.2)?INK:metal(P,v)),nz=m.mat(24,24,(u,v)=>Math.hypot(u-.5,v-.5)<.2?INK:k(P,.9));
 m.band(cuff,[[-.112,.0135],[-.108,.0145],[-.060,.0095],[-.016,.0072],[-.012,.0062]],{n:18,rim});
 for(const a of[52,104,156,204,256,308])m.plate(plate,-.100,-.026,a-19,a+19,.0085,.0165,{side,n:2,deg:2});
 m.lathe(side,A.at(-.093,0,.010),A.dir(0),[[.0105,0],[.0095,.0055]],{n:10,cap:dots});
 // lever: clasp, nozzle, spoon
 m.plate(plate,-.052,-.014,-17,17,.0075,.0150,{side,n:2});
 m.lathe(bar,add(A.at(-.030,0,.0155),A.pl,.001),A.ax,[[.0052,-.012],[.0052,.010],[.0034,.012],[.0034,.022]],{n:8,cap:nz});
 for(const s of[-.034,-.022])m.lathe(bar,add(A.at(s,0,.0150),A.th,-.011),A.th,[[.0026,0],[.0026,.022]],{n:6,cap:side});
 if(!bare)return m;// worn under the glove: the lever is only seen on a bare hand
 trigger(m,lever(m,P),{s0:-.018,h0:.0095,half:.0032,wide:.0036,s1:.068});
 const pad=palm(.074,PRESS[1],.0040);m.lathe(bar,add(pad,A.pl,-.002),A.pl,[[.0085,0],[.0092,.0018],[.0078,.0042]],{n:10,cap:m.mat(24,24,(u,v)=>{const r=Math.hypot(u-.5,v-.5);return r>.42?INK:r>.30?k(P,1.2):Math.abs(r-.28)<.03?INK:k(P,.8)}),w:1});return m}};
// --- 3. The Amazing Spider-Man (2012): watch case with red lens, open gears, green cells, cartridge tube, knurled knob, bar into the palm
M.amazing={name:'Amazing',from:'The Amazing Spider-Man (2012)',make(o0={}){const bare=!!o0.bare,m=new Model('amazing',256),A=arm(),N=[40,46,74,170],S=[150,156,170,200],BR=[196,150,70,190],s0=-.062;
 const strap=m.mat(120,20,(u,v)=>edge(.5,v,99,20,1.6)?INK:(v>.40&&v<.60)?[58,64,96,150]:Math.abs(v-.40)<.03||Math.abs(v-.60)<.03?INK:N),rim=m.mat(24,8,()=>k(N,.6)),
 bez=m.mat(120,14,(u,v)=>v<.12||v>.9?INK:v<.40?k(N,1.75,200):N),dark=m.mat(16,16,()=>[24,26,38,140]),
 gear=m.mat(72,72,(u,v)=>{const x=(u-.5)*72,y=(v-.5)*72,R=Math.hypot(x,y);if(R>34.6)return INK;let c=[48,42,40,120];for(const[a,r,n,col]of[[20,9.5,10,BR],[62,8,9,S],[104,10,11,BR],[150,8.5,9,k(BR,.8)],[196,9.5,10,S],[238,8,9,BR],[282,10,11,k(BR,.85)],[328,8.5,9,S]]){const cx=25*Math.cos(a*D),cy=25*Math.sin(a*D),q=Math.hypot(x-cx,y-cy),w=Math.atan2(y-cy,x-cx),t=r+(Math.cos(w*n)>0?0:-1.8);if(q<t+1.1)c=INK;if(q<t)c=col;if(q<t*.62&&q>t*.34&&Math.cos(w*3)<.55)c=[48,42,40,120];if(q<1.6)c=INK}return c}),
 lens=m.mat(56,56,(u,v)=>{const x=u-.5,y=v-.5,r=Math.hypot(x,y);if(r>.47)return INK;if(r>.42)return[92,12,18,200];const sp=Math.hypot(x+.15,y+.17)<.085;if(sp)return[255,206,196,255];if(x+y<-.24&&r>.27)return[236,66,54,230];const ring=Math.abs(r-.24)<.018;return ring?[92,10,16,220]:r<.24?[158,18,24,230]:[196,28,32,230]}),
 lcd=m.mat(56,16,(u,v)=>{if(edge(u,v,56,16,1.6))return INK;const x=(u-.08)/.84*5,i=Math.floor(x),f=x-i;if(x<0||x>=5||f<.14||f>.86||v<.25||v>.75)return[30,34,46,140];return i<4?[84,236,150,255]:[40,84,66,180]}),
 tube=m.mat(60,24,(u,v)=>{if(v<.06||v>.94)return INK;if(Math.abs(v-.24)<.03)return INK;const l=(u+.13)%1;return l<.12?k(N,2.3,220):l<.45?k(N,1.35):l>.8?k(N,.7):N}),tcap=m.mat(20,20,(u,v)=>{const r=Math.hypot(u-.5,v-.5);return r>.42||r<.12?INK:k(S,.75)}),
 knob=m.mat(48,14,(u,v)=>v<.1||v>.9?INK:Math.sin(u*Math.PI*2*12)>.35?k(S,1.2):k(S,.5)),bar=m.mat(48,16,(u,v)=>edge(.5,v,99,16,1)?INK:metal(S,v));
 m.band(strap,[[s0-.0165,.0030],[s0-.0145,.0044],[s0+.0145,.0044],[s0+.0165,.0030]],{n:20,rim});
 // case: the dial lies flat on the palm side, a foot closes the gap to the round arm
 const o=A.at(s0,0,.0015),d=A.dir(0),q=A.th;m.lathe(dark,add(o,d,-.0125),d,[[.0225,0],[.0265,.0125],[.0278,.0140],[.0278,.0160]],{n:16,cap:gear,embed:.013});
 const p=add(o,d,.0032);m.lathe(bez,p,d,[[.0205,0],[.0205,.0062],[.0185,.0088]],{n:16,cap:dark});m.lathe(lens,add(p,d,.0086),d,[[.0165,0],[.0164,.0004]],{n:14,cap:lens});
 // green cells beside the lens (little finger side), like the lower edge of the watch in the film
 const box=(c,ax2,hx,hy,hz,top,sd)=>{const e=norm(ax2),f=norm(cross(d,e)),pt=(x,y,z)=>({p:add(add(add(c,e,x*hx),f,y*hy),d,z)}),fr=()=>add(c,d,hz*.4),X=[[-1,-1],[1,-1],[1,1],[-1,1]];m.grid([[pt(-1,-1,hz),pt(1,-1,hz)],[pt(-1,1,hz),pt(1,1,hz)]],top,{from:fr});for(let i=0;i<4;i++){const a=X[i],b=X[(i+1)%4];m.grid([[pt(...a,-.004),pt(...b,-.004)],[pt(...a,hz),pt(...b,hz)]],sd,{from:fr})}};
 box(add(add(o,d,.0034),q,-.0225),A.ax,.0135,.0048,.0052,lcd,dark);
 m.lathe(tube,add(add(o,d,.0124),A.ax,-.019),A.ax,[[.0062,-.0315],[.0076,-.0295],[.0076,0]],{n:10,cap:tcap});
 m.lathe(knob,add(add(o,d,.0085),A.ax,.0195),A.ax,[[.0030,0],[.0030,.0055],[.0052,.0056],[.0052,.0155]],{n:10,cap:tcap});
 if(!bare)return m;// no lever over the glove in the film; on the bare hand after the drawings of Ed Natividad for the film
 trigger(m,lever(m,S),{s0:s0+.026,h0:.0062,half:.0036,wide:.0052,s1:.070,th:.0013,n:7});const A2=palm(.074,PRESS[1],.0032);m.lathe(bar,add(A2,d,-.0015),d,[[.0082,0],[.0082,.0036]],{n:8,cap:m.mat(24,24,(u,v)=>{const r=Math.hypot(u-.5,v-.5);return r>.41?INK:Math.abs(r-.22)<.035?INK:k(S,r<.22?.7:1)}),w:1});return m}};
// ---- common parts of the models below
const lin=(a,b,n)=>[...Array(n+1)].map((_,i)=>lerp(a,b,i/n)),rr=(u,v)=>Math.hypot(u-.5,v-.5);
const paints={cyl:(c,w,h,ends=1.2)=>(u,v)=>(ends&&(v*h<ends||(1-v)*h<ends))?INK:(l=>l<.10?k(c,1.45,230):l<.22?k(c,1.2):l<.62?c:k(c,.62))((u*2)%1),
 disc:(c,ring)=>(u,v)=>{const r=rr(u,v);return r>.43?INK:ring&&Math.abs(r-ring)<.035?INK:ring&&r<ring?k(c,1.2):c},
 flat:(c,w,h,px=1.3)=>(u,v)=>edge(u,v,w,h,px)?INK:c,
 hole:c=>(u,v)=>rr(u,v)<.27?INK:rr(u,v)>.44?INK:c};
// --- 4. Homemade (Spider-Man: Homecoming): wide black strap, on the inner wrist a bulky frame of scrap: layered plates, rods, bolts, bright nozzle
M.homemade={name:'Homemade',from:'Spider-Man: Homecoming (2017), first web shooters',make(o0={}){const bare=!!o0.bare,m=new Model('homemade',256),A=arm(),K=[44,45,54,120],G=[98,100,110,190],S=[176,180,190,220],DK=[62,63,72,170],d=A.dir(0),ax=A.ax,th=A.th,s0=-.050,Z=.0110;
 const strap=m.mat(150,34,(u,v)=>(v<.05||v>.95)?INK:(Math.abs(v-.14)<.02||Math.abs(v-.86)<.02)&&(u*60)%1<.6?[112,112,124,110]:v<.3?k(K,1.35):K),rim=m.mat(16,8,()=>k(K,.7)),dark=m.mat(16,16,()=>[34,35,42,140]),
 pl=m.mat(60,44,(u,v)=>{if(edge(u,v,60,44,1.6))return INK;for(const[x,y]of[[.1,.14],[.9,.14],[.1,.86],[.9,.86]])if(Math.hypot((u-x)*60,(v-y)*44)<2.4)return Math.hypot((u-x)*60,(v-y)*44)<1.3?S:INK;return u+v*.4<.34?k(G,1.35):Math.abs(v-.5)<.02?INK:v>.5?k(G,.8):G}),
 pl2=m.mat(48,24,(u,v)=>edge(u,v,48,24,1.5)?INK:v<.22?k(S,1.2):v>.74?k(S,.66):S),cy=m.mat(40,30,paints.cyl(S,40,30)),dc=m.mat(40,30,paints.cyl(DK,40,30)),bolt=m.mat(20,20,paints.disc(S,0)),rib=m.mat(40,30,(u,v)=>(v*7)%1<.3?INK:u%.5<.12?k(S,1.3):u%.5>.32?k(S,.6):S),nz=m.mat(24,24,paints.hole(S));
 m.band(strap,[[s0-.027,.0024],[s0-.0245,.0058],[s0+.0245,.0058],[s0+.027,.0024]],{n:20,rim});
 // buckle bars at both sides of the frame
 for(const a of[-50,50]){const c=A.at(s0,a,.0052),q=A.dir(a);m.box(c,ax,q,.0250,.0042,-.002,.0042,pl2,dark,{bev:.001});for(const x of[-.017,0,.017])m.lathe(cy,add(add(c,ax,x),q,.0038),q,[[.0024,0],[.0024,.0030],[.0014,.0042]],{n:6,cap:bolt})}
 const o=A.at(s0,0,0);m.box(o,ax,d,.0325,.0235,-.009,Z,pl,dark,{bev:.0012});
 m.box(add(add(o,ax,-.006),d,Z),add(ax,th,.12),d,.021,.0125,-.001,.0046,pl2,dark,{bev:.001});
 // rods along the frame, ribbed pressure tube in the middle, bright nozzle to the hand
 for(const t of[-.0172,.0172]){const c=add(add(o,d,Z+.0046),th,t);m.lathe(t<0?dc:cy,c,ax,[[.0047,t<0?-.034:-.028],[.0047,.0]],{n:8,cap:bolt});m.lathe(t<0?cy:dc,c,ax,[[.0034,-.001],[.0034,t<0?.026:.031]],{n:7,cap:bolt});for(const x of[-.020,.012])m.box(add(add(c,ax,x),d,-.0046),ax,d,.0026,.0060,-.0005,.0104,pl2,dark)}
 const c=add(o,d,Z+.0105);m.lathe(rib,c,ax,[[.0072,-.026],[.0072,.006]],{n:9,cap:bolt});m.lathe(cy,c,ax,[[.0050,.005],[.0050,.024],[.0068,.0245],[.0068,.033],[.0045,.040]],{n:8,cap:nz});
 // knobs and bolts standing up
 for(const[x,t,h]of[[-.0285,.0095,.012],[-.0285,-.0095,.009],[.021,.0095,.013],[.021,-.0095,.015],[.029,.0195,.007],[-.004,-.0225,.008]]){const q=add(add(add(o,ax,x),th,t),d,Z-.0005);m.lathe(cy,q,d,[[.0020,0],[.0020,h-.0035],[.0038,h-.0034],[.0038,h],[.0020,h+.0016]],{n:7,cap:bolt})}
 // trigger, over the fingerless glove too: two copper and black rods across the ball of the hand, cross head, flat lever under two fingers
 const w=s=>st(s,-.006,.032),cop=m.mat(24,16,paints.cyl([176,120,70,200],24,16)),P=(s,t,h)=>({p:palm(s,t,h),w:w(s)});
 for(const t of[-.0062,.0062]){m.wire(cop,lin(-.024,.024,5).map(s=>P(s,t+PRESS[1]*st(s,-.02,.03),lerp(.0062,.0050,st(s,-.02,.03)))),.0021,6);m.wire(dc,[P(-.016,t+PRESS[1]*.05,.0064),P(-.004,t+PRESS[1]*.3,.0060)],.0031,6)}
 const x=palm(.027,PRESS[1],.0010);m.box(x,ax,d,.0046,.0112,0,.0086,pl2,dark,{bev:.001,w:w(.027)});for(const t of[-.0085,.0085])m.lathe(cy,add(add(x,th,t),d,.0080),d,[[.0024,0],[.0024,.0024],[.0015,.0032]],{n:6,cap:bolt,w:w(.027)});
 m.strip(lever(m,S),lin(.029,.074,5).map(s=>({...P(s,PRESS[1],lerp(.0062,.0036,st(s,.029,.060))),half:lerp(.0036,.0056,st(s,.045,.062)),th:.0011})),d);return m}};
// --- 5. Stark: pale gold shell at the thumb side running into a point, dark plate with cyan circuits, arm to a round sensor in the palm
M.stark={name:'Stark',from:'Spider-Man: Homecoming (2017), suit made by Tony Stark',make(o0={}){const bare=!!o0.bare,m=new Model('stark',256),A=arm(),AU=[172,156,112,235],SI=[150,156,166,240],DK=[26,30,40,170],CY=[70,232,240,255],d=A.dir(0);
 const line=(x,y,L,w)=>L.some(([a,b,c,e])=>{const X=c-a,Y=e-b,t=Math.max(0,Math.min(1,((x-a)*X+(y-b)*Y)/(X*X+Y*Y||1)));return Math.hypot(x-a-X*t,y-b-Y*t)<w});
 const Ls=[[10,8,10,34],[10,34,20,44],[20,44,20,70],[28,6,28,26],[28,26,40,38],[40,38,40,60],[50,8,50,30],[50,30,62,42],[62,42,62,76],[70,10,70,30],[70,30,82,42],[82,42,82,66],[34,66,48,80],[48,80,72,80],[8,56,8,84]],dots=[[20,70],[40,60],[62,76],[82,66],[34,66],[8,84],[72,80]];
 const hex=(x,y,r)=>Math.max(Math.abs(x)*.866+Math.abs(y)*.5,Math.abs(y))/r,
 plate=m.mat(92,92,(u,v)=>{const x=u*92,y=v*92;if(edge(u,v,92,92,1.5))return INK;const hx=hex(x-46,y-80+22,0+11);if(hx<1)return hx>.78?[232,240,240,220]:Math.abs((x-46)*(y-58))<5?[240,244,244,220]:[206,34,40,220];if(dots.some(([a,b])=>Math.hypot(x-a,y-b)<2.3))return CY;if(line(x,y,Ls,.95))return[92,112,128,210];/* the light of the lines in the film frame is a projection */return y>84?k(DK,1.7):DK}),
 shell=m.mat(100,60,(u,v)=>{if(edge(u,v,100,60,1.7))return INK;if(u<.05)return k(AU,1.45,250);if(Math.abs(u-.34-.08*v)<.012||Math.abs(v-.80)<.016&&u>.34)return INK;if(u<.36)return u<.14?k(AU,.62):u<.20?k(AU,1.5,250):u<.29?AU:k(AU,.74);if(v>.80)return k(SI,u%.2<.06?1.5:.95);const q=u+v*.10;return q<.44?k(SI,.70):q<.50?k(SI,1.55,255):q<.64?k(SI,1.08):q<.74?k(SI,.80):q<.78?k(SI,1.4,250):k(SI,.60)}),
 sd=m.mat(16,16,()=>[96,90,78,170]),rim=m.mat(16,8,()=>[20,22,30,130]),base=m.mat(100,20,(u,v)=>edge(.5,v,9,20,1.4)?INK:v<.26?[78,82,96,180]:[52,56,68,160]),
 bar=m.mat(30,60,(u,v)=>edge(u,v,30,60,1.6)?INK:Math.abs(u-.5)<.06?[74,82,98,190]:DK),
 sens=m.mat(44,44,(u,v)=>{const r=rr(u,v);if(r>.45)return INK;if(Math.abs(r-.36)<.03)return[120,210,216,240];if(Math.abs(r-.20)<.035)return CY;if(r<.08)return CY;return DK}),sw=m.mat(20,10,()=>[44,48,58,170]);
 // dark band all round (its far side does not show in the pictures and stays plain)
 m.band(base,[[-.058,.0018],[-.056,.0032],[-.012,.0032],[-.010,.0018]],{n:20,rim});
 m.sheet(plate,lin(-50,37,5),a=>-.108+.00026*Math.abs(a+5),a=>-.006-.00008*Math.abs(a+5),(a,t)=>.0038+.0010*Math.sin(Math.PI*t),{ts:[0,.35,.7,1],side:sd,bev:.0012});
 m.sheet(shell,[33,42,54,68,84,102,122,142,160],a=>a<35?-.138:lerp(-.126,-.048,st(a,35,162)),a=>-.003-.00005*(a-34),(a,t)=>lerp(.0022,.0058,st(t,0,.45))+(a>40&&a<150?.0008:0),{ts:[0,.2,.4,.6,.8,1],side:sd,bev:.0014});
 // small raised emitter at the front edge between plate and shell
 m.lathe(sw,A.at(-.012,8,.0068),A.ax,[[.0044,-.012],[.0050,-.002],[.0050,.006],[.0034,.008]],{n:9,cap:m.mat(16,16,(u,v)=>rr(u,v)<.26?CY:rr(u,v)>.43?INK:SI)});
 // flat round sensor in the palm, no lever and no cable; on a bare hand a dull dark strip holds it (our addition)
 if(bare)press(m,lever(m,[52,58,72,180]),sens,sw,{s0:-.013,h0:.0050,half:.0060,wide:.0026,r:.0105});else contact(m,sens,sw,.0105,.0022);return m}};
// --- 6. Insomniac (Marvel's Spider-Man, 2018): red wing across the inner wrist, dark panels, silver tips, big chrome nozzle with three holes, double lights
M.insomniac={name:'Insomniac',from:"Marvel's Spider-Man (2018), Advanced Suit",make(o0={}){const bare=!!o0.bare,m=new Model('insomniac',256),A=arm(),RD=[206,34,38,190],DK=[48,50,60,150],W=[224,226,226,215],S=[170,176,188,230],d=A.dir(0),ax=A.ax,th=A.th;
 const red=m.mat(80,20,(u,v)=>edge(u,v,80,20,1.4)?INK:v>.72?k(RD,.68):v<.25?[240,72,66,200]:RD),hood=m.mat(70,60,(u,v)=>{if(edge(u,v,70,60,1.6))return INK;const x=Math.abs(u-.5);if(Math.abs(x-.16-.12*(1-v))<.012)return INK;if(Math.abs(v-.62)<.014&&x<.17)return INK;return x>.36?k(RD,.72):v<.2?[240,72,66,200]:RD}),rsd=m.mat(12,12,()=>k(RD,.52)),
 pan=m.mat(80,50,(u,v)=>{if(edge(u,v,80,50,1.5))return INK;if(Math.abs((u-.5)*1.2+(v-.5))<.022||Math.abs((u-.2)-(v-.5)*.3)<.014)return INK;for(const[x,y]of[[.12,.2],[.88,.24],[.12,.8],[.85,.8]])if(Math.hypot((u-x)*80,(v-y)*50)<1.7)return[210,160,90,200];return v<.3?k(DK,1.3):DK}),
 dsd=m.mat(12,12,()=>[26,27,34,120]),blk=m.mat(24,40,(u,v)=>edge(u,v,24,40,1.4)?INK:v>.62&&v<.70?INK:v<.62?[34,36,44,150]:[74,80,96,170]),tip=m.mat(30,40,(u,v)=>edge(u,v,30,40,1.4)?INK:v>.6?k(W,.78):W),tsd=m.mat(12,12,()=>k(W,.6)),
 chr=m.mat(60,34,(u,v)=>{if(v<.05||v>.95||Math.abs(v-.32)<.03||Math.abs(v-.62)<.025)return INK;const l=(u*2)%1;return l<.12?k(S,1.45,250):l<.24?S:l<.4?k(S,.55):l<.72?k(S,1.12):k(S,.72)}),
 face=m.mat(48,48,(u,v)=>{const x=u-.5,y=v-.5,r=Math.hypot(x,y);if(r>.46)return INK;if(r>.38)return k(S,1.3,250);if(r>.34)return INK;for(let i=0;i<3;i++){const a=(90+i*120)*D;const q=Math.hypot(x-.19*Math.cos(a),y-.19*Math.sin(a));if(q<.085)return INK;if(q<.125)return k(S,1.3)}return r<.07?INK:k(S,.62)}),
 lamp=m.mat(20,20,(u,v)=>{const r=rr(u,v);return r>.42?INK:Math.hypot(u-.4,v-.38)<.14?[255,255,255,255]:r<.3?[150,176,200,240]:W}),coil=m.mat(30,30,(u,v)=>(v*8)%1<.38?INK:u%.5<.15?k(S,1.2):k(S,.7)),rim=m.mat(12,8,()=>[24,25,32,120]),strap=m.mat(60,16,(u,v)=>edge(.5,v,9,16,1.3)?INK:DK);
 const f=a=>-.002-.012*st(Math.abs(a),45,120)+.003*Math.exp(-Math.pow((Math.abs(a)-54)/12,2)),r=a=>{const x=Math.abs(a);return x<24?-.082+.006*x/24:x<42?lerp(-.076,-.058,(x-24)/18):lerp(-.070,-.046,(x-42)/78)};
 // the strap below closes the ring (the far side is not shown in the picture: plain)
 m.band(strap,[[-.048,.0014],[-.046,.0026],[-.020,.0026],[-.018,.0014]],{n:20,rim});
 for(const g of[1,-1]){const A1=lin(14,116,6).map(a=>a*g).sort((a,b)=>a-b);m.sheet(pan,A1,a=>r(a)+.003,a=>f(a)-.003,.0052,{side:dsd,h0:.0005});
  m.sheet(red,lin(40,112,5).map(a=>a*g).sort((a,b)=>a-b),r,a=>r(a)+.0075,.0088,{side:rsd,bev:.0010});
  m.sheet(blk,[66,73,80].map(a=>a*g).sort((a,b)=>a-b),a=>r(a)-.0012,a=>f(a)-.009,.0100,{side:dsd,bev:.0009});
  m.sheet(tip,[98,108,122].map(a=>a*g).sort((a,b)=>a-b),a=>r(a)-.001+.0006*(Math.abs(a)-98),a=>f(a)+.001-.0007*(Math.abs(a)-98),.0104,{side:tsd,bev:.0014});
  // pod with two lights at the front edge
  const c=A.at(f(54)-.004,54*g,.0060),q=A.dir(54*g);m.box(c,ax,q,.0065,.0048,-.005,.0074,red,rsd,{bev:.0012});for(const[z,rad]of[[.0036,.0030],[-.0020,.0023]])m.lathe(tsd,add(add(c,q,z),ax,.0060),ax,[[rad,0],[rad,.0022]],{n:8,cap:lamp});
  // pipe in the gap beside the spine
  m.lathe(coil,add(A.at(-.034,22*g,.0060),ax,0),ax,[[.0034,-.014],[.0034,.012]],{n:7})}
 m.sheet(red,lin(-112,112,12),a=>f(a)-.0115,f,(a,t)=>.0088+.0035*Math.exp(-Math.pow(a/26,2)),{side:rsd,bev:.0010});
 m.sheet(hood,[-36,-24,-11,11,24,36],r,a=>Math.abs(a)>30?-.058:Math.abs(a)>16?-.046:-.010,(a,t)=>.0095+.0050*Math.exp(-Math.pow(a/24,2))*st(t,-.3,.6),{ts:[0,.5,1],side:rsd,bev:.0012});
 // nozzle under the front bar, pointing to the hand; it stands clear of the bending wrist
 const c=A.at(-.012,0,.0110);m.lathe(chr,c,ax,[[.0088,-.012],[.0088,.004],[.0104,.0045],[.0104,.0165],[.0092,.0180]],{n:14,cap:face});
 if(bare)press(m,lever(m,[78,82,94,180]),m.mat(28,28,paints.disc(DK,.28)),tsd,{s0:-.020,h0:.0022});return m}};// our addition: a lever is not known
// --- 7. Scarlet Spider: ring of silver capsules standing side by side round the wrist, two thin bands hold them
M.scarlet={name:'Scarlet Spider',from:'Web of Spider-Man #118 (1994) and later comics, Ben Reilly',make(o0={}){const bare=!!o0.bare,m=new Model('scarlet',256),A=arm(),S=[186,194,206,225],s0=-.040,N=14,L=.0185;
 const cap=m.mat(56,70,(u,v)=>{if(u<.04||u>.96)return INK;const a=Math.min(v,1-v);if(Math.abs(a-.20)<.018)return INK;return u<.24?k(S,.88):u<.42?k(S,1.35,250):u<.68?S:k(S,.60)}),end=m.mat(20,20,()=>k(S,.72)),ring=m.mat(80,10,(u,v)=>v<.16||v>.84?INK:[104,112,128,200]),under=m.mat(16,16,()=>[30,32,40,120]);
 m.band(under,[[s0-.0150,.0012],[s0-.0145,.0030],[s0+.0145,.0030],[s0+.0150,.0012]],{n:18,rim:under});
 for(let i=0;i<N;i++){const a=(i+.5)/N*360,o=A.at(s0,a,0),d=A.dir(a),t=norm(cross(d,A.ax)),hw=Math.PI*(A.rad(s0,a)+.004)/N*.985,C=lin(-90,90,6),pt=(s,q,e)=>({p:add(add(A.at(s,a,.0012),t,Math.sin(q*D)*hw*e),d,(.0012+Math.cos(q*D)*.0082)*e)}),mid=add(o,d,-.004);
  m.grid([[s0-L,.52],[s0-L+.0045,1],[s0+L-.0045,1],[s0+L,.52]].map(([s,e])=>C.map(q=>pt(s,q,e))),cap,{from:()=>mid});
  for(const g of[-1,1]){const n=++m.nm,I=C.map(q=>{const x=pt(s0+g*L,q,.52);return m.vert(x.p,.5+.5*Math.sin(q*D),.5+.5*Math.cos(q*D),end,n)});for(let j=1;j+1<I.length;j++)m.face([I[0],I[j],I[j+1]],p=>add(p,A.ax,-g))}}
 for(const s of[s0-.0085,s0+.0085])m.band(ring,[[s-.0016,.0088],[s-.0014,.0106],[s+.0014,.0106],[s+.0016,.0088]],{n:28});
 if(bare)press(m,lever(m,S),m.mat(28,28,paints.disc(S,.26)),end,{s0:-.024,h0:.0040});return m}};// our addition: a lever is not known
// --- 8. Prototype made for the film of 2002 and not used: strap of black links, brass plate with cells, grey cylinder, brass nozzle, wires to two buttons
M.raimi={name:'Raimi Prototype',from:'prop made for Spider-Man (2002), not used in the film',make(o0={}){const bare=!!o0.bare,m=new Model('raimi',256),A=arm(),K=[40,41,48,170],BR=[190,142,62,210],G=[150,154,162,205],S=[196,200,208,235],d=A.dir(0),ax=A.ax,th=A.th,s0=-.044;
 const link=m.mat(40,44,(u,v)=>edge(u,v,40,44,1.6)?INK:v<.2?k(K,2.2,210):v<.28?k(K,1.5):K),ks=m.mat(12,12,()=>[22,22,27,130]),base=m.mat(60,50,(u,v)=>edge(u,v,60,50,1.5)?INK:v<.3?k(BR,1.15):k(BR,.8)),bs=m.mat(12,12,()=>k(BR,.6)),
 cell=m.mat(40,18,(u,v)=>v<.08||v>.93||Math.abs(v-.5)<.05?INK:(u*3)%1<.2?k(S,1.25,250):(u*3)%1>.6?k(S,.55):S),ctop=m.mat(32,32,(u,v)=>{const r=rr(u,v);return r>.44||Math.abs(r-.33)<.025?INK:u+v<.82&&r<.33?k(S,1.2,250):k(S,.86)}),clip=m.mat(20,14,(u,v)=>edge(u,v,20,14,1.2)?INK:[196,120,64,210]),
 cyl=m.mat(40,30,paints.cyl(G,40,30)),cc=m.mat(20,20,paints.disc(G,.2)),perf=m.mat(56,30,(u,v)=>{if(v<.05||v>.95)return INK;const x=(u*9)%1-.5,y=(v*4+(Math.floor(u*9)%2)*.5)%1-.5;return Math.hypot(x*.8,y)<.24?[8,8,10,90]:(u*2)%1<.18?k(K,2):k(K,1.25)}),
 brs=m.mat(40,30,paints.cyl(BR,40,30)),bn=m.mat(16,16,paints.disc(BR,0)),red=m.mat(16,8,(u)=>u<.3?[236,70,70,170]:[186,24,34,150]),gw=m.mat(16,8,(u)=>u<.3?[190,194,204,150]:[126,130,142,130]),wire=m.mat(12,8,()=>[120,122,130,200]),
 btn=m.mat(36,36,(u,v)=>{const r=rr(u,v);return r>.45?INK:Math.abs(r-.25)<.03?[96,98,108,190]:r<.10?[120,122,132,200]:[34,35,41,160]});
 // black links: rounded cushions round the arm; steel wire loops join them to the plate
 // on wide sleeves the strap begins closer to the plate, so that no gap opens beside it
 const near=.0305/((A.rad(s0,40)+A.rad(s0,-40))/2),k0=near>.93?1:Math.max(.6,near),pt=(360-96*k0)/(4+48/54),hf=pt*24/54;
 for(let i=0;i<5;i++){const a=48*k0+hf+i*pt;m.sheet(link,[a-hf,a-hf/2,a+hf/2,a+hf],()=>s0-.019,()=>s0+.019,(q,t)=>Math.abs(q-a)>hf*.84?.0052:.0082,{side:ks,bev:.0022})}
 for(const g of[1,-1])for(const s of[-.016,.016])m.wire(wire,[{p:A.at(s0+s,30*k0*g,.0050)},{p:A.at(s0+s,42*k0*g,.0066)},{p:A.at(s0+s,56*k0*g,.0060)}],.0010,5);
 for(const g of[1,-1]){const q=A.dir(38*k0*g);m.box(A.at(s0,40*k0*g,.0022),ax,q,.0200,.0034,-.003,.0036,link,ks,{bev:.0010})}
 const o=A.at(s0,0,0);m.box(o,ax,d,.0225,.0200,-.007,.0062,base,bs,{bev:.0008});
 // little finger side: three cells in copper clips; thumb side: small brass and red parts with their wires
 for(const x of[-.0150,0,.0150]){const c=add(add(add(o,ax,x),th,-.0142),d,.0060);m.lathe(cell,c,d,[[.0066,0],[.0070,.0008],[.0070,.0058],[.0060,.0066]],{n:12,cap:ctop});m.box(add(add(c,th,.0050),d,0),th,d,.0040,.0022,.0055,.0096,clip,bs,{bev:.0006})}
 for(const x of[-.0150,0,.0150]){const c=add(add(add(o,ax,x),th,.0142),d,.0060);m.lathe(x?cell:brs,c,d,[[.0050,0],[.0050,.0050],[.0040,.0058]],{n:9,cap:x?ctop:bn})}
 for(const[t,y]of[[.0085,.0150],[.0105,.0130]])m.wire(red,[-.020,-.012,-.003,.006,.015].map((x,i)=>({p:add(add(add(o,ax,x),th,t+(i%2?.003:0)),d,y+(i%2?.0030:0)-(i===0||i===4?.005:0))})),.0011,5);
 m.lathe(brs,add(add(add(o,ax,-.018),th,.0060),d,.0140),ax,[[.0028,0],[.0028,.008],[.0018,.009],[.0018,.014]],{n:7,cap:bn});
 // grey cylinder, black perforated sleeve, pointed brass nozzle in one line
 const c=add(add(o,d,.0138),th,-.0012);m.lathe(cyl,c,ax,[[.0070,-.0235],[.0070,-.008]],{n:11,cap:cc});m.lathe(cyl,c,ax,[[.0044,-.009],[.0044,-.004],[.0060,-.0038],[.0060,.006]],{n:10,cap:cc});m.lathe(perf,c,ax,[[.0064,.005],[.0072,.0055],[.0072,.0165],[.0060,.0175]],{n:11,cap:ks});m.lathe(brs,c,ax,[[.0052,.017],[.0052,.0205],[.0044,.021],[.0010,.0345]],{n:10,cap:bn});
 if(!bare&&!RAIMI_WIRES_OVER_GLOVE)return m;// the prop is only known on a bare hand; over the glove by the user's decision
 // grey twin wires to two round buttons in the palm, below middle and ring finger
 for(const g of[1,-1]){for(const e of[-.0009,.0009]){const P=[];for(let i=0;i<=7;i++){const x=i/7,s=lerp(-.022,.066,x),t=g*lerp(.0014,.0112,st(x,.25,1))+PRESS[1]*st(x,.2,.9)+e,h=lerp(.0068,.0022,st(x,0,.55));P.push({p:add(A.at(s,0,0),th,t).map((v,j)=>v),w:st(s,-.006,.032),s,t,h})}for(const q of P){q.p=A.at(q.s,side(q.s,q.t),q.h)}m.wire(gw,P,.0010,4)}
  const a=side(.072,g*.0112+PRESS[1]),q=A.at(.072,a,.0012),e=A.dir(a*.35);m.lathe(ks,q,e,[[.0092,-.001],[.0092,.0022],[.0078,.0036]],{n:12,cap:btn,w:1})}
 return m}};
// --- 9. What If...?: smooth light grey cuff with black rims, double ring at the hand, few thin ink lines, a slot for the web
M.whatif={name:'What If...?',from:'What If...? (2021), episode 5',make(o0={}){const bare=!!o0.bare,m=new Model('whatif',256),A=arm(),G=[176,180,182,165];
 const cuff=m.mat(220,60,(u,v)=>{const x=((u*360+180)%360)-180;if(Math.abs(Math.abs(x)-15+v*4)<.8)return INK;if(Math.abs(x-64)<4.4)return[52,56,62,130];if(Math.abs(x-112)<7)return Math.abs(x-112)<3?[88,94,102,150]:[34,37,43,130];return x<-20&&x>-34?[206,222,204,190]:x>119||x<-120?k(G,.80):Math.abs(x)<11?k(G,1.10):G}),
 blk=m.mat(60,12,(u,v)=>v>.38&&v<.55?[92,96,106,190]:[24,25,31,150]),rim=m.mat(12,8,()=>[18,18,23,120]),none=0;
 m.band(cuff,[[-.080,.0072],[-.050,.0066],[-.020,.0062]],{n:24});
 m.band(blk,[[-.0850,.0056],[-.0838,.0088],[-.0792,.0088],[-.0780,.0066]],{n:24,rim});
 m.band(blk,[[-.0205,.0060],[-.0195,.0078],[-.0160,.0078],[-.0150,.0060]],{n:24,rim});m.band(blk,[[-.0152,.0058],[-.0142,.0070],[-.0108,.0070],[-.0098,.0050]],{n:24,rim});
 // opening for the web, a small lip on the palm side at the hand end
 const o=A.at(-.0165,0,.0040);m.lathe(m.mat(40,30,(u,v)=>v>.90?[60,64,72,180]:(u*2)%1<.3?k(G,1.12):k(G,.86)),o,A.ax,[[.0050,-.016],[.0066,-.008],[.0072,.0085]],{n:12,cap:m.mat(28,28,(u,v)=>rr(u,v)>.40?[70,75,84,190]:[12,12,15,80])});
 // small dark round contact in the palm of the glove; on a bare hand a grey strip holds it (our addition)
 const pad=m.mat(28,28,(u,v)=>{const r=rr(u,v);return r>.44?INK:r>.27?[44,46,52,150]:r>.23?INK:[128,134,142,200]}),ps=m.mat(12,12,()=>[30,31,37,140]);if(bare)press(m,lever(m,G),pad,ps,{s0:-.012,h0:.0030});else contact(m,pad,ps,.0074,.0018);return m}};
// --- 10. Brand New Day (after the picture of the user): four polished steel plates in two rows, chrome mechanism between the columns, red lines
M.brandnewday={name:'Brand New Day',from:'Spider-Man: Brand New Day (2026), picture given by the user',make(o0={}){const bare=!!o0.bare,m=new Model('brandnewday',256),A=arm(),S=[150,153,158,250],C=[178,186,198,240],BR=[176,136,72,215],d=A.dir(0),ax=A.ax,th=A.th,E=-.140,H=-.022,mid=(E+H)/2,gap=.0015,a0=13.5,a1=80;
 const pan=m.mat(78,74,(u,v)=>{const x=u*78,y=v*74;if(edge(u,v,78,74,1.5))return INK;for(const[p,q]of[[6,6],[72,6],[6,68],[72,68]]){const r=Math.hypot(x-p,y-q);if(r<3)return r<1.7?k(S,1.25,250):INK}
   for(const p of[13,65])if(Math.abs(x-p)<.8&&y>8&&y<66)return INK;for(const p of[15,67])if(Math.abs(x-p)<1.1&&y>8&&y<66)return k(S,1.5,255);if(Math.abs(y-9)<.8&&x>24&&x<54||Math.abs(y-65)<.8&&x>24&&x<54)return k(S,.62);
   if(x<13)return k(S,.52);if(x>66)return k(S,.44);const z=x+y*.05;return z<20?k(S,.66):z<27?k(S,.92):z<34?k(S,1.62,255):z<38?k(S,1.12):z<46?k(S,.74):z<51?k(S,1.34,255):z<59?k(S,.86):k(S,.58)}),
 sd=m.mat(12,12,()=>k(S,.52)),base=m.mat(24,60,(u,v)=>edge(u,v,24,60,1.2)?INK:[34,34,40,130]),bs=m.mat(12,12,()=>[24,24,29,110]),red=m.mat(10,60,(u,v)=>u<.25?[255,84,70,255]:[232,14,20,255]),lt=m.mat(10,16,(u,v)=>edge(u,v,10,16,1)?INK:k(C,1.2)),
 cyl=m.mat(44,60,(u,v)=>{if(v<.03||v>.97)return INK;const l=(u*2)%1;return l<.14?k(C,1.4,255):l<.24?k(C,.9):l<.36?k(C,.55):l<.7?k(C,1.1):k(C,.7)}),col=m.mat(40,20,paints.cyl(BR,40,20)),cap=m.mat(16,16,paints.disc(C,0)),bcap=m.mat(16,16,paints.disc(BR,.2)),
 fork=m.mat(30,30,(u,v)=>edge(u,v,30,30,1.4)?INK:u<.3?k(BR,1.3):u>.7?k(BR,.7):BR),blk=m.mat(30,24,(u,v)=>edge(u,v,30,24,1.4)?INK:v<.3?k(C,1.3,250):v>.7?k(C,.66):C),dia=m.mat(36,44,(u,v)=>{if(edge(u,v,36,44,1.3))return INK;return u<.34?k(C,1.3,250):u<.6?C:k(C,.62)});
 // plates: notches of trapezoid shape in the edges at the gap of the rows and at the outer ends
 for(const g of[1,-1]){const U=[0,.27,.36,.64,.73,1],An=U.map(u=>lerp(a0,a1,u)*g).sort((a,b)=>a-b),nt=a=>{const u=(Math.abs(a)-a0)/(a1-a0);return u>.33&&u<.67?.0028:0},hh=(a,t)=>{const u=(Math.abs(a)-a0)/(a1-a0);return .0042+.0006*Math.sin(Math.PI*u)};
  for(const[x,y]of[[E,mid-gap],[mid+gap,H]])m.sheet(pan,An,a=>x+nt(a),a=>y-nt(a),hh,{side:sd,bev:.0011});
  // dark foot below, seen in the gap and in the notches
  m.sheet(base,lin(a0-1.5,a1-2,4).map(a=>a*g).sort((a,b)=>a-b),()=>E+.0015,()=>H-.0015,.0020,{side:bs})
  // red line along the channel with bright ends
  const R=[],q=s=>add(A.at(s,0,.0048),th,g*.0067);m.wire(red,lin(E+.012,H-.006,5).map(s=>({p:q(s)})),.0016,6);for(const[x,y]of[[E+.001,E+.013],[H-.008,H-.001]])m.wire(lt,[{p:q(x)},{p:q(y)}],.0021,6)}
 m.sheet(base,[-13,0,13],()=>E+.0015,()=>H-.0015,.0020,{side:bs});
 // upper half: brass collar, chrome cylinder, chrome clasp, brass fork out over the plates towards the hand
 const z=.0092,at=s=>A.at(s,0,z);m.lathe(cyl,at(mid+.004),sub(at(H-.008),at(mid+.004)),[[.0040,0],[.0052,.002],[.0052,.043],[.0040,.045]],{n:12,cap});
 m.lathe(col,at(mid-.002),sub(at(mid+.01),at(mid-.002)),[[.0046,0],[.0060,.001],[.0060,.0065],[.0048,.0075]],{n:10,cap:bcap});
 m.box(A.at(H-.004,0,.0030),ax,d,.0070,.0064,-.001,.0135,blk,sd,{bev:.0014});
 m.box(add(A.at(H-.004,0,.0165),ax,.001),ax,d,.0022,.0024,-.0005,.0008,bs,bs);
 m.box(A.at(H+.007,0,.0050),ax,d,.0065,.0058,0,.0092,fork,fork,{bev:.0010});for(const t of[-.0043,0,.0043])m.box(add(A.at(H+.0165,0,.0050),th,t),ax,d,.0055,.0013,t?0:.002,t?.0090:.0070,fork,fork,{taper:.7});
 // lower half: hourglass of chrome: wide clasp, narrow waist with a brass piece, wide foot
 const wedge=(s,t,x0,x1,h0,h1,mt)=>{const n=[[s,x0,h0],[t,x1,h1]].map(([q,x,h])=>[[-x,.0030],[-x*.75,h],[x*.75,h],[x,.0030]].map(([a,b])=>({p:add(A.at(q,0,b),th,a)}))),ce=A.at((s+t)/2,0,.004);m.grid(n,mt,{flat:true,from:()=>ce});for(const i of[0,1]){const g=++m.nm,I=n[i].map((v,j)=>m.vert(v.p,[0,.2,.8,1][j],[0,1,1,0][j],blk,g));m.quad(I,()=>ce)}};
 wedge(mid-.004,mid-.013,.0066,.0066,.0120,.0126,dia);wedge(mid-.013,mid-.024,.0066,.0026,.0126,.0100,dia);wedge(mid-.024,mid-.036,.0032,.0032,.0084,.0084,fork);wedge(mid-.033,mid-.043,.0028,.0058,.0106,.0112,dia);wedge(mid-.043,mid-.055,.0058,.0036,.0112,.0078,dia);
 m.lathe(col,A.at(mid-.0285,0,.0080),d,[[.0024,0],[.0024,.0028]],{n:7,cap:bcap});
 if(bare)press(m,lever(m,BR),m.mat(28,28,paints.disc(C,.26)),sd,{s0:-.004,h0:.0034});return m}};// our addition: a lever is not known

module.exports=M;
if(require.main===module)for(const id in M)try{const m=M[id].make(),r=m.done();m.texture();console.log(id,'triangles per arm',m.T.length,'vertices',m.V.length)}catch(e){console.log(id,e.stack.split('\n').slice(0,3).join('|'))}
