// Styles: a last step over the finished picture. A new one gets the next number here, in the bridge (city_choice) and in the mod (render_choice.h); strength, dots, offset and ink are common to all.
// 0 Modern: nothing on top, 1 Spider-Verse, 2 Noir, 3 Sixties. They do not tint the finished picture: light and own colour of a surface are taken apart again and drawn anew. Hatching lies on the
// surface, printed dots are fixed to the picture. c: colour as shown (0..1), glow: what shines around lights, w: distance in metres.
#include "verse.glsl"
bool styleShifts(int s){return s==1;} // colours printed beside each other
int gSub=0; // which of the finer points inside one pixel is drawn
float slope(vec3 N,vec3 vd,float w){return w/max(pow(abs(dot(N,vd)),.6),.42);} // hatching grows on walls seen from the side, or its lines run together and flicker
// the smoothing over time shifts every picture by a part of a point (render.cpp: Halton 2 and 3, 16 steps, number in F.quality). Patterns are laid where the unshifted ray hits the surface, or they tremble
float halt(int i,int b){float v=0,q=1;while(i>0){q/=float(b);v+=q*float(i%b);i/=b;}return v;}
vec2 shiftNow(){if(F.quality<2)return vec2(0);int n=(F.quality-2+15)%16+1;return (vec2(halt(n,2),halt(n,3))-.5)/vec2(F.size);}
vec3 stillPoint(vec3 P,vec3 N,vec2 q,float w){vec3 D=normalize(worldPos(q+shiftNow(),.5)-F.cam);float d=dot(D,N);if(abs(d)<.03)return P;vec3 S=F.cam+D*(dot(P-F.cam,N)/d);return distance(S,P)<w*F.pix*30.?S:P;}
struct Pt{vec3 P,N,vd,own;uint k;float w,sun,ao,light;vec2 sp;bool sky,man,lamp;};
Pt pointOf(vec3 c,vec2 uv,ivec2 ip,float w,bool sky,bool man){Pt p;int s=int(F.ss);ivec2 g=ip*s+(s>1?ivec2(gSub&1,gSub>>1):ivec2(0));p.sky=sky;p.man=man;p.w=w;p.N=vec3(0,1,0);p.own=vec3(.5);p.k=0u;p.sun=0;p.ao=1;p.light=1;p.sp=vec2(0);p.lamp=false;p.P=F.cam;p.vd=vec3(0,0,1);if(sky)return p;
  vec2 q=(vec2(g)+.5)/vec2(F.size);p.P=worldPos(q,texelFetch(T[F.gDepth],g,0).r);p.vd=(p.P-F.cam)/max(w,.01);p.N=deoct(texelFetch(T[F.gNrm],g,0).xy);vec4 a=texelFetch(T[F.gAlb],g,0);p.k=uint(a.a*255+.5);p.own=pow(max(a.rgb,0.),vec3(1/2.2));
  float ndl=dot(p.N,F.sun);p.sun=ndl>0?smoothstep(0.,.06,ndl)*shadow(p.P,p.N,w)*(1-.7*F.rain):0.;p.ao=texelFetch(T[F.aoTex],g/2,0).r;p.sp=surfUV(stillPoint(p.P,p.N,q,w),p.N);
  float l=pow(max(lum(pow(c,vec3(2.2))),0.)/max(lum(a.rgb),.045),1/2.2);p.light=clamp(l*mix(.95,1.7,F.night),0.,1.4);p.lamp=lum(c)>.62&&F.night>.5&&p.light>1.1;return p;}
// outline from steps of the distance, thinner far away
float outline(ivec2 ip,ivec2 sz,float w,float wide){int s=int(F.ss);ivec2 g=ip*s+(s>1?ivec2(gSub&1,gSub>>1):ivec2(0));float r=max(1.,float(sz.y)/1440.*mix(2.3,1.,smoothstep(5.,45.,w))*wide)*F.ss;int R=int(r+.5);float a=1/w;vec4 n=1/vec4(vDist(g-ivec2(R,0)),vDist(g+ivec2(R,0)),vDist(g-ivec2(0,R)),vDist(g+ivec2(0,R)));float top=max(a,max(max(n.x,n.y),max(n.z,n.w)));return smoothstep(.05,.13,max(abs(n.x+n.y-2*a),abs(n.z+n.w-2*a))/top)*gInk;}
float edgeOf(vec3 N,vec3 vd){return 1-clamp(-dot(N,vd),0.,1.);}
float dotsAt(ivec2 ip,ivec2 sz,float size){size*=float(sz.y)/1440.;vec2 p=vec2(ip)/size;return length(fract(vec2(p.x+p.y,p.x-p.y)*.70710678)-.5);}
float soft(float d,float size,ivec2 sz){return max(.06,.55/(size*float(sz.y)/1440.));}
// a figure stands free: paper white round its outline, as an inker leaves it
float halo(ivec2 ip,ivec2 sz,float w,bool man,float wide){if(man)return 0.;int s=int(F.ss);ivec2 g=ip*s;float r=max(1.5,float(sz.y)/1440.*wide)*F.ss;for(int i=0;i<12;i++){float a=float(i)*.5236;ivec2 q=g+ivec2(vec2(cos(a),sin(a))*r);if(vCls(q)==C_FIGURE){float d=vDist(q);if(d<w+.3&&d<45.)return 1-smoothstep(25.,45.,d);}}return 0.;}
// 2 Noir: greys laid with a wet brush, the distance stands in mist. Soft steps and no fine grain, so that nothing works in the picture while he swings
vec3 noirWash(vec3 c,Pt p,ivec2 ip,ivec2 sz){float L=lum(c);if(p.sky)return vec3(mix(.78,.07,max(F.night,F.rain*.6))+.20*(smoothstep(.35,.8,L)-.5)*(1-.6*F.night))*vec3(1.,.985,.955);
  float t=mix(mix(L*1.25,p.light*mix(.50,1.,p.sun),.40)*mix(.8,1.,p.ao),(L-.07)*1.5,F.night);
  vec2 q=p.sp;float n=(vnoise(q*vec2(.55,.30))-.5)*.09*(1-smoothstep(60.,240.,p.w));t+=n*(p.man?.25:1.);
  if(p.man){float o=lum(p.own);t=mix(.10,.95,smoothstep(.06,.55,o))*mix(.72,1.05,smoothstep(.2,.6,mix(p.light*mix(.55,1.,p.sun),L*2.,F.night)));}
  // four washes with soft inner and dark outer edge, as wet paint dries
  float soft_=mix(.05,.10,smoothstep(15.,90.,p.w)),rim_=.045*(1-smoothstep(12.,50.,p.w));float g=.035;for(int i=0;i<4;i++){float e=.16+.20*float(i);float k=smoothstep(e-soft_,e+soft_,t);g+=k*(i==0?.17:i==1?.22:i==2?.25:.25);g-=rim_*exp(-pow((t-e+.02)/.022,2.))*(p.man?.3:1.);}
  if(p.k==C_BULB||p.lamp&&L>.7)g=.98;float mist=1-exp(-max(p.w-25.,0.)/230.);g=mix(g,mix(.80,.15,F.night),mist*.85*(L>.55&&F.night>.5?.3:1.));
  vec3 v=vec3(g);if(p.man){float red=smoothstep(.16,.30,p.own.r-max(p.own.g,p.own.b))*smoothstep(.50,.30,p.own.g);v=mix(v,vec3(.70,.10,.09)*mix(.35,1.05,smoothstep(.05,.6,g)),red*.8);v=mix(v,vec3(.93),smoothstep(.74,.82,edgeOf(p.N,p.vd))*step(lum(p.own),.30)*(1-red));}
  v=mix(v,vec3(.02),outline(ip,sz,p.w,1.)*(1-mist)*.9);v=mix(v,vec3(.94),.75*halo(ip,sz,p.w,p.man,5.));return clamp(v,0.,1.)*vec3(1.,.985,.955);}
float lay(float v,float n){v*=n;float f=fract(v);return (floor(v)+smoothstep(.35,.65,f))/n;}
// old brick is printed in red, not in ochre
vec3 redBrick(vec3 own,uint k){float r=own.r-own.b;return k==C_BRICK?mix(own,lum(own)/.335*vec3(.70,.21,.16),.85*smoothstep(.05,.16,r)):own;}
// few inks: brightness goes in steps, the hue stays (steps of each ink alone turn brick into olive)
vec3 plate(vec3 own,float n){float l=lum(own);own=clamp(mix(vec3(l),own,1.5)*1.12,0.,1.);float m=max(max(own.r,own.g),max(own.b,.02));return own*min(max(lay(m,n)+.25/n,.5/n),1.)/m;}
// own colour, but glass, shop windows and unlit black keep the finished picture (their own colour is black)
vec3 bodyOf(vec3 c,Pt p){if(p.man)return max(p.own*1.18,vec3(.05,.05,.075));float g=max(p.k==C_GLASS||p.k==C_SHOPWIN?1.:0.,smoothstep(.16,.05,lum(p.own)));float m=max(max(p.own.r,p.own.g),max(p.own.b,.02));vec3 o=p.own*pow(m,-.28);o=clamp(mix(vec3(lum(o)),o,1.35),0.,1.);return mix(o,mix(vec3(.30,.42,.60),vec3(.12,.14,.34),F.night)*.55+c*.95,g);}
float glassOf(Pt p){return !p.man&&(p.k==C_GLASS||p.k==C_SHOPWIN||lum(p.own)<.08)?1.:0.;}
// 3 Sixties: few printing inks, black shadows with feathered strokes, dots only in the half tones, cream paper
vec3 classic60(vec3 c,Pt p,ivec2 ip,ivec2 sz){vec3 paper=vec3(.985,.955,.875);float d=dotsAt(ip,sz,8.),e=soft(d,8.,sz);if(p.sky){float cl=smoothstep(.12,.05,c.b-c.r);vec3 day=mix(vec3(.38,.74,.93),vec3(1),cl);return mix(day,mix(vec3(.10,.13,.40),vec3(.24,.24,.55),smoothstep(e,-e,d-.30)),F.night)*paper;}
  float far=smoothstep(120.,420.,p.w),gl=glassOf(p);bool floor_=p.N.y>.7&&!p.man;float t=mix(p.light*mix(.66,1.,p.sun),lum(c)*1.3,mix(.3,.75,F.night))*mix(.78,1.,p.ao);if(p.man)t=max(t,.52);t=mix(t,.9,gl);p.own=redBrick(p.own,p.k);vec3 ink=plate(bodyOf(c,p),4.);
  float hue=max(max(p.own.r,p.own.g),p.own.b)-min(min(p.own.r,p.own.g),p.own.b);ink*=mix(mix(vec3(1),mix(vec3(1.07),vec3(1.20,1.06,.90),smoothstep(.10,.28,hue)),p.sun),vec3(1),F.night);if(!p.man)ink=mix(ink,vec3(lum(ink)),.8*(1-smoothstep(.05,.14,hue))*(1-gl)); /* white paint stays paper white in the sun */ink=mix(ink,mix(vec3(.55,.80,.92),vec3(.20,.22,.52),F.night),far*.7);
  float half_=smoothstep(.80,.52,t)*(1-far);ink=mix(ink,ink*mix(vec3(.55,.62,.95),vec3(.42,.45,.95),F.night),smoothstep(e,-e,d-.60*half_)*gDots);if(p.lamp)ink=mix(vec3(1,.93,.45),c,.35);
  float col=max(max(c.r,c.g),c.b)-min(min(c.r,c.g),c.b);ink=mix(ink,c*1.25,F.night*(p.man?0.:.55)*smoothstep(.10,.40,col)); /* coloured light on wet streets and walls */
  float dark=smoothstep(.50,.20,t)*(1-far)*mix(.9,.7,F.night),h=hatch(p.sp,slope(p.N,p.vd,p.w),5.);if(floor_)h=mix(h,.5,smoothstep(9.,22.,p.w));float blk=dark>.03?1-smoothstep(dark-.18,dark+.15,h):0.;ink=mix(ink,mix(ink*.25,vec3(.05,.04,.10),.6),blk*(floor_?.55:.85));
  ink=mix(ink,vec3(.03,.02,.05),outline(ip,sz,p.w,1.35)*(1-.6*far));return mix(ink,vec3(1),.85*halo(ip,sz,p.w,p.man,3.))*paper;}
// 1 Spider-Verse: the older style (verse.glsl), pushed: poster colours, big dots in the light, coloured hatching in the shade, light from two sides
vec3 verseInk(vec3 c,vec3 glow,Pt p,vec2 uv,ivec2 ip,ivec2 sz){vec3 v=verse(c,glow,uv,ip,sz,p.w,p.sky,p.man);float l=lum(v);v=clamp(mix(vec3(l),v,1.45),0.,1.);float d=dotsAt(ip,sz,13.),e=soft(d,13.,sz);
  if(p.sky){float g=1-uv.y;vec3 up=mix(mix(vec3(1.,.55,.62),vec3(.25,.45,1.),smoothstep(.45,1.,g)),mix(vec3(.75,.10,.55),vec3(.10,.08,.45),smoothstep(.5,1.,g)),F.night);v=mix(v,up,.38);return mix(v,v*vec3(.80,.72,1.),smoothstep(e,-e,d-.42*smoothstep(1.,.45,g))*gDots);}
  float near_=1-smoothstep(90.,220.,p.w);bool floor_=p.N.y>.7&&!p.man;float dark=smoothstep(.62,.22,mix(p.light*mix(.65,1.,p.sun)*p.ao,lum(c)*1.8,.5*F.night));float sw=slope(p.N,p.vd,p.w),h=hatch(p.sp,sw,7.),x=hatchX(p.sp,sw,7.);if(floor_){float k=smoothstep(9.,22.,p.w);h=mix(h,.5,k);x=mix(x,.5,k);}
  vec3 cold=mix(vec3(.10,.34,1.),vec3(.02,.80,.95),F.night),hot=mix(vec3(.95,.10,.60),vec3(1.,.08,.55),F.night);float side=smoothstep(-.2,.2,dot(p.N,normalize(vec3(.8,.1,-.6))));vec3 col=mix(hot,cold,side);float calm=p.man?0.:glassOf(p)>.5?.25:1.;
  v=mix(v,mix(v,v*.45+col*.42,.8),dark*.75*near_*calm);float a=dark*.46;v=mix(v,v*.35+col*.16,a>.03?(1-smoothstep(a-.16,a+.13,h))*near_*.85*calm:0.);float b=max(dark-.55,0.)*.7;v=mix(v,v*.35,b>.03?(1-smoothstep(b-.16,b+.13,x))*near_*.8*calm:0.);
  float lit=smoothstep(.45,.95,l)*(1-dark)*(p.man?.4:1.);v=mix(v,min(v*1.22+vec3(.10,.07,.0),1.),smoothstep(e,-e,d-.46*lit)*.8*gDots);float rim=smoothstep(.60,.68,edgeOf(p.N,p.vd));if(p.man||p.k==C_CAR)v+=col*rim*(p.man?.95:.45);
  return clamp(mix(v,mix(vec3(1.),hot,.25),.7*halo(ip,sz,p.w,p.man,3.)),0.,1.);}
vec3 styled(int s,float k,vec3 c,vec3 glow,vec2 uv,ivec2 ip,ivec2 sz,float w,bool sky,bool person){
  vec3 v=c;gDots=pc.b.z;gInk=float(pc.a.z)*.01;
  if(s==1)v=verseInk(c,glow,pointOf(c,uv,ip,w,sky,person),uv,ip,sz);
  else if(s>1){int n=F.ss>=2?4:1;v=vec3(0);for(gSub=0;gSub<n;gSub++){Pt p=pointOf(c,uv,ip,w,sky,person);v+=s==2?noirWash(c,p,ip,sz):classic60(c,p,ip,sz);if(sky){n=1;break;}}gSub=0;v/=float(n);}
  return mix(c,v,k);}
