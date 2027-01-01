#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// a.y 0: halo of a lamp, 1: cone of light, 2: rain, 3: splash on the ground
layout(location=0) out vec2 q; layout(location=1) out vec4 col; layout(location=2) flat out int kind; layout(location=3) out vec3 wp;
void main(){int k=pc.a.y;kind=k;int c=gl_VertexIndex%6;vec2 u=vec2[6](vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1))[c];q=u;vec3 p;col=vec4(0);
 if(k<2){Light l=F.lights.l[gl_InstanceIndex];vec3 v=l.p-F.cam;float d=length(v);if(l.kind!=0){gl_Position=vec4(0,0,-1,1);return;}v/=d;vec3 r=normalize(cross(vec3(0,1,0),v)),up=cross(v,r);
  bool in_=(F.levels&16)!=0&&l.range<12;if(k==0&&in_){gl_Position=vec4(0,0,-1,1);return;}if(k==0){float s=1.05+d*.006;p=l.p-v*.25+(r*u.x+up*u.y)*s;col=vec4(l.col,1);}
  else{float y=u.y*.5+.5;float w=in_?mix(.30,1.25,1-y):mix(.28,3.5,1-y);p=vec3(l.p.x,in_?mix(max(1.1,l.p.y-3.6),l.p.y-.9,y):mix(max(l.p.y-8.2,.05),l.p.y-.05,y),l.p.z)+normalize(vec3(r.x,0,r.z))*u.x*w;col=vec4(l.col,y);}
 }else if(k==4){float i=float(gl_InstanceIndex);float t=fract(F.time*.16+i/16.+h11(i)*.03);vec3 b=pc.b.xyz+vec3((h11(i*3.1)-.5)*.5+t*t*1.3+sin(t*5.+i)*.12,.1+t*3.4,(h11(i*5.7)-.5)*.5+t*.4);vec3 v=normalize(b-F.cam);vec3 r=normalize(cross(vec3(0,1,0),v)),up=cross(v,r);float s=.16+.62*t;p=b+(r*u.x+up*u.y)*s;col=vec4(t,h11(i*7.7),0,0);
 }else if(k==2){float i=float(gl_InstanceIndex);vec3 h=vec3(h11(i*1.13+.1),h11(i*2.37+.7),h11(i*3.71+.3));vec3 B=vec3(46,24,46)*(1+step(.6,h11(i+.9))*1.2);float sp=24+8*h11(i*.77);vec3 b=h*B+vec3(1.2,-sp,.6)*F.time;vec3 o=F.cam-B*.5;b=o+mod(b-o,B);vec3 dir=normalize(vec3(1.2,-sp,.6));vec3 v=normalize(b-F.cam);vec3 r=normalize(cross(dir,v));float d=length(b-F.cam);float w=max(.0045,d*F.pix*.45);p=b+r*u.x*w+dir*u.y*.42;float near=smoothstep(1.,3.,d);col=vec4(near*(.0045/w));}
 else{float i=float(gl_InstanceIndex);float T0=F.time*2.2+h11(i*1.9);float n=floor(T0);float ph=fract(T0);vec2 h=h22(vec2(i,n));vec2 B=vec2(40);vec2 o=F.cam.xz-B*.5;vec2 b=o+mod(h*B*3.-o,B);p=vec3(b.x,pc.b.x+.02,b.y)+vec3(u.x,0,u.y)*.16;q=u;col=vec4(1-ph,ph,0,0);}
 wp=p;gl_Position=F.vp*vec4(p,1);}
