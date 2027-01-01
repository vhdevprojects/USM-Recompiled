// Style "Spider-Verse" over the finished light: the formulas and strengths of the mod (look_shader.h: ps_compose, shade_figure, style 2), fed with the
// depth, normals and shadows of this renderer. Strengths as in usm_modern.ini: Dots, Offset, Ink = 100 %.
float gDots=1,gInk=1; // sliders of the mod
float vDist(ivec2 q){ivec2 m=ivec2(F.size)-1;float z=texelFetch(T[F.gDepth],clamp(q,ivec2(0),m),0).r;if(z<=0)return 60000.;vec3 P=worldPos((vec2(clamp(q,ivec2(0),m))+.5)/vec2(F.size),z);return min(length(P-F.cam),60000.);}
uint vCls(ivec2 q){return uint(texelFetch(T[F.gAlb],clamp(q,ivec2(0),ivec2(F.size)-1),0).a*255+.5);}
bool vWho(ivec2 q){return vDist(q)<50000.&&vCls(q)==C_FIGURE;}
// misprinted colours towards the edge of the picture and in the distance; figures stay clean
vec2 vOffset(vec2 uv,float w,bool sky){vec2 e=uv-.5;return e*dot(e,e)*.010+vec2(1./float(F.size.x)*F.ss,0)*(sky?0.:1.6*clamp((w-25.)/120.,0.,1.));}
vec3 verse(vec3 c,vec3 glow,vec2 uv,ivec2 ip,ivec2 sz,float w,bool sky,bool person){
  int s=int(F.ss);ivec2 g=ip*s;float H=float(sz.y);float shade=0;vec3 N=vec3(0,1,0);vec3 vd=vec3(0,0,1);
  if(!sky){vec2 q=(vec2(g)+.5)/vec2(F.size);vec3 P=worldPos(q,texelFetch(T[F.gDepth],g,0).r);vd=(P-F.cam)/max(w,.01);N=deoct(texelFetch(T[F.gNrm],g,0).xy);float ndl=dot(N,F.sun);float sun_=mix(1.,ndl>0?shadow(P,N,w):1.,1-.55*F.rain);float lit=smoothstep(-.02,.10,ndl)*sun_,ao=mix(1.,texelFetch(T[F.aoTex],g/2,0).r,.85);
    float own=F.night*smoothstep(.40,.70,max(c.r,max(c.g,c.b)));shade=clamp(1-lit*ao,0.,1.)*(1-own);
    if(person){ // strokes in the dark parts, and the light of the city from both sides at night
      float key=.62*smoothstep(.05,.07,ndl)+.38*smoothstep(.44,.46,ndl);key*=sun_;float l0=lum(c),ink=1-smoothstep(.03,.09,l0);vec2 at=vec2(ip)*1440./H;float st=abs(fract(dot(at,vec2(.64,.77))/6.5)-.5)*2,near_=clamp(1.6-w/14.,0.,1.),dark=clamp(1-key*1.6,0.,1.)*(1-ink),wide=.42*dark*mix(.55,1.,smoothstep(.15,-.35,ndl));
      c=mix(c,c*vec3(.52,.46,.72),smoothstep(wide+.12,wide-.12,st)*near_*step(.03,wide)*(1-smoothstep(.45,.62,min(c.r,min(c.g,c.b)))));
      vec3 rt=normalize(cross(vec3(0,1,0),vd));float nx=dot(N,rt),gr=1-clamp(-dot(N,vd),0.,1.);vec3 neon=nx>0?vec3(.10,.62,.95):vec3(.95,.16,.52);c+=neon*(.35+.65*c)*smoothstep(.62,.68,gr)*smoothstep(.30,.55,abs(nx))*.30*F.night;}
  }
  // heavier outline of every thing, from steps of the distance; creases keep the lines of the renderer
  {float r=max(1.,H/1440.*mix(2.3,1.,smoothstep(5.,45.,w)))*F.ss;int R=int(r+.5);float a=1/w;vec4 n=1/vec4(vDist(g-ivec2(R,0)),vDist(g+ivec2(R,0)),vDist(g-ivec2(0,R)),vDist(g+ivec2(0,R)));float top=max(a,max(max(n.x,n.y),max(n.z,n.w)));float st=max(abs(n.x+n.y-2*a),abs(n.z+n.w-2*a))/top;float ink=gInk*smoothstep(.05,.13,st)*mix(1.,.25,clamp(1/top/500.,0.,1.))*(1-.35*F.night)*(vWho(g)||vWho(g+ivec2(R,0))||vWho(g-ivec2(R,0))?1-.75*smoothstep(18.,55.,w):1.);c=mix(c,c*vec3(.10,.08,.16),ink);}
  float l=dot(c,vec3(.299,.587,.114));c=mix(vec3(l),c,person?1.05:mix(1.16,1.10,F.night));c=clamp(c,0.,1.);c=mix(c,c*c*(3-2*c),mix(.10,.05,F.night));c+=(1-l)*(1-l)*vec3(.010,0,.035)*(1-.6*F.night);
  // printed dots: dark ones in the shade, light ones where something glows. They stay fixed to the screen
  float size=7.*H/1440.;vec2 p=vec2(ip)/size;vec2 q=vec2(p.x+p.y,p.x-p.y)*.70710678;float d=length(fract(q)-.5),e=max(.06,.55/size);uint k_=vCls(g);float calm=N.y>.7&&(k_==C_ASPHALT||k_==C_SIDEWALK||k_==C_ROOF)?mix(.22,1.,smoothstep(.22,.42,l)):mix(.6,1.,smoothstep(.08,.22,l)); /* wide dark ground stays calm */float want=sky||person?0.:shade*calm*smoothstep(.03,.18,l)*smoothstep(.80,.30,l)*clamp(1.3-w/160.,0.,1.);
  c*=1+.22*want*gDots; /* the dots take light away: the paper between them is a little brighter, so the shade keeps its value */
  c=mix(c,c*vec3(.72,.62,.86),smoothstep(e,-e,d-.46*want)*.75*gDots*smoothstep(.01,.03,want));
  float gl=smoothstep(e,-e,d-.5*clamp(dot(glow,vec3(.299,.587,.114))*1.6,0.,1.))*(sky||person?0.:1.);c+=glow*gl*.35*gDots*smoothstep(.85,.35,l);
  return clamp(c,0.,1.);}
