#version 450
layout(push_constant) uniform P { mat4 clip; vec4 place; vec4 sun; vec4 color; } p;   // place: centre, half size. clip: rows of a row vector matrix = columns here
layout(location=0) out vec3 n; layout(location=1) out vec3 l;
void main() {
    const vec3 N[6] = vec3[6](vec3(1,0,0), vec3(-1,0,0), vec3(0,1,0), vec3(0,-1,0), vec3(0,0,1), vec3(0,0,-1));
    const vec2 Q[6] = vec2[6](vec2(-1,-1), vec2(1,-1), vec2(1,1), vec2(-1,-1), vec2(1,1), vec2(-1,1));
    n = N[gl_VertexIndex / 6];
    vec2 q = Q[gl_VertexIndex % 6];
    vec3 a = abs(n.y) > 0.5 ? vec3(1,0,0) : vec3(0,1,0), b = cross(n, a);
    l = n + a * q.x + b * q.y;
    gl_Position = p.clip * vec4(p.place.xyz + l * p.place.w, 1);
}
