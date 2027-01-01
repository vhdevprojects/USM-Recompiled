// People and cars that pass a window. The cubes around stand still for seconds and do not have them, so the ray meets drawn silhouettes in the real colours instead:
// calm, without grain, and also for what the camera itself does not see. F.near: 5 vec4 each, nearest first
//  0 place of the feet, height (cars: negative)   1 cos and sin of the heading, person: step, car: half length; car: half width   2 top or paint, skin r   3 trousers or lower part, skin g   4 hair or windows, skin b
float soft(float d,float e){return 1-smoothstep(-e,e,d);}
vec4 passing(vec3 p,vec3 r,float dist){if(F.nearN==0||dist>50.||F.quality==0)return vec4(0);vec4 best=vec4(0);float bt=32.;float hr=length(r.xz);if(hr<.05)return best;
 vec3 lit=F.shade*1.1+F.sunCol*.5+vec3(.34,.23,.12)*F.lamps;
 for(int i=0;i<F.nearN;i++){vec4 a=F.near.v[i*5],b=F.near.v[i*5+1];vec2 q=a.xz-p.xz;float along=dot(q,r.xz)/(hr*hr);float side=(q.x*r.z-q.y*r.x)/hr;
  if(a.w>0){if(along<.15||along>bt||abs(side)>.45)continue;float h=(p.y+r.y*along-a.y)/a.w;if(h<-.02||h>1.03)continue;float x=side/a.w*1.75,e=.026+.0018*(dist+along*hr); // one unit: a person of 1.75 m
    vec3 c2=F.near.v[i*5+2].rgb,c3=F.near.v[i*5+3].rgb,c4=F.near.v[i*5+4].rgb,sk=vec3(F.near.v[i*5+2].w,F.near.v[i*5+3].w,F.near.v[i*5+4].w);
    float view=abs(b.x*r.z-b.y*r.x)/hr;view=mix(1.,.62,1-clamp(view,0.,1.)); // narrower from the side
    float st=b.z*.10*(1-h/.5),sd=.085*view;float legs=min(abs(x-sd-st),abs(x+sd+st))-.072+.03*(1-h*2.);float body=abs(x)-(.17+.05*smoothstep(.52,.80,h)-.12*smoothstep(.79,.86,h))*view;float arm=abs(abs(x)-(.235*view+b.z*.03))-.042;float neck=abs(x)-.05;vec2 hd=vec2(x,(h-.925)*1.75);float head=length(hd*vec2(1.15,.92))-.105;
    float k=0;vec3 c=c2;if(h<.50){k=soft(legs,e);c=h<.045?vec3(.03):c3;}if(h>.46){float t=soft(body,e)*step(h,.86);if(t>k){k=t;c=c2;}}if(h>.44&&h<.81){float t=soft(arm,e);if(t>k){k=t;c=h<.50?sk:c2;}}if(h>.80&&h<.9){float t=soft(neck,e);if(t>k){k=t;c=sk;}}{float t=soft(head,e);if(t>k){k=t;c=hd.y>.02?c4:sk;}}
    if(k<=.01)continue;c*=lit*mix(.72,1.,smoothstep(-.12,.12,x));if(along<bt){best=vec4(mix(best.rgb,c,k),max(best.a,k));if(k>.5)bt=along;}}
  else{float H=-a.w,L=b.z,Wd=b.w;if(length(q)>30.)continue;vec2 f=vec2(b.y,b.x),s=vec2(f.y,-f.x);vec3 o=vec3(-dot(q,s),p.y-a.y,-dot(q,f)),d=vec3(dot(r.xz,s),r.y,dot(r.xz,f));d=mix(d,vec3(1e-4),lessThan(abs(d),vec3(1e-4)));
    // lower body, then the cabin
    for(int k=0;k<2;k++){bool bus=H>2.4;vec3 lo=k==0?vec3(-Wd,.22,-L):vec3(-Wd*.86,H*.55,-L*(bus?.98:.62)),hi=k==0?vec3(Wd,H*.60,L):vec3(Wd*.86,H,L*(bus?.98:.36));vec3 t0=(lo-o)/d,t1=(hi-o)/d,mn=min(t0,t1),mx=max(t0,t1);float n=max(mn.x,max(mn.y,mn.z)),x=min(mx.x,min(mx.y,mx.z));if(n>x||n<.15||n>=bt)continue;vec3 h=o+d*n;vec3 c=k==0?F.near.v[i*5+2].rgb*mix(.55,1.,smoothstep(.2,H*.55,h.y)):(h.y>H*.94||abs(fract(h.z*.8+.5)-.5)<.06)?F.near.v[i*5+2].rgb:F.near.v[i*5+4].rgb;
      if(k==0){float wz=min(abs(h.z-L*.62),abs(h.z+L*.62));if(length(vec2(wz,h.y-.33))<.36)c=vec3(.025);else if(h.y<.34)c*=.35;if(mn.z>mn.x&&mn.z>mn.y&&abs(abs(h.x)-Wd*.7)<Wd*.2&&abs(h.y-H*.42)<.11){c=h.z>0?vec3(1.):vec3(.75,.05,.03);if(F.lamps>.3)c*=3.;}}
      best=vec4(c*(k==0||h.y>H*.94?lit*1.1:lit),1);bt=n;}}}
 best.a*=1-smoothstep(36.,50.,dist);return best;}
vec3 envM(vec3 p,vec3 r,float dist){vec3 e=env(p,r);vec4 m=passing(p,r,dist);return mix(e,m.rgb,m.a);}
