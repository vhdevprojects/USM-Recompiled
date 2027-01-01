// see damage.glsl. Colours here are those of the pictures (gamma); the caller turns them into light
vec3 toLin(vec3 c){return lin(c);} vec3 toPic(vec3 c){return max(1.055*pow(max(c,vec3(0)),vec3(.4166667))-.055,vec3(0));}
int tornPic(int d,int i){return TORN[d].pic[i>>2][i&3];}
vec4 tp(int i,vec2 s,vec2 a,vec2 b,vec4 none){return i<0?none:textureGrad(TX(i),s,a,b);}
// drawn marks seen close: no stair steps. Kind and time are left as they are
vec4 softTop(int q,vec2 uv,vec2 a,vec2 b){if(q<0)return vec4(0);vec2 sz=vec2(textureSize(T[q],0));vec4 c=textureGrad(TX(q),uv,a,b);float mag=clamp(1.6-1.6*max(length(a*sz),length(b*sz)),0.,1.);if(mag<=0)return c;vec2 p=uv*sz-.5,f=fract(p),g=floor(p);vec2 w0=(1-f)*(1-f)*(1-f)/6,w1=(4-6*f*f+3*f*f*f)/6,w3=f*f*f/6,w2=1-w0-w1-w3,g0=w0+w1,g1=w2+w3,h0=(g-.5+w1/g0)/sz,h1=(g+1.5+w3/g1)/sz;
  vec4 m=g0.y*(g0.x*textureLod(TX(q),vec2(h0.x,h0.y),0)+g1.x*textureLod(TX(q),vec2(h1.x,h0.y),0))+g1.y*(g0.x*textureLod(TX(q),vec2(h0.x,h1.y),0)+g1.x*textureLod(TX(q),vec2(h1.x,h1.y),0));return vec4(c.r,mix(c.g,clamp((m.g-.5)*1.7+.56,0.,1.),mag),c.b,mix(c.a,m.a,mag));}
vec4 softMetal(int q,vec2 uv,vec2 a,vec2 b){if(q<0)return vec4(0);vec2 sz=vec2(textureSize(T[q],0));vec4 c=textureGrad(TX(q),uv,a,b);float mag=clamp(1.6-1.6*max(length(a*sz),length(b*sz)),0.,1.);if(mag<=0)return c;vec2 g=.6/sz;return mix(c,(textureLod(TX(q),uv+g,0)+textureLod(TX(q),uv-g,0)+textureLod(TX(q),uv+vec2(g.x,-g.y),0)+textureLod(TX(q),uv+vec2(-g.x,g.y),0))*.25,mag);}
// numbers that must not be mixed: the nearest texel
vec4 exactAt(int q,vec2 uv,vec4 none){if(q<0)return none;ivec2 z=textureSize(T[q],0);return texelFetch(T[q],clamp(ivec2(uv*vec2(z)),ivec2(0),z-1),0);}
float softHole(int q,vec2 s,vec2 a,vec2 b){if(q<0)return 1.;vec2 z=vec2(textureSize(T[q],0)),k=.9/z;if(max(length(a*z),length(b*z))>2)return textureGrad(TX(q),s,a,b).r;return(textureLod(TX(q),s+k,0).r+textureLod(TX(q),s-k,0).r+textureLod(TX(q),s+vec2(-k.x,k.y),0).r+textureLod(TX(q),s+vec2(k.x,-k.y),0).r)*.25;}
bool tornHead(int d,vec3 place){return place.y>TORN[d].how.x&&abs(place.x)<TORN[d].how.y;}
// one drawing of broken metal over the colour. alpha 0 nothing, .5 twice the colour below x rgb, 1 the colour itself; x: level as time runs, when: at which level it appears
void metalMark(inout vec3 c,inout float painted,inout float bare,vec4 f,float when,float x,float hard,vec4 line,bool heals){
  float seen=(x>=2.999?when<.995:when*3<=x)?hard:0.;seen*=f.a>.25?1.:0.;float own=clamp(2*f.a-1,0.,1.),factor=clamp(2*f.a,0.,1.);float white=min(f.r,min(f.g,f.b));f.rgb*=1-.38*own*smoothstep(.45,.85,white);
  vec3 to=c*mix(vec3(1),2*f.rgb,factor)*(1-own)+f.rgb*own;float dim=clamp(1-5*dot(c,vec3(.30,.59,.11)),0.,1.);to+=.30*dim*factor*(1-own)*clamp(2*f.rgb-1,0.,1.);
  if(heals)to=mix(to,line.rgb,(1-smoothstep(0.,.035,x-when*3))*seen*own);c=mix(c,to,seen);painted=max(painted,seen*max(clamp(3*own,0.,1.),.35*clamp(1-2*f.g,0.,1.)));bare=max(bare,seen*own*smoothstep(.20,.45,white));}
// c: colour of the costume with its lines; N: normal, bent for the swollen lip. painted: this place is no costume any more; living: black mass; bare: bright broken metal. Leaves by discard where the mask is gone
void tornSurface(int d,int kind,bool front,vec2 uv,vec2 spot,vec3 place,int tex,inout vec3 c,inout vec3 N,out float painted,out float living,out float bare){
  painted=living=bare=0;int own_=int(TORN[d].how2.y+.5);bool part=kind==4,liv=own_==4;int o=part?12:0;vec2 s=part?uv:spot;if(!part&&s.x<0)return;vec2 sa=dFdx(s),sb=dFdy(s),ua=dFdx(uv),ub=dFdy(uv);vec3 pa=dFdx(place),pb=dFdy(place),wa=dFdx(P),wb=dFdy(P);
  bool eye=kind==2,tooth=kind==3,head=!part&&(tornHead(d,place)||(liv&&(eye||tooth)));vec4 op=head?TORN[d].head:TORN[d].body;float x=head?TORN[d].how2.x:TORN[d].how.w;float px=max(max(length(pa),length(pb))*.8,.0002);
  bool armour=!part&&!liv&&tornPic(d,10)>=0;vec4 area=vec4(1,1,0,0);if(armour&&own_==2&&tornPic(d,11)>=0)area=textureLod(TX(tornPic(d,11)),s,0);else if(armour&&tornPic(d,11)>=0){area=textureLod(TX(tornPic(d,11)),s,0);area.g=1;}
  if(part&&tornPic(d,12)<0){if(!front)discard;}else{
  int g_=tornPic(d,3+o);vec4 grow=tp(g_,s,sa,sb,vec4(1));vec3 h;for(int i=0;i<3;i++)h[i]=op[i]<.004?1.:((liv?softHole(tornPic(d,o+i),s,sa,sb):tp(tornPic(d,o+i),s,sa,sb,vec4(1)).r)-.5)*.04;float wide=grow.a;
  vec3 slope=max(fwidth(grow.rgb),vec3(.004))/(px*1.4),fr=(grow.rgb-op.xyz*1.06+.02)/slope;for(int i=0;i<3;i++)fr[i]=op[i]>.995?-1.:op[i]<.004?1.:fr[i];vec3 q=max(h,fr);
  vec2 hi=q.yz;/* before older openings close: used for the living mass */ q.x+=clamp(op.y*2-1,0.,1.)*.04;q.y+=clamp(op.z*2-1,0.,1.)*.04;hi.x+=clamp(op.z*2-1,0.,1.)*.04;float third=q.z,r=min(q.x,min(q.y,q.z));
  if(armour){float end=(.5-area.g)*.08;third=max(third,end);r=max(r,end);}
  float e=min(hi.x,hi.y),mu=tp(tornPic(d,4+o),s,sa,sb,vec4(.5)).r;
  if(liv){float live=.0006*sin(TORN[d].how2.w*2.2+wide*25);if(r<.02)r+=live*clamp(op.x*4,0.,1.);if(e<.02)e+=live*clamp(op.x*4,0.,1.);}
  float rs=r;if(liv&&op.x>.995&&(op.y<.004||op.y>.995)&&(op.z<.004||op.z>.995)){vec3 n=vec3(1);for(int i=0;i<3;i++)if(op[i]>.5)n[i]=(tp(tornPic(d,o+i),s,sa*11.,sb*11.,vec4(1)).r-.5)*.04;if(op.y>.5)n.x=1;if(op.z>.5)n.y=1;rs=min(n.x,min(n.y,n.z));}/* the slope from smaller pictures: the steps of the packed distance would make the lip restless */
  float aa=clamp(fwidth(r)*.7,px*.25,px*1.5);
  // direction in which the distance grows, at rest and in the world
  vec3 ac=cross(pa,pb),dir=(dFdx(rs)*cross(pb,ac)+dFdy(rs)*cross(ac,pa))/max(dot(ac,ac),1e-16);dir/=max(length(dir),liv?.6:.3);vec3 aw=cross(wa,wb),bend=(dFdx(rs)*cross(wb,aw)+dFdy(rs)*cross(aw,wa))/max(dot(aw,aw),1e-16);bend/=max(length(bend),liv?1.3:.6);
  // what lies on top at level 1 to 3. Older things fold away while the next opening tears; dust and light marks stay until those of the next level are there
  vec4 L0=liv||op.x<.42||op.y>.99?vec4(0):softTop(tornPic(d,5+o),s,sa,sb),L1=op.y<.42||op.z>.99?vec4(0):liv?tp(tornPic(d,6+o),s,sa,sb,vec4(0)):softTop(tornPic(d,6+o),s,sa,sb),L2=op.z<.42?vec4(0):liv?tp(tornPic(d,7+o),s,sa,sb,vec4(0)):softTop(tornPic(d,7+o),s,sa,sb);
  vec3 come=clamp((op.xyz-.42)/.55,0.,1.);{int k0=int(L0.r*5+.5),k1=int(L1.r*5+.5);bool m0=k0==3||k0==5,m1=k1==3||k1==5;come.x*=clamp(m0?(.99-op.y)*4:1-op.y*1.7,0.,1.);come.y*=clamp(m1?(.99-op.z)*4:1-op.z*1.7,0.,1.);}
  vec3 seen=smoothstep(.35,.65,vec3(L0.g,L1.g,L2.g));seen*=vec3(L0.b<=come.x*1.02&&come.x>.001?1.:0.,L1.b<=come.y*1.02&&come.y>.001?1.:0.,L2.b<=come.z*1.02&&come.z>.001?1.:0.);vec4 top=seen.z>=max(seen.x,seen.y)?L2:seen.y>=seen.x?L1:L0;float cover=max(seen.x,max(seen.y,seen.z));if(armour&&area.g<.5)cover=0;int k=int(top.r*5+.5);
  float lw=max(.0014,px*.95),in_=lw*(.55+.9*wide),out_=lw*(.35+.75*wide);
  // the mask is gone here: the head below shows
  bool gone=liv?head&&op.y>0&&e+.0022<0:head&&op.z>0&&!(cover>.5&&(k<2||k>4))&&third+(TORN[d].how2.z>.5?0.:in_+.0012*wide)<0;if(gone)discard;
  if(!front){c=vec3(.02);painted=1;return;}
  if(part&&mu>.027&&mu<.09&&r<-.0012)discard;/* loose cloth: right through */
  vec3 pn=vec3(0);
  if(!liv){
    float light=dot(dir,vec3(-.50,.86,0));vec3 cloth=tex<0?c:textureGrad(TX(tex),uv,ua*16,ub*16).rgb;bool blue=cloth.b>cloth.r;
    float rim=.0026*max(0.,wide*1.7-.62);if(!eye){vec3 rc=clamp(cloth*(blue?(light>0?.80:.45):(light>0?1.12:.66)),0.,1.);float w=smoothstep(out_+rim+aa,out_+rim-aa,r)*(rim>.0002?1.:0.);pn=mix(pn,rc,w);painted=w;}
    float cl=op.w*(head?0.:1.);cl=TORN[d].body.w*(1-smoothstep(0.,.0016+px,abs(r-out_-.0008)));pn=mix(pn,vec3(.75,.78,.85),cl);painted=max(painted,cl);
    float ink=1-smoothstep(out_-aa,out_+aa,r);pn=mix(pn,vec3(.02),ink);painted=max(painted,ink);float ins=1-smoothstep(-in_-aa,-in_+aa,r);
    if(ins>0){float size=op.z>.5?1.:op.y>.5?.75:.45,at=dot(place,vec3(.8,.6,.5))/.0046,saw=(1-abs(fract(at)-.5)*2)*(.2+1.2*fract(sin(floor(at)*12.99)*43758.5))*smoothstep(.45,.7,fract(wide*3.7)),reach=.0072*size*(.55+.9*wide+saw)*max(0.,light),sh=smoothstep(-reach-aa,-reach+aa,r);
      vec3 sk=mix(SKIN_D,SKIN_L,smoothstep(.60,.90,mu));sk=mix(sk,mu<.75?SKIN_S:SKIN_D,sh);sk=mix(SKIN_P,sk,smoothstep(.10,.42,mu));float edge=.0085*size*wide*max(0.,-dot(dir,vec3(-.54,.84,0)))+.0004;sk=mix(sk,mix(cloth,vec3(.80,.60,.52),.30),smoothstep(-in_-edge-aa,-in_-edge+aa,r));pn=mix(pn,sk,ins);painted=max(painted,ins);}
    float shade=1;if(cover>0){if(k==4){if(r<0)pn=mix(pn,SKIN_S,cover*ins);else shade=mix(1.,.30,cover);}else{vec3 t=k==2?SKIN_W:k==3?mix(c,vec3(.50,.45,.40),.50):k==5?vec3(.80):cloth*top.a;if(top.a<.12&&k!=2&&k!=3)t=vec3(.02);pn=mix(pn,t,cover);painted=max(painted,cover);}}
    c=mix(c*shade,pn,painted);
  }else{
    vec3 mass=head?TORN[d].massHead.rgb:TORN[d].mass.rgb;float lip=TORN[d].how.z*(.75+.6*wide),round_=0;
    if(!tooth){living=1-smoothstep(lip*.85,lip*1.35,rs);float w=(rs/lip-.42)/.42;round_=2*w*exp(-w*w)*1.45*living;if(cover>.5&&k==0&&r>=0&&!eye){if(top.a<.25){pn=vec3(.02);painted=1;}else if(top.a>.75){pn=mix(mass*1.4,TORN[d].gloss.rgb,.55);painted=1;}else living=1;}
      if(r<0){painted=1;if(e>0){float at=(place.x*.35+place.y+place.z*.3+.007*sin(place.x*60)+.005*sin(place.y*75))/.034+wide*1.2+.5*sin(place.x*47+place.y*31),str=abs(fract(at)-.5)*2;bool gap=str>.34;pn=gap||r>-.0022?mass*.13:mass*.8;if(gap&&r<-.0036&&str>.46&&!head)pn=mix(SKIN_D*.72,SKIN_L*.95,smoothstep(.30,.80,mu));}
        else{pn=mix(SKIN_D,SKIN_L,smoothstep(.60,.90,mu));pn=mix(SKIN_P,pn,smoothstep(.10,.42,mu));if(cover>.5&&k==4)pn*=vec3(.62,.50,.58);if(cover>.5&&k==2)pn=vec3(.055,.030,.064);float wall=.0022+.0035*wide+.0045*max(0.,dot(dir,vec3(-.5,.86,0)));if(r>-wall)pn=mass*(r>-wall*.45?.45:.12);}}
      float iw=max(.0013,px*.6),ink=1-smoothstep(iw*.6-aa,iw*.6+aa,abs(r));pn=mix(pn,vec3(.02),ink);painted=max(painted,ink);living*=1-painted;c=mix(mix(c,mass,living),pn,painted);if(living>.01)N=normalize(N+bend*round_);}
  }}
  if(own_==2||own_==3){int a=8+o;if(tornPic(d,a+2)>=0){vec4 w=exactAt(tornPic(d,a+2),s,vec4(1));float hard=part?1.:smoothstep(.45,.55,area.r);bool heals=TORN[d].body.w>.5;metalMark(c,painted,bare,softMetal(tornPic(d,a),s,sa,sb),w.r,part?TORN[d].how.w:x,hard,TORN[d].line,heals);metalMark(c,painted,bare,softMetal(tornPic(d,a+1),s,sa,sb),w.g,part?TORN[d].how.w:x,hard,TORN[d].line,heals);}}
}
