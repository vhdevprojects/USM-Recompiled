#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference2 : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require
#extension GL_EXT_samplerless_texture_functions : require
layout(set=0,binding=0) uniform texture2D T[];
layout(set=0,binding=0) uniform utexture2D TU[];
#ifndef WFMT
#define WFMT rgba16f
#endif
layout(set=0,binding=1,WFMT) uniform writeonly image2D W[];
layout(set=0,binding=2) uniform texture3D TV[];
layout(set=0,binding=3) uniform textureCube TC[];
layout(set=0,binding=4) uniform sampler Rep;
layout(set=0,binding=5) uniform sampler Cla;
layout(set=0,binding=6) uniform sampler Nea;
layout(set=0,binding=7) uniform samplerShadow Sha;
layout(set=0,binding=8,rgba16f) uniform writeonly image3D WV[];
struct Material { int tex, night; uint cls, flags; vec3 col; float emit; vec2 run; int aux; float room; };
struct Light { vec3 p; float range; vec3 col; float cone; vec3 dir; uint kind; };
struct Inst { vec4 r0,r1,r2; vec3 c; float r; uint first,count; int voff; uint mat,obj; float rank; uint mode,pad,dir; float shift; };
struct Vertex { vec3 p; vec2 uv; uint col, nrm, id; };
layout(buffer_reference,scalar) readonly buffer VertexBuf { Vertex v[]; };
layout(buffer_reference,scalar) readonly buffer InstBuf { Inst i[]; };
layout(buffer_reference,scalar) readonly buffer MatBuf { Material m[]; };
layout(buffer_reference,scalar) readonly buffer LightBuf { Light l[]; };
layout(buffer_reference,scalar) buffer UintBuf { uint u[]; };
layout(buffer_reference,scalar) buffer Vec4Buf { vec4 v[]; };
#include "damage.glsl"
struct Frame {
  mat4 vp, ivp; vec3 cam; float time;
  vec3 sun; float night; vec3 sunCol; float wet; vec3 zen; float rain; vec3 hor; float exposure; vec3 shade; float hazeD; vec3 haze; float lamps; vec3 ground; float cloud;
  mat4 casc[4]; vec4 cascS[4];
  vec3 probeO; float probeCell; ivec3 probeN; int nlights;
  vec3 cubeP; float sunset;
  ivec2 size; float ss; float pix;              // pix = size of one final pixel at distance 1
  int gAlb, gNrm, gId, gEmi, gExt, gDepth, colTex, colUav; int shTex[4]; int aoTex, reflTex, cubeTex, skyVol, bounceVol, bloomTex, isMirror, quality, envReady, hasRefl; float flash, winFrac;
  vec4 cubes[8]; int cubeT[8]; vec3 probeO2; float volMix; int skyVol2, bounceVol2; float bounceMix; int nearN; vec3 bounceO2; int levels; vec3 disc; float ember;
  vec3 heroC; float heroR; vec4 mirP[4]; vec4 mirC[4]; int mirT[4]; UintBuf votes; UintBuf none_;
  VertexBuf verts; MatBuf mats; LightBuf lights; UintBuf tiles; InstBuf inst; Vec4Buf tints; Vec4Buf near; Vec4Buf looks; TornBuf torn; UintBuf was; /* corners of the figures in the picture before, 3 floats each, numbered like verts */
};
layout(buffer_reference,scalar) readonly buffer FrameBuf { Frame f; };
layout(push_constant,scalar) uniform PC { FrameBuf fb; mat4 m; ivec4 a; vec4 b; } pc;
#define F pc.fb.f
const uint C_GENERIC=0,C_BRICK=1,C_STONE=2,C_OFFICE=3,C_SHOPWIN=4,C_METAL=5,C_ASPHALT=6,C_SIDEWALK=7,C_ROOF=8,C_SIGN=9,C_LEAVES=10,C_WATER=11,C_CAR=12,C_FIGURE=13,C_WOOD=14,C_BULB=15,C_GRASS=16,C_GLASS=17,C_INK=18;
vec3 deoct(vec2 e){vec3 n=vec3(e,1-abs(e.x)-abs(e.y));if(n.z<0)n.xy=(1-abs(n.yx))*vec2(n.x>=0?1:-1,n.y>=0?1:-1);return normalize(n);}
vec2 enoct(vec3 n){n/=abs(n.x)+abs(n.y)+abs(n.z);if(n.z<0)n.xy=(1-abs(n.yx))*vec2(n.x>=0?1:-1,n.y>=0?1:-1);return n.xy;}
// figures keep their way since the last picture beside their number: bit 31, 11 + 10 bits in eighths of a point, 10 bits number
uint idOf(uint v){return v>>31!=0?v&0x800003ffu:v;}
uint wayIn(uint id,vec2 w){ivec2 q=clamp(ivec2(round(w*8.)),ivec2(-1023,-511),ivec2(1023,511));return 0x80000000u|(id&1023u)|uint(q.y+512)<<10|uint(q.x+1024)<<20;}
vec2 wayOut(uint v){return vec2(float(v>>20&2047u)-1024.,float(v>>10&1023u)-512.)/8.;}
vec3 lin(vec3 c){return c*(c*(c*0.305306011+0.682171111)+0.012522878);}
float lum(vec3 c){return dot(c,vec3(.25,.6,.15));}
float h11(float p){p=fract(p*.1031);p*=p+33.33;p*=p+p;return fract(p);}
float h21(vec2 p){precise vec3 q=fract(vec3(p.xyx)*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
vec2 h22(vec2 p){precise vec3 q=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));q+=dot(q,q.yzx+33.33);return fract((q.xx+q.yz)*q.zy);}
float vnoise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3-2*f);return mix(mix(h21(i),h21(i+vec2(1,0)),f.x),mix(h21(i+vec2(0,1)),h21(i+vec2(1,1)),f.x),f.y);}
float fbm(vec2 p){float a=.5,s=0;for(int i=0;i<4;i++){s+=a*vnoise(p);p=mat2(1.6,1.2,-1.2,1.6)*p;a*=.5;}return s;}
// Below the sea, seen from above it: there the light shader paints the water. The game's own picture says where there is sea (alpha); the ramps of the tunnels are open, there is none. Its number + 1 stands in F.levels from bit 8 on
bool underSea(vec3 p){int t=F.levels>>8;if(t==0||p.y>=-2.5||F.cam.y<=-2.5)return false;vec2 q=mix(F.cam.xz,p.xz,(F.cam.y+2.5)/(F.cam.y-p.y));vec2 u=(q-vec2(1600.,-1900.))/vec2(-3500.,4400.);return all(greaterThan(u,vec2(0)))&&all(lessThan(u,vec2(1)))&&textureLod(sampler2D(T[t-1],Nea),u,0).a>.5;}
// world to screen with depth 1/z
vec3 worldPos(vec2 uv,float d){vec4 p=F.ivp*vec4(uv*2-1,d,1);return p.xyz/p.w;}
// the player in the mirror at p: n the plane without small bumps, r the ray that leaves it. Colour times cover, cover
vec4 heroIn(vec3 p,vec3 n,vec3 r){if(!(F.heroR>0))return vec4(0);vec3 v=F.heroC-p;float t=dot(v,r);if(t<=0||length(v-r*t)>F.heroR*1.3)return vec4(0);
  for(int k=0;k<4;k++){if(F.mirT[k]<0)continue;vec4 q=F.mirP[k];if(dot(q.xyz,n)<.998||abs(dot(p,q.xyz)-q.w)>.45)continue;vec4 c=F.vp*vec4(p+reflect(r,q.xyz)*t,1);if(c.w<.1)continue;vec2 u=(c.xy/c.w-F.mirC[k].xy)/F.mirC[k].zw*.5+.5;if(any(lessThan(u,vec2(0)))||any(greaterThan(u,vec2(1))))continue;return textureLod(sampler2D(T[F.mirT[k]],Cla),u,0.);}
  return vec4(0);}

// ---- patterns that lie on the surface -------------------------------------------------------------------------------
vec2 surfUV(vec3 p,vec3 n){vec3 a=abs(n);return a.y>a.x&&a.y>a.z?p.xz:a.x>a.z?p.zy:p.xy;}
// size of the pattern grows in steps of two with the distance; two steps are mixed, so nothing swims
void patLevel(float dist,float px,out float s0,out float s1,out float k){float want=max(dist,.5)*F.pix*px;float l=log2(want);float f=floor(l);s0=exp2(f);s1=s0*2;k=smoothstep(.25,.75,l-f);}
float dots(vec2 p){p=mat2(.7071,.7071,-.7071,.7071)*p;vec2 q=fract(p)-.5;return 1-clamp(length(q)*1.41421,0.,1.);}       // 0..1, threshold
float lines(vec2 p){return abs(fract(p.x*.7071+p.y*.7071)-.5)*2;}
float lines2(vec2 p){return abs(fract(p.x*.7071-p.y*.7071)-.5)*2;}
float halftone(vec2 p,float dist,float px){float a,b,k;patLevel(dist,px,a,b,k);return mix(dots(p/a),dots(p/b),k);}
float hatch(vec2 p,float dist,float px){float a,b,k;patLevel(dist,px,a,b,k);p+=.06*sin(p.yx*3.1)*0;return mix(lines(p/a),lines(p/b),k);}
float hatchX(vec2 p,float dist,float px){float a,b,k;patLevel(dist,px,a,b,k);return mix(lines2(p/a),lines2(p/b),k);}

#define CLOUDSLOPE .06 // change of the cloud shape over .0225 at a usual edge
// ---- painted sky -----------------------------------------------------------------------------------------------------
float cloudBig(vec2 q){return smoothstep(.36,.60,vnoise(q*.62+11.3)*.7+vnoise(q*1.31+4.1)*.3);} // where clouds may be at all: groups with blue between them
float cloudShape(vec2 q){float b=fbm(q*1.0);float d=0,a=.5;vec2 p=q*2.2;for(int i=0;i<3;i++){vec2 c=floor(p),f=p-c;float m=1;for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){vec2 o=vec2(x,y);vec2 r=o+h22(c+o)-f;m=min(m,dot(r,r));}d+=a*(1-sqrt(m));p*=2.1;a*=.5;}return b*.75+d*.45;}
// Stars on the faces of a cube, so that they are equally big and equally round everywhere. n cells along a face, share of cells with a star, radius in radians
vec4 starLayer(vec3 d,float n,float share,float rad,float id){vec3 a=abs(d);vec2 u;int k=0;float g_;if(a.y>=a.x&&a.y>=a.z){u=d.xz/a.y;g_=sign(d.y);id+=3;}else if(a.x>a.z){u=d.zy/a.x;k=1;g_=sign(d.x);id+=d.x>0?17:31;}else{u=d.xy/a.z;k=2;g_=sign(d.z);id+=d.z>0?47:61;}
  vec2 c=floor((u*.5+.5)*n),h=h22(c+id*7.31);float r=h21(c*1.7+id*3.13+.5);if(r>share)return vec4(0);vec2 m=(c+.25+.5*h)/n*2-1;/* its direction, then the way to it across the line of sight: round everywhere */
  vec3 p=normalize(k==0?vec3(m.x,g_,m.y):k==1?vec3(g_,m.y,m.x):vec3(m,g_)),x=normalize(cross(vec3(0,1,.001),p)),y=cross(p,x);return vec4(dot(d,x),dot(d,y),rad*(.55+.9*fract(r*91.7)),fract(r*417.3)+.001);}
vec3 starTone(float t){return t<.62?vec3(.80,.88,1.):t<.86?vec3(1.,.97,.90):t<.95?vec3(1.,.80,.58):vec3(.62,.74,1.);}
float fwidthStar(float p,vec2 q){return clamp(p*.5*length(.5/sqrt(max(q,vec2(.02)))),.02,.5);}
vec3 starField(vec3 d){vec3 c=vec3(0);float px=max(F.pix,.0002),b=dot(d,normalize(vec3(.62,.35,-.70)));float band=exp(-b*b*14.)*(.55+.9*vnoise(d.xz*5.+d.y*3.));
  vec4 s=starLayer(d,120.,.10+.34*band,.00085,1.);if(s.w>0){float r=max(s.z,px*.75);c+=starTone(s.w)*smoothstep(r+px*.5,r-px*.5,length(s.xy))*min(1.,s.z*s.z/(r*r))*.55;}
  s=starLayer(d,44.,.12+.16*band,.0017,2.);if(s.w>0){float r=max(s.z,px*.9);c+=starTone(s.w)*smoothstep(r+px*.5,r-px*.5,length(s.xy))*.95;}
  s=starLayer(d,13.,.20,.0085,3.);if(s.w>0){float r=max(s.z,px*4.)*(.93+.07*sin(F.time*(.8+s.w)+s.w*40.));vec2 q=abs(s.xy)/r;float m=pow(q.x,.5)+pow(q.y,.5);float w=fwidthStar(px/r,q);c=max(c,starTone(s.w)*1.25*smoothstep(1.+w,1.-w,m));}
  return c;}
// HEAPS BEGIN
// ---- clouds drawn as in the comic pictures of the game: heaps of round domes on a flat base, seen from the side, light bulge, blue crescent, thin ink ----
#define HEAP_MORE 1.   // 0..1 more heaps
// One heap. p: x along the base (-1.3..1.3), y up from the base; px: one pixel; L: way to the light in the picture. Premultiplied colour and cover, front to back
vec4 heap(vec2 p,float id,float px,vec2 L,vec3 hi,vec3 mid,vec3 lo,vec3 ink){
  if(p.y<-px||p.y>1.15||abs(p.x)>2.2)return vec4(0);vec2 h=h22(vec2(id,id*1.37+2.));p.x/=1.28-.33*h.y;/* flat ones are wider */
  p+=.030*(vec2(vnoise(p*5.+id),vnoise(p*5.+id+40.))-.5)+.007*(vec2(vnoise(p*13.+id+9.),vnoise(p*13.+id+70.))-.5);
  vec4 o=vec4(0);float top=(h.x-.5)*.75,tall=.55+.45*h.y;
  for(int l=0;l<4&&o.a<.995;l++){int n=l==0?6:l==1?5:l==2?3:2;float span=l==0?1.22:l==1?.95:l==2?.46:.26,rb=l==0?.125:l==1?.235:l==2?.40:.56;
    for(int i=0;i<n;i++){vec2 k=h22(vec2(id+float(l)*7.7,float(i)*3.1+id*.7));float x=((float(i)+.2+.6*k.x)/float(n)*2-1)*span+top*(l==0?.35:.8);float e=max(0.,1-pow(abs(x-top*.8)/1.45,1.8));
      float r=rb*(l<2?.60+.75*k.y*k.y:(.72+.45*k.y)*tall)*(.40+.65*e);vec2 c=vec2(x-(l>1?L.x*.10:0.),r*(l==0?.05:l==1?.30:l==2?.42:.50));if(l==0&&(p.y>.40||abs(x-top*.35)>.96))continue;
      vec2 v=p-c;if(abs(v.x)>r+px||v.y>r+px)continue;float up=v.y/r;if(v.y<0)v.y*=.55;/* round down to the base, its foot lies behind smaller domes */float D=r-length(v),cov=smoothstep(-px,px,D);if(cov<=0)continue;
      float low=smoothstep(-1.1,.25,up);                                  // the lower part of a dome runs into the white
      float bulge=smoothstep(-px-.012*r,px+.012*r,r*(l>1?.80:.84)-length(v-L*r*(l>1?.27:.20)+vec2(0,.12*r)));float edge=smoothstep(r*.10,r*.10-px*2-.01*r,D)*smoothstep(r*.045-px,r*.045+px,D); // light line inside the crescent
      vec3 cr=mix(lo,mid,l==0?.70:l==1?.45:l==2?.15:0.);cr=mix(cr,hi,edge*.55*(1-bulge));vec3 b=mix(hi,mid,l==3?.85:l==2?.22:0.);b=mix(b,mid,.35*smoothstep(.2,-.9,up));vec3 col=mix(mix(b,cr,low),b,bulge);
      float w=max(.0065*(1.+.9*(1-bulge)),px*.8);col=mix(col,ink,(1-smoothstep(w,w+px*1.6,D))*smoothstep(-.35,.35,up)*mix(l<2?.28:.45,.85,smoothstep(.45,-.35,dot(v,L)/r)));o+=vec4(col,1)*cov*(1-o.a);}}
  // the long thin base with its tapering ends
  float t=clamp(1-abs(p.x-top*.2)/(1.35+.35*h.x),0.,1.),b=.060*pow(t,.75)*step(1e-4,t);float cov=smoothstep(-px,px,b-p.y)*smoothstep(0.,.12,t);o+=vec4(mix(mid,hi,.5),1)*cov*(1-o.a);
  float g=smoothstep(.030+px,.012,p.y);o.rgb=mix(o.rgb,mix(lo,ink,.35)*o.a,g*.8);return o*smoothstep(-px,px,p.y);}
// All heaps: rings around the horizon, small far below, big ones above. Those above are nearer and in front. Whole numbers of places in a ring, so there is no seam
vec4 heaps(vec3 d,float grey){
  vec4 o=vec4(0);float el=asin(clamp(d.y,-1.,1.)),az=atan(d.z,d.x);float dayk=1-F.night;
  float low=1-smoothstep(.10,.45,F.disc.y);vec3 sunC=mix(F.sunCol/max(max(F.sunCol.r,max(F.sunCol.g,F.sunCol.b)),.01),vec3(1.,.47,.24),smoothstep(.30,.12,F.disc.y));vec3 lamp=normalize(mix(F.disc,F.sun,smoothstep(.55,.95,F.night)));
  vec3 HI=mix(mix(vec3(1.18),sunC*1.12,low*.75),vec3(.062,.077,.150),F.night),MI=mix(mix(vec3(.52,.80,1.06),mix(F.hor,sunC,.25)*.80,low*.8),vec3(.035,.045,.095),F.night),LO=mix(mix(vec3(.24,.55,.92),mix(F.zen,F.hor,.40)*.72,low*.8),vec3(.019,.026,.062),F.night),IN=mix(mix(vec3(.10,.27,.50),F.zen*.35,low*.8),vec3(.010,.014,.036),F.night);
  if(F.wet>0){HI=mix(HI,F.hor*.84,F.wet);MI=mix(MI,F.hor*.62,F.wet);LO=mix(LO,F.hor*.44,F.wet);IN=mix(IN,F.hor*.24,F.wet);}
  const float E[7]=float[](1.02,.72,.49,.32,.195,.105,.045),S[7]=float[](.34,.32,.25,.19,.13,.080,.047);const int N[7]=int[](5,7,9,12,16,22,32);
  for(int r=0;r<7&&o.a<.995;r++){float s=S[r];if(el<E[r]-s*1.25/* the ends of a wide base hang lower */||el>E[r]+s*1.9)continue;float n=float(N[r]),u=(az/6.2831853+F.time*.00011*(1.+.25*float(r&1)))*n+float(r)*.37;float c0=floor(u+.5);
    for(int j=0;j<3&&o.a<.995;j++){float c=c0+(j==0?0.:j==1?-1.:1.),cw=mod(c,n);vec2 h=h22(vec2(cw*3.17+float(r)*19.3,float(r)*5.1+cw*.77));float g=h21(vec2(cw+.5,float(r)*11.+3.));if(g>mix(mix(.50,.74,HEAP_MORE),1.,grey))continue;
      float a=(c+(h.x-.5)*.55-float(r)*.37)/n*6.2831853-F.time*.00011*(1.+.25*float(r&1))*6.2831853,e=E[r]+(h.y-.5)*s*.65,z=s*(.62+.55*fract(g*37.3));
      vec3 C=vec3(cos(e)*cos(a),sin(e),cos(e)*sin(a));float f=dot(d,C);if(f<.3)continue;vec3 X=vec3(-sin(a),0,cos(a)),Y=cross(X,C);if(Y.y<0)Y=-Y;vec2 p=vec2(dot(d,X),dot(d,Y))/(f*z);if(h.x>.5)p.x=-p.x;
      vec2 L=vec2(dot(lamp,X)*(h.x>.5?-1:1),max(dot(lamp,Y),0.)+.35);L=normalize(L+1e-4);float far_=smoothstep(.40,.03,e)*.62;vec3 H=mix(F.hor*1.06,F.zen,.10);
      vec4 q=heap(p,cw*1.7+float(r)*31.7+1.,F.pix*.75/(f*z),L,mix(HI,H,far_*.8),mix(MI,H,far_),mix(LO,H,far_),mix(IN,H,far_*1.1));o+=q*(1-o.a);}}
  return o*smoothstep(.0,.030,d.y);}
// HEAPS END
vec3 sky(vec3 d){
  vec3 stars=vec3(0);float y=max(d.y,0.);float g=pow(1-y,3.2);vec3 c=mix(F.zen,F.hor,g);
  if(F.night>.01)c+=vec3(.150,.082,.110)*exp(-y*6.5)*F.night;/* glow of the city low in the sky */ float sd=max(dot(d,F.sun),0.);c+=F.sunCol*(.10*pow(sd,6.)+.25*pow(sd,60.))*(1-F.night)*(1-.85*F.wet);
  if(F.disc.y>-.20){/* the sun, bigger and redder near the horizon, with the hard rings of a printed page */
    float k=F.ember,dry=1-F.wet,up=smoothstep(-.20,-.02,F.disc.y);float an=acos(clamp(dot(d,F.disc),-1.,1.)),r=mix(.0345,.105,k*k),e=max(F.pix,.0012);
    float side=max(dot(normalize(vec2(d.x,d.z)+1e-5),normalize(F.disc.xz+1e-5)),0.);c+=vec3(1.05,.36,.10)*k*up*dry*(1-.5*F.night)*exp(-y*5.5)*(.30*side+.95*pow(side,6.));
    c+=vec3(.95,.38,.12)*k*k*up*dry*(.22*(1-smoothstep(r*2.7-e,r*2.7+e,an))+.34*(1-smoothstep(r*1.6-e,r*1.6+e,an)));
    float low_=clamp((F.disc.y+r-d.y)/(2.*r),0.,1.);vec3 face=mix(vec3(3,2.6,1.8),mix(vec3(3.2,1.55,.34),vec3(2.7,.40,.14),smoothstep(.35,.95,low_)),k);
    c=mix(c,face,(1-smoothstep(r-e,r+e,an))*dry*smoothstep(-.012,.004,d.y));}
  float moon=smoothstep(.55,.90,F.night);if(F.night>.01){stars=starField(d)*F.night*(1-F.wet)*smoothstep(.02,.20,d.y);
    float m=dot(d,F.sun);float disc=smoothstep(.99945,.9995,m);vec3 u=normalize(cross(F.sun,vec3(0,1,0)));float bite=smoothstep(.9994,.99945,dot(d,normalize(F.sun+u*.018)));c=mix(c,vec3(1.5,1.45,1.2),disc*(1-.92*bite)*moon*(1-F.wet));c+=vec3(.08,.10,.16)*smoothstep(.985,.9995,m)*moon*(1-F.wet);}
  float grey=smoothstep(.62,1.,F.cloud);vec3 cR=c,sR=stars;/* rain keeps its own closed sky, the heaps are for all other weather */
  if(grey>0){
  if(d.y>.015){vec2 q=d.xz/(d.y+.20)*.62+vec2(F.time*.0011,3.1);float over=smoothstep(.62,1.,F.cloud);float cov=mix(.60,.30,F.cloud);vec2 l=normalize(F.sun.xz+1e-4)*.09;float big=mix(cloudBig(q),1.,over),big2=mix(cloudBig(q+l),1.,over);float s=cloudShape(q)*(.62+.42*big)-.10*(1-big),t=cloudShape(q+l)*(.62+.42*big2)-.10*(1-big2);
    float ew=.004+.004/(d.y+.1),lw=1;if(abs(s-cov-.045)<.10){/* where the shape is nearly level the edge would spread over a wide patch: there it gets as narrow as elsewhere */vec2 n_=vec2(-l.y,l.x);float bn=mix(cloudBig(q+n_*.25),1.,over),bl=mix(cloudBig(q+l*.25),1.,over);vec2 sl=vec2(cloudShape(q+l*.25)*(.62+.42*bl)-.10*(1-bl),cloudShape(q+n_*.25)*(.62+.42*bn)-.10*(1-bn))-s;lw=clamp(length(sl)/CLOUDSLOPE,.04,1.);{float px_=length(sl)*F.pix*28./((d.y+.2)*(d.y+.2));lw=max(lw,min(px_/ew,1.));}ew*=lw;}float a=smoothstep(cov,cov+ew,s)*smoothstep(.015,.10,d.y);float body=smoothstep(cov+.075,cov+.075+ew,s);float lit=smoothstep(-.003*lw,.004*lw,s-t);float rim=(1-smoothstep(ew*.7,ew*1.8,abs(s-cov-ew)))*smoothstep(.05,.2,d.y);
    vec3 hi=mix(F.hor*1.25+F.sunCol*.16,vec3(.050,.065,.12)*1.4,F.night),lo=mix(mix(F.zen,F.hor,.55)*.92,vec3(.020,.028,.065),F.night);hi=mix(hi,F.hor*1.05,F.wet);lo=mix(lo,F.hor*.72,F.wet);
    vec3 cl=mix(lo,hi,lit*.75+.25*(1-body));stars*=1-a;/* behind the clouds */a*=mix(.96,.8,F.night);c=mix(c,cl,a);c=mix(c,mix(F.zen*.75,c*.4,F.night),rim*.55*(1-.7*F.wet*step(.5,F.rain)));}
  }
  vec3 cO=c,sO=stars;c=cR;stars=sR;
  if(d.y>0&&grey<1){vec4 h=heaps(d,0.);stars*=1-h.a;c=c*(1-h.a)+h.rgb;}
  c=mix(c,cO,grey);stars=mix(stars,sO,grey);
  return c+stars;}
float highSun(){return mix(1.,.40,smoothstep(.47,.58,F.sun.y)*(1-F.night));} /* around noon the air is clear: less of the yellow veil towards the sun. Morning and evening keep it */
vec3 hazeCol(vec3 d){float sd=max(dot(normalize(vec3(d.x,.12,d.z)),F.sun),0.);return F.haze+vec3(.030,.014,.016)*F.night+F.sunCol*.10*pow(sd,5.)*(1-F.night)*(1-F.wet)*highSun();}
vec3 addHaze(vec3 c,vec3 p){vec3 v=p-F.cam;float d=length(v);v/=max(d,1e-3);float h=exp(-max(min(p.y,F.cam.y)*.35+p.y*.65,0.)/95.);float k=1-exp(-(d<300.?max(d-14,0.)*.5:d-157.)*F.hazeD*(.25+.75*h));return mix(c,hazeCol(v),clamp(k,0.,.97));}

// What is seen from p in direction r. Every cube also holds distances, so the ray is followed to the point it really hits: all cubes then show the same
// thing at the same place of the wall. Their shares depend on the wall, never on the camera; only the slow coming and going of a cube changes them.
vec4 cubeHit(int k,vec3 p,vec3 r,float lod){vec3 q=p-F.cubes[k].xyz;float b=dot(q,r),qq=dot(q,q);vec3 h=vec3(34,60,34);vec3 i=1/mix(r,vec3(1e-4),lessThan(abs(r),vec3(1e-4)));vec3 m=max((h-q)*i,(-h-q)*i);float t=clamp(min(min(m.x,m.y),m.z),2.,200.);
  if(F.envReady==2)return vec4(textureLod(samplerCube(TC[F.cubeT[k]],Cla),q+r*min(min(m.x,m.z),200.),lod).rgb,1);
  vec3 d=q+r*t;float s=0,e=1;for(int n=0;n<5;n++){s=textureLod(samplerCube(TC[F.cubeT[k]],Cla),d,0).a;float L=length(d);e=abs(L-s)/max(min(L,s),1.);if(e<.01)break;float D=b*b-qq+s*s;float u=D>0?-b+sqrt(D):t*.6;t=mix(t,max(u,.5),n<3?1.:.6);d=q+r*t;}
  return vec4(textureLod(samplerCube(TC[F.cubeT[k]],Cla),d,lod).rgb,1-.94*smoothstep(.06,.35,e));}
vec3 around(vec3 p,vec3 r,float lod){float w[8];float sum=0;for(int k=0;k<8;k++){vec3 q=p-F.cubes[k].xyz;float a=dot(q,q)/400.;w[k]=F.cubes[k].w<=0?0:F.cubes[k].w/(1+a*a);sum+=w[k];}if(sum<=0)return sky(vec3(r.x,abs(r.y),r.z));vec4 c=vec4(0);for(int k=0;k<8;k++){float x=w[k]/sum;x=max(x-.03,0.);if(x<=0)continue;vec4 h=cubeHit(k,p,r,lod);c+=vec4(h.rgb,1)*h.a*x;}return c.rgb/max(c.a,1e-5);}
#define ROADTONE .05
