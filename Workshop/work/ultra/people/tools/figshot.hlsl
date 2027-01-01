cbuffer V : register(b0) { row_major float4x4 vp; row_major float4x4 lightvp; float4 eyeR0, eyeR1, eyeR2; float4 opt; float4 px; float4 sec; float4 clothA; float4 matk; float4 plain; float4 lensA, lensB; }
// lensA: x height of the rim (m, + frame standing up), y depth of the lens below the rim (m), z curvature 0..1, w kind (0 flat 1 curved 2 mesh 3 mirror 4 glass 5 glow); lensB: x glow, y shutters closed 0..1, z on
// opt: x new look, y damage level, z outline width, w pass ; sec: x kind(0 plain 1 body 2 eye 3 mouth 4 part 5 face) y shade(0 soft 1 ink 2 mask) z base material(0 cloth 1 metal 2 symbiote 3 leather 4 skin) w has area
struct VI { float3 p:POSITION; float3 n:NORMAL; float2 uv:TEXCOORD0; float2 spot:TEXCOORD1; uint4 b:BLENDINDICES; float4 w:BLENDWEIGHT; float3 o:NORMAL1; float hem:TEXCOORD2; };
struct VO { float4 pos:SV_Position; float3 n:NORMAL; float2 uv:TEXCOORD0; float2 spot:TEXCOORD1; float3 place:TEXCOORD2; float4 sh:TEXCOORD3; float3 world:TEXCOORD4; float3 rn:TEXCOORD5; float2 jh:TEXCOORD6; float3 on:TEXCOORD7; };
StructuredBuffer<float4> bones : register(t0);
Texture2D tex:register(t1); Texture2D sphSoft:register(t2); Texture2D sphInk:register(t3); Texture2D area:register(t4);
Texture2D h1:register(t5); Texture2D h2:register(t6); Texture2D h3:register(t7); Texture2D growT:register(t8); Texture2D skinT:register(t9); Texture2D top2:register(t10); Texture2D top3:register(t11);
Texture2D shadow:register(t12); Texture2D webT:register(t13);
SamplerState an:register(s0); SamplerState cl:register(s1); SamplerComparisonState cmp:register(s2);
VO vs(VI v){ VO o; o.rn=v.n; o.jh=float2(1-max(max(v.w.x,v.w.y),max(v.w.z,v.w.w)),v.hem); if(opt.w==1) v.n=v.o; float4 q=float4(v.p,1); float3 p=0,n=0,m=0; [unroll]for(int k=0;k<4;k++){uint i=v.b[k]*3; m+=v.w[k]*float3(dot(v.o,bones[i].xyz),dot(v.o,bones[i+1].xyz),dot(v.o,bones[i+2].xyz)); p+=v.w[k]*float3(dot(q,bones[i]),dot(q,bones[i+1]),dot(q,bones[i+2])); n+=v.w[k]*float3(dot(v.n,bones[i].xyz),dot(v.n,bones[i+1].xyz),dot(v.n,bones[i+2].xyz));}
 n=normalize(n); if(opt.w==1) p+=n*opt.z; float4 W=float4(p,1);
 o.pos=opt.w==2?mul(W,lightvp):mul(W,vp); if(opt.w==1) o.pos.z+=0.0006; o.n=float3(dot(n,eyeR0.xyz),dot(n,eyeR1.xyz),dot(n,eyeR2.xyz)); o.on=float3(dot(m,eyeR0.xyz),dot(m,eyeR1.xyz),dot(m,eyeR2.xyz)); o.uv=v.uv;o.spot=v.spot;o.place=v.p;o.sh=mul(float4(p+n*0.004,1),lightvp);o.world=p;return o; }
float lum(float3 c){return dot(c,float3(.299,.587,.114));}
float S(float a,float b,float x){return smoothstep(a,b,x);}
// crisp sampling: pushes a blurred step of the picture back to an edge, never beyond the colours around it
float4 cubic(float2 uv,float2 sz){ float2 p=uv*sz-.5,f=frac(p),b=floor(p); float2 w0=(1-f)*(1-f)*(1-f)/6,w1=(4-6*f*f+3*f*f*f)/6,w3=f*f*f/6,w2=1-w0-w1-w3; float2 g0=w0+w1,g1=w2+w3,h0=(b-.5+w1/g0)/sz,h1=(b+1.5+w3/g1)/sz; return g0.y*(g0.x*tex.SampleLevel(an,float2(h0.x,h0.y),0)+g1.x*tex.SampleLevel(an,float2(h1.x,h0.y),0))+g1.y*(g0.x*tex.SampleLevel(an,float2(h0.x,h1.y),0)+g1.x*tex.SampleLevel(an,float2(h1.x,h1.y),0)); }
float4 crisp(float2 uv){ float2 sz; tex.GetDimensions(sz.x,sz.y); float4 c=tex.Sample(an,uv); float mag=saturate(1.5-max(length(ddx(uv)*sz),length(ddy(uv)*sz))); float2 g=1.5/sz; float4 m=cubic(uv,sz),a=cubic(uv+float2(g.x,0),sz),b=cubic(uv-float2(g.x,0),sz),d=cubic(uv+float2(0,g.y),sz),e=cubic(uv-float2(0,g.y),sz); float4 lo=min(m,min(min(a,b),min(d,e))),hi=max(m,max(max(a,b),max(d,e))); float4 k=(m-lo)/max(hi-lo,.02); float4 r=lo+(hi-lo)*lerp(k,k*k*(3-2*k),.9); return lerp(c,r,mag); }
struct PO{float4 c:SV_Target0;float4 g:SV_Target1;};
float hash1(float n){return frac(sin(n*12.9898)*43758.5453);}
float noise1(float x){float i=floor(x),k=x-i;k=k*k*(3-2*k);return lerp(hash1(i),hash1(i+1),k);}
// one family of pen strokes: a = across the strokes, b = along them (both in metres on the figure at rest)
float strokes(float a,float b,float gap,float len,float px){ float bend=(noise1(b/len*.7+3.1)-.5)*1.5; float k=a/gap+bend,i=floor(k),q=abs(frac(k)-.5)*2; float on=noise1(b/len+i*7.31); float w=.30*S(.52,.92,on); float e=clamp(px/gap*2,.02,.6); return w>.01?1-S(w-e,w+e,q):0; }
static float4 sc; // like sec, but the mask on the eye piece outside the rim counts as body
float shade_map(float3 n,out float3 spec,float a){ float2 u=float2(n.x*.5+.5,.5-n.y*.5); float4 s=sphSoft.Sample(cl,u),k=sphInk.Sample(cl,u); float4 m=sc.y>1.5?(a<.5?lerp(k,s,2*a):float4(s.rgb,lerp(s.a,1,2*a-1))):(sc.y>.5?k:s); spec=m.rgb; return m.a; }
// exact web line: distance to its edge in metres (plain.x = half width of the line, 0 = height picture)
float signD(float2 uv,float2 a,float2 b){return (webT.SampleGrad(an,uv,a,b).g-.5)*.012;}
static float2 webTx=0; // metres per texel, across and down the texture
bool4 and4(float4 m,float4 n){ return bool4(m.x<=0&&n.x<webTx.x*1.6,m.y<=0&&n.y<webTx.x*1.6,m.z<=0&&n.z<webTx.y*1.6,m.w<=0&&n.w<webTx.y*1.6); }
// lines are thinner than two texels: the lowest bit tells the side, so the distance is interpolated straight through the line
float webD(float2 uv,float2 a,float2 b){ float u=(webT.SampleGrad(an,uv,a,b).r-.5)*.012; if(webTx.x<=0||plain.x<=0) return u; float2 z; webT.GetDimensions(z.x,z.y); float l=max(length(a*z),length(b*z)); if(l>1.8) return u;
 float2 p=uv*z-.5,f=frac(p); int2 i=int2(floor(p)); float4 q=floor(float4(webT.Load(int3(i,0)).r,webT.Load(int3(i+int2(1,0),0)).r,webT.Load(int3(i+int2(0,1),0)).r,webT.Load(int3(i+int2(1,1),0)).r)*255+.5); float4 s=frac(q*.5)*4-1; float4 d=max(0,((q-frac(q*.5)*2+.5)/255-.5)*.012+plain.x)*s;
 float4 e=d.xzxy,g=d.ywzw; bool4 x=and4(e*g,abs(e)+abs(g)); float4 kn=floor(float4(webT.Load(int3(i,0)).g,webT.Load(int3(i+int2(1,0),0)).g,webT.Load(int3(i+int2(0,1),0)).g,webT.Load(int3(i+int2(1,1),0)).g)*255+.5); if(any(frac(kn*.5)>.25)||!any(x)) return lerp(lerp(abs(d.x),abs(d.y),f.x),lerp(abs(d.z),abs(d.w),f.x),f.y)-plain.x; float c=abs(lerp(lerp(d.x,d.y,f.x),lerp(d.z,d.w,f.x),f.y))-plain.x; return lerp(c,u,saturate((l-1.2)/.6)); }
float webH(float2 uv,float2 a,float2 b){ if(plain.x<=0) return webT.SampleGrad(an,uv,a,b).r; float p=1-saturate(-webD(uv,a,b)/plain.x); float s=1-saturate(-signD(uv,a,b)/.0016); return max(sqrt(saturate(1-p*p)),sqrt(saturate(1-s*s))*plain.y); }
// height of rim and lens around the eye
float2 eyeD(float2 uv,float2 a,float2 b){ return (webT.SampleGrad(an,uv,a,b).ba-.5)*.036; }
float eyeH(float2 uv,float2 a,float2 b){ float2 d=eyeD(uv,a,b); float mid=(d.x-d.y)*.5+1e-5; float rim=saturate(1-abs(d.y+mid)/max(mid,.0005)); rim=sqrt(saturate(1-(1-rim)*(1-rim))); float in_=S(.0006,-.0006,d.x); return lensA.x*rim*(d.y<.017)-lensA.y*in_+lensA.z*.0030*in_*(1-pow(1-saturate(-d.x/.006),2)); }
PO ps(VO v,bool front:SV_IsFrontFace){ PO o; float3 n=normalize(v.n); sc=sec; if(sec.x==2&&lensB.z>0&&plain.x>=0){ float rimD=(webT.Sample(an,v.uv).a-.5)*.036; if(rimD>.0002) sc.x=1; else {sc.y=0;sc.z=0;} }  if(opt.w==1){o.c=float4(.012,.012,.016,1);o.g=float4(0,0,0,0);return o;}
 float4 t=opt.x>.5?crisp(v.uv):tex.Sample(an,v.uv); if(sc.x==2&&t.a<.5&&plain.w>.5) discard; if(!(sc.y>1.5)) t.a=1; float al=t.a; float paint=0; float webC=0,webE=9,sig=0; float2 wux=ddx(v.uv),wuy=ddy(v.uv); if(plain.x>0){ float wp=max(length(ddx(v.place)),length(ddy(v.place)))*.8; { float2 z; webT.GetDimensions(z.x,z.y); float2 a=wux*z,b=wuy*z; float D=a.x*b.y-a.y*b.x; D=abs(D)<1e-9?1e-9:D; float3 X=ddx(v.place),Y=ddy(v.place); webTx=float2(length(X*b.y-Y*a.y),length(Y*a.x-X*b.x))/abs(D); } webE=webD(v.uv,wux,wuy); webC=saturate(.5-webE/max(wp,1e-6))*min(1,2*plain.x/max(wp,1e-6)); t.rgb=lerp(t.rgb,matk.rgb,webC); al=lerp(al,.5,webC); sig=S(.0002,-.0002,signD(v.uv,wux,wuy)); }
 float3 L=normalize(float3(-.45,.62,.64));
 // ---- battle damage at full strength, rebuilt from torn() of the game
 if(opt.y>.5&&(sc.x==1||(sc.x==2&&v.spot.x>=0))){ float3 d3=(float3(h1.Sample(an,v.spot).r,h2.Sample(an,v.spot).r,h3.Sample(an,v.spot).r)-.5)*.04; float4 gr=growT.Sample(an,v.spot); int lv=(int)(opt.y+.5); if(lv<3)d3.z=1;if(lv<2)d3.y=1; if(lv>=2)d3.x+=.04; if(lv>=3)d3.y+=.04; float d=min(d3.x,min(d3.y,d3.z)); float pw=max(length(ddx(v.place)),length(ddy(v.place)))*.8; float aa=clamp(fwidth(d)*.7,pw*.25,pw*1.5); float lw=max(.0014,pw*.95),in_=lw*(.55+.9*gr.a),out_=lw*(.35+.75*gr.a); bool head=v.place.y>.49;
  float4 a=top2.Sample(an,v.spot),b=top3.Sample(an,v.spot); float2 seen=float2(S(.35,.65,a.g)*(lv==2),S(.35,.65,b.g)*(lv==3)); float4 top=seen.y>=seen.x?b:a; float cover=max(seen.x,seen.y); int kind=(int)(top.r*5+.5);
  if(head&&lv==3){float un=-(d3.z+in_+.0012*gr.a); clip(cover>.5&&(kind<2||kind>4)?1:-un);}
  float3 cloth=tex.SampleBias(an,v.uv,4).rgb; float3 pc=0; float ink=1-S(out_-aa,out_+aa,d); pc=lerp(pc,.02,ink);paint=ink; float ins=1-S(-in_-aa,-in_+aa,d);
  if(ins>0){float mu=skinT.Sample(an,v.spot).r; float3 sk=lerp(float3(.44,.285,.235),float3(.645,.45,.355),S(.6,.9,mu)); sk=lerp(float3(.15,.066,.07),sk,S(.1,.42,mu)); pc=lerp(pc,sk,ins);paint=max(paint,ins);}
  float sh=1; if(cover>0){ if(kind==4){ if(d<0)pc=lerp(pc,float3(.285,.155,.15),cover*ins); else sh=lerp(1,.3,cover);} else { float3 c=kind==2?float3(.36,.175,.145):kind==3?lerp(t.rgb,float3(.5,.45,.4),.42):kind==5?.8:cloth*top.a; if(top.a<.12&&kind!=2&&kind!=3)c=.02; pc=lerp(pc,c,cover);paint=max(paint,cover);} }
  t.rgb=lerp(t.rgb*sh,pc,paint); }
 float3 spec; float left=shade_map(n,spec,al); left=lerp(left,1,paint);spec*=1-paint; float ndl=dot(n,L); float aa=fwidth(ndl)*.75+.006;
 if(opt.x>.5&&(sc.x==1||sc.x==4)&&sc.z!=2&&sc.z!=1&&paint<=0){ float3 sp2; float3 nc=normalize(lerp(n,normalize(v.on),lerp(sc.x==4?.95:.90,1,S(.10,.35,v.jh.x)))); left=shade_map(nc,sp2,al); }
 float graz=1-saturate(n.z);
 float key=.62*S(.06-aa,.06+aa,ndl)+.38*S(.45-aa,.45+aa,ndl);
 float3 full=1.28,dim=.68*float3(.82,.80,1.20); float3 c;
 float blue=saturate((t.b-max(t.r,t.g))*2),vio=blue*saturate((t.r-t.g)*4);
 float ink=1-S(.06,.34,left);
 if(opt.x<.5){ c=t.rgb*lerp(dim,full,key); c=lerp(c,lum(c)*float3(.70,1.18,2.70),(blue-vio)*.55)*(1-.55*vio); c*=saturate(.20+.88*left); c=lerp(c,t.rgb*full*float3(.03,.034,.03)+float3(.006,.006,.008),ink); c+=spec*lerp(1,S(.12,.3,lum(spec)),.7); float gw=fwidth(graz)+.02; c+=float3(1,.95,.84)*(.25+.75*t.rgb)*full*S(.64-gw,.64+gw,graz)*S(.05,.25,dot(n,normalize(L+float3(0,.7,0))))*.26*.5; }
 else {
  // ---- new look: own shadow, three steps of light, one material per place
  float3 sp=v.sh.xyz/v.sh.w; float2 su=float2(sp.x*.5+.5,.5-sp.y*.5); float sh=0; for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++)sh+=shadow.SampleCmpLevelZero(cmp,su+float2(i,j)*.0005,sp.z-.0012); sh=S(.35,.65,sh/9); if(sc.x==5) sh=1;
  float4 ar=sc.w>.5?(sc.x==4?area.Sample(an,v.uv):v.spot.x>=0?area.Sample(an,v.spot):0):0; if(sc.w>.5&&sc.x==1){float4 oa=area.Sample(an,v.uv); if(oa.a<.6) ar=float4(oa.r,0,0,1);} /* alpha .39 = own map of the hard places, on the uv of the body */ float aw=S(.45,.55,ar.r),smo=(sc.x==4)*S(.45,.55,ar.g); float metal=max(aw,sc.z==1)*(1-paint),sym=(sc.z==2)*(1-paint)*(sc.x!=2),lea=(sc.z==3)*(1-paint)*(1-metal);
  float half_=S(.45-aa,.45+aa,ndl)*sh; float lit=S(.02-aa,.02+aa,ndl)*sh, hi=S(.52-aa,.52+aa,ndl)*sh; float3 shadeC=lerp(float3(.44,.42,.66),float3(.50,.42,.56),saturate(t.r-t.b)); 
  float3 base=t.rgb; base=lerp(base,lum(base)*float3(.70,1.18,2.70),(blue-vio)*.55)*(1-.55*vio);
  c=base*lerp(shadeC*.88,lerp(.74,.97,half_),lit); c+=base*float3(.05,.06,.12)*saturate(n.y*.5+.5);
  float cloth=(1-metal)*(1-sym)*(sc.x==1||sc.x==4||sc.x==0)*(1-paint);
  if(cloth>0){
   float pw=max(length(ddx(v.place)),length(ddy(v.place))); float3 an_=abs(normalize(v.rn)); float3 dx=ddx(v.world),dy=ddy(v.world);
   // three clean tones; the drawn map of the costume gives a fourth, softer step in the light
   float ns=dot(normalize(lerp(n,normalize(v.on),lerp(.8,1,S(.10,.35,v.jh.x)))),L),as=fwidth(ns)*.75+.006; float mid=S(.40-as,.40+as,ns)*sh, top=S(.82-as,.82+as,ns)*sh; float map=S(.40,.46,left);
   float3 cool=lerp(float3(.36,.34,.62),float3(.46,.28,.44),saturate((t.r-t.b)*2)); 
   cool=lerp(cool,float3(.40,.44,.66),saturate(blue*1.5)); cool=lerp(cool,float3(.60,.63,.78),S(.55,.8,lum(base))); /* skin, bone, cream fur: warm shade */ cool=lerp(cool,float3(.67,.57,.60),S(.04,.14,base.r-base.b)*S(.30,.48,lum(base))*S(.56,.68,base.g/max(base.r,.01))); float dk=1-S(.14,.42,lum(base)); cool=lerp(cool,float3(.46,.47,.52),dk); float3 tone=lerp(cool,lerp(.70,1.0,mid*lerp(.55,1,map)).xxx,lit); tone+=.30*top*map*(1-.6*dk); tone*=lerp(1,saturate(.20+.88*left),.78*dk)*lerp(1,.80,dk*(1-saturate(clothA.x*2000))); 
   // drawn weave, still on the cloth, gone in the distance; not on the web lines
   float wv_=sc.x==0?0:1-smo; float web=plain.x>0?webC:clothA.x>0?webT.Sample(an,v.uv).r:0;
   float2 q=an_.x>an_.y&&an_.x>an_.z?v.place.zy:an_.y>an_.z?v.place.xz:v.place.xy; float g=sc.x==4?.0072:v.place.y>.49?.0036:.0044; float2 wv=abs(frac(float2(q.x+q.y,q.x-q.y)/g)-.5)*2; float we=clamp(pw/g*2.4,.05,1); float wl=max(S(.80-we,.80+we,wv.x),S(.80-we,.80+we,wv.y));
   float3 k=base*tone*(1-.17*(1-sig)*wv_*wl*S(g*.15,g*.05,pw)*lerp(.7,1,lit)*(1-S(.2,.6,web))*(1-S(.5,.65,lum(base))));
   // web lines standing up: height comes from the picture, light edge towards the lamp, dark edge and small shadow behind, shine for cords
   if(clothA.x>0){ float2 ux=ddx(v.uv),uy=ddy(v.uv); float2 wsz; webT.GetDimensions(wsz.x,wsz.y); float ks=max(1,1.3/max(max(length(ux*wsz),length(uy*wsz)),1e-5)); float3 ex=float3(dot(dx,eyeR0.xyz),dot(dx,eyeR1.xyz),dot(dx,eyeR2.xyz)),ey=float3(dot(dy,eyeR0.xyz),dot(dy,eyeR1.xyz),dot(dy,eyeR2.xyz)); float H=clothA.x;
     float hx=(webH(v.uv+ux*ks,ux,uy)-webH(v.uv-ux*ks,ux,uy))*.5*H/ks,hy=(webH(v.uv+uy*ks,ux,uy)-webH(v.uv-uy*ks,ux,uy))*.5*H/ks; float3 r1=cross(ey,n),r2=cross(n,ex); float det=dot(ex,r1); float3 nb=normalize(abs(det)*n-sign(det)*(hx*r1+hy*r2)+1e-12*n);
     float df=dot(nb,L)-ndl,cord=S(.0009,.0017,H),e=fwidth(df)*.4+.02; float on=S(.10,.45,web);
     float3 lc=base; if(plain.x>0) k*=1-cord*.80*S(.0013+pw,.0003,webE)*(1-webC);
     k+=S(.00060,.00022,pw)*S(.10-e,.16+e,df)*(lc*.55+.05)*lerp(.30,1,lit)*lerp(.55,1,cord); k*=1-S(.10-e,.16+e,-df)*lerp(.34,.55,cord);
     float2 to=(ux*L.x-uy*L.y)*(H*1.6/max(pw,1e-6)); float drop=saturate(webH(v.uv+to,ux,uy)-web*1.2); k*=1-lerp(.18,.50,cord)*S(.15,.55,drop)*lit;
     float gl=dot(nb,normalize(L+float3(0,0,1))),ge=fwidth(gl)*.5+.01; float near_=S(.00050,.00020,pw); k+=clothA.y*near_*on*S(.93-ge,.95+ge,gl)*sh*float3(.62,.64,.70); }
   if(clothA.z>0){ float3 ne=normalize(lerp(n,normalize(v.on),.6)); float bl=saturate((base.b-max(base.r,base.g))*4)*clothA.z; float s1=dot(ne,normalize(L+float3(0,0,1))),fs=fwidth(s1)+.006; float e2=ne.y*.5-ne.x*.7,f2=fwidth(e2)+.012; float hi=S(.90-fs,.90+fs,s1)*sh,lo=S(.36-f2,.36+f2,e2)*(1-S(.50-f2,.50+f2,e2)); k=lerp(k,k*float3(.74,.82,.90)+hi*float3(.20,.30,.36)+lo*float3(.06,.15,.21),bl); }
   // folds: where two bones share the cloth, stronger where the pose presses it together
   float joint=S(.10,.38,v.jh.x); float ar=length(cross(dx,dy))/max(length(cross(ddx(v.place),ddy(v.place))),1e-14); float press=S(1.02,.70,ar); bool arm=abs(v.place.x)>.21&&v.place.y>.15; float along=arm?v.place.x:v.place.y, round_=arm?atan2(v.place.y-.42,v.place.z)*.07:(v.place.y<-.12?atan2(v.place.x-sign(v.place.x)*.12,v.place.z)*.10:v.place.x+v.place.z*.5);
   bool off=abs(v.place.x)>.68||v.place.y>.49; float sa=along+round_*.35*sign(v.place.x),str=joint*(.45+.55*press)*(off?0:wv_)*(1-S(.2,.6,web)*.8); float st=strokes(sa,round_,.034,.085,pw)*str;
   if(sc.x==4&&v.place.y<-.02){ float an2=atan2(v.place.x,v.place.z); st=max(st,strokes(an2*.20,v.place.y,.055,.16,pw)*.9*S(-.02,-.16,v.place.y)); }
   k*=1-.62*st*lerp(.6,1,lit); float st2=strokes(sa-.0042,round_,.034,.085,pw)*str; k+=base*.20*saturate(st2-st)*lit;
   // hem of coats and hoods: bright cut edge, then a sewn line
   if(sc.x==4&&v.jh.y<.03){ float e=max(pw,.0004); k+=(base*.45+.05)*S(.0042+e,.0042-e,v.jh.y)*lerp(.4,1,lit); k*=1-.45*S(.0012+e,.0012,abs(v.jh.y-.0125))*step(.35,frac((v.place.x+v.place.y+v.place.z)/.011)); }
   // cool light from behind on the shadow side: lifts the body off the background, one clean band
   float rf=fwidth(graz)+.012; float rim=S(.68-rf,.68+rf,graz)*S(.05,.35,dot(n,normalize(float3(.85,.10,-.25)))); k+=rim*(base*float3(.42,.55,.80)+float3(.03,.04,.07));
   c=lerp(c,k,cloth); }
  // black places of the costume keep their drawn shadow, thinner and only where the light does not reach
  if(lensB.z>0&&sc.x==1&&paint<=0){ float2 d=eyeD(v.uv,wux,wuy); ink*=S(-.0002,.0004,d.y); } float inkN=ink*(1-metal)*(1-sym)*(sc.y>.5); if(cloth>0){ float rf=fwidth(graz)+.012; inkN*=1-.8*S(.68-rf,.68+rf,graz)*S(.05,.35,dot(n,normalize(float3(.85,.10,-.25)))); } c=lerp(c,base*float3(.030,.034,.034)+float3(.006,.006,.008),inkN);
  float3 R=reflect(float3(0,0,-1),n); 
  if(metal>0){ float e=n.y+.22*n.x; float fw=fwidth(e)+.010; float pwm=max(length(ddx(v.world)),1e-6); float bend=length(ddx(n))/pwm; float big=S(38,16,bend); float3 Hm=normalize(L+float3(0,0,1)); float hh=dot(n,Hm),fh=fwidth(hh)+.005; float glint=S(.965-fh,.965+fh,hh); float sky=S(-.12-fw,-.12+fw,e),band=S(.42-fw,.42+fw,e)*(1-S(.66-fw,.66+fw,e)),thin=S(.60-fw,.60+fw,e)*(1-S(.66-fw,.66+fw,e)),low=S(-.75-fw,-.75+fw,-abs(e+.48))*0+S(-.62-fw,-.62+fw,e)*(1-S(-.50-fw,-.50+fw,e)); float3 mt=max(base,.05); float3 m=mt*lerp(.60,.98,sky)*lerp(.76,1,sh); m+=mt*.62*band*big+(.10+mt*.25)*glint*sh; m*=1-.30*S(.62,.70,graz)*(1-big*.5); c=lerp(c,m,metal);}
  if(sym>0){ float3 b=base*lerp(lerp(float3(.50,.50,.50),lerp(float3(.62,.65,.76),float3(.70,.64,.60),S(.12,.35,max(base.r,max(base.g,base.b))-min(base.r,min(base.g,base.b)))),S(.35,.75,lum(base))),lerp(.95,1.12,S(.55,.8,lum(base))),lit)*lerp(1,.05,ink); float3 H=normalize(L+float3(0,0,1)); float s1=dot(n,H),f1=fwidth(s1)+.004; float3 q1=n-H*s1; float t1=S(.35,.95,dot(q1/max(length(q1),1e-4),normalize(float3(-.55,.80,.1)))); float w1=.011*t1; float wet=t1*(1-S(w1-f1,w1+f1,abs(s1-.962)))*sh*lerp(1,.35,lum(base)); float3 H2=normalize(float3(.75,.25,.45)+float3(0,0,1)); float s2=dot(n,H2),f2=fwidth(s2)+.004; float3 q2=n-H2*s2; float t2=S(.45,.95,dot(q2/max(length(q2),1e-4),normalize(float3(.85,.35,.1)))); float w2=.008*t2; float wet2=t2*(1-S(w2-f2,w2+f2,abs(s2-.965)))*.7*lerp(1,.3,lum(base)); float e=R.y,fw=fwidth(e)+.02; float streak=S(.62-fw,.62+fw,e)*(1-S(.80-fw,.80+fw,e))*S(.15,.45,graz); b+=wet*float3(.78,.84,.95)+wet2*float3(.24,.30,.46)+streak*float3(.10,.12,.21); b+=S(.70,.78,graz)*saturate(-n.x*.5+.6)*float3(.07,.09,.17); c=lerp(c,b,sym);}
  if(lea>0){ float3 H=normalize(L+float3(0,0,1)); float s1=dot(n,H),f1=fwidth(s1)+.006; c+=lea*S(.95-f1,.95+f1,s1)*sh*(.03+base*.30);}
  if(sc.x==2){ c=base*lerp(.86,1.06,lit)+S(.93,.94,dot(n,normalize(float3(-.35,.5,1))))*.12*S(.45,.7,lum(base)); }
  // ---- eyes: rim and lens as real relief, material of the lens, shutters
  if(lensB.z>0&&(sc.x==1||sc.x==2)&&paint<=0){ float2 d=eyeD(v.uv,wux,wuy); if(d.y<.016){ float3 dx=ddx(v.world),dy=ddy(v.world); float pw=max(length(dx),length(dy)); float2 wsz; webT.GetDimensions(wsz.x,wsz.y); float ks=max(1,1.3/max(max(length(wux*wsz),length(wuy*wsz)),1e-5));
    float hx=(eyeH(v.uv+wux*ks,wux,wuy)-eyeH(v.uv-wux*ks,wux,wuy))*.5/ks,hy=(eyeH(v.uv+wuy*ks,wux,wuy)-eyeH(v.uv-wuy*ks,wux,wuy))*.5/ks; float3 ex=float3(dot(dx,eyeR0.xyz),dot(dx,eyeR1.xyz),dot(dx,eyeR2.xyz)),ey=float3(dot(dy,eyeR0.xyz),dot(dy,eyeR1.xyz),dot(dy,eyeR2.xyz)),r1=cross(ey,n),r2=cross(n,ex); float det=dot(ex,r1); float3 m0=normalize(lerp(n,normalize(v.on),.8)); float3 m=normalize(m0-sign(det)*(hx*r1+hy*r2)/max(abs(det),1e-12)); if(m.z<.02)m.z=.02;
    float inL=saturate(.5-d.x/max(pw,1e-6)),inR=saturate(.5-d.y/max(pw,1e-6))*(1-inL); float3 H=normalize(L+float3(0,0,1)); float nh=dot(m,H),fh=fwidth(nh)*.6+.008,nl=dot(m,L),fl=fwidth(nl)*.6+.01;
    // rim: dark body, one bright edge towards the lamp when it stands up
    float stand=S(.0002,.0012,lensA.x); float3 rc=t.rgb*lerp(.75,1.05,S(.1-fl,.1+fl,nl))+stand*S(.80-fh,.80+fh,nh)*(.05+.30*t.rgb+float3(.12,.13,.15))*lerp(.4,1,sh); c=lerp(c,rc,inR);
    // lens
    int kind=(int)(lensA.w+.5); float3 b=t.rgb; float shade=lerp(.80,1.06,S(.18-fl,.18+fl,nl)); float3 lc=b*lerp(1,shade,kind==0?.35:1)*lerp(.80,1,sh);
    if(kind==1) lc+=S(.965-fh,.965+fh,nh)*.30*(1-b);
    if(kind==2){ float2 q=v.place.xy/.0030; float2 g=abs(frac(float2(q.x+q.y*.5,q.y*.87))-.5); float ho=S(.34,.24,length(g)); lc*=1-.42*ho*S(.0011,.0005,pw)-.12*S(.0005,.0011,pw); lc+=S(.93-fh,.93+fh,nh)*.10; }
    if(kind==3){ float e=m.y+.25*m.x,fe=fwidth(e)+.01; lc=b*lerp(.74,1.0,S(-.12-fe,-.12+fe,e)); lc+=b*.22*S(.34-fe,.34+fe,e)*(1-S(.50-fe,.50+fe,e))+S(.96-fh,.96+fh,nh)*.5; }
    if(kind==4){ float e=m.y+.3*m.x,fe=fwidth(e)+.01; lc=b*lerp(.45,.95,S(.0-fe,.0+fe,e))+S(.42-fe,.42+fe,e)*(1-S(.52-fe,.52+fe,e))*.22+S(.955-fh,.955+fh,nh)*.55; }
    // shadow of the rim on a sunk lens
    float dp=max(lensA.y,0)+max(lensA.x,0)*.5; if(dp>0){ float2 to=(wux*L.x-wuy*L.y)*(dp*1.9/max(pw,1e-6)); float s2=S(-.0004,.0006,eyeD(v.uv+to,wux,wuy).x); lc*=1-.55*s2; lc*=1-.35*S(-.0012,-.0002,d.x); }
    if(lensB.x>0||kind==5){ float gl=max(lensB.x,kind==5?.7:0); lc=lerp(lc,b*1.12+.10*S(-.001,-.005,d.x),saturate(gl)); }
    // shutters: plates that close from the rim, mostly from above and below
    if(lensB.y>0){ float close=lensB.y*.0056; float e2=d.x+close,aa2=max(pw*.7,1e-6); float lid=saturate(.5+e2/aa2); float seam_=1-S(.0002+pw*.5,.0002+pw*1.3,abs(e2)); float3 pl=float3(.055,.06,.07)+S(.80-fh,.80+fh,nh)*.10; pl*=1-.6*S(.35,.45,abs(frac(d.x/.0016)-.5))*S(.0009,.0004,pw); lc=lerp(lc,pl,lid); lc*=1-seam_*.8; }
    c=lerp(c,lc,inL); } }
 float gw=fwidth(graz)+.015; c+=(1-sym)*float3(1,.93,.80)*(.10+.75*t.rgb)*S(.70-gw,.70+gw,graz)*S(.10,.30,dot(n,normalize(L+float3(0,.7,-.4))))*.42; c=lerp(c,t.rgb*lerp(.62,1.18,lit),paint*.85);
 }
 o.c=float4(saturate(c),1); o.g=float4(n*.5+.5,1); return o; }
// ---- drawn lines and background
Texture2D colT:register(t0); Texture2D norT:register(t1); Texture2D<float> depT:register(t2);
struct QO{float4 p:SV_Position;float2 u:TEXCOORD0;}; QO vq(uint i:SV_VertexID){QO o;o.u=float2(i&1?2:0,i&2?2:0);o.p=float4(o.u*float2(2,-2)+float2(-1,1),0,1);return o;}
float4 pq(QO q):SV_Target{ int2 p=int2(q.p.xy)-int2(px.xy); float4 c=colT[p]; float3 bg=lerp(float3(.90,.885,.85),float3(.70,.70,.725),saturate(p.y/px.w)); if(c.a>0&&opt.x>.5){ int r=max(1,(int)(opt.z+.5)); float d=depT[p]; float3 n=norT[p].xyz*2-1; float e=0; int2 k[4]={int2(1,0),int2(-1,0),int2(0,1),int2(0,-1)}; [unroll]for(int i=0;i<4;i++){float d2=depT[p+k[i]*r]; float3 n2=norT[p+k[i]*r].xyz*2-1; float g=norT[p+k[i]*r].w; e=max(e,S(.0035,.006,(d2-d)-.004*(1-saturate(n.z)))*g); e=max(e,S(.75,1.05,1-dot(n,n2))*.8*g*norT[p].w);} c.rgb=lerp(c.rgb,float3(.012,.012,.016),e*.92);} return float4(lerp(bg,c.rgb,c.a),1); }
