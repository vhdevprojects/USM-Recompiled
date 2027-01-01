// Shops behind glass, drawn without geometry: 0 store with shelves, 1 cafe, 2 deli counter. p = place on the glass in metres, d = ray (z into the room)
float ell(vec2 p,vec2 c,vec2 r){return (length((p-c)/r)-1)*min(r.x,r.y);}
struct Lay{float s;vec3 c;};
void put(inout Lay a,float s,vec3 c,float fw){float k=inkw(s,-.010,fw);if(s<a.s+.0||s<0){a.c=s<0?mix(vec3(.05,.04,.06),c,k):a.c;}a.s=min(a.s,s);}
Lay person(vec2 m,float x,float y,float r,float fw,bool sit){Lay a;a.s=1e3;a.c=vec3(0);vec3 skin=mix(vec3(.88,.62,.46),vec3(.45,.28,.20),step(.6,h11(r*17.)));vec3 cl=pow(pal(h11(r*91.)),vec3(1.5));vec3 hair=mix(vec3(.16,.09,.06),vec3(.62,.42,.20),step(.7,h11(r*53.)));m.x-=x;float tn=h11(r*29.)<.5?-1.:1.;m.x+=tn*.035*clamp((y-.45-m.y)/.6,-1.,1.)+.012*sin(F.time*.55+r*40.)*clamp((m.y-(y-1.5))/1.5,0.,1.);
  float sh=boxf(m,vec2(0,y-.57),vec2(.20-.55*max(0.,m.y-(y-.37)),.34))-.03;put(a,sh,cl*(m.x>.06?.72:1.),fw);if(!sit)put(a,boxf(m,vec2(0,y-1.25),vec2(.15,.36)),cl*.35,fw);
  {vec2 q=vec2(m.x*tn,m.y);put(a,boxf(q,vec2(-.235,y-.66),vec2(.030,.27))-.018,cl*.62,fw);put(a,boxf(q,vec2(-.235,y-.98),vec2(.018,.030))-.014,skin*.8,fw);float bend=boxf(vec2(q.x,q.y-(q.x-.05)*-.35),vec2(.10,y-.66),vec2(.12,.022))-.022;put(a,bend,cl*.80,fw);put(a,length(q-vec2(-.045,y-.61))-.036,skin*.9,fw);}
  bool lng=h11(r*7.)<.5;if(lng)put(a,min(ell(m,vec2(0,y+.03),vec2(.135,.155)),boxf(m,vec2(0,y-.10),vec2(.115,.10))-.015),hair*.8,fw);
  put(a,boxf(m,vec2(0,y-.17),vec2(.040,.06)),skin*.7,fw);put(a,ell(m,vec2(.012,y),vec2(.092,.125)),skin*(m.x>.045?.78:1.),fw);
  put(a,max(ell(m,vec2(0,y+.035),vec2(.118,.135)),(y+.045+.05*sin(m.x*14.+r*9.))-m.y),hair,fw);
  if(fw<.014&&a.s<0){vec2 q=vec2(m.x*tn-.012,m.y-y);float k=1-smoothstep(.006,.014,fw); // face, turned a little: brows, eyes, nose, mouth, shade of the chin
    vec3 f=a.c;float e=min(boxf(q,vec2(-.026,.010),vec2(.011,.0045)),boxf(q,vec2(.040,.010),vec2(.013,.0050)))-.002;float br=min(boxf(q,vec2(-.026,.032),vec2(.015,.0025)),boxf(q,vec2(.040,.033),vec2(.017,.0025)))-.0015;
    f=mix(f,vec3(.06,.04,.05),inkw(e,0,fw));f=mix(f,hair*.6,inkw(br,0,fw));f=mix(f,skin*.62,inkw(max(boxf(q,vec2(.014,-.018),vec2(.007,.022)),-q.x+.010),0,fw));f=mix(f,skin*vec3(.62,.36,.34),inkw(boxf(q,vec2(.012,-.062),vec2(.019,.0030))-.002,0,fw));f=mix(f,skin*.66,inkw(max(q.y+.092,length(q/vec2(.09,.125))-1.),0,fw));a.c=mix(a.c,f,k);}
  a.c*=mix(.42,1.,smoothstep(.0012,.0045,fw)); // right in front of the glass: only a dim shape, no cut-out
  return a;}
vec3 goods(vec2 q,float seed,float fw){ // a row of things on a board; q.x free, q.y 0..  height above the board
  float n=floor(q.x/.17);float r=h11(abs(n)*1.7+seed),r2=h11(abs(n)*3.1+seed*2.);vec2 b=vec2(q.x-(n+.5)*.17,q.y);float s=1e3;vec3 c=pow(pal(r2),vec3(1.6));float H=.15+.13*h11(abs(floor(q.x/.85))+seed);
  if(r<.16)return vec3(-1);if(r<.45){s=boxf(b,vec2(0,H*.5),vec2(.072,H*.5));if(abs(b.y-H*.55)<.03)c*=1.9;}
  else if(r<.75){s=min(boxf(b,vec2(0,H*.36),vec2(.045,H*.36))-.006,boxf(b,vec2(0,H*.85),vec2(.015,H*.22)));if(b.y>H*.95)c=vec3(.8,.7,.4);else if(abs(b.y-H*.35)<.035)c=vec3(.85,.80,.66);}
  else{s=boxf(b,vec2(0,.055),vec2(.05,.05))-.008;if(b.y>.09)c=vec3(.7,.7,.72);}
  if(s>fw)return vec3(-1);return mix(vec3(.05,.03,.04),c*(b.x>.03?.65:1.),inkw(s,-.006,fw));}
RoomHit shopRoom(vec3 p,vec3 d,float seed,float fw){const float h=3.7,D=4.4;d.z=max(d.z,1e-3);int kind=int(h11(seed*1.37+.7)*2.999);float r1=h11(seed+3.3);vec3 warm=kind==0?vec3(.52,.55,.50):kind==1?vec3(.60,.33,.20):vec3(.42,.52,.46);warm*=.8+.4*r1;
  float ty=(d.y>0?(h-p.y):-p.y)/(d.y>0?max(d.y,1e-4):min(d.y,-1e-4));float t=min(D/d.z,ty);vec3 q=p+d*t;vec3 c;float z=q.z;float L=1;
  if(t<D/d.z){if(d.y>0){c=vec3(.40,.38,.36);float b=boxf(vec2(abs(fract(q.x/2.4)-.5)*2.4,q.z),vec2(0,2.2),vec2(.5,.16));c=mix(c,vec3(1.9,1.75,1.4),inkw(b,0,fw));}else{vec2 k=floor(q.xz/.45);c=mix(vec3(.30,.20,.15),vec3(.46,.36,.28),mod(k.x+k.y,2.));}}
  else{c=warm;
    if(kind==0){float cy=fract(q.y/.52)*.52;c*=.38;if(q.y<2.75){if(cy<.045)c=vec3(.34,.21,.13);else{vec3 g=goods(vec2(q.x,cy-.045),floor(q.y/.52)*7.+seed,fw);if(g.x>=0)c=g*.85;}}float px=abs(fract(q.x/2.4)-.5)*2.4;if(px<.05)c=vec3(.24,.15,.10);}
    else{if(q.y<1.05){c=vec3(.24,.13,.09)*(abs(fract(q.x/.5)-.5)<.03?.4:1.);}else if(q.y<1.12)c=vec3(.42,.25,.15);
      if(kind==1){float n=floor(q.x/1.5);vec2 m=vec2(fract(q.x/1.5)*1.5-.75,q.y);float b=boxf(m,vec2(0,1.95+.15*h11(abs(n))),vec2(.34,.27));c=mix(c,vec3(.10,.06,.04),inkw(b,.05,fw));if(b<0){float g=smoothstep(-.01,.01,m.y-1.85-.12*sin(m.x*7.+n));c=mix(pal(h11(abs(n)+.3))*.55,pal(h11(abs(n)+.8)),g);}}
      else{float b=boxf(vec2(fract(q.x/1.9)*1.9-.95,q.y),vec2(0,2.5),vec2(.86,.38));c=mix(c,vec3(.05,.07,.07),inkw(b,.03,fw));if(b<-.06){float ln=fract(q.y/.12);float w=h11(abs(floor(q.y/.12)*3.+floor(q.x/.63)));if(ln>.35&&ln<.62&&fract(q.x/.63)<.25+.5*w)c=vec3(.88,.82,.62);}
        float cy=q.y-1.45;if(cy>0&&cy<.42){if(cy<.04)c=vec3(.34,.21,.13);else{vec3 g=goods(vec2(q.x,cy-.04),seed*3.,fw);if(g.x>=0)c=g*.8;}}}}}
  // things in front of the back wall, from the back to the front
  for(int i=0;i<4;i++){float zz=kind==2?(i==0?3.2:i==1?2.6:i==2?2.2:1.2):(i==0?3.3:i==1?2.4:i==2?1.7:1.2);float tt=zz/d.z;if(tt>t)continue;vec2 m=p.xy+d.xy*tt;if(m.y<0||m.y>h)continue;float n=floor(m.x/1.7);float r=h11(abs(n)*2.3+seed+float(i)*5.);float cx=(n+.5)*1.7;Lay a;a.s=1e3;a.c=vec3(0);
    if(kind==2){if(i==0){if(r>.45)a=person(m,cx,1.66+.08*r,r,fw,false);if(r>.45){float ap=boxf(m,vec2(cx,1.02),vec2(.14,.30));if(ap<0)a.c=vec3(.82,.80,.74);}}
      else if(i==1){put(a,m.y-1.02,vec3(.50,.30,.18)*(m.y>.95?1.5:abs(fract(m.x/.6)-.5)<.02?.4:1.),fw);float gc=boxf(vec2(fract(m.x/3.4)*3.4-1.7,m.y),vec2(0,1.24),vec2(1.45,.21));if(gc<0){vec3 g=goods(vec2(m.x*1.3,(m.y-1.04)*1.2),seed*5.,fw);vec3 k=g.x>=0?g*1.2:vec3(.62,.56,.42);a.s=min(a.s,gc);a.c=abs(gc)<.012?vec3(.10):k;}}
      else if(i==3&&r>.72)a=person(m,cx,1.64+.1*r,r*3.,fw,false);}
    else if(kind==1){if(i==0){put(a,max(m.y-1.08,abs(m.x-cx)-.84+step(.5,r)*9.),vec3(.40,.22,.13),fw);}
      else if(i==2){if(r>.25){put(a,boxf(m,vec2(cx,.74),vec2(.42,.022)),vec3(.62,.38,.22),fw);put(a,boxf(m,vec2(cx,.36),vec2(.03,.36)),vec3(.15,.12,.12),fw);put(a,boxf(m,vec2(cx+.1,.80),vec2(.035,.04)),vec3(.9,.88,.8),fw);}
        if(r>.5){Lay b=person(m,cx-.52,1.22,r*5.,fw,true);if(b.s<0||b.s<a.s)a=b;}}
      else if(i==1){if(r>.6)a=person(m,cx+.3,1.62,r*9.,fw,false);}
      else{float cord=boxf(m,vec2(cx,3.1),vec2(.008,.62));put(a,cord,vec3(.06),fw);float y=m.y-2.28;float shd=max(abs(m.x-cx)-.05-.23*(1-clamp(y/.22,0.,1.)),max(-y,y-.22));put(a,shd,vec3(.75,.20,.12),fw);if(y<0&&y>-.035&&abs(m.x-cx)<.2){a.s=-1;a.c=vec3(2.6,2.0,1.1);}}}
    else{if(i==1&&r>.55){float cy=fract(m.y/.42)*.42;put(a,boxf(m,vec2(cx,.62),vec2(.7,.62)),vec3(.34,.22,.15),fw);if(a.s<-.05&&cy>.05){vec3 g=goods(vec2(m.x,cy-.05),r*31.,fw);a.c=g.x>=0?g:vec3(.10,.07,.06);}}
      else if(i==2&&r>.62)a=person(m,cx+.2,1.63+.1*r,r*7.,fw,false);
      else if(i==3&&r>.78){put(a,boxf(m,vec2(cx,.95),vec2(.40,.24)),pow(pal(r1),vec3(1.4)),fw);if(boxf(m,vec2(cx,.95),vec2(.33,.17))<0&&fract(m.y/.11)>.45)a.c*=.35;}}
    if(a.s<.012){c=a.s<0?a.c:vec3(.05,.04,.06);z=zz;t=tt;}}
  float lx=abs(fract(q.x/2.4)-.5)*2.;L=mix(1.15,.42,clamp((z-.8)/3.6,0.,1.))*(1.12-.3*step(.5,lx));RoomHit o;o.c=c*L;o.lit=1;return o;}
