// Rooms behind glass without geometry: one room per window tile. f = place in the tile 0..1 (y up), d = view ray in metres (x along the wall, y up, z into the room)
float boxf(vec2 p,vec2 c,vec2 h){vec2 q=abs(p-c)-h;return max(q.x,q.y);}
vec3 pal(float h){const vec3 a[8]=vec3[8](vec3(.80,.66,.45),vec3(.42,.62,.60),vec3(.75,.45,.38),vec3(.83,.70,.36),vec3(.50,.58,.40),vec3(.52,.46,.66),vec3(.72,.70,.64),vec3(.36,.46,.62));return a[int(h*7.99)];}
struct RoomHit{vec3 c;float lit;};
float inkw(float d,float w,float fw){return 1-smoothstep(w,w+fw,d);}
RoomHit room(vec2 cell,vec2 f,vec3 d,float w,float h,float D,float dist,bool shop,float litFrac){
  float r0=h21(cell+.37),r1=h21(cell*1.7+9.1),r2=h21(cell*2.3+4.4),r3=h21(cell+31.7);RoomHit o;float fw=dist*F.pix*1.2;float iw=.018;
  float on=step(1-litFrac,r0);if(shop)on=1;
  vec3 p=vec3(f.x*w,f.y*h,0);vec3 dd=d;dd.z=max(dd.z,1e-3);
  float tz=D/dd.z,tx=(dd.x>0?(w-p.x):-p.x)/(dd.x>0?max(dd.x,1e-4):min(dd.x,-1e-4)),ty=(dd.y>0?(h-p.y):-p.y)/(dd.y>0?max(dd.y,1e-4):min(dd.y,-1e-4));float t=min(tz,min(tx,ty));vec3 q=p+dd*t;
  vec3 wall=pal(r1);vec3 lamp=mix(vec3(1.25,.86,.42),vec3(.80,.95,1.05),step(.86,r3));if(shop)lamp=mix(vec3(1.3,1.0,.6),vec3(1.0,1.1,1.1),step(.7,r3));
  float md=fract(r0*37.3+r2*5.1);bool tv=!shop&&md<.16,drawn=!shop&&md>.70;if(tv)lamp=vec3(.30,.62,1.35);if(!shop)wall=mix(pow(wall,vec3(1.7)),vec3(.62,.52,.38),.45);
  float shadeK;vec3 c;vec2 e;
  if(t==tz){c=wall;shadeK=.95;e=vec2(min(q.x,w-q.x),min(q.y,h-q.y));
    // back wall: door, picture or shelf
    if(shop){float sh=abs(fract(q.y/.62)-.5)*.62;float bx=abs(floor(q.x/.34))+floor(q.y/.62)*17+cell.x*7;float bh=.18+.26*h11(bx);vec2 b=vec2(fract(q.x/.34)*.34,fract(q.y/.62)*.62);if(q.y<h*.8){c=wall*.22;if(b.y<.05)c=vec3(.30,.17,.10);else if(b.y<bh&&b.x>.04&&b.x<.30){c=pow(pal(h11(abs(bx)+3)),vec3(1.7))*1.1;if(b.y>bh-.02||b.x<.055||b.x>.285)c*=.25;}}}
    else if(r2<.33){float b=boxf(q.xy,vec2(w*.68,h*.55),vec2(.34,.26));c=mix(c,vec3(.12,.09,.10),inkw(b,.04,fw));c=mix(c,pal(r3)*1.1,inkw(b,-.02,fw));c=mix(c,vec3(.9,.85,.7),inkw(length(q.xy-vec2(w*.68,h*.60))-.11,0,fw));}
    else if(r2<.6){float b=boxf(q.xy,vec2(w*.28,h*.36),vec2(.44,h*.36));c=mix(c,vec3(.10,.08,.09),inkw(b,.04,fw));c=mix(c,wall*.45,inkw(b,-.01,fw));}
    else {float b=boxf(q.xy,vec2(w*.5,h*.40),vec2(w*.34,h*.40));if(b<0.03){float cy=fract(q.y/.4)*.4;float id=floor(q.x/.11)+floor(q.y/.4)*31+cell.y;c=b>0?vec3(.1,.08,.09):cy<.04?vec3(.35,.22,.15):cy<.18+.17*h11(id)?pal(h11(id+.5)):wall*.35;}}
  }else if(t==tx){c=wall*vec3(.82,.80,.86);if(shop){float cy=fract(q.y/.62)*.62;c=cy<.05?vec3(.42,.28,.18):cy<.4&&q.y<h*.8?pal(h11(floor(q.z/.3)+floor(q.y/.62)*17))*.9:wall*.55;}shadeK=.72-.22*q.z/D;e=vec2(min(q.z,D-q.z),min(q.y,h-q.y));}
  else if(dd.y>0){c=vec3(.88,.86,.80);shadeK=.8;e=vec2(min(q.x,w-q.x),min(q.z,D-q.z));float b=length((q.xz-vec2(w*.5,D*.5))*vec2(1,1))-.42;if(on>.5&&b<0)shadeK=3.2;c=mix(c,vec3(.1),inkw(abs(b),.02,fw));}
  else{c=mix(vec3(.45,.30,.20),vec3(.40,.38,.42),step(.5,r3));shadeK=.8;e=vec2(min(q.x,w-q.x),min(q.z,D-q.z));c*=.86+.14*step(.5,fract(q.x*1.6+floor(q.z*1.2)*.5));}
  c*=mix(1.,.12,inkw(min(e.x,e.y),iw,fw));
  float gx=shop?abs(fract(q.x/2.5)-.5)*2.5:q.x-w*.5;float glow=1-.45*clamp(length(vec2(gx,(h-q.y)*.8))/(shop?3.4:max(w,h)),0.,1.);glow=glow>.78?1.12:glow>.62?.95:.76;
  // things in the middle of the room
  float zm=D*(.35+.3*r1);float tm=zm/dd.z;vec2 m=p.xy+dd.xy*tm;if(tm<t&&m.x>0&&m.x<w&&m.y>0&&m.y<h){float s=1e3;vec3 mc=pal(r3)*.6;float cx=w*(.25+.5*r2);
    if(shop){float n=floor(m.x/1.1);float hx=(n+.5)*1.1;float k=h11(abs(n+cell.x*13.+cell.y*3.));if(k>.45){s=min(length((m-vec2(hx,1.52))*vec2(1.15,1.))-.12,boxf(m,vec2(hx,1.08),vec2(.20-.05*(m.y-1.),.30)));s=min(s,boxf(m,vec2(hx,.40),vec2(.13,.42)));mc=m.y>1.40?vec3(.86,.72,.58):m.y>.78?pal(h11(k*91)):pal(h11(k*37))*.45;}else{s=boxf(m,vec2(hx,.45),vec2(.48,.45));mc=vec3(.50,.33,.20);}}
    else if(r0*7.-floor(r0*7.)<.30){s=min(length((m-vec2(cx,1.50))*vec2(1.1,1.))-.13,boxf(m,vec2(cx,.72),vec2(.24-.08*max(m.y-1.,0.),.66)));mc=m.y>1.36?vec3(.72,.50,.38):pal(r2)*.8;if(length(m-vec2(cx,1.57))<.135)mc=vec3(.12,.07,.06);}
    else if(r2<.55){s=boxf(m,vec2(cx,.42),vec2(.75,.40));s=max(s,-boxf(m,vec2(cx,.75),vec2(.52,.22)));mc=pal(r3)*.8;}
    else{s=length((m-vec2(cx,1.25+.12*sin(m.x*17.)))*vec2(1.,.8))-.34;s=min(s,boxf(m,vec2(cx,.45),vec2(.17,.45)));mc=m.y>.92?vec3(.22,.46,.22):vec3(.70,.38,.24);}
    if(s<.02){float k=inkw(s,-.012,fw);c=mix(vec3(.05,.04,.06),mc,k);shadeK=.8;glow=.9;}}
  // curtains and blinds close behind the glass
  if(!shop){float k=r3;if(k<.30){float g=w*(.14+.10*r1);float x=min(p.x,w-p.x)+.03*sin(p.y*2.+r0*9.);if(x<g){c=pal(r2)*(.75+.25*step(.5,fract(x*7.)));shadeK=on>.5?.85:.95;glow=1;c*=mix(1.,.15,inkw(abs(g-x),.014,fw));}}
    else if(k<.52){float yb=h*(.35+.5*r1);if(p.y>yb){float s=fract(p.y/.11);c=vec3(.86,.82,.70)*(s<.22?.55:1.);shadeK=on>.5?.9:.95;glow=1;}}}
  if(drawn&&on>.5){float fd=abs(fract(p.x*3.1+.12*sin(p.y*1.3+r1*9.))-.5)*2.;vec3 cu=mix(vec3(.88,.70,.46),pow(pal(r2),vec3(1.5)),r1>.86?.8:.16);c=cu*mix(.55,.95,smoothstep(.1,.9,fd));float fx_=w*(.25+.5*r2);float fg=min(length((p.xy-vec2(fx_,min(1.5,h*.62)))*vec2(1.1,1.))-.13,boxf(p.xy,vec2(fx_,min(1.5,h*.62)-.75),vec2(.22,.58)));if(r3>.55)c*=mix(1.,.42,1-smoothstep(-.02,.07,fg)); /* a shadow of somebody behind the cloth */shadeK=.85;glow=.72+.4*smoothstep(1.1,.2,length(p.xy-vec2(w*(.3+.4*r3),h*.45)));float gap=abs(p.x-w*.5);if(gap<.02)c*=.25;}
  else if(!shop&&on>.5){vec2 lp=vec2(w*(.2+.6*fract(r1*9.7)),h*.42);if(tv){glow*=.55+.9*exp(-dot(q.xy-vec2(lp.x,h*.3),q.xy-vec2(lp.x,h*.3))*.9);}else glow*=.55+.95*exp(-dot(q.xy-lp,q.xy-lp)*.8);}
  vec3 day=mix(F.shade,F.hor,.35)*.42+F.sunCol*.035;float deep=1-.45*clamp(q.z/D,0.,1.);
  o.c=c*(day*deep*(1-.3*on)+on*lamp*glow*shadeK*mix(shop?.85:.40,shop?1.15:.86,F.lamps));o.lit=on;return o;}
