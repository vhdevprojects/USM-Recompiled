#version 450
layout(push_constant) uniform P { mat4 clip; vec4 place; vec4 sun; vec4 color; } p;
layout(location=0) in vec3 n; layout(location=1) in vec3 l; layout(location=0) out vec4 o; layout(location=1) out float z;  // z: only used by the way with a picture of our own
void main() {
    float light = 0.42 + 0.58 * max(dot(normalize(n), p.sun.xyz), 0.0);
    vec3 c = p.color.rgb * light;
    o = vec4(c * p.sun.w, 1);
    z = gl_FragCoord.z;
}
