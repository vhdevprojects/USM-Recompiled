#pragma once

// All passes of the picture style, the figures and the shadow maps, compiled at start with d3dcompiler_47.dll (part of Windows).
// mods\look\look.hlsl replaces this text if it exists and is reloaded when it changes.
inline constexpr char LOOK_HLSL[] = R"hlsl(
sampler2D s0 : register(s0);
sampler2D s1 : register(s1);
sampler2D s2 : register(s2);
sampler2D s3 : register(s3);
sampler2D s4 : register(s4);
sampler2D s5 : register(s5);
sampler2D s6 : register(s6);
sampler2D s7 : register(s7);
sampler2D s8 : register(s8);
sampler2D s9 : register(s9);

float4 g_size : register(c0);    // 1/width, 1/height, width, height of the source
float4 g_cam : register(c1);     // near, tan(fov/2) x, y, time
float4 g_row0 : register(c2);    // world axes in view space
float4 g_row1 : register(c3);
float4 g_row2 : register(c4);
float4 g_mode : register(c5);    // style 1 to 4, time of day 0 day 1 night 2 rain 3 sunset, zw: offset of the picture (look_temporal.cpp)
float4 g_amount : register(c6);  // ink, light, glow, haze
float4 g_dir : register(c7);     // blur direction
float4 g_more : register(c8);    // cel shading, shadows, dots, offset
float4 g_sun : register(c9);     // direction to the sun in view space, w: strength of the shadow maps
float4 g_map[9] : register(c10); // view position -> shadow map (u, v, depth), 3 rows each: near, far, figures
float4 g_texel : register(c19);  // width of a shadow map texel in metres: near, far, figures. w: texels per side
float4 g_old[6] : register(c20); // the near and far map before the last change
float4 g_fade : register(c26);   // how far the shown maps have replaced them: near, far
float4 g_time : register(c27);   // share of day, night, rain, sunset, together 1
float4 g_new : register(c28);    // soft light, lit windows and signs, light shafts, 1 = look_temporal.cpp smooths the edges and prints the dots
float4 g_wet : register(c29);    // how wet the ground is, how full the puddles are, strength of the reflections, seconds
float4 g_eye : register(c30);    // camera in the world, w: strength of Noir and Sixties
float4 g_box : register(c31);    // part of the picture with a camera of its own (small box of a cut scene): left, top, right, bottom

bool in_box(float2 uv) { return all(uv > g_box.xy) && all(uv < g_box.zw); }

void vs_main(float4 p : POSITION, float2 t : TEXCOORD0, out float4 op : POSITION, out float2 ot : TEXCOORD0)
{
    op = p;
    ot = t;
}

float luma(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }

// w = near / distance. It is linear in screen space on every plane.
float inv_depth(float2 uv) { return 1.0 - tex2Dlod(s0, float4(uv, 0, 0)).r; }

float3 view_pos(float2 uv, float w)
{
    float z = g_cam.x / max(w, 1e-7);
    return float3((uv.x * 2 - 1 - g_mode.z) * g_cam.y * z, (1 - uv.y * 2 - g_mode.w) * g_cam.z * z, z);
}

// Figures leave their smooth normal, their distance and the amount of light behind. Whatever is drawn over them
// later has another distance, so this also tells where a figure is really visible.
// Result: normal, amount of light (below 0: no figure)
// The same picture holds the smooth normals of some meshes of the city (add_smooth_mesh): w = 3, or 4 without light and shadow.
bool is_person(float w) { return w >= 0.5 && w < 2.5; }

float4 figure_at(float4 m, float z)
{
    if (!is_person(m.w) || abs(m.z - z) > 0.02 + 0.012 * z) return float4(0, 0, 0, -1);
    return float4(m.xy, -sqrt(saturate(1 - dot(m.xy, m.xy))), m.w - 1);
}

// Pass 1: normal in view space + distance
float4 ps_normal(float2 uv : TEXCOORD0) : COLOR
{
    float w = inv_depth(uv);
    if (w < 2e-6) return float4(0, 0, 0, 60000);
    float4 m = tex2Dlod(s1, float4(uv, 0, 0));
    float far_z = g_cam.x / w;
    if (m.w >= 0.5 && abs(m.z - far_z) <= 0.02 + 0.012 * far_z) return float4(m.xy, -sqrt(saturate(1 - dot(m.xy, m.xy))), far_z);
    float2 dx = float2(g_size.x, 0), dy = float2(0, g_size.y);
    float wl = inv_depth(uv - dx), wr = inv_depth(uv + dx), wu = inv_depth(uv - dy), wd = inv_depth(uv + dy);
    float3 p = view_pos(uv, w);
    float3 h = abs(wl - w) < abs(wr - w) ? p - view_pos(uv - dx, wl) : view_pos(uv + dx, wr) - p;
    float3 v = abs(wu - w) < abs(wd - w) ? view_pos(uv - dy, wu) - p : p - view_pos(uv + dy, wd);
    float3 n = normalize(cross(v, h));
    if (dot(n, p) > 0) n = -n;
    return float4(n, min(p.z, 60000));
}

float3 pos_from(float2 uv, float z)
{
    return float3((uv.x * 2 - 1 - g_mode.z) * g_cam.y * z, (1 - uv.y * 2 - g_mode.w) * g_cam.z * z, z);
}

// 0 bright, 1 dark: what the game shows counts, not only the time of day
float gloom_of(float3 air)
{
    float l = max(luma(air), 0.001);
    return dot(g_time, float4(smoothstep(0.14, 0.07, l), 1, smoothstep(0.42, 0.22, l), smoothstep(0.30, 0.16, l)));
}

float noise(float2 px) { return frac(52.9829189 * frac(dot(px, float2(0.06711056, 0.00583715)))); }

// Pass 2 (half size): x corner darkness, y short sun shadows
float4 ps_occlusion(float2 uv : TEXCOORD0) : COLOR
{
    float4 g = tex2Dlod(s0, float4(uv, 0, 0));
    if (g.w > 400) return 1;
    float3 p = pos_from(uv, g.w);
    float n0 = noise(uv * g_size.zw * 0.5);
    float radius = clamp(0.035 * g.w, 0.5, 2.5);
    float scale = 0.5 / (g_cam.z * g.w) * radius;
    float sum = 0;
    [loop] for (int i = 0; i < 14; ++i) {
        float r = (i + n0) / 14.0;
        float a = (i * 2.399963 + n0 * 6.2831853);
        float2 o = float2(cos(a) * g_size.x * g_size.w, sin(a)) * r * scale;
        float z = tex2Dlod(s0, float4(uv + o, 0, 0)).w;
        float3 d = pos_from(uv + o, z) - p;
        float l2 = dot(d, d);
        sum += max(0, dot(d, g.xyz) - 0.02 * radius) / (l2 + 0.02) * saturate(1 - l2 / (radius * radius * 2)) * radius;
    }
    float ao = saturate(1 - sum * 0.16);

    // Soft light: whole corners, passages and the foot of houses get less of the sky
    float open = 1;
    [branch] if (g_new.x > 0) {
        float wide = clamp(0.12 * g.w, 3, 9);
        float size = 0.5 / (g_cam.z * g.w) * wide;
        float all = 0;
        [loop] for (int k = 0; k < 14; ++k) {
            float r = (k + n0) / 14.0;
            float a = k * 2.399963 + n0 * 6.2831853 + 1.3;
            float2 o = float2(cos(a) * g_size.x * g_size.w, sin(a)) * r * size;
            float3 d = pos_from(uv + o, tex2Dlod(s0, float4(uv + o, 0, 0)).w) - p;
            float l2 = dot(d, d);
            all += max(0, dot(d, g.xyz) - 0.06 * wide) / (l2 + 0.05) * saturate(1 - l2 / (wide * wide * 2)) * wide;
        }
        open = saturate(1 - all * 0.10);
    }

    // Shadows inside the picture: only where the shadow maps do not reach
    float3 l = g_sun.xyz;
    float lit = 1;
    if (dot(g.xyz, l) > 0 && g_more.y > 0 && (g_sun.w < 0.999 || g.w > 150)) {
        float reach = clamp(g.w * 0.45, 3, 30);
        float3 start = p + g.xyz * (0.02 + g.w * 0.003);
        [loop] for (int j = 0; j < 28; ++j) {
            float t = (j + n0) / 28.0;
            float3 q = start + l * reach * t * t;
            if (q.z < 0.2) break;
            float2 s = float2(q.x / (q.z * g_cam.y) * 0.5 + 0.5, 0.5 - q.y / (q.z * g_cam.z) * 0.5);
            if (any(s < 0) || any(s > 1)) break;
            float z = tex2Dlod(s0, float4(s, 0, 0)).w;
            float gap = q.z - z;
            if (gap > 0.03 + g.w * 0.002 && gap < 0.45 + g.w * 0.05) {
                // fades out towards the edge of the picture and at the end of the ray instead of being cut off
                float2 e = min(s, 1 - s);
                lit = 1 - smoothstep(0, 0.08, min(e.x, e.y)) * smoothstep(1.0, 0.75, t);
                break;
            }
        }
    }
    return float4(ao, lit, open, 1);
}

// Share of light at a point of a shadow map: 6x6 texels, weighted without steps, then sharpened to a clean edge
float map_light(sampler2D map, float3 p)
{
    float size = g_texel.w;
    float2 t = p.xy * size - 0.5;  // a wide filter turns the steps of the texels into a drawn line
    float2 base = floor(t), f = t - base;
    float sum = 0;
    [loop] for (int y = 0; y < 6; ++y) {
        float wy = y == 0 ? 1 - f.y : y == 5 ? f.y : 1;
        [loop] for (int x = 0; x < 6; ++x) {
            float wx = x == 0 ? 1 - f.x : x == 5 ? f.x : 1;
            if (tex2Dlod(map, float4((base + float2(x - 2, y - 2) + 0.5) / size, 0, 0)).r >= p.z) sum += wx * wy;
        }
    }
    return smoothstep(0.38, 0.62, sum / 25);
}

float3 map_point(int i, float4 p) { return float3(dot(g_map[i], p), dot(g_map[i + 1], p), dot(g_map[i + 2], p)); }
float3 old_point(int i, float4 p) { return float3(dot(g_old[i], p), dot(g_old[i + 1], p), dot(g_old[i + 2], p)); }
float map_edge(float3 q) { float2 e = abs(q.xy * 2 - 1); return max(e.x, e.y); }

// Pass 2b: sun shadows. x light, y how far the maps are responsible. s0 depth, s1 normals, s2 near, s3 far, s4 figures,
// s5 and s6 near and far before the last change
float4 ps_shadow(float2 uv : TEXCOORD0) : COLOR
{
    float w = inv_depth(uv);
    if (w < 2e-6 || g_sun.w <= 0) return float4(1, 0, 0, 1);
    float3 p = view_pos(uv, w);
    float3 n = tex2Dlod(s1, float4(uv, 0, 0)).xyz;
    float ndl = dot(n, g_sun.xyz);
    if (ndl <= 0) return float4(1, g_sun.w, 0, 1);
    float away = 1.6 + 2.6 * sqrt(saturate(1 - ndl * ndl));
    float precise = p.z * 0.0004;

    float light = 1;
    float3 q = map_point(6, float4(p + n * (g_texel.z * away + precise), 1));
    float edge = map_edge(q);
    [branch] if (edge < 1) light = lerp(map_light(s4, q), 1, smoothstep(0.85, 0.98, edge));

    float cover = 1;
    q = map_point(0, float4(p + n * (g_texel.x * away + precise), 1));
    edge = map_edge(q);
    float use_far = smoothstep(0.88, 0.97, edge);
    [branch] if (use_far < 1) {
        float l = map_light(s2, q);
        [branch] if (g_fade.x < 1) {
            q = old_point(0, float4(p + n * (g_texel.x * away + precise), 1));
            [branch] if (map_edge(q) < 0.99) l = lerp(map_light(s5, q), l, g_fade.x);
        }
        light = min(light, lerp(l, 1, use_far));
    }
    [branch] if (use_far > 0) {
        q = map_point(3, float4(p + n * (g_texel.y * away + precise), 1));
        cover = 1 - smoothstep(0.88, 0.98, map_edge(q));
        [branch] if (cover > 0) {
            float l = map_light(s3, q);
            [branch] if (g_fade.y < 1) {
                q = old_point(3, float4(p + n * (g_texel.y * away + precise), 1));
                [branch] if (map_edge(q) < 0.99) l = lerp(map_light(s6, q), l, g_fade.y);
            }
            light = min(light, lerp(1, l, use_far * cover));
        }
    }
    return float4(light, cover * g_sun.w, 0, 1);
}

// Pass 3 (quarter size): what glows
float4 ps_bright(float2 uv : TEXCOORD0) : COLOR
{
    float3 c = 0;
    float2 o = g_size.xy;
    c += tex2D(s0, uv + o * float2(-1, -1)).rgb + tex2D(s0, uv + o * float2(1, -1)).rgb;
    c += tex2D(s0, uv + o * float2(-1, 1)).rgb + tex2D(s0, uv + o * float2(1, 1)).rgb;
    c *= 0.25;
    float m = max(c.r, max(c.g, c.b));
    float sat = m - min(c.r, min(c.g, c.b));
    float night = g_time.y + g_time.z;
    float k = lerp(smoothstep(0.90, 1.0, m) * 0.35, smoothstep(0.45, 0.85, m) * (0.35 + sat), night);
    float4 g = tex2Dlod(s1, float4(uv, 0, 0));
    float sky = g.w > 50000 ? 0.25 * (1 - night) : 1.0;
    // windows and signs: bright places on walls
    bool person = is_person(tex2Dlod(s3, float4(uv, 0, 0)).w);
    float wall = person ? 0 : smoothstep(0.6, 0.3, abs(dot(g.xyz, g_row1.xyz)));
    float dark = gloom_of(tex2Dlod(s2, float4(0.5, 0.5, 0, 0)).rgb);
    if (person) k *= 1 - 0.9 * dark;  // figures are lit, they do not shine
    k += dark * g_new.y * wall * smoothstep(0.34, 0.70, m) * (0.30 + 0.9 * sat);
    return float4(c * k * sky, 1);
}

float4 ps_blur(float2 uv : TEXCOORD0) : COLOR
{
    float3 c = tex2D(s0, uv).rgb * 0.1964826;
    float2 d = g_dir.xy;
    c += (tex2D(s0, uv + d * 1.411764).rgb + tex2D(s0, uv - d * 1.411764).rgb) * 0.2969069;
    c += (tex2D(s0, uv + d * 3.294117).rgb + tex2D(s0, uv - d * 3.294117).rgb) * 0.0944704;
    c += (tex2D(s0, uv + d * 5.176470).rgb + tex2D(s0, uv - d * 5.176470).rgb) * 0.0103813;
    return float4(c, 1);
}

// Is there a world behind this picture? Panels of the comic are flat pictures without depth, below the horizon of the
// camera there is nothing then. Only single holes are left open by the city. s0 normals, s1 figures, g_dir.x: 0 no world.
// Result: x for places without depth, y for places with depth
float4 ps_proof(float2 uv : TEXCOORD0) : COLOR
{
    float below = 0, solid = 0, all_solid = 0, count = 0;
    [loop] for (int y = 0; y < 12; ++y)
        [loop] for (int x = 0; x < 16; ++x) {
            float2 q = float2((x + 0.25 + 0.5 * (y % 2)) / 16, (y + 0.5) / 12);
            if (in_box(q) || is_person(tex2Dlod(s1, float4(q, 0, 0)).w)) continue;  // figures are no proof
            float there = tex2Dlod(s0, float4(q, 0, 0)).w < 50000;
            float low = dot(g_row1.xyz, normalize(pos_from(q, 1))) < -0.02;
            below += low;
            solid += low * there;
            all_solid += there;
            count += 1;
        }
    float k = below > 7 ? smoothstep(0.30, 0.55, solid / below) : smoothstep(0.02, 0.10, all_solid / max(count, 1));
    return float4(k * g_dir.x, g_dir.x, 0, 1);
}

// Mean colour of the sky and the far city in the picture of the game. s0 picture, s1 normals, s2 proof, g_dir.x: share of the
// new value, y: nothing is known yet
float4 ps_air(float2 uv : TEXCOORD0) : COLOR
{
    float4 sum = 0;
    [loop] for (int y = 0; y < 10; ++y)
        [loop] for (int x = 0; x < 20; ++x) {
            float2 q = float2((x + 0.5 + 0.5 * (y % 2)) / 20.5, (y + 0.5) / 10);
            float z = tex2Dlod(s1, float4(q, 0, 0)).w;
            float3 c = tex2Dlod(s0, float4(q, 0, 0)).rgb;
            // the sky counts most, lamps and lit windows hardly
            float k = smoothstep(200, 500, z) * (z > 1500 ? 6 : 1) / (0.25 + max(c.r, max(c.g, c.b)));
            sum += float4(c, 1) * k;
        }
    float known = saturate(sum.w / 20) * tex2Dlod(s2, float4(0.5, 0.5, 0, 0)).r;
    float3 mean = sum.rgb / max(sum.w, 0.001);
    if (g_dir.y > 0.5) return float4(lerp(0.6, mean, saturate(sum.w * 100)), 1);
    return float4(mean, g_dir.x * known);
}

// ---- Wet ground ----

float hash(float2 p)
{
    float3 q = frac(p.xyx * float3(0.1031, 0.1030, 0.0973));
    q += dot(q, q.yzx + 33.33);
    return frac((q.x + q.y) * q.z);
}

float spots(float2 p)
{
    float2 i = floor(p), f = p - i;
    f = f * f * (3 - 2 * f);
    return lerp(lerp(hash(i), hash(i + float2(1, 0)), f.x), lerp(hash(i + float2(0, 1)), hash(i + 1), f.x), f.y);
}

// Above 0: inside a puddle. They lie still in the world and grow while it rains.
float puddle(float2 at) { return spots(at * 0.17) * 0.68 + spots(at * 0.47 + 7.3) * 0.32 - lerp(0.90, 0.60, g_wet.y); }

float3 world_of(float3 p) { return g_eye.xyz + float3(dot(g_row0.xyz, p), dot(g_row1.xyz, p), dot(g_row2.xyz, p)); }

// Rings of the falling drops: slope of the water in x and z
float2 rings(float2 at, float rain)
{
    float2 slope = 0;
    [unroll] for (int i = 0; i < 2; ++i) {
        float2 p = at * (1.1 + 0.5 * i) + i * 17.7;
        float2 cell = floor(p);
        float turn = hash(cell + 3.1) + g_wet.w * 1.1;
        float2 d = p - cell - 0.3 - 0.4 * float2(hash(cell + floor(turn) * 1.7), hash(cell + floor(turn) * 2.9 + 9));
        float r = length(d), age = frac(turn);
        float wave = smoothstep(0.07, 0, abs(r - age * 0.45)) * (1 - age);
        slope += d / max(r, 0.01) * wave;
    }
    return slope * rain;
}

// Pass (half size): what the wet ground mirrors. s0 normals, s1 picture, s2 colour of the distance
float4 ps_mirror(float2 uv : TEXCOORD0) : COLOR
{
    float4 g = tex2Dlod(s0, float4(uv, 0, 0));
    float3 up = g_row1.xyz;
    if (g.w > 260 || dot(g.xyz, up) < 0.80 || in_box(uv)) return 0;
    float3 p = pos_from(uv, g.w);
    float3 at = world_of(p);
    float smooth_k = smoothstep(-0.02, 0.02, puddle(at.xz));
    float2 slope = rings(at.xz, g_time.z) * smooth_k * saturate(1.2 - g.w / 35) * 0.10;
    float3 ray = reflect(normalize(p), normalize(up + g_row0.xyz * slope.x + g_row2.xyz * slope.y));

    float reach = clamp(g.w * 3, 25, 160);
    float n0 = noise(uv * g_size.zw * 0.5);
    float before = 0;
    float2 s = uv;
    float found = 0, left = 0;
    [loop] for (int i = 0; i < 26; ++i) {
        float t = (i + 0.4 + 0.6 * n0) / 26;
        t = reach * t * t;
        float3 q = p + up * 0.03 + ray * t;
        if (q.z < 0.2) { left = 1; break; }
        s = float2(q.x / (q.z * g_cam.y) * 0.5 + 0.5, 0.5 - q.y / (q.z * g_cam.z) * 0.5);
        if (any(s < 0) || any(s > 1)) { left = 1; break; }
        float gap = q.z - tex2Dlod(s0, float4(s, 0, 0)).w;
        if (gap > 0 && gap < 0.4 + (t - before) * 1.5) {
            // halve the last step until the edge is exact
            float a = before, b = t;
            [loop] for (int k = 0; k < 5; ++k) {
                float mid = (a + b) * 0.5;
                q = p + up * 0.03 + ray * mid;
                s = float2(q.x / (q.z * g_cam.y) * 0.5 + 0.5, 0.5 - q.y / (q.z * g_cam.z) * 0.5);
                if (q.z > tex2Dlod(s0, float4(s, 0, 0)).w) b = mid; else a = mid;
            }
            found = 1;
            break;
        }
        before = t;
    }

    // nothing hit: the ray ends in the sky or behind the edge of the picture
    float3 air = tex2Dlod(s2, float4(0.5, 0.5, 0, 0)).rgb;
    if (found < 0.5 && left < 0.5) {
        float3 far_p = p + ray * 3000;
        float2 f = float2(far_p.x / (far_p.z * g_cam.y) * 0.5 + 0.5, 0.5 - far_p.y / (far_p.z * g_cam.z) * 0.5);
        // behind something that is seen from the front only: its edge is the best guess
        if (far_p.z > 1 && all(f > 0) && all(f < 1) && tex2Dlod(s0, float4(f, 0, 0)).w > 1200) { s = f; found = 1; }
    }
    s = saturate(s);
    float2 e = min(s, 1 - s);
    float known = found * smoothstep(0, 0.12, min(e.x, e.y));

    // wet asphalt draws lights out into long strokes, water shows them clearly
    float3 c = 0;
    float wide = max((1 - smooth_k) * 0.035, 0.03 * (1 - known));
    [loop] for (int j = -2; j <= 2; ++j) c += tex2Dlod(s1, float4(s + float2(0, (j + n0 - 0.5) * wide), 0, 0)).rgb;
    c /= 5;
    // outside the picture: goes on like its edge, a little darker and with the colour of the air
    return float4(lerp(lerp(c, air, 0.30) * 0.85, c, known), 1);
}

// Pass: the ground of the game made wet, everything after it takes this for the picture of the game.
// s0 picture, s1 normals, s2 reflections (half size), s3 figures
float4 ps_wet(float2 uv : TEXCOORD0) : COLOR
{
    float3 c = tex2Dlod(s0, float4(uv, 0, 0)).rgb;
    float4 g = tex2Dlod(s1, float4(uv, 0, 0));
    float flat_k = smoothstep(0.86, 0.95, dot(g.xyz, g_row1.xyz)) * smoothstep(240, 120, g.w);
    if (flat_k <= 0 || in_box(uv) || figure_at(tex2Dlod(s3, float4(uv, 0, 0)), g.w).w >= 0) return float4(c, 1);
    float3 p = pos_from(uv, g.w);
    float3 at = world_of(p);
    float lawn = smoothstep(0.015, 0.06, c.g - max(c.r, c.b));  // grass drinks most of it
    float deep = puddle(at.xz) - 0.05 * lawn;
    // distance to the edge in metres
    float2 fall = float2(puddle(at.xz + float2(0.1, 0)) - puddle(at.xz - float2(0.1, 0)),
                         puddle(at.xz + float2(0, 0.1)) - puddle(at.xz - float2(0, 0.1))) * 5;
    deep /= max(length(fall), 0.04);
    float soft = 0.01 + g.w * 0.0012;
    float water = smoothstep(-soft, soft, deep) * (g_wet.y > 0);
    float graze = pow(1 - saturate(-dot(normalize(p), g_row1.xyz)), 3);
    float mirror = lerp(lerp(0.05, 0.55, graze) * (1 - 0.8 * lawn), lerp(0.38, 0.92, graze), water) * g_wet.z;

    // smooth between the pixels of the half size pass, but take nothing from walls and figures
    float4 r = 0;
    [loop] for (int i = 0; i < 4; ++i) {
        float2 q = uv + g_size.xy * float2(i % 2 ? 1 : -1, i > 1 ? 1 : -1);
        r += tex2Dlod(s2, float4(q, 0, 0));
    }
    float3 seen = r.rgb / max(r.a, 0.001);
    if (r.a < 0.5) mirror = 0;
    // drawn, not photographed: few tones
    float l = luma(seen);
    float tones = 7;
    float step_l = (floor(l * tones) + smoothstep(0.35, 0.65, frac(l * tones))) / tones;
    seen *= lerp(1, (step_l + 0.02) / (l + 0.02), 0.65 * water);

    float wet = g_wet.x * flat_k;
    float3 ground = c * lerp(1, lerp(0.74, 0.50, water), wet);
    ground = lerp(luma(ground), ground, 1 + 0.25 * wet);
    float3 o = lerp(ground, seen * float3(0.94, 0.97, 1.04), saturate(mirror * wet));
    // edge of the water: a dark line with a light one inside
    float line_w = 0.028 + g.w * 0.0016;
    float near_k = saturate(1.4 - g.w / 60) * wet * (g_wet.y > 0.05) * g_wet.z;
    o *= 1 - 0.45 * near_k * smoothstep(line_w, 0, abs(deep + line_w));
    o += (0.05 + 0.22 * l) * near_k * smoothstep(line_w, 0, abs(deep - line_w));
    return float4(saturate(o), 1);
}

// ---- Light shafts between the houses ----

// Pass (quarter size): share of the way to the surface that lies in the sun. s0 normals, s1 near, s2 far shadow map
float4 ps_beams(float2 uv : TEXCOORD0) : COLOR
{
    float z = tex2Dlod(s0, float4(uv, 0, 0)).w;
    float3 dir = pos_from(uv, 1);
    float end = min(z, 140);
    float n0 = noise(uv * g_size.zw * 0.25);
    float sum = 0, all = 0;
    [loop] for (int i = 0; i < 22; ++i) {
        float t = (i + n0) / 22;
        float4 p = float4(dir * end * t, 1);
        float lit = 1;
        float3 q = map_point(0, p);
        if (map_edge(q) < 0.96) lit = tex2Dlod(s1, float4(q.xy, 0, 0)).r >= q.z;
        else {
            q = map_point(3, p);
            if (map_edge(q) < 0.96) lit = tex2Dlod(s2, float4(q.xy, 0, 0)).r >= q.z;
        }
        float k = exp(-end * t / 110);
        sum += lit * k;
        all += k;
    }
    return float4(pow(sum / all, 1.2) * (1 - exp(-end / 45)), min(z, 60000), 0, 1);
}

// Soft without running over the edges of houses and figures. s0 light shafts
float4 ps_beam_blur(float2 uv : TEXCOORD0) : COLOR
{
    float2 mid = tex2Dlod(s0, float4(uv, 0, 0)).xy;
    float sum = 0, all = 0;
    [loop] for (int i = -4; i <= 4; ++i) {
        float2 v = tex2Dlod(s0, float4(uv + g_dir.xy * i, 0, 0)).xy;
        float k = exp(-i * i * 0.10) / (0.05 + abs(v.y - mid.y) / min(mid.y, 400));
        sum += v.x * k;
        all += k;
    }
    return float4(sum / all, mid.y, 0, 1);
}

// Pass 4: everything together. s0 picture, s1 normals, s2 occlusion, s3 near glow, s4 wide glow, s5 figures, s6 shadows,
// s7 colour of the distance, s8 light of the lamps far around them, s9 proof of a real world
// Noir: four greys with a soft edge, as the new renderer lays them (styles.glsl). Red of the figures stays a little.
float3 noir_wash(float3 c, bool person, bool sky, float z, float gloom)
{
    const float3 paper = float3(1.0, 0.985, 0.955);
    float l = luma(c);
    if (sky) return (lerp(0.78, 0.07, gloom) + 0.20 * (smoothstep(0.35, 0.80, l) - 0.5) * (1 - 0.6 * gloom)) * paper;
    float t = person ? lerp(0.06, 1.0, smoothstep(0.02, 0.62, l)) : lerp(l * 1.25, (l - 0.05) * 1.45, gloom);
    float4 edge = float4(0.16, 0.36, 0.56, 0.76);
    float v = 0.035 + dot(smoothstep(edge - 0.05, edge + 0.05, t), float4(0.17, 0.22, 0.25, 0.25));
    v = lerp(v, lerp(0.80, 0.15, gloom), (1 - exp(-max(z - 25, 0) / 230)) * 0.85 * (person || (l > 0.55 && gloom > 0.5) ? 0.3 : 1));
    float red = person ? smoothstep(0.12, 0.26, c.r - max(c.g, c.b)) * smoothstep(0.50, 0.30, c.g) : 0;
    return lerp(v.xxx, float3(0.70, 0.10, 0.09) * lerp(0.35, 1.05, smoothstep(0.05, 0.60, v)), red * 0.8) * paper;
}

// Sixties: few printing inks on cream paper. The brightness goes in steps, the hue stays
float3 sixties(float3 c, bool person, bool sky, float gloom)
{
    const float3 paper = float3(0.985, 0.955, 0.875);
    if (sky) return lerp(lerp(float3(0.38, 0.74, 0.93), 1, smoothstep(0.12, 0.05, c.b - c.r)), float3(0.10, 0.13, 0.40) + 0.5 * c, gloom) * paper;
    c = saturate(lerp(luma(c).xxx, c, 1.45) * 1.10);
    float top = max(max(c.r, c.g), max(c.b, 0.02));
    float s = top * 4, f = frac(s);
    float step4 = (floor(s) + smoothstep(0.35, 0.65, f)) / 4;
    return lerp(c, c * clamp(step4 + 0.06, 0.12, 1) / top, person ? 0.65 : 0.85) * paper;
}

float4 ps_compose(float2 uv : TEXCOORD0) : COLOR
{
    float2 px = g_size.xy;
    float4 g = tex2Dlod(s1, float4(uv, 0, 0));
    bool sky = g.w > 50000;
    bool verse = g_mode.x > 1.5 && g_mode.x < 2.5;
    float3 air = tex2Dlod(s7, float4(0.5, 0.5, 0, 0)).rgb;
    float air_l = max(luma(air), 0.001);
    float gloom = gloom_of(air);
    float up = dot(g.xyz, g_row1.xyz);

    float4 mask = tex2Dlod(s5, float4(uv, 0, 0));
    float4 figure = figure_at(mask, g.w);
    bool person = figure.w >= 0;
    bool smooth_mesh = mask.w > 2.5 && abs(mask.z - g.w) <= 0.02 + 0.012 * g.w;
    bool spark = mask.w > 4.5;  // sparks of broken armour: light of their own, without any line
    bool plain = spark || (smooth_mesh && mask.w > 3.5);  // the flame of the statue

    float3 c = tex2D(s0, uv).rgb;
    if (verse && !person) {
        // misprinted colours towards the edge and in the distance
        float2 e = uv - 0.5;
        float2 o = e * dot(e, e) * 0.010 + float2(px.x, 0) * (sky ? 0 : 1.6 * saturate((g.w - 25) / 120));
        o *= g_more.w;
        // figures stay clean and do not leave a coloured edge on their surroundings either
        if (!is_person(tex2Dlod(s5, float4(uv + o, 0, 0)).w)) c.r = tex2D(s0, uv + o).r;
        if (!is_person(tex2Dlod(s5, float4(uv - o, 0, 0)).w)) c.b = tex2D(s0, uv - o).b;
    }

    if (person) {
        // the game lights the figures very brightly in the dark: bring that down without changing the colour
        float m = max(c.r, max(c.g, c.b));
        c *= lerp(1, min(1, (0.27 + 0.46 * m) / max(m, 0.01)) * 0.92, gloom);
    } else if (!sky) {
        // walls are almost black at night: deep blue, just enough to see bricks and windows
        // (the game leaves only a little blue, 0 to 13 of 255)
        float m = max(c.r, max(c.g, c.b));
        float3 lift = float3(0.013, 0.011, 0.024) * (1 + 0.6 * abs(g.x)) + float3(0.046, 0.040, 0.074) * pow(saturate(m * 16), 0.8);
        c += gloom * lift * smoothstep(0.16, 0.05, m) * smoothstep(0.9, 0.5, up);
    }
    float3 raw = c;
    float shade = 0;
    if (!sky) {
        // smooth the half size pass without crossing edges
        float2 map = tex2Dlod(s6, float4(uv, 0, 0)).xy;
        float3 occ = 0;
        float total = 0;
        float reach = map.y > 0.99 ? 1 : 2;  // the shadows of the half size pass need more smoothing
        [loop] for (int y = -2; y <= 2; ++y)
            [loop] for (int x = -2; x <= 2; ++x) {
                if (abs(x) > reach || abs(y) > reach) continue;
                float2 q = uv + float2(x, y) * px * 2.5;
                float k = 1.0 / (0.02 + abs(tex2Dlod(s1, float4(q, 0, 0)).w - g.w) / g.w * 8);
                occ += tex2Dlod(s2, float4(q, 0, 0)).xyz * k;
                total += k;
            }
        occ /= total;

        float cast = lerp(smoothstep(0.40, 0.60, occ.y), map.x, map.y);
        // rain has no sharp sun
        cast = lerp(1, cast, saturate(g_more.y * (1 - 0.55 * g_time.z)));
        float ndl = dot(g.xyz, g_sun.xyz);
        // Round shapes: the shadow begins before the first of their flat triangles turns away from the sun
        float lit = (person ? figure.w : smooth_mesh ? smoothstep(0.06, 0.26, ndl) : smoothstep(-0.02, 0.10, ndl)) * cast;
        if (plain) {
            lit = 1;
            occ = 1;
        }
        float day = g_time.x + g_time.y;
        float3 dark = float3(0.78, 0.84, 1.08) * day + float3(0.90, 0.94, 1.06) * g_time.z + float3(0.78, 0.70, 1.02) * g_time.w;
        float3 bright = float3(1.42, 1.34, 1.18) * day + float3(1.14, 1.15, 1.18) * g_time.z + float3(1.48, 1.22, 0.94) * g_time.w;
        dark = lerp(dark, float3(0.92, 0.90, 1.16), gloom);
        bright = lerp(bright, float3(1.16, 1.18, 1.32), gloom);
        float ao = lerp(1, occ.x, person ? 0.60 : 0.85);
        // figures bring their own light steps along, a shadow on them has to take the light away again
        if (person) {
            bright = lerp(1, bright, 0.75);
            dark = lerp(1, dark, 0.60);
            // black costumes must not turn blue at night
            bright = lerp(bright, 1, 0.8 * gloom);
            dark = lerp(dark, luma(dark), 0.7 * gloom);
        }
        float3 light = lerp(dark, bright, lit);
        if (person) light *= lerp(1, float3(0.62, 0.60, 0.84), figure.w * (1 - cast));
        light *= lerp(float3(0.50, 0.48, 0.70), 1, ao);
        // soft light: cool from the sky, warm from the ground, little of both in corners
        float3 around = lerp(float3(1.10, 0.99, 0.88), float3(0.97, 1.01, 1.08), 0.5 + 0.5 * up);
        light *= lerp(1, around, g_new.x * (person ? 0 : 1 - lit) * (1 - 0.6 * gloom));
        light *= lerp(1, lerp(float3(0.42, 0.40, 0.60), 1, occ.z), g_new.x * (person ? 0.3 : 0.8));
        // lamps, windows and signs keep their own light
        float own = person ? 0 : gloom * smoothstep(0.40, 0.70, max(c.r, max(c.g, c.b)));
        c *= lerp(lerp(1, light, g_amount.y), 1, own);
        shade = person ? 0 : saturate(1 - lit * ao) * (1 - own);  // figures are hatched instead of dotted
    }

    // Lit windows and signs shine by themselves and throw their colour on what is near
    float top = max(raw.r, max(raw.g, raw.b));
    float lamp = person || sky ? 0 : gloom * g_new.y * smoothstep(0.6, 0.3, abs(up)) * smoothstep(0.34, 0.62, top);
    // A window right beside the camera would only be a white area: there it keeps its picture
    float beside = lamp * smoothstep(45, 8, g.w);
    c = lerp(luma(c).xxx, c, 1 + 0.30 * lamp) * (1 + 0.40 * lamp - 0.58 * beside);
    if (!sky) c += (raw + 0.03) * tex2Dlod(s8, float4(uv, 0, 0)).rgb * 5.0 * g_new.y * gloom * (1 - lamp) * exp(-g.w / 250);

    if (spark) c = max(c, raw);

    // glow
    float3 glow = tex2D(s3, uv).rgb * 0.7 + tex2D(s4, uv).rgb * 0.9;
    c = 1 - (1 - saturate(c)) * (1 - saturate(glow * g_amount.z * lerp(0.8, person ? 0.35 : 1.25, gloom) * (1 - 0.80 * beside)));

    // ink: outlines from distance steps, creases from the normals
    float ink = 0;
    {
        float r = max(1.0, g_size.w / 1440.0 * (g.w < 12 ? 1.35 : 1.0));
        float2 ox = float2(px.x * r, 0), oy = float2(0, px.y * r);
        float4 a = tex2Dlod(s1, float4(uv - ox, 0, 0)), b = tex2Dlod(s1, float4(uv + ox, 0, 0));
        float4 d = tex2Dlod(s1, float4(uv - oy, 0, 0)), e = tex2Dlod(s1, float4(uv + oy, 0, 0));
        float w = 1 / g.w;
        float4 n4 = 1 / float4(a.w, b.w, d.w, e.w);
        float top_w = max(w, max(max(n4.x, n4.y), max(n4.z, n4.w)));
        float step2 = max(abs(n4.x + n4.y - 2 * w), abs(n4.z + n4.w - 2 * w)) / top_w;
        float near_z = 1 / top_w;
        float outline = smoothstep(0.035, 0.10, step2) * lerp(1, 0.25, saturate(near_z / 500));
        float crease = 0;
        if (!sky && a.w < 50000 && b.w < 50000 && d.w < 50000 && e.w < 50000) {
            float bend = max(1 - dot(a.xyz, b.xyz), 1 - dot(d.xyz, e.xyz));
            crease = smoothstep(0.55, 0.85, bend) * saturate(1.25 - g.w / 90) * 0.8;
        }
        bool rim = any(uv < px * 3) || any(uv > 1 - px * 3);
        ink = rim || spark ? 0 : max(outline, crease) * g_amount.x;
        [branch] if (ink > 0) {
            // no line beside a spark either
            float4 beside_spark = float4(tex2Dlod(s5, float4(uv - ox, 0, 0)).w, tex2Dlod(s5, float4(uv + ox, 0, 0)).w,
                                         tex2Dlod(s5, float4(uv - oy, 0, 0)).w, tex2Dlod(s5, float4(uv + oy, 0, 0)).w);
            ink *= any(beside_spark > 4.5) ? 0 : 1;
        }
    }

    // haze
    float3 haze = float3(0.66, 0.83, 0.98) * g_time.x + float3(0.22, 0.17, 0.42) * g_time.y + float3(0.52, 0.58, 0.66) * g_time.z
                + float3(0.98, 0.62, 0.45) * g_time.w;
    // In the dark the distance sinks into the sky of the game, with a touch of violet
    float3 deep_air = lerp(air, air_l * float3(0.98, 0.74, 1.95), 0.20) * min(1, 0.20 / air_l) + float3(0.004, 0.000, 0.006);
    haze = lerp(haze, deep_air, gloom);
    bool ground = sky && dot(g_row1.xyz, normalize(pos_from(uv, 1))) < 0.002;
    float far_k = sky ? (ground ? 0.72 * g_amount.w : 0) : (1 - exp(-max(0, g.w - 40) / lerp(700.0, 900.0, gloom))) * 0.75 * g_amount.w;
    // clouds stay visible, lamps and windows shine through
    far_k *= 1 - gloom * max(g.w > 1500 && !ground ? 0.45 : 0.15, 0.85 * smoothstep(0.28, 0.60, top));
    c = lerp(c, c * float3(0.10, 0.08, 0.16), ink);
    float2 proof = tex2Dlod(s9, float4(0.5, 0.5, 0, 0)).rg;
    far_k *= ground ? proof.x : proof.y;
    if (spark || (ground && in_box(uv))) far_k = 0;
    c = lerp(c, haze, far_k);


    // colour: stronger, warm light and cool shadow
    float l = luma(c);
    c = lerp(l.xxx, c, lerp(verse ? 1.38 : 1.20, person ? 1.05 : 1.12, gloom));
    c = saturate(c);
    float3 curve = c * c * (3 - 2 * c);
    c = lerp(c, curve, lerp(verse ? 0.28 : 0.18, 0.12, gloom));  // darkness keeps its drawing
    c += (1 - l) * (1 - l) * float3(0.010, 0.000, 0.035) * (1 - 0.6 * gloom);

    [branch] if (g_mode.x > 2.5) c = lerp(c, g_mode.x < 3.5 ? noir_wash(c, person, sky, g.w, gloom) : sixties(c, person, sky, gloom), g_eye.w);
    l = luma(c);

    float later = 0;  // dots for look_temporal.cpp: 0 none, 0.5 only light ones, up to 1 dark ones
    if (verse || g_mode.x > 3.5) {
        // printed dots: dark ones in the shadow, light ones in the haze and glow
        float size = 7.0 * g_size.w / 1440.0;
        float2 p = uv * g_size.zw / size;
        float2 q = float2(p.x + p.y, p.x - p.y) * 0.70710678;
        float dist = length(frac(q) - 0.5);
        // clear in the shadow, hardly visible on bright surfaces
        float want = sky ? 0 : shade * smoothstep(0.03, 0.18, l) * smoothstep(0.80, 0.30, l) * saturate(1.3 - g.w / 160);
        later = sky || person ? 0 : 0.5 + 0.5 * want;
        [branch] if (g_new.w < 0.5) {
        float dots = smoothstep(0.06, -0.06, dist - 0.46 * want);
        c = lerp(c, c * float3(0.72, 0.62, 0.86), saturate(dots * 0.75 * g_more.z) * (want > 0.02));
        float lit_dots = smoothstep(0.06, -0.06, dist - 0.5 * saturate(luma(glow) * 1.6)) * (sky || person ? 0 : 1);
        c += glow * lit_dots * 0.35 * g_more.z * smoothstep(0.85, 0.35, l);
        }
    }

    return float4(saturate(c), g_new.w > 0.5 ? later : 1);
}

// Smooth edges (FXAA)
float3 smooth_edges(float2 uv)
{
    float2 px = g_size.xy;
    float3 m3 = tex2Dlod(s0, float4(uv, 0, 0)).rgb;
    float m = luma(m3);
    float nw = luma(tex2Dlod(s0, float4(uv + px * float2(-0.5, -0.5), 0, 0)).rgb), ne = luma(tex2Dlod(s0, float4(uv + px * float2(0.5, -0.5), 0, 0)).rgb);
    float sw = luma(tex2Dlod(s0, float4(uv + px * float2(-0.5, 0.5), 0, 0)).rgb), se = luma(tex2Dlod(s0, float4(uv + px * float2(0.5, 0.5), 0, 0)).rgb);
    float lo = min(m, min(min(nw, ne), min(sw, se))), hi = max(m, max(max(nw, ne), max(sw, se)));
    if (hi - lo < max(0.03, hi * 0.08)) return m3;
    float2 d = float2(-((nw + ne) - (sw + se)), (nw + sw) - (ne + se));
    float reduce = max((nw + ne + sw + se) * 0.03125, 0.0078125);
    d = clamp(d / (min(abs(d.x), abs(d.y)) + reduce), -8, 8) * px;
    float3 a = 0.5 * (tex2Dlod(s0, float4(uv + d * (1.0 / 3 - 0.5), 0, 0)).rgb + tex2Dlod(s0, float4(uv + d * (2.0 / 3 - 0.5), 0, 0)).rgb);
    float3 b = a * 0.5 + 0.25 * (tex2Dlod(s0, float4(uv - d * 0.5, 0, 0)).rgb + tex2Dlod(s0, float4(uv + d * 0.5, 0, 0)).rgb);
    float lb = luma(b);
    return lb < lo || lb > hi ? a : b;
}

// Pass 5: smooth edges and the light shafts in front of everything. s0 picture, s1 normals, s2 light shafts, s3 colour of
// the distance, s4 proof of a real world
float4 ps_smooth(float2 uv : TEXCOORD0) : COLOR
{
    float4 plain = tex2Dlod(s0, float4(uv, 0, 0));
    float3 c = plain.rgb;
    [branch] if (g_new.w < 0.5) c = smooth_edges(uv);

    // light shafts, strongest when looking towards the sun
    [branch] if (g_new.z > 0) {
        float4 g = tex2Dlod(s1, float4(uv, 0, 0));
        float gloom = gloom_of(tex2Dlod(s3, float4(0.5, 0.5, 0, 0)).rgb);
        float2 o = g_size.xy * 2;
        float sum = 0, all = 0;
        [loop] for (int i = 0; i < 4; ++i) {
            float2 v = tex2Dlod(s2, float4(uv + o * float2(i % 2 ? 1 : -1, i > 1 ? 1 : -1), 0, 0)).xy;
            float k = 1 / (0.02 + abs(v.y - g.w) / min(g.w, 400));
            sum += v.x * k;
            all += k;
        }
        float towards = dot(normalize(pos_from(uv, 1)), g_sun.xyz) * 0.5 + 0.5;
        float3 warm = lerp(float3(1.00, 0.60, 0.32), float3(1.00, 0.92, 0.72), smoothstep(0.40, 0.68, dot(g_sun.xyz, g_row1.xyz)));
        float3 beam = warm * sum / all * (0.06 + 1.05 * pow(towards, 4)) * g_new.z * g_sun.w * (1 - gloom) * dot(tex2Dlod(s4, float4(0.5, 0.5, 0, 0)).rg, g.w > 50000 ? float2(1, 0) : float2(0, 1)) * !in_box(uv) * (g.w > 50000 ? 0.5 : 1);
        if (g_mode.x > 2.5 && g_mode.x < 3.5) beam = lerp(beam, luma(beam).xxx, g_eye.w);
        c = 1 - (1 - saturate(c)) * (1 - saturate(beam));
    }
    return float4(c, g_new.w > 0.5 ? plain.a : 1);
}

// A picture of a film with the style Noir. s0 the picture
float4 ps_film(float2 uv : TEXCOORD0) : COLOR { return float4(luma(tex2Dlod(s0, float4(uv, 0, 0)).rgb) * float3(1.0, 0.985, 0.955), 1); }

// The city of the new renderer has its light, ink and haze already: there the picture as it was drawn comes back. s0 that picture, s1 its depth,
// s2 depth of the city, 1 = none. g_dir.y: alpha to write
float4 ps_city(float2 uv : TEXCOORD0) : COLOR
{
    float here = 1 - tex2Dlod(s1, float4(uv, 0, 0)).r;
    float city = 1 - tex2Dlod(s2, float4(uv, 0, 0)).r;
    bool same = city > 0 && abs(here - city) <= 0.002 * max(here, city) + 0.0000002;
    clip(same ? 1 : -1);
    return float4(tex2Dlod(s0, float4(uv, 0, 0)).rgb, g_dir.y);
}

// Pass for look_hdr.cpp: the finished picture of the world, alpha how much brighter than paper white it may get.
// s0 picture, s1 normals, s2 colour of the distance, s3 figures, s4 near glow, s5 wide glow
float4 ps_light(float2 uv : TEXCOORD0) : COLOR
{
    float3 c = tex2Dlod(s0, float4(uv, 0, 0)).rgb;
    float4 g = tex2Dlod(s1, float4(uv, 0, 0));
    bool sky = g.w > 50000;
    float gloom = gloom_of(tex2Dlod(s2, float4(0.5, 0.5, 0, 0)).rgb);
    float top = max(c.r, max(c.g, c.b));
    float glow = max(max(tex2Dlod(s4, float4(uv, 0, 0)).r, tex2Dlod(s4, float4(uv, 0, 0)).g), tex2Dlod(s4, float4(uv, 0, 0)).b);
    float light = 0;
    if (sky) {
        // the sun and what lies right around it, no clouds
        float towards = dot(normalize(pos_from(uv, 1)), g_sun.xyz);
        light = (1 - gloom) * g_time.x * smoothstep(0.990, 0.9995, towards) * smoothstep(0.75, 1.0, top)
              + (1 - gloom) * g_time.w * smoothstep(0.980, 0.9995, towards) * smoothstep(0.65, 0.95, top);
    } else if (!is_person(tex2Dlod(s3, float4(uv, 0, 0)).w)) {
        // lamps, lit windows and signs: they are bright and they glow
        light = gloom * smoothstep(0.55, 0.95, top) * smoothstep(0.05, 0.30, glow);
    }
    return float4(c, saturate(light));
}

// Pass 6, photo mode only: blur in front of and behind the sharp distance. s0 picture, s1 distance in w
// g_dir: sharp distance, largest radius / picture height, strength. A figure at the sharp distance stays sharp as a whole
float blur_at(float z) { return saturate((abs(1 - g_dir.x / max(z, 0.01)) - 0.12) * g_dir.z); }

float4 ps_focus(float2 uv : TEXCOORD0) : COLOR
{
    float z = tex2Dlod(s1, float4(uv, 0, 0)).w;
    float own = blur_at(z);
    float3 sum = tex2Dlod(s0, float4(uv, 0, 0)).rgb;
    float total = 1;
    float2 size = g_dir.y * float2(g_size.w * g_size.x, 1);
    float turn = noise(uv * g_size.zw) * 0.6;
    [loop] for (int i = 0; i < 48; ++i) {
        float r = sqrt((i + 0.5) / 48);
        float a = i * 2.3999632 + turn;
        float2 p = uv + float2(cos(a), sin(a)) * r * size;
        float there = tex2Dlod(s1, float4(p, 0, 0)).w;
        float radius = blur_at(there);
        // what lies behind does not run over a sharp figure
        if (there > z) radius = min(radius, own);
        float3 c = tex2Dlod(s0, float4(p, 0, 0)).rgb;
        float l = luma(c);
        float weight = saturate((radius - r) * 8 + 0.5) * (1 + 3 * l * l * l * l);
        sum += c * weight;
        total += weight;
    }
    return float4(sum / total, 1);
}

// Speed: only the outermost edge gets softer, away from the middle. g_dir.x: how much, 1 = as intended
float4 ps_speed(float2 uv : TEXCOORD0) : COLOR
{
    float2 away = uv - float2(0.5, 0.47);
    float edge = smoothstep(0.78, 1.36, length(away * 2));
    float3 c = tex2Dlod(s0, float4(uv, 0, 0)).rgb;
    [branch] if (edge <= 0) return float4(c, 1);
    float2 step = away * (0.040 * g_dir.x * edge / 9);
    float start = noise(uv * g_size.zw) * 0.8;
    float3 sum = c;
    [loop] for (int i = 0; i < 9; ++i) sum += tex2Dlod(s0, float4(uv - step * (i + start), 0, 0)).rgb;
    return float4(sum / 10, 1);
}

// ---------------------------------------------------------------------------------------------
// Figures. Replaces the vertex and pixel shader of the game while a figure is drawn, all other registers keep
// the values of the game: c0-c3 clip matrix, c4-c5 sphere map, c6 light direction (length = contrast), c7 light,
// c8 ambient light, from c11 on bones with three rows each, c90 factor and offset of the bone index.
float4 v_reg[92] : register(c0);
float4 v_cam : register(c200);   // tan(fov/2) x, y, style, light of the game is set
float4 v_sun : register(c201);   // direction to the sun in view space. w: this is a lamp in front of the figure (page SUITS)
float4 v_light[3] : register(c202);  // object -> shadow map

struct figure_in {
    float4 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float4 bone : BLENDINDICES;
    float4 weight : BLENDWEIGHT;
};

void skin(figure_in v, out float4 p, out float3 n)
{
    float4 i = v.bone * v_reg[90].x + v_reg[90].y + 0.25;
    float4 r0 = 0, r1 = 0, r2 = 0;
    [unroll] for (int k = 0; k < 4; ++k) {
        r0 += v.weight[k] * v_reg[(int)i[k]];
        r1 += v.weight[k] * v_reg[(int)i[k] + 1];
        r2 += v.weight[k] * v_reg[(int)i[k] + 2];
    }
    float4 q = float4(v.pos.xyz, 1);
    p = float4(dot(q, r0), dot(q, r1), dot(q, r2), 1);
    n = normalize(float3(dot(v.normal, r0.xyz), dot(v.normal, r1.xyz), dot(v.normal, r2.xyz)));
}

struct figure_out {
    float4 pos : POSITION;
    float2 uv : TEXCOORD0;
    float3 normal : TEXCOORD1;   // view space, like everything below
    float3 light : TEXCOORD2;
    float3 view : TEXCOORD3;
    float4 sphere : TEXCOORD4;   // xy sphere map, zw where the figure stands in the picture
    float4 full : TEXCOORD5;     // colour of the light, w contrast
    float3 ambient : TEXCOORD6;
};

figure_out vs_figure(figure_in v)
{
    figure_out o;
    float4 p;
    float3 n;
    skin(v, p, n);
    o.pos = float4(dot(p, v_reg[0]), dot(p, v_reg[1]), dot(p, v_reg[2]), dot(p, v_reg[3]));
    o.uv = v.uv;
    float3 ax = normalize(v_reg[0].xyz), ay = normalize(v_reg[1].xyz), az = normalize(v_reg[3].xyz);
    o.normal = float3(dot(n, ax), dot(n, ay), dot(n, az));
    o.view = float3(o.pos.x * v_cam.x, o.pos.y * v_cam.y, o.pos.w);
    float3 l = v_reg[6].xyz;
    float size = length(l);
    bool lamp = v_sun.w > 0.5;
    bool has = v_cam.w > 0.5 && size > 0.001 && !lamp;
    o.light = has ? float3(dot(l, ax), dot(l, ay), dot(l, az)) / size : v_sun.xyz;
    o.full = has ? float4(v_reg[7].rgb, size) : float4(0, 0, 0, 1);
    o.ambient = v_cam.w > 0.5 ? v_reg[8].rgb : 0;
    if (lamp) {
        o.full = float4(0.30, 0.30, 0.29, 1);
        o.ambient = 0.34;
    }
    o.sphere.xy = float2(dot(float4(n, 1), v_reg[4]), dot(float4(n, 1), v_reg[5]));
    float w = max(v_reg[3].w, 0.1);
    o.sphere.zw = float2(v_reg[0].w, -v_reg[1].w) / w * 0.5;
    return o;
}

float4 f_plain : register(c2);    // from the game: colour without light
float4 f_kind : register(c220);   // black areas, highlights, light of the game is set (2 = lamp, see v_sun), style
float4 f_mode : register(c221);   // strength, time of day, picture width and height
float4 f_up : register(c222);     // up in view space. w: 1 = shading of the suit from its alpha, -1 = web around an enemy
float4 f_time : register(c223);   // share of day, night, rain, sunset

struct figure_pixel { float4 color : COLOR0; float4 mask : COLOR1; };

// t: colour of the costume, m: sphere map, see us_person
figure_pixel shade_figure(figure_out v, float2 px, float4 t, float4 m, float paint)
{
    figure_pixel o;
    if (f_up.w > 0.5) {
        // Suit with Shade=mask (suits.cpp): its alpha chooses the shading, 0 = black ink, 0.5 = soft, 1 = plain colour
        float4 ink_map = tex2D(s2, v.sphere.xy);
        m = t.a < 0.5 ? lerp(ink_map, m, 2 * t.a) : float4(m.rgb, lerp(m.a, 1, 2 * t.a - 1));
        t.a = 1;
    }
    m = lerp(m, float4(0, 0, 0, 1), paint);  // painted by the battle damage: neither ink nor highlights
    bool verse = f_kind.w > 1.5 && f_kind.w < 2.5;
    float night = f_time.y, evening = f_time.w, day = f_time.x + f_time.z;
    float3 n = normalize(v.normal);
    float3 l = normalize(v.light);
    float3 to_eye = -normalize(v.view);
    float ndl = dot(n, l);

    // what the game would draw
    float3 game = t.rgb * (f_kind.z > 0.5 ? 2 * saturate(v.ambient + v.full.rgb * saturate(ndl * v.full.w)) : f_plain.rgb);
    if (f_kind.x > 0.5) game *= m.a;
    if (f_kind.y > 0.5) game += m.rgb;

    // two hard steps of light: shadow, half light, full light
    float aa = fwidth(ndl) * 0.75 + 0.006;
    float key = 0.62 * smoothstep(0.06 - aa, 0.06 + aa, ndl) + 0.38 * smoothstep(0.45 - aa, 0.45 + aa, ndl);
    float3 full = f_kind.z > 0.5 ? 2 * saturate(v.ambient + v.full.rgb) : f_plain.rgb * 1.08;
    float3 dim = f_kind.z > 0.5 ? 2 * saturate(v.ambient) : f_plain.rgb * 0.60;
    float3 tint = float3(0.84, 0.74, 1.28) * night + float3(0.98, 0.72, 1.16) * evening + float3(0.82, 0.80, 1.20) * day;
    dim = max(dim, full * 0.36) * tint;
    if (f_up.w < -0.5) {
        // Webs stay in their colour, like the lines: neither blue shade nor yellow sun
        full = clamp(luma(full), 0.95, 1.10);
        dim = full * 0.80;
    }
    float3 c = t.rgb * lerp(dim, full, key);

    // Strong blue would glow after the colours of the picture are raised: more cobalt, less neon. Violet only gets darker.
    float blue = saturate((t.b - max(t.r, t.g)) * 2);
    float violet = blue * saturate((t.r - t.g) * 4);
    c = lerp(c, luma(c) * float3(0.70, 1.18, 2.70), (blue - violet) * 0.55) * (1 - 0.55 * violet);

    // The sphere map says how much colour is left: a grey value is a shade of the costume, black is ink. Ink stays
    // black (Venom is all violet below it), with just enough of the costume to see its drawing from close up.
    float left = f_kind.x > 0.5 ? m.a : 1;
    float ink = 1 - smoothstep(0.06, 0.34, left);
    c *= saturate(0.20 + 0.88 * left);
    float3 deep = t.rgb * full * float3(0.030, 0.034, 0.030) + float3(0.006, 0.006, 0.008);
    c = lerp(c, deep, ink);

    // highlights with an edge
    if (f_kind.y > 0.5) c += m.rgb * lerp(1, smoothstep(0.12, 0.30, luma(m.rgb)), 0.7);

    // light from the back along the contour
    float grazing = 1 - saturate(dot(n, to_eye));
    float gw = fwidth(grazing) + 0.02;
    float rim = smoothstep(0.64 - gw, 0.64 + gw, grazing);
    float3 from = normalize(l + f_up.xyz * 0.7);
    if (verse) {
        // city lights: magenta from one side, cyan from the other
        float3 neon = n.x > 0 ? float3(0.10, 0.62, 0.95) : float3(0.95, 0.16, 0.52);
        c += neon * (0.35 + 0.65 * t.rgb) * rim * smoothstep(0.30, 0.55, abs(n.x)) * 0.30 * night;
    }
    {
        float3 warm = float3(1.00, 0.68, 0.42) * evening + float3(0.55, 0.66, 1.00) * (verse ? 0 : night) + float3(1.00, 0.95, 0.84) * day;
        c += warm * (0.25 + 0.75 * t.rgb) * full * rim * smoothstep(0.05, 0.25, dot(n, from)) * (verse ? 0.42 : 0.26) * (1 - 0.5 * (f_time.y + f_time.z));
    }

    if (verse) {
        // strokes in the dark. They hang on the figure, not on the screen.
        float2 at = (px - v.sphere.zw * f_mode.zw) * 1440.0 / f_mode.w;
        float near_k = saturate(1.6 - v.view.z / 14.0);
        float s = dot(at, float2(0.64, 0.77)) / 6.5;
        float stroke = abs(frac(s) - 0.5) * 2;
        float dark = saturate(1 - key * 1.6) * (1 - ink);
        float wide = 0.42 * dark * smoothstep(0.15, -0.35, ndl);
        c = lerp(c, c * float3(0.52, 0.46, 0.72), smoothstep(wide + 0.12, wide - 0.12, stroke) * near_k * (wide > 0.03));
        // light strokes lead from the black area back into the colour
        float edge = smoothstep(0.98, 0.70, ink) * smoothstep(0.10, 0.45, ink) + smoothstep(0.25, 0.60, grazing) * 0.55 * ink;
        float thin = 0.30 * saturate(edge);
        c = lerp(c, t.rgb * full * float3(0.24, 0.22, 0.32), smoothstep(thin + 0.12, thin - 0.12, stroke) * near_k * (thin > 0.03) * 0.8);
    }

    o.color = float4(lerp(game, c, f_mode.x), t.a);
    // With the lamp no shadow of the city may lie on the figure
    o.mask = float4(n.xy, v.view.z, 1 + (f_kind.z > 1.5 ? 0 : saturate(key)));
    return o;
}

figure_pixel ps_figure(figure_out v, float2 px : VPOS)
{
    return shade_figure(v, px, tex2D(s0, v.uv), tex2D(s1, v.sphere.xy), 0);
}

// ---------------------------------------------------------------------------------------------
// Battle damage (battle_damage.cpp). The player's figure once more with openings in the costume. The second texture
// coordinates lead to the pictures of mods\suits\_base\damage_cloth, made by work\battledamage\tools\bake.js:
// s3-s5 signed distance to the edge of the openings of level 1 to 3, s6 skin and muscles below, s7 when a point opens and
// (alpha) slow noise along the edges, s8 and s9 what lies on top at level 2 and 3: shade (alpha), cover (g), kind (r),
// when it appears (b).
float4 f_open_body : register(c212);  // how far the openings of level 1..3 are, w: they are closing
float4 f_open_head : register(c213);  // the same for the head. w: 1, below 0 = clothes over the body
float4 f_cloth_a : register(c214);    // red cloth of the original look, w: 1 / tint of the material
float4 f_cloth_b : register(c215);    // blue cloth, w: 0 red area, 1 blue area, 2 lens, 3 colour from the texture of the suit

struct torn_out {
    figure_out f;
    float3 place : TEXCOORD7;  // in the bind pose: metres, y up, face to +z
    float2 spot : TEXCOORD8;
};

torn_out vs_figure_torn(figure_in v, float2 spot : TEXCOORD1)
{
    torn_out o;
    o.f = vs_figure(v);
    o.place = v.pos.xyz;
    o.spot = spot;
    return o;
}

// ---------------------------------------------------------------------------------------------
// Battle damage of armour (kinds armor and mixed). Data: work\bd-armor, see WIRING.md.
// s10 armor_a, s11 armor_b, s12 armor_when, s13 area of the suit (or white-green-0-0 = 1,1,0,0)
sampler s10 : register(s10);
sampler s11 : register(s11);
sampler s12 : register(s12);
sampler s13 : register(s13);
float4 f_armor : register(c217);        // x body 0..3, x head 0..3 (not sprung), seconds, 1 = metal is healing
float4 f_armor_more : register(c218);   // 1 = helmet of metal, 1 = lamps flicker, side of area.dds in texels (0 = none), 1 = whole armour: nothing keeps the helmet shut
float4 f_armor_line : register(c219);   // colour of the line that runs over the metal while it heals (gold-white, cyan, white)

// how bright a group of lamps is. 1.2..1.7: a quarter fails, a quarter is dim. 2.2..2.7: nearly all go out
float lamp_group(float g, float x)
{
    float h = frac(sin(g * 12.9898) * 43758.5453);
    float four = fmod(g, 4), five = fmod(g, 5), seven = fmod(g, 7);
    float a = four < 0.5 ? 0 : (four < 1.5 ? 0.5 : 1);
    float b = five > 0.5 && five < 1.5 ? 0.5 : (seven > 2.5 && seven < 3.5 ? 0.3 : 0.06);
    float k = x < 1.2 + 0.5 * h ? 1 : (x < 2.2 + 0.5 * h ? a : min(a, b));
    // half dead lamps: on 80 ms, off 50 ms, on 40 ms, then 1 to 4 s of rest
    float every = 1.2 + 2.8 * h, at = frac(f_armor.z / every + h) * every;
    float on = at < 0.08 ? 1 : (at < 0.13 ? 0 : (at < 0.17 ? 1 : k));
    return k > 0.1 && k < 0.9 && f_armor_more.y > 0.5 ? on : k;
}

// colour of the suit with failing lamps. area.b = lamp, area.a = group
float3 lamps(float3 c, float lamp, float group, float x)
{
    if (group < 0.5 || lamp < 0.3) return c;
    float3 dark = 0.13 * c + 0.10 * dot(c, float3(0.30, 0.59, 0.11)) + 0.03;
    return lerp(c, dark, saturate(lamp * 1.6) * (1 - lamp_group(group, x)));
}

// one picture over the colour so far. alpha 0 nothing, 0.5 factor 2 x rgb, 1 the colour itself
void metal(inout float3 c, inout float painted, float4 f, float when, float x, float hard)
{
    float seen = (x >= 2.999 ? when < 0.995 : when * 3 <= x) ? hard : 0;
    seen *= f.a > 0.25;
    float own = saturate(2 * f.a - 1), factor = saturate(2 * f.a);
    // The light of the game doubles the colours: bare edges that are nearly white would look like paper
    float white = min(f.r, min(f.g, f.b));
    f.rgb *= 1 - 0.38 * own * smoothstep(0.45, 0.85, white);
    float3 to = c * lerp(1, 2 * f.rgb, factor) * (1 - own) + f.rgb * own;
    // on dark paint a factor changes nothing, there scratches and bare edges get some light of their own
    float dim = saturate(1 - 5 * dot(c, float3(0.30, 0.59, 0.11)));
    to += 0.30 * dim * factor * (1 - own) * saturate(2 * f.rgb - 1);
    // while it heals, a thin bright line runs back over the metal
    float line_at = f_armor.w * (1 - smoothstep(0, 0.035, x - when * 3)) * seen * own;
    to = lerp(to, f_armor_line.rgb, line_at);
    c = lerp(c, to, seen);
    painted = max(painted, seen * max(saturate(3 * own), 0.35 * saturate(1 - 2 * f.g)));
}

float4 armor_area(float2 spot)
{
    if (f_armor_more.z < 1) return float4(1, 1, 0, 0);
    float4 a = tex2Dlod(s13, float4(spot, 0, 0));
    // the group must not be mixed between two texels
    a.a = floor(tex2Dlod(s13, float4((floor(spot * f_armor_more.z) + 0.5) / f_armor_more.z, 0, 0)).a * 255 / 16 + 0.5);
    if (f_armor_more.w > 0.5) a.g = 1;
    return a;
}

// shoulder plates, arms on the back ... : parts.mesh with its own UV and the pictures *_parts
figure_pixel ps_figure_parts(figure_out v, float2 px : VPOS)
{
    float4 t = tex2D(s0, v.uv);
    float4 a = tex2D(s10, v.uv), b = tex2D(s11, v.uv), when = tex2D(s12, v.uv);
    float group = floor(when.b * 255 / 16 + 0.5), painted = 0;
    t.rgb = lamps(t.rgb, group > 0.5, group, f_armor.x);
    metal(t.rgb, painted, a, when.r, f_armor.x, 1);
    metal(t.rgb, painted, b, when.g, f_armor.x, 1);
    t.a = lerp(t.a, 1, painted);
    return shade_figure(v, px, t, tex2D(s1, v.sphere.xy), painted);
}

struct tear {
    float d;       // distance to the edge in metres, below 0 inside
    float third;   // the same for the openings of level 3 alone
    float wide;    // noise along the edge
    float px;      // size of a pixel in metres
};

// The final outline limits the openings, and s7 says how far they have come: a cut first, then both edges spring apart
tear openings(float2 spot, float3 place, float3 open)
{
    tear r;
    float4 grow = tex2D(s7, spot);
    float3 d = (float3(tex2D(s3, spot).r, tex2D(s4, spot).r, tex2D(s5, spot).r) - 0.5) * 0.04;
    r.wide = grow.a;
    r.px = max(max(length(ddx(place)), length(ddy(place))) * 0.8, 0.0002);
    float3 slope = max(fwidth(grow.rgb), 0.004) / (r.px * 1.4);
    float3 front = (grow.rgb - open * 1.06 + 0.02) / slope;
    front = open > 0.995 ? -1 : (open < 0.004 ? 1 : front);
    d = max(d, front);
    // An older opening lies inside the next one. What still looks out of it disappears
    d.x += saturate(open.y * 2 - 1) * 0.04;
    d.y += saturate(open.z * 2 - 1) * 0.04;
    r.third = d.z;
    r.d = min(d.x, min(d.y, d.z));
    return r;
}

figure_pixel torn(torn_out v, float2 px, uniform bool armor)
{
    float4 area = float4(1, 1, 0, 0);
    if (armor) area = armor_area(v.spot);
    float4 t = tex2D(s0, v.f.uv);
    float4 m = tex2D(s1, v.f.sphere.xy);
    bool head = v.place.y > 0.49 && f_open_head.w > 0;
    bool lens = abs(f_cloth_b.w - 2) < 0.5;
    float4 open = head ? f_open_head : float4(f_open_body.xyz, 0);
    tear r = openings(v.spot, v.place, open.xyz);
    float x = head ? f_armor.y : f_armor.x;
    if (armor) {
        t.rgb = lamps(t.rgb, area.b, area.a, x);
        // no opening where there is no cloth
        float end = (0.5 - area.g) * 0.08;
        r.third = max(r.third, end);
        r.d = max(r.d, end);
    }

    // slope of the distance on the figure
    float3 px_x = ddx(v.place), px_y = ddy(v.place), across = cross(px_x, px_y);
    float3 slope = (ddx(r.d) * cross(px_y, across) + ddy(r.d) * cross(across, px_x)) / max(dot(across, across), 1e-16);
    slope /= max(length(slope), 0.3);

    float aa = clamp(fwidth(r.d) * 0.7, r.px * 0.25, r.px * 1.5);
    float line_width = max(0.0014, r.px * 0.95);
    float ink_in = line_width * (0.55 + 0.9 * r.wide), ink_out = line_width * (0.35 + 0.75 * r.wide);
    float light_at = dot(slope, float3(-0.50, 0.86, 0));  // edge towards the light: the cloth throws a shadow there

    // colours of the cloth here
    float to_paint = f_cloth_a.w;
    bool blue = abs(f_cloth_b.w - 1) < 0.5;
    float3 red_cloth = f_cloth_a.rgb, blue_cloth = f_cloth_b.rgb;
    if (f_cloth_b.w > 2.5) red_cloth = blue_cloth = tex2Dbias(s0, float4(v.f.uv, 0, 4)).rgb / to_paint;
    float3 cloth = blue ? blue_cloth : red_cloth;

    // what lies on top. The older things fold away while the next opening tears
    float4 a = tex2D(s8, v.spot), b = tex2D(s9, v.spot);
    float2 come = saturate((float2(open.y, open.z) - 0.42) / 0.55);
    come.x *= saturate(1 - open.z * 1.7);
    float2 seen = smoothstep(0.35, 0.65, float2(a.g, b.g)) * (float2(a.b, b.b) <= come * 1.02) * (come > 0.001);
    float4 top = seen.y >= seen.x ? b : a;
    float cover = max(seen.x, seen.y);
    if (armor && area.g < 0.5) cover = 0;
    int kind = (int)(top.r * 5 + 0.5);  // blue, red, stroke on the skin, dust, shadow, white

    // half of the mask is gone: Peter's own head is below
    float under = 0;
    if (head && open.z > 0) {
        under = -(r.third + (armor && f_armor_more.x > 0.5 ? 0 : ink_in + 0.0012 * r.wide));
        clip(cover > 0.5 && (kind < 2 || kind > 4) ? 1 : -under);
    }

    float3 paint = 0;
    float painted = 0, shade = 1;

    // --- outside: torn rim, dust, scratches
    float rim = 0.0026 * max(0, r.wide * 1.7 - 0.62);
    float3 rim_cloth = saturate(cloth * (blue ? (light_at > 0 ? 0.80 : 0.45) : (light_at > 0 ? 1.12 : 0.66)));
    if (!lens) {
        float k = smoothstep(ink_out + rim + aa, ink_out + rim - aa, r.d) * (rim > 0.0002);
        paint = lerp(paint, rim_cloth, k);
        painted = max(painted, k);
    }
    // while it closes, the web of the cloth shows as a light line
    float closing = f_open_body.w * (1 - smoothstep(0.0, 0.0016 + r.px, abs(r.d - ink_out - 0.0008)));
    paint = lerp(paint, float3(0.75, 0.78, 0.85), closing);
    painted = max(painted, closing);

    float ink = 1 - smoothstep(ink_out - aa, ink_out + aa, r.d);
    paint = lerp(paint, 0.02, ink);
    painted = max(painted, ink);

    // --- inside
    float inside = 1 - smoothstep(-ink_in - aa, -ink_in + aa, r.d);
    if (inside > 0) {
        float muscle = tex2D(s6, v.spot).r;
        // lit: as the skin in face.dds. The game doubles its light, brighter colours turn white
        float3 lit = float3(0.645, 0.450, 0.355), dark = float3(0.440, 0.285, 0.235), deep = float3(0.285, 0.155, 0.150), pen = float3(0.150, 0.066, 0.070);
        // Shadow of the cloth above: smooth, in a few places drawn out into strokes
        float size = open.z > 0.5 ? 1 : (open.y > 0.5 ? 0.75 : 0.45);
        float at = dot(v.place, float3(0.8, 0.6, 0.5)) / 0.0046;
        float saw = (1 - abs(frac(at) - 0.5) * 2) * (0.2 + 1.2 * frac(sin(floor(at) * 12.99) * 43758.5)) * smoothstep(0.45, 0.7, frac(r.wide * 3.7));
        float reach = 0.0072 * size * (0.55 + 0.9 * r.wide + saw) * max(0, light_at);
        float in_shadow = head && !(f_open_head.z > 0.99) ? 0.6 * smoothstep(-reach - aa, -reach + aa, r.d) : smoothstep(-reach - aa, -reach + aa, r.d);
        float3 skin = lerp(dark, lit, smoothstep(0.60, 0.90, muscle));
        skin = lerp(skin, muscle < 0.75 ? deep : dark, in_shadow);
        skin = lerp(pen, skin, smoothstep(0.10, 0.42, muscle));
        // cut edge of the cloth
        float edge = 0.0085 * size * r.wide * max(0, -dot(slope, float3(-0.54, 0.84, 0))) + 0.0004;
        skin = lerp(skin, lerp(cloth, float3(0.80, 0.60, 0.52), 0.30), smoothstep(-ink_in - edge - aa, -ink_in - edge + aa, r.d));
        paint = lerp(paint, skin, inside);
        painted = max(painted, inside);
    }

    // --- on top
    if (cover > 0) {
        float3 c;
        if (kind == 2) c = float3(0.36, 0.175, 0.145);
        else if (kind == 3) c = lerp(t.rgb / to_paint, float3(0.50, 0.45, 0.40), 0.42);
        else if (kind == 5) c = 0.80;
        else c = (kind == 0 ? blue_cloth : red_cloth) * top.a;
        if (kind == 4) {
            if (r.d < 0) paint = lerp(paint, float3(0.285, 0.155, 0.150), cover * inside);
            else shade = lerp(1, 0.30, cover);
        } else {
            c = top.a < 0.12 && kind != 2 && kind != 3 ? 0.02 : c;
            paint = lerp(paint, c, cover);
            painted = max(painted, cover);
        }
    }

    // The light contains the tint of the material and is cut off at 1: take it out there, so that skin looks as on the face
    bool lit_by_game = f_kind.z > 0.5;
    t.rgb = lerp(t.rgb * shade, paint * (lit_by_game ? 1 : to_paint), painted);
    if (lit_by_game) {
        float k = lerp(1, to_paint, painted);
        v.f.full.rgb *= k;
        v.f.ambient *= k;
    }
    if (armor) {
        float4 when = tex2D(s12, v.spot);
        float hard = smoothstep(0.45, 0.55, area.r);
        metal(t.rgb, painted, tex2D(s10, v.spot), when.r, x, hard);
        metal(t.rgb, painted, tex2D(s11, v.spot), when.g, x, hard);
    }
    if (painted > 0.5) t.a = 1;
    return shade_figure(v.f, px, t, m, painted);
}

figure_pixel ps_figure_torn(torn_out v, float2 px : VPOS) { return torn(v, px, false); }
figure_pixel ps_figure_armor(torn_out v, float2 px : VPOS) { return torn(v, px, true); }

// Black outline of the game, with the hole of the mask. Behind it the outline of the far side makes the inside dark.
torn_out vs_outline_torn(figure_in v, float2 spot : TEXCOORD1)
{
    torn_out o;
    o.f = (figure_out)0;
    float4 p;
    float3 n;
    skin(v, p, n);
    p.xyz += n * v_reg[9].w;
    o.f.pos = float4(dot(p, v_reg[0]), dot(p, v_reg[1]), dot(p, v_reg[2]), dot(p, v_reg[3]));
    o.place = v.pos.xyz;
    o.spot = spot;
    return o;
}

float4 f_line : register(c0);

float4 ps_outline_torn(torn_out v) : COLOR
{
    float third = max((tex2D(s5, v.spot).r - 0.5) * 0.04, (tex2D(s7, v.spot).b - f_open_head.z * 1.06 + 0.02) * 0.05);
    if (f_open_head.z > 0.995) third = (tex2D(s5, v.spot).r - 0.5) * 0.04;
    clip(v.place.y > 0.49 && third < 0 ? -1 : 1);
    return f_line;
}

float4 ps_outline_armor(torn_out v) : COLOR
{
    float third = max((tex2D(s5, v.spot).r - 0.5) * 0.04, (tex2D(s7, v.spot).b - f_open_head.z * 1.06 + 0.02) * 0.05);
    if (f_open_head.z > 0.995) third = (tex2D(s5, v.spot).r - 0.5) * 0.04;
    third = max(third, (0.5 - armor_area(v.spot).g) * 0.08);
    clip(v.place.y > 0.49 && third < 0 ? -1 : 1);
    return f_line;
}

// Scraps of cloth that fly off. Four corners each on one point of the figure; they stay behind in the world.
// more: level, random number, size, corner 0..3, +4 = colour of the clothes. uv: place in the texture of the suit, for its colour
float4 v_place[3] : register(c202);   // object -> world, where the figure was at the start
float4 v_world[4] : register(c205);   // world -> clip space
float4 v_flight : register(c209);     // seconds, level, 1 = pieces of metal

struct scrap_out {
    float4 pos : POSITION;
    float2 uv : TEXCOORD0;
    float3 more : TEXCOORD1;   // random number, colour, distance
    float light : TEXCOORD2;
    float2 source : TEXCOORD3;
};

scrap_out vs_scrap(figure_in v, float4 more : TEXCOORD1)
{
    scrap_out o;
    float4 p;
    float3 n;
    skin(v, p, n);
    float worn = more.w > 3.5 ? 1 : 0, at = more.w - 4 * worn;
    float2 corner = float2(abs(at - 1.5) < 1 ? 1 : -1, at > 1.5 ? 1 : -1);
    float a = more.y * 61.7, b = more.y * 23.1;
    float delay = frac(more.y * 7.31) * 0.16, live = 0.55 + 0.55 * frac(more.y * 3.17);
    float t = v_flight.x - delay;
    float gone = saturate(t / live);
    float3 w = float3(dot(p, v_place[0]), dot(p, v_place[1]), dot(p, v_place[2]));
    float3 out_dir = float3(dot(n, v_place[0].xyz), dot(n, v_place[1].xyz), dot(n, v_place[2].xyz));
    float3 way = out_dir * (1.1 + 1.3 * frac(b)) + float3(sin(a), 0.9 + 0.7 * sin(b), cos(a)) * 0.55;
    // thrown fast, stopped by the air, then it sinks and swings
    float far = (1 - exp(-5.5 * max(t, 0))) / 5.5;
    w += way * far * 1.6;
    w.y -= 1.6 * max(t, 0) * max(t, 0);
    w.y -= 2.6 * v_flight.z * max(t, 0) * max(t, 0);
    w.xz += float2(sin(a + t * 9), cos(b + t * 8)) * 0.05 * saturate(t * 2) * (1 - v_flight.z);
    float size = more.z * (t > 0 ? smoothstep(0.0, 0.05, t) * (v_flight.z > 0.5 ? 0.62 * (gone < 1) : 1 - smoothstep(0.7, 1, gone)) : 0) * (abs(more.x - v_flight.y) < 0.5);
    float turn = a + t * (6 + 5 * sin(b)), flip = cos(b + t * (9 + 5 * sin(a)));
    float2 q = corner * float2(1, 0.25 + 0.75 * abs(flip));
    q = float2(q.x * cos(turn) - q.y * sin(turn), q.x * sin(turn) + q.y * cos(turn)) * size;
    float4 c = float4(w, 1);
    o.pos = float4(dot(c, v_world[0]), dot(c, v_world[1]), dot(c, v_world[2]), dot(c, v_world[3]));
    float3 ax = normalize(v_world[0].xyz), ay = normalize(v_world[1].xyz);
    c.xyz += ax * q.x + ay * q.y;
    o.pos = float4(dot(c, v_world[0]), dot(c, v_world[1]), dot(c, v_world[2]), dot(c, v_world[3]));
    o.uv = corner;
    o.source = v.uv;
    o.more = float3(more.y, worn, o.pos.w);
    o.light = flip > 0 ? 1.15 : 0.8;
    return o;
}

float4 f_scrap_light : register(c216);  // w: 1 = pieces of metal
float4 f_piece : register(c219);        // their colour
sampler2D s_worn : register(s14);

void ps_scrap(scrap_out v, out float4 color : COLOR0, out float4 mask : COLOR1)
{
    if (f_scrap_light.w > 0.5) {
        // a splinter with three to five corners
        float corners = 3 + floor(v.more.x * 2.99), a = atan2(v.uv.y, v.uv.x) / 6.2831853 + 0.5, k = frac(a * corners) - 0.5;
        float reach = (0.52 + 0.4 * frac(sin(floor(a * corners) * 7.7 + v.more.x * 91) * 437.5)) / cos(k * 6.2831853 / corners);
        float inside = reach - length(v.uv);
        clip(inside);
        float3 steel = f_piece.rgb * (v.uv.x + v.uv.y > 0.15 ? 1.5 : 0.8) * v.light;
        color = float4(steel * f_scrap_light.rgb, 1);
        mask = float4(0, 0, v.more.z, 1.95);
        return;
    }
    // a shred of cloth: long, bent, one end pointed, the other one frayed
    float s = v.more.x * 40;
    float2 q = v.uv;
    q.y += 0.22 * sin(q.x * 2.2 + s);
    float along = q.x * 0.5 + 0.5;
    float half_width = lerp(0.10, 0.44, saturate(along * 1.3)) + 0.07 * sin(q.x * 9 + s * 2.3) + 0.04 * sin(q.x * 21 + s);
    float fray = 0.86 - 0.24 * abs(frac(q.y * 2.6 + s) * 2 - 1);
    float d = min(half_width - abs(q.y), min(fray - q.x, q.x + 0.92) * 0.8);
    clip(d);
    bool blue = abs(f_cloth_b.w - 1) < 0.5;
    bool worn = v.more.y > 0.5, own = f_cloth_b.w > 2.5 || worn;
    float3 cloth = worn ? tex2Dbias(s_worn, float4(v.source, 0, 3)).rgb : own ? tex2Dbias(s0, float4(v.source, 0, 3)).rgb : (blue ? f_cloth_b.rgb : f_cloth_a.rgb);
    float web = abs(frac(v.uv.x * 1.1 + v.uv.y * 0.5 + s) - 0.5);
    float3 c = cloth * v.light * (!blue && !own && web < 0.07 ? 0.1 : 1);
    // The line around it is drawn with those of the figures. One of its own on top would leave only black of small ones.
    color = float4(c * f_scrap_light.rgb, 1);
    mask = float4(0, 0, v.more.z, 1.95);
}

// Sparks of broken armour as pen drawings, as in work\bd-armor\tools\spark.js: a flash, a burst, streaks, embers. One quad on a point of
// the figure. more: level, random number, unused, corner 0..3
float4 v_spark : register(c210);      // seed of this spark, half size of the quad

struct spark_out {
    float4 pos : POSITION;
    float2 uv : TEXCOORD0;
    float depth : TEXCOORD1;
};

spark_out vs_spark(figure_in v, float4 more : TEXCOORD1)
{
    spark_out o;
    float4 p;
    float3 n;
    skin(v, p, n);
    float2 corner = float2(abs(more.w - 1.5) < 1 ? 1 : -1, more.w > 1.5 ? 1 : -1);
    float3 ax = normalize(v_reg[0].xyz), ay = normalize(v_reg[1].xyz), az = normalize(v_reg[3].xyz);
    // off the metal and towards the eye, so that the figure does not cut it in half. The far side of the figure has none
    p.xyz += n * 0.02 - az * 0.05;
    float size = v_spark.y * (dot(n, az) < 0.35 ? 1 : 0);
    p.xyz += (ax * corner.x + ay * corner.y) * size;
    o.pos = float4(dot(p, v_reg[0]), dot(p, v_reg[1]), dot(p, v_reg[2]), dot(p, v_reg[3]));
    o.uv = corner * 2.4;
    o.depth = o.pos.w;
    return o;
}

float4 f_spark : register(c217);      // seed, phase 0..3, size of a pixel in the unit of the star

float spark_random(float a) { return frac(sin(a * 12.9898 + f_spark.x * 78.233) * 43758.5453); }

// How far inside a star with straight edges this point lies, below 0 outside. a: angle in turns, k: waist
float star(float r, float a, float points, float radius, float k)
{
    float at = frac(a) * points, i = floor(at), f = at - i;
    float half_turn = 3.14159265 / points;
    float tip = radius * (0.72 + 0.45 * spark_random(f < 0.5 ? i : fmod(i + 1, points))) * (fmod(f < 0.5 ? i : i + 1, 2) > 0.5 ? 0.62 : 1);
    float waist = radius * k;
    float t = (f < 0.5 ? f : 1 - f) * 2 * half_turn;  // from the tip to the waist
    float edge = tip * waist * sin(half_turn) / max(tip * sin(t) + waist * sin(half_turn - t), 1e-4);
    return (edge - r) * 0.5;
}

void ps_spark(spark_out v, out float4 color : COLOR0, out float4 mask : COLOR1)
{
    float phase = f_spark.y;
    float r = length(v.uv), a = atan2(v.uv.y, v.uv.x) / 6.2831853 + 1 + spark_random(91);
    float4 is = float4(phase < 0.5, abs(phase - 1) < 0.5, abs(phase - 2) < 0.5, phase > 2.5);
    float ink = max(0.045, f_spark.z * 0.8);  // a glowing edge instead of a black line, black would eat up the small ones
    float3 yellow = float3(1.00, 0.78, 0.13), white = float3(1.00, 0.98, 0.86), orange = float3(1.00, 0.45, 0.08);

    float size = dot(is, float4(0.62, 0.92, 0.46, 0)), points = is.y ? 10 : 8;
    float body = size > 0 ? star(r, a, points, size, 0.25) : -1;
    float inner = size > 0 ? star(r, a, points, size * dot(is, float4(0.60, 0.84, 0.56, 0)), 0.25) : -1;
    float core = is.y ? star(r, a, points, size * 0.48, 0.25) : -1;

    // streaks that fly outwards and fall a little
    float2 q = v.uv;
    q.y += is.z * 0.10 * r + is.w * 0.24 * r;
    float count = dot(is, float4(4, 9, 10, 7)), from = dot(is, float4(0.70, 0.95, 0.75, 0.72)), to = dot(is, float4(1.0, 1.5, 1.55, 1.10));
    float turn = frac(atan2(q.y, q.x) / 6.2831853 + 1 + spark_random(57)) * count, i = floor(turn);
    float len = length(q), off = (turn - i - 0.3 - 0.4 * spark_random(i + 20)) / count * 6.2831853 * len;
    float start = from * (0.85 + 0.3 * spark_random(i + 40)), along = (len - start) / ((to - from) * (0.6 + spark_random(i + 60)));
    float thick = max(0.052 * (0.8 + 0.5 * spark_random(i + 80)), f_spark.z * 1.6) * (1 - 0.6 * saturate(along));
    float streak = min(thick - abs(off), min(len - start, (1 - along) * 0.4));

    float d = max(body, streak);
    clip(d + ink);
    float3 c = float3(0.86, 0.26, 0.03);
    if (streak > 0) c = streak > thick * 0.45 ? white : (is.w && fmod(i, 2) > 0.5 ? orange : yellow);
    if (body > 0) c = is.y ? orange : yellow;
    if (inner > 0) c = is.y ? yellow : white;
    if (core > 0) c = white;
    color = float4(c, 1);
    mask = float4(0, 0, v.depth, 5);
}

// Shadow maps: anything that throws a shadow, seen from the sun
void vs_caster(float4 p : POSITION, float2 uv : TEXCOORD0, out float4 op : POSITION, out float2 ot : TEXCOORD0)
{
    float4 q = float4(p.xyz, 1);
    op = float4(dot(q, v_light[0]), dot(q, v_light[1]), dot(q, v_light[2]), 1);
    ot = uv;
}

void vs_caster_figure(figure_in v, out float4 op : POSITION, out float2 ot : TEXCOORD0)
{
    float4 p;
    float3 n;
    skin(v, p, n);
    op = float4(dot(p, v_light[0]), dot(p, v_light[1]), dot(p, v_light[2]), 1);
    ot = v.uv;
}

float4 ps_caster(float2 uv : TEXCOORD0) : COLOR
{
    clip(tex2D(s0, uv).a - g_dir.x);  // below 0: solid
    return 0;
}

// Smooth normals of a mesh of the city, only for the mask. Colour is switched off meanwhile
float4 v_mesh[4] : register(c205);  // clip matrix of the game
float4 f_code : register(c220);

void vs_round(float4 p : POSITION, float3 n : NORMAL, out float4 op : POSITION, out float4 on : TEXCOORD0)
{
    float4 q = float4(p.xyz, 1);
    op = float4(dot(q, v_mesh[0]), dot(q, v_mesh[1]), dot(q, v_mesh[2]), dot(q, v_mesh[3]));
    on = float4(dot(n, normalize(v_mesh[0].xyz)), dot(n, normalize(v_mesh[1].xyz)), dot(n, normalize(v_mesh[3].xyz)), op.w);
}

void ps_round(float4 n : TEXCOORD0, out float4 color : COLOR0, out float4 mask : COLOR1)
{
    float3 m = normalize(n.xyz);
    m = normalize(float3(m.xy, min(m.z, -0.001)));  // never away from the camera
    color = 0;
    mask = float4(m.xy, n.w, f_code.x);
}

// Way of moving parts and figures since the last picture (draw_motion). The positions keep the offset of the picture, the
// way is measured without it
float4 v_shift : register(c210);
float4 v_here[4] : register(c211);
float4 v_then[4] : register(c215);
float4 v_old[81] : register(c100);   // c11-c91 of the last picture

struct motion_out { float4 pos : POSITION; float4 here : TEXCOORD0; float4 then : TEXCOORD1; };

motion_out moved(float4 here, float4 then)
{
    motion_out o;
    o.here = here;
    o.then = then;
    o.pos = here + float4(v_shift.xy * here.w, 0, 0);
    return o;
}

motion_out vs_motion(float4 p : POSITION)
{
    float4 q = float4(p.xyz, 1);
    return moved(float4(dot(q, v_here[0]), dot(q, v_here[1]), dot(q, v_here[2]), dot(q, v_here[3])),
                 float4(dot(q, v_then[0]), dot(q, v_then[1]), dot(q, v_then[2]), dot(q, v_then[3])));
}

motion_out vs_motion_figure(figure_in v)
{
    float4 p;
    float3 n;
    skin(v, p, n);
    p.xyz += n * 0.012;
    float4 i = v.bone * v_reg[90].x + v_reg[90].y + 0.25 - 11;
    float4 r0 = 0, r1 = 0, r2 = 0;
    [unroll] for (int k = 0; k < 4; ++k) {
        r0 += v.weight[k] * v_old[(int)i[k]];
        r1 += v.weight[k] * v_old[(int)i[k] + 1];
        r2 += v.weight[k] * v_old[(int)i[k] + 2];
    }
    float4 q = float4(v.pos.xyz, 1);
    q = float4(dot(q, r0), dot(q, r1), dot(q, r2), 1);
    q.xyz += normalize(float3(dot(v.normal, r0.xyz), dot(v.normal, r1.xyz), dot(v.normal, r2.xyz))) * 0.012;
    return moved(float4(dot(p, v_reg[0]), dot(p, v_reg[1]), dot(p, v_reg[2]), dot(p, v_reg[3])),
                 float4(dot(q, v_then[0]), dot(q, v_then[1]), dot(q, v_then[2]), dot(q, v_then[3])));
}

float4 ps_motion(motion_out v) : COLOR
{
    float2 way = v.then.xy / max(v.then.w, 0.01) - v.here.xy / v.here.w;
    return float4(way.x * 0.5, way.y * -0.5, 1, 1);
}
)hlsl";
