// Surface of a figure of the game (FIG 1): drawn black from the light maps of the costume, exact web lines, weave, metal, living suit, lenses.
// Six vec4 for each material: 0 picture of the web line (R8, see lineAt), half width of the line (m), height (m), symbol raised; 1 colour of the web, metres per unit of the picture place;
// 2 rim height, lens depth, curve, kind (0 flat 1 curved 2 mesh 3 mirror 4 glass 5 glow); 3 glow, lens on, base material, area picture;
// 4 picture of the symbol, picture of the lens, range of the line distance (m, lowest and highest); 5 area lies on the damage place, back arms, sheen, torn: 0 whole, otherwise 1 + number of the damage + 16 x kind of the section
float gInk=0; // share of drawn black, for light.comp
float fsd(float a,float b,float x){return smoothstep(a,b,x);}
// one texel of the line picture: bit 0 side of the line, bit 1 knot, bits 2 to 7 distance in 63 parts of the range
vec3 lineAt(int i,ivec2 p,vec2 r){int v=int(texelFetch(T[i],p,0).r*255+.5);return vec3(mix(r.x,r.y,float(v>>2)/63.),float((v&1)*2-1),float(v>>1&1));}
float gWet=0; // living suit: gloss is the share of the wet stroke, light.comp colours it
float wetStroke(vec3 n,vec3 H,vec3 up,vec3 rt,float pw,float at,float wide){float s=dot(n,H),g=length(vec2(dFdx(s),dFdy(s)))/max(pw,1e-6);vec3 q=n-H*s;float t=fsd(.35,.95,dot(q/max(length(q),1e-4),normalize(up*.80-rt*.55)));float w=min(wide,.009*g)*t,f=fwidth(s)*.75+.0015;return t*(1-fsd(w-f,w+f,abs(s-at)))*min(1.,2.*w/f);}
// marks of a fight on the bare face: one cell for each step, the face unrolled (facemarks.js)
void faceMarks(int i,int step_,inout vec3 c){vec2 a=vec2(atan(Place.x,Place.z-.03)*.095,Place.y),q=vec2(a.x*5.+.5,(.73-a.y)*5.),dx=dFdx(q),dy=dFdy(q);if(i<0||step_<1||Place.z<0||(UV.x>=.5&&UV.y<.5)||any(lessThan(q,vec2(.004)))||any(greaterThan(q,vec2(.996))))return;
  vec2 n=vec2(1./3.,.5);vec4 m=textureGrad(TX(i),(q+vec2((step_-1)%3,(step_-1)/3))*n,dx*n,dy*n);vec3 g=toPic(c);float k=min(1.,g.r*1.53);if(m.a>.004)c=toLin(g*(1-m.a*k)+m.rgb*k);}
void figureSurface(Material m,bool front,vec3 vd,float dist,vec4 t,vec3 soft,vec2 dux,vec2 duy,inout vec3 N,inout vec3 alb,inout vec3 emi,inout float gloss){
  int o=m.aux*6;vec4 k4=F.looks.v[o+4],k5=F.looks.v[o+5],k0=F.looks.v[o],k1=F.looks.v[o+1],k2=F.looks.v[o+2],k3=F.looks.v[o+3];int base=int(k3.z+.5),web=int(k0.x),sign_=int(k4.x),lens_=int(k4.y),area_=int(k3.w);
  bool glow=base==11,own=area_>=0&&k5.x<.5;if(own){float a=textureGrad(TX(area_),UV,dux,duy).r;if(a>.5)base=1;}/* hard places of a costume; those on the damage place come with the battle damage */
  bool metal=base==1||base==9||glow,sym=base==2,skin=base==4||(base>=6&&base<=8),sharp_=(m.flags&256u)!=0;float pw=max(length(dFdx(P)),length(dFdy(P)));
  if(dot(soft,N)<0&&dot(soft,vd)>0)soft=-soft;vec3 n2=normalize(mix(N,soft,skin?.95:metal?.5:.92));float al=sharp_?t.a:1.,webC=0,webE=9;
  if(web>=0&&k0.y>0){vec2 z=vec2(textureSize(T[web],0));float l=max(length(dux*z),length(duy*z));float sg_=F.quality>1?.6:1.;float e=mix(k4.z,k4.w,clamp((textureGrad(TX(web),UV,dux*sg_,duy*sg_).r*255-.75)/252.,0.,1.));/* smaller sizes: the two marks count for less than a step */
    if(l<1.8){vec2 p=UV*z-.5,f=fract(p);ivec2 i=ivec2(floor(p)),s=ivec2(z);vec4 d,sg,kn;for(int j=0;j<4;j++){ivec2 c=ivec2(j&1,j>>1);vec3 x=lineAt(web,((i+c)%s+s)%s,k4.zw);d[j]=max(0.,x.x+k0.y);sg[j]=x.y;kn[j]=x.z;}
      bool knot=any(greaterThan(kn,vec4(.5)));vec4 v=knot?d:d*sg;float c=mix(mix(v.x,v.y,f.x),mix(v.z,v.w,f.x),f.y);
      vec2 tm=k1.w/z;bool near_=max(max(d.x,d.y),max(d.z,d.w))<2.5*max(tm.x,tm.y);if(!near_)c=mix(mix(d.x,d.y,f.x),mix(d.z,d.w,f.x),f.y);e=mix((knot||!near_?c:abs(c))-k0.y,e,smoothstep(1.2,1.8,l));}
    webE=e;
    // a drawn line never gets thinner than about half a point, up to LINEMAX: like a pen, not like a thread. From afar the picture holds mean distances: a line of half width h leaves (h+range)^2 of missing distance in it, so its share of the point is known
    float hw=k0.y,W=clamp(.70*pw*F.ss,2*hw,max(2*hw,.0085)),H=k4.w+hw,near2=clamp(.5-(e-(W*.5-hw))/max(pw,1e-6),0.,1.)*min(1.,W/max(pw,1e-6)),far2=clamp((k4.w-e)*W/(H*H),0.,.92);webC=mix(near2,far2,fsd(.5,1.4,pw/H));/* dark lines are laid on after the light like ink (gInk): in full sun a half covered point would stay red otherwise */if(lum(k1.rgb)>=.1)alb=mix(alb,lin(k1.rgb),webC);al=mix(al,.5,webC);}
  float torn_=0;if(k5.w>.5&&((int(k5.w)-1)&15)>3)faceMarks(lens_,int(TORN[(int(k5.w)-1)&15].how.x+.5),alb);else if(k5.w>.5){int c=int(k5.w)-1;float liv,bare;vec3 q=toPic(alb),q0=q,nt=n2;tornSurface(c&15,c>>4,front,UV,Spot,Place,m.tex,q,nt,torn_,liv,bare);if(q!=q0)alb=toLin(q);n2=nt;
    if(liv>.5&&torn_<.5)sym=true;if(torn_>.5||liv>.5){web=-1;sign_=-1;webC=0;webE=9;if(torn_>.5){metal=sym=glow=false;skin=true;base=4;lens_=-1;gloss=max(gloss,bare*.35);if(bare>.01){vec3 e=env(P,reflect(vd,n2));emi+=e*alb*bare*.9;}}}}
  // light maps of the costume: how much light the drawing leaves at this place
  vec3 rt=normalize(cross(vec3(0,1,0),vd)),up=cross(vd,rt);vec2 u=vec2(dot(n2,rt)*.5+.5,.5-dot(n2,up)*.5);float ki=textureLod(sampler2D(T[m.night],Cla),u,0).a,ks=textureLod(sampler2D(T[m.night+1],Cla),u,0).a;
  bool drawn=(m.flags&384u)!=0;float left=sharp_?(al<.5?mix(ki,ks,2*al):mix(ks,1.,2*al-1)):drawn?ki:ks;float ink=drawn?1-fsd(.13,.22,left):0.;if(skin&&base!=8)ink*=.80;if(metal&&base==1)ink*=.25;if(base==10)ink=max(ink,fsd(.40,.55,n2.y));/* visor: black from above */
  ink*=1-torn_;bool lens=false;
  if(k3.y>0&&lens_>=0){vec2 d=(textureGrad(TX(lens_),UV,dux,duy).rg-.5)*.036;if(d.y<.016){float in_=clamp(.5-d.x/max(pw,1e-6),0.,1.),rim=clamp(.5-d.y/max(pw,1e-6),0.,1.)*(1-in_);ink*=1-max(in_,rim);int kind=int(k2.w+.5);lens=in_>.5;
      alb=mix(alb,alb*.8,rim);if(in_>0){alb=mix(alb,alb*1.05,in_);alb*=1-.35*in_*fsd(-.0014,-.0002,d.x)*step(1e-5,k2.y+k2.x);if(kind>=3||kind==1){vec3 r=reflect(vd,n2);float f=(kind==1?.05:.16)+.45*pow(1-abs(dot(vd,n2)),3.);emi+=in_*env(P,r)*f;if(kind==4)alb*=mix(1.,.6,in_);}emi+=in_*alb*(k3.x+(kind==5?.7:0.))*.8;emi+=in_*alb*.10*F.night;gloss=max(gloss,in_*.5);}}}
  if(!lens&&!metal&&!sym&&!skin){ // weave, close by only, not on the lines
    vec2 q=UV*k1.w;float g=.0044;vec2 w=abs(fract(vec2(q.x+q.y,q.x-q.y)/g)-.5)*2;float e=clamp(pw/g*2.4,.05,1.);float l=max(fsd(.80-e,.80+e,w.x),fsd(.80-e,.80+e,w.y));alb*=1-.20*l*fsd(g*.15,g*.05,pw)*(1-fsd(.2,.6,webC));}
  if(web>=0&&k0.y>0&&!lens){float cord=fsd(.0009,.0017,k0.z);alb*=1-(.25+.45*cord)*fsd(.0011+pw,.0003,webE)*(1-webC)*fsd(.0016,.0005,pw);} // the raised line throws a thin shade
  if(sign_>=0&&k0.w>0&&!lens){float e=(textureGrad(TX(sign_),UV,dux,duy).r-.5)*.012;alb*=1-.45*k0.w*fsd(.0011+pw,.0003,e)*fsd(-pw,.0001,e)*fsd(.0016,.0005,pw);} // so does the raised symbol
  float lamp=glow?fsd(.06,.30,t.r-max(t.g,t.b)):0.;ink*=1-lamp;
  gInk=1-(1-ink)*(1-webC*(lum(k1.rgb)<.1?1.:.85*(1-fsd(.26,.40,lum(k1.rgb)))));
  if(metal){vec3 r=reflect(vd,normalize(mix(N,soft,.35)));vec3 e=env(P,r);float b=lum(e);e*=mix(1.,floor(b*4.+.5)/4./max(b,.02),.35);emi+=e*mix(alb,vec3(lum(alb)),.15)*1.25*(1-ink)*(1-lamp);alb*=.72;gloss=.35;}
  if(sym){vec3 r=reflect(vd,n2);float f=pow(1-abs(dot(vd,n2)),3.);vec3 e=env(P,r);float el=lum(e)*F.exposure;emi+=e*(alb*1.6+.05)*min(1.,1.2/max(el,.01))*fsd(.55,.85,el)*(.05+.95*fsd(.10,.22,f))*.30*(1-.5*ink)+vec3(.022,.034,.075)*fsd(.60,.72,1-abs(dot(vd,n2)))*fsd(-.5,.3,n2.y)*(1-.5*F.night);
    // wet edge: a thin bent stroke beside the brightest place, never a blot. On flat places the turn of the surface is slow, so its width is held in metres
    alb*=mix(.76,1.,fsd(.10,.42,lum(alb)));/* wet colour is deeper than cloth, white signs stay */gloss=min(1.,wetStroke(n2,normalize(F.sun-vd),up,rt,pw,.962,.017)+.55*wetStroke(n2,normalize(normalize(rt*.8+up*.35-vd*.45)-vd),up,rt,pw,.965,.012))*(1-torn_);gWet=1;}
  if(glow){float hot=fsd(.55,.95,t.r)*max(0.,dot(n2,-vd));emi+=lamp*(vec3(1.,.012,.006)*(.5+1.6*t.r*t.r)+vec3(.0,.10,.04)*hot)*mix(1.6,1.,F.night);emi+=(1-lamp)*vec3(.035,.001,.001);alb*=1-lamp;}
  if(base==3){vec3 H=normalize(F.sun-vd);emi+=F.sunCol*(.006+alb*.10)*fsd(.955,.965,dot(n2,H));}
  if(base==6)alb*=vec3(1.05,1.,.94);
  if(k5.z>0&&!metal&&!sym&&!skin&&!lens){vec3 r=reflect(vd,n2);float bl=clamp((alb.b-max(alb.r,alb.g))*6,0.,1.)*k5.z;emi+=env(P,r)*alb*bl*(.35+.9*pow(1-abs(dot(vd,n2)),3.))*(1-ink);}/* sheen of blue cloth */
  // the pictures are painted with light in them; light.comp turns them down only where no sun reaches
  if(!lens&&!metal&&!sym&&!skin&&torn_<.5){float dk=1-fsd(.02,.15,lum(alb));alb*=mix(.80,1.,fsd(.36,.48,left))*mix(1.,clamp(.25+.85*left,0.,1.),.7*dk);}
  {float mx=max(alb.r,max(alb.g,alb.b));alb=max(alb,vec3(mx*.022));}
  N=n2;
}
