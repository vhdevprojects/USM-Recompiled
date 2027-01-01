#version 450
// The city's corner: place, texture place, colour, second texture place (32 bytes). All numbers come from the constants the game has set for this very draw
layout(location=0) in vec3 pos; layout(location=1) in vec2 uv; layout(location=2) in vec4 col; layout(location=3) in vec2 uv2;
layout(push_constant) uniform P { vec4 row[4]; vec4 up; vec4 fade; vec4 color; vec4 tint; vec4 more; } p;  // fade.z: 0 building, 1 plain with the first colour of the corner for all three, 2 plain with all, 3 building with lamps, 4 two textures; plain: up.xy = shift of the texture
layout(location=0) out vec2 t; layout(location=1) out vec4 c; layout(location=2) out vec2 f; layout(location=3) out vec2 t2;
out gl_PerVertex { invariant vec4 gl_Position; };
void main() {
    vec4 q = vec4(pos, 1); const int kind = int(p.fade.z); const bool house = kind == 0 || kind == 3;
    // exactly the steps of DXVK for dp4 (x, then fma y, z, w): where two walls lie in one plane, the last bit decides which one is seen
    precise vec4 r; for (int i = 0; i < 4; ++i) { precise float s = pos.x * p.row[i].x; s = fma(pos.y, p.row[i].y, s); s = fma(pos.z, p.row[i].z, s); s = fma(1.0, p.row[i].w, s); r[i] = s; }
    gl_Position = r; t = house || kind == 4 ? uv : uv + p.up.xy; t2 = kind == 3 ? uv * p.more.xy : uv2;
    c = clamp(vec4((kind == 2 ? col.xyz : col.xxx) * p.color.xyz, house ? p.color.w : (kind == 4 ? col.x : col.w) * p.color.w), 0, 1);  // Direct3D limits colours of corners
    const float up = dot(q, p.up); f = vec2((up + p.fade.y) * p.fade.x, (up + p.more.w) * p.more.z);
}
