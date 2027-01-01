// surfaces of the new cars. k: 0 paint, 1 chrome, 2 glass, 3 matt, 4 white lamp, 5 rim, 6 coloured lamp, 7 sign
vec3 drawnMirror(vec3 R){float y=R.y;vec3 up=mix(F.hor*1.05,F.zen*.9+F.hor*.12,smoothstep(.10,.14,y)*.55+smoothstep(.42,.47,y)*.45);vec3 dn=mix(F.ground*.55,F.shade*.30,smoothstep(-.30,-.26,y));return mix(dn,up,smoothstep(-.012,.012,y));}
// surfaces of the statue island. UV.x: shade, UV.y: depth of fold (flame: height). 13 copper, 15 stone, 17 flame, 18 leaves, 20 grass, 21 painted steel (with a value: windows)
// surfaces of the statue island. UV.x: shade, UV.y: depth of fold (flame: height). 13 copper, 15 stone, 17 flame, 18 leaves, 20 grass, 21 painted steel (with a value: windows)
bool islandSurface(Material m,uint k0,float dist,vec3 N,inout vec3 alb,inout vec3 emi,inout float gloss){if(k0!=13u&&k0!=15u&&k0!=17u&&k0!=18u&&k0!=20u&&k0!=21u)return false;
  float sh=mix(.42,1.,UV.x),near_=1.-smoothstep(45.,130.,dist),fine=1.-smoothstep(12.,45.,dist);vec3 c=m.col;gloss=.08;emi=vec3(0);vec3 al=normalize(vec3(N.z,0,-N.x)+1e-5);
  if(k0==13u){float run=.5*vnoise(vec2(P.x*1.5+P.z*.35,P.y*.10))+.5*vnoise(vec2(P.z*1.7-P.x*.3+9.,P.y*.12+5.));float cl=vnoise(P.xz*.16+P.y*.11);
    float dv=UV.y+(run-.5)*.34,dk=smoothstep(.34,.50,dv),dk2=smoothstep(.58,.76,dv),pale=smoothstep(.60,.64,run+(cl-.5)*.25)*(1.-dk)*step(-.55,N.y);
    alb=c*mix(.92,1.10,smoothstep(.42,.58,cl));alb=mix(alb,c*vec3(1.50,1.30,1.30)+.01,pale*.55);alb=mix(alb,c*vec3(.46,.58,.60),dk*.80);alb=mix(alb,c*vec3(.20,.30,.34),dk2*.80);
    float row=P.y/1.45,w=.007+fwidth(row)*.7,l=1.-smoothstep(w*.5,w*1.3,abs(fract(row)-.5)*-1.+.5);alb*=1.-.26*l*near_*(1.-dk2); // seams of the copper sheets
    alb*=sh;gloss=.16;float up=clamp(.62-.55*N.y,0.,1.);emi=alb*vec3(1.,.90,.66)*F.lamps*(.30+.95*up)*UV.x*mix(.7,1.,smoothstep(40.,75.,P.y));return true;}
  if(k0==15u){float h=max(m.emit,.3);bool flat_=abs(N.y)>.72;vec2 q=flat_?P.xz/(h*1.25):vec2(dot(P,al)/(h*2.1),P.y/h);float r=floor(q.y);q.x+=.5*mod(r,2.);vec2 id=vec2(floor(q.x),r);vec2 f=fract(q),e=min(f,1.-f)*(flat_?vec2(h*1.25):vec2(h*2.1,h));float d=min(e.x,e.y),px=max(fwidth(P.x)+fwidth(P.y)+fwidth(P.z),.002)*.6;
    float t=h21(id+17.3);alb=c*mix(.84,1.12,t)*mix(1.,.90,step(.8,h21(id+3.1)));float soil=vnoise(vec2(dot(P,al)*1.1,P.y*.16));if(!flat_)alb*=1.-.22*smoothstep(.62,.70,soil);
    float ln=1.-smoothstep(.013,.013+px,d);alb*=1.-.55*ln*near_;alb*=1.+.14*(1.-smoothstep(.04,.05+px,d))*(1.-ln)*fine;alb*=1.-.13*step(.80,vnoise(flat_?P.xz*7.:vec2(dot(P,al)*7.,P.y*4.)))*fine;
    alb*=sh;float up=flat_?.10:.42;emi=alb*vec3(1.,.80,.50)*F.lamps*up*UV.x*smoothstep(12.,20.,P.y);return true;}
  if(k0==17u){float y=UV.y,a=vnoise(vec2(P.x*1.1+P.z*.9,P.y*.55-F.time*1.6)),q=y-UV.x*.34*smoothstep(.0,.25,y)+(a-.5)*.16;vec3 k1=vec3(1.,.78,.20),k2=vec3(1.,.42,.035),k3=vec3(.88,.13,.015);float w=fwidth(q)+.004,s1=smoothstep(.16-w,.16+w,q),s2=smoothstep(.42-w,.42+w,q);vec3 g=mix(mix(k1,k2,s1),k3,s2);alb=g*.22;emi=g*mix(.72,1.7,F.night);gloss=0.;return true;}
  if(k0==18u){float t=N.y*.55+(vnoise(P.xz*1.7+P.y)-.5)*.7+UV.x*.5;alb=c*(UV.y>.5?mix(.80,1.75,smoothstep(.42,.50,t)):.50)*mix(vec3(1),vec3(1.25,1.08,.7),step(.72,h21(floor(P.xz*3.)+floor(P.y*3.)))*UV.y*.7)*sh;gloss=0.;return true;}
  if(k0==20u){float a=vnoise(P.xz*.23),b=vnoise(P.xz*vec2(2.6,2.2));alb=c*(.86+.26*smoothstep(.46,.52,a)+.20*smoothstep(.60,.66,b)*near_-.18*(1.-smoothstep(.24,.30,b))*near_);float s=h21(floor(P.xz*vec2(9.,3.5)));alb*=1.+.28*step(.90,s)*fine;gloss=0.;return true;}
  if(m.emit>0.){float sky=smoothstep(.45,.5,fract((dot(P,al)+P.y*.7)*.21+.1));alb=mix(vec3(.030,.055,.080),vec3(.075,.125,.165),sky);gloss=.5;float lit=step(.25,h21(floor(vec2(dot(P,al)*.45,P.y*.35))));emi=c*m.emit*F.lamps*mix(.25,1.,lit);return true;} // windows: dark glass by day, lit at night
  {float a=dot(P,al),run=vnoise(vec2(a*1.6,P.y*.22));alb=c;if(abs(N.y)<.7){float pl=min(abs(fract(a/3.2)-.5),abs(fract(P.y/1.5)-.5)*.47)*3.2;alb*=1.-.22*(1.-smoothstep(.012,.02+fwidth(a),pl))*near_;alb=mix(alb,alb*vec3(.62,.44,.34),.75*smoothstep(.80,.83,run)*step(fract(a*.37+.2),.62));}else alb*=mix(.9,1.05,vnoise(P.xz*1.2));alb*=sh;gloss=.22;emi=alb*vec3(1.,.8,.55)*F.lamps*.10;return true;}}
// lamps of a driven vehicle. role: 1 headlamp, 2 rear lamp, 3 rear lamp with indicator in its outer third, 4 indicator, 5 reversing lamp, 6 emergency light, 7 marker, 8 front lamp or its housing with indicator in the outer third
bool drivenLamp(Material m,uint k,vec3 B,vec3 R,float nv,inout vec3 alb,inout vec3 emi,inout float gloss){if(pc.a.z!=1||pc.b.y<.5||k==0u)return false;int c=m.tex>=0?int(C.a*255.+.5):int(UV.x+.5);if(c<2||c>17)return false;uint L=floatBitsToUint(pc.b.x);int role=c>>1;bool left=(c&1)==1,ind=pc.b.z>.5&&(L&(left?4u:8u))!=0u,outer=m.tex<0&&UV.y>.66;
  float on=(L&1u)!=0u?1.:0.,day=mix(1.,.8,F.night);vec3 A=vec3(1.,.36,.02),g=vec3(0),red=vec3(1.,.035,.015);vec3 mir=drawnMirror(R)*(.07+.40*pow(1-nv,3.));if(k==3u)mir=vec3(0);
  if(role==1)g=vec3(1.,.86,.58)*7.*on;
  else if(role==2)g=red*((L&2u)!=0u?5.:.75*on);
  else if(role==3)g=outer?(ind?A*4.5:red*.5*on):red*((L&2u)!=0u?5.:.75*on);
  else if(role==4)g=ind?A*4.5:A*.10*on;
  else if(role==5)g=vec3(1.,.97,.88)*((L&16u)!=0u?5.:0.);
  else if(role==6){float t=F.time*3.2+float((m.flags>>11&31u)>>3)*.5;float f=step(.5,fract(t))*step(.22,fract(t*3.));g=(L&32u)!=0u?B*7.*mix(.10,1.,f):vec3(0);}
  else if(role==7)g=B*2.2*on;
  else{if(outer){alb=mix(B,vec3(.55,.20,.02),.75);g=ind?A*4.5:vec3(0);}else{if(k==3u)return false;g=vec3(1.,.86,.58)*7.*on;}}
  if(!(role==8&&outer))alb=B*(role==1||role==5?.75:1.);emi=mir+g*day;gloss=0.;return true;}
void carSurface(Material m,uint k0,vec3 vd,float dist,vec3 N,float ao,inout vec3 alb,inout vec3 emi,inout float gloss){if(islandSurface(m,k0,dist,N,alb,emi,gloss))return;uint k=k0&7u,beacon=k0>>3u;
  vec3 B=m.tex>=0?alb*m.col:m.col; // refined game meshes bring their texture
  if(k0==12u){ // plating of large craft: drawn lines stronger, light from the water below, windows lit
    float l=dot(B,vec3(.33));B*=mix(.30,.62,smoothstep(.05,.24,l));alb=B;float dn=max(-N.y,0.);emi=B*(F.hor*.55+vec3(.02,.09,.13))*dn*(1.-.75*F.night)+B*F.zen*.10*(1.-abs(N.y))*(1.-F.night)+B*vec3(1.,.72,.36)*m.emit*mix(.55,1.6,F.lamps);gloss=.2;return;}
  if(k0==19u){ // engine jets: flat steps, white core, blue edge
    float s=dot(B,vec3(.33)),h=step(.22,s)*.5+step(.52,s)*.5;vec3 c=mix(vec3(.10,.38,.95),vec3(.80,.95,1.),h);gA=mix(.45,.85,h);alb=c*.5;emi=c*mix(.55,1.1,F.night);gloss=0;return;}
  if(k0==11u){gA*=.55;alb=B;emi=B*.10;gloss=0;return;} // rotor blur and jets, blended
  vec3 R=reflect(vd,N);float nv=max(dot(N,-vd),0.);alb=B;emi=k==0u?B*m.emit*F.lamps:vec3(0);if(drivenLamp(m,k,B,R,nv,alb,emi,gloss))return;
  if(k==0u){gloss=.45; // painted reflection: the street below, the sky above, a drawn edge between them
    vec3 al=normalize(vec3(N.z,0,-N.x)+1e-5);float a=dot(P,al),w=-.015+.010*sin(a*2.6+1.)+.004*sin(a*6.7);float near_=1-smoothstep(30.,70.,dist);float flat_=smoothstep(.45,.85,N.y);w=mix(w,-.015,flat_*.75);float e=max(fwidth(R.y),.004)*1.2+.085*flat_+.10*(1-flat_);/* soft on the sides: a hard edge follows the flat faces and looks dented */float up=smoothstep(w-e,w+e,R.y);
    float lowd=smoothstep(w*2.-.44-e*2.,w*2.-.44+e*2.,R.y);alb*=mix(1.,mix(mix(.26,.68,lowd),1.,up),near_);emi+=F.hor*alb*.12*near_*up*(1-smoothstep(w+.05,w+.05+e*2.,R.y))*(1-.6*F.night);emi+=mix(F.hor,F.zen,.5)*alb*.06*smoothstep(.55,.60,R.y)*near_;}
  else if(k==1u||k==5u){vec3 e=mix(drawnMirror(R),env(P,R),.35);float s=k==1u?.78:.42;emi=e*s*mix(.35,1.,ao)*(m.tex>=0?max(B*2.2,vec3(.30)):m.col)*1.5;alb=B*(k==1u?.12:.38);gloss=0;}
  else if(k==2u){float fr=pow(1-nv,3.2);vec3 e=mix(env(P,R),drawnMirror(R),.35);vec3 al=normalize(vec3(N.z,0,-N.x)+1e-5);float s=dot(P,al)*.9+P.y*1.1;float b=smoothstep(.50,.515,fract(s*1.15))*(1-smoothstep(.70,.715,fract(s*1.15)))+.6*smoothstep(.76,.775,fract(s*1.15))*(1-smoothstep(.81,.825,fract(s*1.15)));b*=1-F.lamps*.8;gA=clamp(.50+.45*fr,0.,.96);alb=m.tex>=0?B*.35:m.col;emi=e*(.16+.78*fr)+F.hor*b*.075;gloss=0;}
  else if(k==3u){emi=B*m.emit*F.lamps*mix(.45,1.,ao);gloss=0;}
  else if(k==4u){vec3 e=drawnMirror(R);emi=e*(.16+.5*pow(1-nv,3.))+B*m.emit*F.lamps;alb=B*.75;gloss=0;}
  else if(k==6u&&beacon>0u){float t=F.time*3.2+float(beacon)*.5;float on=step(.5,fract(t))*step(.22,fract(t*3.));emi=drawnMirror(R)*(.06+.35*pow(1-nv,3.))+B*m.emit*mix(.12,1.,on)*mix(.55,1.,F.night);gloss=0;}
  else if(k==6u){emi=drawnMirror(R)*(.05+.35*pow(1-nv,3.))+B*m.emit*mix(.10,1.,F.lamps);gloss=0;}
  else{emi=B*m.emit*mix(.12,1.,F.lamps);gloss=0;}
}
