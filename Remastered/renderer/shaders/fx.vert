#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// light around costumes (fx.cpp): flames, soft light, sparks. a.xy: address of the corners, a.z picture of the flame drawings, a.w mirror picture
struct FxCorner { vec3 p; vec2 uv; uint col, core; float kind, more; };
layout(buffer_reference,scalar) readonly buffer FxBuf { FxCorner c[]; };
layout(location=0) out vec2 uv; layout(location=1) out vec4 col; layout(location=2) flat out vec4 core; layout(location=3) flat out int kind; layout(location=4) flat out float more; layout(location=5) out vec3 wp;
void main(){FxCorner c=FxBuf(packUint2x32(uvec2(pc.a.xy))).c[gl_VertexIndex];uv=c.uv;col=unpackUnorm4x8(c.col);core=unpackUnorm4x8(c.core);kind=int(c.kind+.5);more=c.more;wp=c.p;gl_Position=F.vp*vec4(c.p,1);}
