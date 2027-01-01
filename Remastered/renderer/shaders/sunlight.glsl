// sunlight at a place: 1 lit, 0 in the shadow; from the four shadow pictures
float shadow(vec3 P,vec3 N,float dist){
  for(int i=0;i<4;i++){if(dist>F.cascS[i].y&&i<3)continue;vec3 q=P+N*F.cascS[i].x*1.6+F.sun*F.cascS[i].x*1.6;vec4 c=F.casc[i]*vec4(q,1);if(any(greaterThan(abs(c.xy),vec2(.995))))continue;vec2 uv=c.xy*.5+.5;float z=c.z;vec2 ts=1/vec2(textureSize(T[F.shTex[i]],0));float s=0;
    for(int k=0;k<4;k++)s+=texture(sampler2DShadow(T[F.shTex[i]],Sha),vec3(uv+ts*(vec2(k&1,k>>1)-.5)*1.1,z));return smoothstep(.30,.70,s*.25);}return 1;}
