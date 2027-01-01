#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "rooms.glsl"
#include "shops.glsl"
layout(location=0) in vec3 P; layout(location=1) in vec2 UV; layout(location=2) in vec4 C; layout(location=3) in vec3 Ni; layout(location=4) flat in uint Mi;layout(location=5) flat in uint Id;layout(location=6) flat in uint One; layout(location=7) in vec2 Spot; layout(location=8) in vec3 Place; layout(location=9) in vec3 Was;
layout(location=0) out vec4 oAlb; layout(location=1) out vec2 oNrm; layout(location=2) out uint oId; layout(location=3) out vec4 oEmi; layout(location=4) out vec4 oExt;
float gA=0;
uint wayId(){vec4 a=F.vp*vec4(P,1),b=F.vp*vec4(Was,1);return b.w<=.01?Id:wayIn(Id,(a.xy/a.w-b.xy/b.w)*.5*vec2(F.size));}
#define TX(i) nonuniformEXT(sampler2D(T[i],Rep))
vec3 env(vec3 p,vec3 r){if(F.envReady==0)return sky(vec3(r.x,abs(r.y),r.z));return around(p,r,1.);}
#include "passing.glsl"
#include "car.glsl"
#include "tear.glsl"
#include "figure.glsl"
// colours of a passer-by: neutral picture x colour of its place, see people\walk\people_tint.hlsli
vec3 peopleColour(Material m,vec2 uv){int o=m.aux*10;vec2 ns=vec2(textureSize(T[m.tex],0));vec2 dx=dFdx(uv)*ns,dy=dFdy(uv)*ns;float mip=clamp(.5*log2(max(max(dot(dx,dx),dot(dy,dy)),1e-6))+(F.quality>1?-1.:-.3),0.,8.);vec3 n=textureLod(TX(m.tex),uv,mip).rgb;float l=dot(n,vec3(.299,.587,.114))*1.6,k=smoothstep(.30,.90,l);
  ivec2 s0=textureSize(T[m.night],0);int mi=int(max(0.,round(mip-log2(ns.x/float(s0.x)))));mi=min(mi,textureQueryLevels(T[m.night])-1);ivec2 sz=textureSize(T[m.night],mi);vec2 p=uv*vec2(sz)-.5,f=fract(p);ivec2 b=ivec2(floor(p));vec4 pat=F.tints.v[o+9];float pk=0;if(pat.w>.5){vec2 q=textureLod(TX(int(F.tints.v[o].w)),uv,max(0.,mip-1)).rg;pk=(pat.w>1.5?q.y:q.x)*.92;}
  vec3 c=vec3(0);for(int j=0;j<4;j++){ivec2 e=ivec2(j&1,j>>1),t=clamp(b+e,ivec2(0),sz-1);int s=int(round(texelFetch(T[m.night],t,mi).r*7));vec3 L=F.tints.v[o+s].rgb,S=s==1?F.tints.v[o+8].rgb:L;if(s==3){L=mix(L,pat.rgb,pk);S=L;}c+=mix(S,L,k)*(e.x>0?f.x:1-f.x)*(e.y>0?f.y:1-f.y);}return n*1.6*c;}
// Shop windows without alpha: the panes are exact rectangles in their pictures, so their edges are sharp from any distance. 1 frame, 0 glass
float pane(Material m,vec2 uv,vec2 fw){vec2 u=fract(uv);vec4 r=m.aux==2?vec4(.059,.059,.937,.933):u.x<.5?vec4(.0185,.063,.4875,.9255):vec4(.5155,.063,.9815,.9255);vec2 e=min(u-r.xy,r.zw-u)/max(fw,1e-5);return 1-clamp(min(e.x,e.y)+.5,0.,1.);}
void main(){
  uint mi=Mi;Material m=F.mats.m[mi];bool front=gl_FrontFacing;if((m.flags&262144u)!=0&&P.y<-2.5||underSea(P))discard;if(pc.a.z==1&&pc.b.y>.5){/* carfade: lamps bits 8 to 15, 255 = not there */uint g8=floatBitsToUint(pc.b.x)>>8&255u;if(g8!=0u&&fract(52.9829189*fract(dot(gl_FragCoord.xy+5.588238*float(F.quality),vec2(.06711056,.00583715))))*255.<float(g8))discard;}if(pc.a.y==1){if(!front&&((m.flags&(2u|1048576u))==0||One==1))discard;}
  if(pc.a.z==1&&pc.b.w>.5){ // outline of a figure; open where its mask is open
    if((m.flags&1048576u)!=0){int c=int(F.looks.v[m.aux*6+5].w)-1,d=c&15,k=c>>4;if(k!=4&&Spot.x>=0){bool liv=TORN[d].how2.y>3.5;if(tornHead(d,Place)||(liv&&k>1)){float e=9.;for(int i=liv?1:2;i<3;i++){float o=TORN[d].head[i];int p=TORN[d].pic[0][i],g=TORN[d].pic[0][3];if(o<.004||p<0)continue;float gr=g<0?1.:texture(TX(g),Spot)[i],h=texture(TX(p),Spot).r-.5;e=min(e,o>.995?h:max(h,gr-o*1.06+.02));}if(e<0)discard;}}}
    oAlb=vec4(0,0,0,float(m.cls)/255.);oNrm=enoct(normalize(F.cam-P));oId=wayId();oEmi=vec4(0,0,0,1);oExt=vec4(0,0,0,.5);return;}
  vec3 N=normalize(Ni);if(!front)N=-N;vec3 V=P-F.cam;float dist=length(V);vec3 vd=V/dist;
  bool fig=(m.flags&524288u)!=0;vec4 col_=fig?vec4(1):C;
  vec4 t=m.tex>=0?texture(TX(m.tex),UV,F.quality>1?-1.:0.):vec4(1);float ao=clamp(lum(col_.rgb),0.,1.);
  vec3 hue=col_.rgb/max(max(col_.r,max(col_.g,col_.b)),.02);vec3 tc=lin(t.rgb);if((m.flags&65536u)!=0)tc=lin(peopleColour(m,UV));if((m.flags&64u)!=0){tc=vec3(lum(tc));hue=vec3(1);ao=1;}vec3 alb=tc*mix(vec3(1),hue,.6)*m.col;const bool own_l=(m.flags&4194304u)!=0&&!fig;if(own_l){/* a room with the light of the game in its corners: all of it is kept, light.comp takes the strength from oExt.r */ao=max(col_.r,max(col_.g,col_.b));if((m.flags&8388608u)!=0)ao*=pow(col_.a,.4545);alb=tc*lin(hue)*m.col;}vec3 emi=vec3(0);float glass=0,gloss=0;uint cls=m.cls;
  if(cls==C_METAL&&m.aux==7){float ru=smoothstep(.004,.030,alb.r-alb.b);vec2 q=surfUV(P,N);float n=fbm(q*3.1)*.6+fbm(q*13.)*.4,far_=smoothstep(12.,45.,dist);float k=mix(smoothstep(.46,.56,ru*.42+n*.62),ru*.6,far_);float l=lum(alb);vec3 st=vec3(.88,1.,1.08)*.066*pow(max(l,.003)/.20,.65);vec3 rs=mix(vec3(.075,.034,.018),vec3(.15,.066,.026),smoothstep(.35,.65,fbm(q*21.+3.)))*clamp(l/.07,.35,1.2);alb=mix(st,rs,k*.85);} // bridge steel: middle grey, rust in small flakes
  if(cls==C_ROOF&&m.tex>=0){vec3 q=lin(texture(TX(m.tex),UV,2.6).rgb)*mix(vec3(1),hue,.6)*m.col;alb=mix(alb,q,.62*smoothstep(6.,30.,dist));} // gravel: calm from afar
  if(cls==C_LEAVES&&(m.flags&8u)!=0&&pc.a.y==1){vec3 fn=normalize(cross(dFdx(P),dFdy(P)));float e=abs(dot(fn,vd));float j=fract(52.9829189*fract(dot(gl_FragCoord.xy+5.588238*float(F.quality),vec2(.06711056,.00583715))));if(e<.10+.16*j)discard;} // cards seen from the edge
  if((m.flags&8u)!=0){float a=t.a;if(pc.a.y==1&&a<.45)discard;}
  vec3 dpx=dFdx(P),dpy=dFdy(P);vec2 dux=dFdx(UV),duy=dFdy(UV);float det=dux.x*duy.y-dux.y*duy.x;
  bool win=(m.flags&1u)!=0;bool shop=cls==C_SHOPWIN;
  if((win||shop)&&abs(det)>1e-12&&abs(N.y)<.7){
    { /* the step of the place from point to point, worked out from camera and wall: far from the middle of the map the differences of P are too coarse, and the edges in the rooms got ragged */
      vec3 q=P-F.cam,n=normalize(Ni),ca=vec3(F.vp[0][0],F.vp[1][0],F.vp[2][0]),cb=vec3(F.vp[0][1],F.vp[1][1],F.vp[2][1]),cw=vec3(F.vp[0][3],F.vp[1][3],F.vp[2][3]);float wv=dot(cw,q);if(wv>.01){vec3 A=ca-cw*(dot(ca,q)/wv),B=cb-cw*(dot(cb,q)/wv),ex=cross(B,n),ey=cross(n,A);float kx=dot(A,ex),ky=dot(B,ey);if(abs(kx)>1e-9&&abs(ky)>1e-9){ex*=wv*2/float(F.size.x)/kx;ey*=wv*2/float(F.size.y)/ky;if(dot(ex,dpx)<0)ex=-ex;if(dot(ey,dpy)<0)ey=-ey;if(length(ex-dpx)<.06*length(dpx)&&length(ey-dpy)<.06*length(dpy)){dpx=ex;dpy=ey;}}}}
    vec3 Tu=(dpx*duy.y-dpy*dux.y)/det,Tv=(dpy*dux.x-dpx*duy.x)/det;float w=length(Tu),h=length(Tv);vec3 tu=Tu/w,tv=Tv/h;
    float zin=max(dot(vd,-N),.02);vec2 duvdz=vec2(dot(vd,tu)/w,dot(vd,tv)/h)/zin;            // change of the texture place per metre into the wall
    float flat_=smoothstep(.03,.22,zin);/* seen almost along the wall: frames and reveals are finer than a point there and jumped from picture to picture, so the reveal gets shallow and the picture of the frames soft */float rec=(shop?.10:.22)*max(flat_,.02);vec2 lim=vec2(.45/max(w,.5),.45/max(h,.5))/rec;vec2 stp=clamp(duvdz,-lim*2,lim*2);
    vec2 g=UV+stp*rec;bool isWin;float a0;
    if(win){a0=flat_<1?mix(textureGrad(TX(m.tex),UV,dux*1.5,duy*1.5).a,t.a,flat_):t.a;}else if(m.aux>0)a0=pane(m,UV,abs(dux)+abs(duy));else{vec3 s=textureGrad(TX(m.tex),UV,dux*3.,duy*3.).rgb;a0=1-smoothstep(.0,.06,s.b-s.r)*smoothstep(.16,.26,s.b);}
    if(a0<.5){
      // the glass lies deeper than the wall: walk to it, a frame in between is the reveal
      float hit=1;if((win||m.aux>0)&&dist<140)for(int i=1;i<=5;i++){vec2 q=UV+stp*rec*(i/5.);float a;if(win)a=textureGrad(TX(m.tex),q,dux,duy).a;else if(m.aux>0)a=pane(m,q,vec2(0));else{vec3 s=textureGrad(TX(m.tex),q,dux,duy).rgb;a=1-smoothstep(.02,.10,s.b-s.r)*smoothstep(.22,.34,s.b);}if(a>=.5){hit=(i-1)/5.;break;}}
      if(hit<1){vec2 q=UV+stp*rec*(hit+.2);vec3 jc=lin(textureGrad(TX(m.tex),q,dux,duy).rgb);alb=max(jc,vec3(.05))*(tv.y*stp.y>0==(tv.y<0)?.42:.62);
        N=normalize((abs(stp.x)*w>abs(stp.y)*h?-sign(stp.x)*tu:-sign(stp.y)*tv)+N*.35);ao*=.75;}/* tilted out of the wall: the place itself lies in the plane of the wall, else the wall shades it by chance */
      else{ // glass
        float up=tv.y>0?1.:-1.;vec2 cell=floor(g);vec2 f=g-cell;if(up<0)f.y=1-f.y;vec3 d=vec3(dot(vd,tu),dot(vd,tv)*up,zin);vec2 seed=cell+vec2(floor(dot(P,abs(tu))/w*.0)+float((Id)%977u)*1.37,mi*.71);
        float hh=clamp(h,2.2,shop?4.2:6.),ww=max(w,1.2);if(shop){vec3 al=normalize(vec3(N.z,0,-N.x)+1e-6);float sx=dot(P,al);d.x=dot(vd,al);float hy=P.y<4.3?P.y-.2:P.y-3.9*floor(P.y/3.9);float W9=7.5;cell=vec2(floor(sx/W9),floor(P.y/4.3));f=vec2(clamp(fract(sx/W9),.004,.996),clamp(hy/3.7,0.,1.));seed=floor(cell*3.)+vec2(abs(tu.x)>.5?7.:3.,float((Id)%61u));ww=W9;h=3.7;d.y=vd.y;}
        float lit_=m.room>0?1.:m.room<0?0.:F.winFrac;/* some windows are always lit or never */RoomHit r;if((F.levels&1)!=0){float s1=h11(abs(seed.x)*.73+abs(seed.y)*1.31+3.1),s2=fract(s1*37.7);r.lit=shop?1.:step(1-lit_,s2);float blind=smoothstep(.02,.0,f.y-(1-.6*s1*step(.45,s2)));vec3 day=mix(F.shade,F.hor,.35)*mix(.10,.34,1-blind);r.c=day+vec3(1.25,.92,.52)*r.lit*F.lamps*mix(.34,.62,s1)*(shop?.55:.62)*mix(.45,1.15,smoothstep(.0,.95,f.y))*mix(.38,1.,smoothstep(.0,.03,f.y-.20-.16*h11(floor(f.x*5.)+seed.x*3.1+seed.y*7.7)))*(1+.55*smoothstep(.90,.92,f.y)*(1-blind));}else if(shop){r=shopRoom(vec3(f.x*ww+cell.x*0.,f.y*h,0),d,h11(abs(seed.x)*.73+abs(seed.y)*1.31)*50.,dist*F.pix*1.2);vec3 day=mix(F.shade,F.hor,.35)*.42+F.sunCol*.035;r.c*=day*.5+vec3(1.25,1.0,.66)*mix(.50,1.0,F.lamps);}else r=room(seed,f,d,ww,h<2.2?2.6:h,shop?2.7:clamp(ww*.9,3.,5.),dist,shop,lit_);vec3 c=r.c;
        // shadow of the frame on the panes and drawn reflections
        float fres=pow(1-zin,3.);vec3 R=reflect(vd,N);vec2 wob=(h22(cell+3.3+float(Id%977u))-.5)*(shop?.05:.085);R=normalize(R+tu*wob.x+tv*wob.y);vec3 e=envM(P,R,dist);vec4 hm=heroIn(P,N,R);e=e*(1-hm.a)+hm.rgb;
        float s=(f.x*ww+f.y*h)*.75+dot(cell,vec2(.37,.61));float band=smoothstep(.50,.505,fract(s*.45))*(1-smoothstep(.72,.725,fract(s*.45)));float b2=smoothstep(.78,.785,fract(s*.45))*(1-smoothstep(.83,.835,fract(s*.45)));
        float dayk=(1-F.lamps);float k=mix(.16,shop?.16:.42,dayk)+.55*fres;k*=1-.55*r.lit*F.lamps;if(shop)k=min(k,.42);k+=(band*.16+b2*.12)*dayk;k=mix(k,max(k,.84),hm.a);/* he is what one looks for: clearer than the houses */c=mix(c*vec3(.86,.95,1.),e,clamp(k,0.,.92));c+=(band+b2)*.05*dayk*F.hor;
        emi=c;alb=vec3(0);glass=1;gloss=1;
      }
    }else if(shop){alb*=.9;}
  }
  if(cls==C_GLASS&&pc.a.z==1){vec3 R=reflect(vd,N);float fr=.35+.6*pow(1-abs(dot(vd,N)),3.);vec3 e=mix(F.hor,F.zen,smoothstep(.0,.55,abs(R.y)))*(R.y<0?.45:.8);float b=fract(dot(P,normalize(cross(N,vec3(0,1,0))+1e-5))*.9+P.y*.8);e*=1+.35*step(.62,b)*(1-step(.80,b));emi=e*fr;alb=vec3(.02,.025,.035);gloss=0;}
  else if(cls==C_GLASS&&glass<.5&&abs(N.y)<.9){vec3 R=reflect(vd,N);float fr=.25+.6*pow(1-abs(dot(vd,N)),3.);vec4 hm=heroIn(P,N,R);fr=mix(fr,max(fr,.95),hm.a);emi=(envM(P,R,dist)*(1-hm.a)+hm.rgb)*fr*.8+alb*vec3(1.1,.8,.4)*F.lamps*.7;alb*=.3;gloss=1;}
  vec3 mean_=cls==C_SIGN&&m.tex>=0?lin(textureLod(TX(m.tex),UV,20.).rgb)*m.col:vec3(0);if(cls==C_SIGN&&(m.tex<0||mean_.b-max(mean_.r,mean_.g)>.35)){float off=1-smoothstep(.15,.6,F.lamps),g_=max(lum(alb),.22),bl=smoothstep(.05,.45,alb.b-max(alb.r,alb.g));alb=mix(alb,mix(vec3(g_),alb,mix(.72,.22,bl))*mix(.9,.75,bl),off);} /* plain strips of light: by day a tube that is switched off, not a flat area of pure colour */
  if(cls==C_SIGN){vec3 n=m.night>=0&&m.night!=m.tex?lin(texture(TX(m.night),UV).rgb):alb;float x=max(n.r,max(n.g,n.b));float mn_=min(n.r,min(n.g,n.b));n=mix(n,n*n*(3-2*n)*1.12,.75*F.night);emi=n*(own_l?1.:F.lamps)*(1.+.75*smoothstep(.25,.8,x)*(1-.75*smoothstep(.35,.85,mn_)));alb*=1-.75*F.lamps;}
  if(cls==C_BULB){alb=vec3(.9,.86,.75);emi=vec3(5.5,3.8,1.9)*F.lamps*(P.y>60.?.22:1.);if((F.levels&16)!=0&&m.tex>=0){vec3 q_=lin(texture(TX(m.tex),UV).rgb);emi=mix(vec3(1.),vec3(1.,.80,.46),.6)*(.12+2.1*q_)*F.lamps;}/* in a room one stands close: the drawn lines of the shade stay */}
  if(fig)figureSurface(m,front,vd,dist,t,normalize(C.xyz*2-1),dux,duy,N,alb,emi,gloss);else if(cls==C_FIGURE&&(m.flags&384u)!=0){vec3 rt=normalize(cross(vec3(0,1,0),vd)),up=cross(vd,rt);vec2 u=vec2(dot(N,rt)*.5+.5,.5-dot(N,up)*.5);float k=textureLod(sampler2D(T[m.night],Cla),u,0).a,s=textureLod(sampler2D(T[m.night+1],Cla),u,0).a;float a=t.a;float left=(m.flags&256u)!=0?(a<.5?mix(k,s,2*a):mix(s,1.,2*a-1)):k;bool sp2=(m.flags&256u)!=0;if(!sp2)left=mix(left,1.,.5);float ink=1-(sp2?smoothstep(.06,.34,left):smoothstep(.54,.62,left));if(!sp2)ink*=.33;alb*=mix(clamp(.45+.65*left+(sp2?0.:.15),0.,1.),.03,ink);}
  if(cls==C_INK)emi=vec3(.55,.60,.70)*mix(1.,.45,F.night);
  if(m.emit>0){emi+=m.col*m.emit*mix(.12,1.,F.lamps);}
  if(dist<45&&(cls==C_ASPHALT||cls==C_SIDEWALK||cls==C_BRICK||cls==C_STONE||cls==C_ROOF)&&glass<.5&&pc.a.y!=2&&m.tex>=0){vec3 r1=cross(dpy,N),r2=cross(N,dpx);float dt=dot(dpx,r1);vec2 tx=vec2(textureSize(T[m.tex],0));float lod=max(.5*log2(max(dot(dux*tx,dux*tx),dot(duy*tx,duy*tx))),0.)+.5;float hh=lum(textureLod(TX(m.tex),UV,lod).rgb),hx=lum(textureLod(TX(m.tex),UV+dux,lod).rgb)-hh,hy=lum(textureLod(TX(m.tex),UV+duy,lod).rgb)-hh;vec3 g=sign(dt)*(hx*r1+hy*r2)/max(abs(dt),1e-9);float gl=length(g)*.028;g=normalize(g+1e-6)*min(gl,.42);N=normalize(N-g*(1-smoothstep(25.,45.,dist)));if(cls==C_ASPHALT||cls==C_SIDEWALK)gloss=.5*smoothstep(.10,.3,hh);}
  // asphalt: cooler and greyer than the pavement, drawn grain, patches of repair and cracks; white paint stays
  if(cls==C_ASPHALT&&pc.a.y!=2&&N.y>.7){float l0=lum(alb);float paint=smoothstep(.12,.20,l0);l0=mix(ROADTONE*pow(max(l0,.004)/ROADTONE,.30)*mix(.15,1.,smoothstep(.005,.016,l0)),l0,paint);/* all road pictures equally bright, no edge where two meet */vec3 g=vec3(.90,.97,1.06)*l0*.80;vec2 p=P.xz;float px=dist*F.pix/max(-vd.y,.08);
    float n1=vnoise(p*.11)+.5*vnoise(p*.37+3.);g*=mix(1.,.86+.10*smoothstep(.62,.68,n1)+.08*smoothstep(.95,1.,n1),1-smoothstep(.6,3.,px));
    vec2 c=floor(p/vec2(7.,9.)),q=p-c*vec2(7.,9.);vec2 h=h22(c+5.1);if(h21(c+2.2)<.13){vec2 o=vec2(1.2)+h*3.,e=vec2(.8,1.)+h.yx*vec2(1.2,2.2);float b=max(abs(q.x-o.x-1.)-e.x,abs(q.y-o.y-1.6)-e.y)+.16*(vnoise(p*2.3)-.5)+.05*(vnoise(p*9.)-.5);float w=max(.07,px);g*=mix(1.,.87,smoothstep(w,-w,b));g*=1-.32*step(.35,vnoise(p*1.7+5.))*(1-smoothstep(.0,w,abs(b)-.01))*(1-smoothstep(.05,.3,px));}
    vec2 k=p*.21+vec2(fbm(p*.9),fbm(p*.9+9.))*.9;float cr=abs(vnoise(k*1.7)-.5);float cw=.006+px*.25;g*=1-.55*(1-smoothstep(cw*.5,cw,cr))*step(.60,vnoise(p*.05+17.))*(1-smoothstep(.05,.25,px));
    {vec2 gp=mat2(.8,.6,-.6,.8)*p*34.;vec2 gi=floor(gp),gf=gp-gi;float sp_=9.;float id=0;for(int a=-1;a<2;a++)for(int b=-1;b<2;b++){vec2 o=h22(gi+vec2(a,b)+7.3);vec2 e=vec2(a,b)+o-gf;float rr=(.10+.20*o.y);float dd=length(e*vec2(1.,1.+.6*o.x))/rr;if(dd<sp_){sp_=dd;id=h21(gi+vec2(a,b)+3.1);}}float aa=max(px*34./.2,.15);float dot_=1-smoothstep(1-aa,1+aa,sp_);g*=1+dot_*(id>.62?.20:id<.40?-.22:0.)*(1-smoothstep(.006,.022,px));}/* drawn grain: small round stones, no squares */alb=mix(g,alb*vec3(.97,1.,1.03),paint);}
  if(cls==C_CAR)gloss=.8;if((m.flags&1024u)!=0)gA=t.a;if((m.flags&1024u)!=0)carSurface(m,(m.flags>>11)&31u,vd,dist,N,ao,alb,emi,gloss);if(cls==C_FIGURE)alb=mix(vec3(lum(alb)),alb,fig?.96:.86);if(cls==C_METAL)gloss=.35;
  oAlb=vec4(alb,float(cls)/255.);oNrm=enoct(N);oId=fig?wayId():Id;oEmi=vec4(emi,1);oExt=vec4(fig?1-gInk:ao,glass,gloss,fig?(gWet>.5?.6:.5):(m.flags&4u)!=0?1.:own_l?.8:0.);
  if(pc.a.y==2){float a=t.a*C.a;oAlb=vec4(alb*a,a);oEmi=vec4(emi*a,a);oExt=vec4(0);if((m.flags&512u)!=0){oAlb=vec4(0);oEmi=vec4(lin(t.rgb)*m.col*((m.flags&4194304u)!=0?C.rgb:vec3(1))*t.a*C.a*mix(.45,.60,F.lamps),0);oId=Id;}}
  if((m.flags&131072u)!=0){vec2 q=abs(UV);float d=m.aux==1?length(q):pow(pow(q.x,4.)+pow(q.y,4.),.25);gA=(m.aux==1?mix(m.room,.86,F.night):m.room)*(1-smoothstep(m.aux==1?.25:.62,1.,d))*(1-smoothstep(60.,110.,dist));alb=vec3(0);emi=vec3(0);} // drawn shade where a car or a person touches the ground
  if(pc.a.y==5){oAlb=vec4(alb*gA,gA);oEmi=vec4(emi,gA);}
}
