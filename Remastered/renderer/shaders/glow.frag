#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location=0) in vec2 q; layout(location=1) in vec4 col; layout(location=2) flat in int kind; layout(location=3) in vec3 wp;
layout(location=0) out vec4 o;
#define SAFE(x) max(min(x,vec4(20)),vec4(0))
void main(){if(underSea(wp))discard;float d=length(wp-F.cam);
 if(kind==0){float r=length(q);float an=atan(q.y,q.x);float ry=pow(abs(cos(an*3.+.5)),14.)*.8+pow(abs(cos(an*3.+1.35)),22.)*.5;float a=.42*exp(-r*r*14.)+.16*exp(-r*r*3.5)*(1-smoothstep(.8,1.,r))+.22*ry*(1-smoothstep(.15,.95,r));float p=halftone(q*1.,1./max(F.pix*1.,1e-6)*.0+1.,1.)*0;o=vec4(col.rgb*a*F.lamps*1.7*exp(-d*F.hazeD*.6),0);return;}
 if(kind==1){float e=1-smoothstep(.15,1.,abs(q.x));e*=e;float a=(.014+.055*smoothstep(.2,1.,col.a))*e*smoothstep(0.,.45,col.a);o=vec4(col.rgb*a*F.lamps*(1+F.wet*.35)*exp(-d*F.hazeD),0);return;}
 if(kind==4){float a=atan(q.y,q.x);float R=.72+.10*sin(a*3.+col.y*20.)+.07*sin(a*5.+col.y*50.);float r=length(q)/R;float m=1-smoothstep(.93,1.,r);float inner=1-smoothstep(.60,.66,length(q-vec2(-.18,.22))/R);float f=smoothstep(0.,.12,col.x)*(1-smoothstep(.45,1.,col.x));vec3 c=mix(F.shade*.30+F.hor*.10,F.hor*.30+F.sunCol*.05+vec3(.05),inner);o=vec4(c*m*f*.42,0);return;}
 if(kind==2){float a=(1-abs(q.y))*(1-abs(q.x)*.6)*col.a;vec3 c=mix(vec3(.55,.66,.80)*(.35+lum(F.hor)*1.1),vec3(.30,.36,.50),F.night);o=vec4(c*a*.55*F.rain,0);return;}
 float r=length(q);float ring=1-smoothstep(.05,.16,abs(r-(.25+.7*col.y)));o=vec4((F.hor*.4+vec3(.10,.12,.16))*ring*col.x*F.rain*.8,0);}
