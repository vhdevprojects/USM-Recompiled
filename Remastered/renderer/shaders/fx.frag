#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location=0) in vec2 uv; layout(location=1) in vec4 col; layout(location=2) flat in vec4 core; layout(location=3) flat in int kind; layout(location=4) flat in float more; layout(location=5) in vec3 wp;
layout(location=0) out vec4 o; // light, and how much of what lies behind is covered
float seed(float a){return fract(sin(a*12.9898+more*78.233)*43758.5453);}
// how far inside a star with straight edges, below 0 outside. a: angle in turns, k: waist
float star(float r,float a,float points,float radius,float k){float at=fract(a)*points,i=floor(at),f=at-i;float h=3.14159265/points;float tip=radius*(.72+.45*seed(f<.5?i:mod(i+1,points)))*(mod(f<.5?i:i+1,2)>.5?.62:1.);float w=radius*k;float t=(f<.5?f:1-f)*2*h;return(tip*w*sin(h)/max(tip*sin(t)+w*sin(h-t),1e-4)-r)*.5;}
void main(){if(underSea(wp))discard;float mine=length(wp-F.cam);
 if(kind<2){ivec2 s=textureSize(T[F.gDepth],0);vec3 b=worldPos(gl_FragCoord.xy/vec2(s),texelFetch(T[F.gDepth],ivec2(gl_FragCoord.xy),0).r);float soft=length(b-F.cam)-mine;
  if(kind==1){float r=length(uv);float a=max(0.,1-r);o=vec4(lin(col.rgb)*col.a*a*a*1.6*smoothstep(0.,.10,soft),0);return;}
  vec4 t=texture(sampler2D(T[pc.a.z],Cla),uv);float a=t.a*col.a*smoothstep(0.,.025,soft);vec3 c=mix(lin(col.rgb),lin(core.rgb),t.r);o=vec4(c*mix(1.1,2.6,t.r)*mix(1.,1.5,F.night)/max(F.exposure,.2)*a,a);return;}
 // a spark as a pen drawing, as in the mod: a flash, a burst, streaks, embers
 float r=length(uv),a=atan(uv.y,uv.x)/6.2831853+1+seed(91.),px=max(length(fwidth(uv)),1e-4)*.7;vec4 is=vec4(kind==2,kind==3,kind==4,kind==5);float ink=max(.045,px*.8);vec3 yellow=vec3(1.,.78,.13),white=vec3(1.,.98,.86),orange=vec3(1.,.45,.08);
 float size=dot(is,vec4(.62,.92,.46,0)),points=is.y>0?10:8,body=size>0?star(r,a,points,size,.25):-1,inner=size>0?star(r,a,points,size*dot(is,vec4(.60,.84,.56,0)),.25):-1,heart=is.y>0?star(r,a,points,size*.48,.25):-1;
 vec2 q=uv;q.y+=is.z*.10*r+is.w*.24*r;float count=dot(is,vec4(4,9,10,7)),from=dot(is,vec4(.70,.95,.75,.72)),to=dot(is,vec4(1.,1.5,1.55,1.10));float turn=fract(atan(q.y,q.x)/6.2831853+1+seed(57.))*count,i=floor(turn);float ln=length(q),off=(turn-i-.3-.4*seed(i+20))/count*6.2831853*ln,st=from*(.85+.3*seed(i+40)),along=(ln-st)/((to-from)*(.6+seed(i+60))),thick=max(.052*(.8+.5*seed(i+80)),px*1.6)*(1-.6*clamp(along,0.,1.)),streak=min(thick-abs(off),min(ln-st,(1-along)*.4));
 float d=max(body,streak);float cover=clamp((d+ink)/px+.5,0.,1.);if(cover<=0)discard;vec3 c=vec3(.86,.26,.03);if(streak>0)c=streak>thick*.45?white:(is.w>0&&mod(i,2)>.5?orange:yellow);if(body>0)c=is.y>0?orange:yellow;if(inner>0)c=is.y>0?yellow:white;if(heart>0)c=white;
 o=vec4(lin(c)*2.2/max(F.exposure,.2)*cover,cover);}
