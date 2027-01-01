#version 450
layout(set=0, binding=0) uniform sampler2D s[4];  // as the stages of the game
layout(push_constant) uniform P { vec4 row[4]; vec4 up; vec4 fade; vec4 color; vec4 tint; vec4 more; } p;  // tint.w: smallest alpha of 255 that is drawn, below 0: all
layout(location=0) in vec2 t; layout(location=1) in vec4 c; layout(location=2) in vec2 f; layout(location=3) in vec2 t2; layout(location=0) out vec4 o; layout(location=1) out float z;  // z: only used by the way with a picture of our own
void main() {
    const int kind = int(p.fade.z); vec4 a = texture(s[0], t);
    if (kind == 0) { vec4 b = texture(s[2], vec2(f.x)); o = vec4(c.xyz * b.xyz * a.xyz, c.w * b.w); }
    else if (kind == 3) { vec4 b = texture(s[2], vec2(f.x)), l = texture(s[1], t2) * texture(s[3], vec2(f.y)); o = vec4(mix(l.xyz, c.xyz * b.xyz * a.xyz, a.w), c.w * b.w); }  // windows: the lit picture where the wall has a hole
    else if (kind == 4) { vec4 d = texture(s[1], t2); o = mix(a, d, d.w) * c; }
    else o = c * a;
    o.w *= p.tint.x;
    if (p.tint.w >= 0 && round(clamp(o.w, 0, 1) * 255) < p.tint.w) discard;
    o.xyz *= p.tint.xyz; if (p.fade.w > 0) o.xyz = vec3(p.fade.w, fract(p.fade.w * 57.31), fract(p.fade.w * 911.7));  // BLOCK_ID: one colour for each part
    z = gl_FragCoord.z;
}
