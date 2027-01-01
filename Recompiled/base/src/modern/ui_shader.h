#pragma once

// Shaders of ui_canvas.cpp, compiled at start by d3dcompiler_47.dll. Shapes and letters are distance fields,
// so they are sharp at every resolution.
inline constexpr const char UI_HLSL[] = R"(
struct V { float4 p : POSITION; float4 a : TEXCOORD0; float4 b : TEXCOORD1; float4 c : COLOR0; float4 d : COLOR1; };
sampler2D S : register(s0);

V vs_main(V i) { return i; }

// q: position from the middle, h: half size, k: how far the upper edge is moved to the right
float slanted(float2 q, float2 h, float k)
{
    float2 e = float2(-k, h.y);
    if (q.y < 0) q = -q;
    float2 w = q - e;
    w.x -= clamp(w.x, -h.x, h.x);
    float2 d = float2(dot(w, w), -w.y);
    float s = q.x * e.y - q.y * e.x;
    if (s < 0) q = -q;
    float2 v = q - float2(h.x, 0);
    v -= e * clamp(dot(v, e) / dot(e, e), -1, 1);
    d = min(d, float2(dot(v, v), h.x * h.y - abs(s)));
    return sqrt(d.x) * (d.y > 0 ? -1 : 1);
}

float4 ps_shapes(V i) : COLOR0
{
    float4 t = tex2D(S, i.a.xy);
    float mode = i.b.z;
    float param = i.b.w;
    float4 col = i.c;

    if (mode > 3.5 && mode < 4.5) {        // text: param = pixels from the edge to a value of 1
        float d = (t.r * 2 - 1) * param;
        float inner = saturate(d + 0.5);
        float outer = (i.b.y > 0 ? saturate(d + i.b.y + 0.5) * i.d.a : 0);
        col.rgb = lerp(i.d.rgb, i.c.rgb, inner / max(max(inner, outer), 0.001));
        col.a = i.c.a * max(inner, outer);
    } else if (mode > 4.5 && mode < 5.5) { // symbol, colours multiplied by alpha
        col = float4(i.c.rgb * t.rgb / max(t.a, 0.004), i.c.a * t.a);
    } else if (mode > 6.5) {               // foreign picture
        col = i.c * t;
        if (param > 0) col.rgb = lerp(i.d.rgb, i.c.rgb, dot(t.rgb, float3(0.3, 0.5, 0.2)));  // two tones
    } else if (mode > 5.5) {               // disc or ring, param = part of the circle around the top
        float r = length(i.a.xy);
        float a = saturate(0.5 - (r - i.a.z));
        if (i.b.y > 0) a *= saturate(0.5 + (r - i.b.y));
        if (param > 0) a *= smoothstep(0, 0.03, param - abs(atan2(i.a.x, -i.a.y))) * (1 - 0.75 * r / i.a.z);
        col.a *= a;
    } else {
        float2 q = i.a.xy;
        float d = slanted(q, i.a.zw, i.b.x);
        float a = saturate(0.5 - d);
        if (i.b.y > 0) a *= saturate(0.5 + d + i.b.y);
        float along = (q.x + i.b.x * q.y / i.a.w) / (2 * i.a.z) + 0.5;
        float down = q.y / i.a.w * 0.5 + 0.5;
        if (mode > 2.5) {                  // tick marks
            float x = along * param;
            float n = round(x);
            a *= saturate(1.3 - abs(x - n) * 2 * i.a.z / param) * step(0.5, n) * step(n, param - 0.5);
        } else if (mode > 1.5) {           // part of a bar, negative = from the right
            float edge = param < 0 ? (along - 1 - param) : (param - along);
            a *= saturate(edge * 2 * i.a.z + 0.5);
            col.rgb *= 1 - 0.2 * step(0.7, down);
        } else if (mode > 0.5) {           // dots growing downwards, negative = to the right
            float size = abs(param);
            float grow = param < 0 ? along : down;
            float2 g = (q + i.a.zw) / size;
            g.x += 0.5 * fmod(abs(floor(g.y)), 2);
            float dot_a = saturate((0.55 * grow * grow - length(frac(g) - 0.5)) * size + 0.5);
            col = lerp(col, i.d, dot_a * i.d.a);
        }
        col.a *= a;
    }
    return col;
}

// District picture of the game (green) in the colours of the new map, cut to a circle
float4 ps_map(V i) : COLOR0
{
    float3 t = tex2D(S, i.a.xy).rgb;
    float l = max(t.r, max(t.g, t.b));
    float3 c = float3(24, 29, 44);
    c = lerp(c, float3(44, 80, 72), smoothstep(0.14, 0.24, l));
    c = lerp(c, float3(92, 108, 134), smoothstep(0.25, 0.35, l));
    c = lerp(c, float3(186, 199, 216), smoothstep(0.40, 0.60, l));
    c = lerp(c, float3(225, 232, 240), smoothstep(0.65, 1.0, l));
    c = lerp(c, i.d.rgb * 255, saturate((t.b - t.g) * 14 - 0.2));
    float a = saturate(0.5 - (length(i.a.zw) - i.b.x));
    return float4(c / 255, a * i.c.a);
}
)";
