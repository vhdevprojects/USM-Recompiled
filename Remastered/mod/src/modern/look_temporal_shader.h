#pragma once

// Passes of look_temporal.cpp
inline constexpr char TEMPORAL_HLSL[] = R"hlsl(
sampler2D s0 : register(s0);
sampler2D s1 : register(s1);
sampler2D s2 : register(s2);
sampler2D s3 : register(s3);
sampler2D s4 : register(s4);
sampler2D s5 : register(s5);

float4 g_size : register(c0);     // 1/width, 1/height, width, height
float4 g_cam : register(c1);      // tan(fov/2) x, y, now and in the last picture
float4 g_move[3] : register(c2);  // view space now -> view space of the last picture
float4 g_set : register(c5);      // offset of the picture (texture space), 1 = there is no last picture, share of the new picture
float4 g_tune : register(c7);     // from when on a change counts, relative to the contrast
float4 g_print : register(c6);    // sharpness, dots, near plane, what the far plane adds

void vs_main(float4 p : POSITION, float2 t : TEXCOORD0, out float4 op : POSITION, out float2 ot : TEXCOORD0)
{
    op = p;
    ot = t;
}

float luma(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }
float3 to_tone(float3 c) { return float3(dot(c, float3(0.25, 0.5, 0.25)), dot(c, float3(0.5, 0, -0.5)), dot(c, float3(-0.25, 0.5, -0.25))); }
float3 from_tone(float3 c) { return float3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }

// Smooth edges of a single picture (FXAA), for places without a past
float3 smooth_edges(float2 uv, float3 m3)
{
    float2 px = g_size.xy;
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

// The past between its pixels without getting soft: Catmull-Rom, kept inside the four pixels around the place
float4 past(float2 uv)
{
    float2 at = uv * g_size.zw;
    float2 mid = floor(at - 0.5) + 0.5;
    float2 f = at - mid;
    float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    float2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    float2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    float2 w3 = f * f * (-0.5 + 0.5 * f);
    float2 w12 = w1 + w2;
    float2 p0 = (mid - 1) * g_size.xy, p3 = (mid + 2) * g_size.xy, p12 = (mid + w2 / w12) * g_size.xy;
    float4 c = tex2Dlod(s3, float4(p12.x, p0.y, 0, 0)) * w12.x * w0.y + tex2Dlod(s3, float4(p0.x, p12.y, 0, 0)) * w0.x * w12.y
             + tex2Dlod(s3, float4(p12, 0, 0)) * w12.x * w12.y + tex2Dlod(s3, float4(p3.x, p12.y, 0, 0)) * w3.x * w12.y
             + tex2Dlod(s3, float4(p12.x, p3.y, 0, 0)) * w12.x * w3.y;
    c /= w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
    float4 a = tex2Dlod(s3, float4(mid * g_size.xy, 0, 0)), b = tex2Dlod(s3, float4((mid + float2(1, 0)) * g_size.xy, 0, 0));
    float4 d = tex2Dlod(s3, float4((mid + float2(0, 1)) * g_size.xy, 0, 0)), e = tex2Dlod(s3, float4((mid + 1) * g_size.xy, 0, 0));
    float4 lo = min(min(a, b), min(d, e)), hi = max(max(a, b), max(d, e));
    return clamp(c, lo - (hi - lo) * 0.3, hi + (hi - lo) * 0.3);
}

// Distance right from the depth buffer, with the far plane. It has to be exact: a wrong or cut off part of a thousandth
// lets the past lag behind in a fast flight
float away_at(float2 uv)
{
    float w = 1.0 - tex2Dlod(s1, float4(uv, 0, 0)).r;
    return w < 1e-7 ? 60000 : min(g_print.z / (w + g_print.w), 60000);
}

// Way of a point of the resting world since the last picture. z: distance now, then_z: distance then
float2 way_of(float2 real, float z, out float then_z)
{
    float4 p = float4((real.x * 2 - 1) * g_cam.x * z, (1 - real.y * 2) * g_cam.y * z, z, 1);
    float3 q = float3(dot(g_move[0], p), dot(g_move[1], p), dot(g_move[2], p));
    then_z = q.z;
    return q.z > 0.01 ? float2(q.x / (q.z * g_cam.z) * 0.5 + 0.5, 0.5 - q.y / (q.z * g_cam.w) * 0.5) - real : 9;
}

// s0 picture, s1 depth buffer, s2 motion of figures and parts (z = 0: none), s3 all pictures so far,
// s4 the last picture: nearest distance around every point (below 0: nothing thin, it cannot be missed), for how many
// pictures it is missing (-1: a figure is here or right beside), s5 figures (w 0.5 to 2.5)
// A figure whose way is not known
bool lost_at(float2 uv) { return abs(tex2Dlod(s5, float4(uv, 0, 0)).w - 1.5) < 1 && tex2Dlod(s2, float4(uv, 0, 0)).z < 0.5; }
bool figure_at(float2 uv) { return abs(tex2Dlod(s5, float4(uv, 0, 0)).w - 1.5) < 1; }

struct sums { float4 all : COLOR0; float4 near_z : COLOR1; };

sums ps_sum(float2 uv : TEXCOORD0)
{
    // At an edge the nearer side decides about the motion, so it takes its background along. On a plane 1 / distance is
    // linear: only what stands out from it is an edge. Otherwise a slanted wall would always take the motion of the
    // point beside, and the past would creep.
    float2 at = uv;
    float z = away_at(uv);
    float far_z = z;
    float mine = 1 / z, best = mine;
    [loop] for (int k = 0; k < 4; ++k) {  // the ink reaches two pixels around an edge
        float2 d = g_size.xy * (k < 2 ? float2(k ? 1 : -1, 1) : k < 3 ? float2(2, 0) : float2(0, 2));
        float one = 1 / away_at(uv + d), two = 1 / away_at(uv - d);
        far_z = max(far_z, 1 / min(one, two));
        float edge_at = mine * 1.03 + abs(mine - min(one, two));
        if (one > edge_at && one > best) { best = one; at = uv + d; }
        if (two > edge_at && two > best) { best = two; at = uv - d; }
    }
    z = 1 / best;
    float near_z = z;
    float4 own = tex2Dlod(s2, float4(at, 0, 0));
    float then_z = z;
    float2 way = way_of(uv - g_set.xy, z, then_z);
    if (own.z > 0.5) {
        way = own.xy;
        then_z = z;
    }
    if (all(abs(way * g_size.zw) < 0.02)) way = 0;

    // Is a figure here? Seen a little wider now than remembered for the next picture: an edge that only moves with the
    // offset of the picture must not count as a figure that has left.
    float person = figure_at(uv) ? 2 : 0, thin = 0, lost = lost_at(uv) ? 1 : 0;
    [loop] for (int n = 0; n < 4; ++n) {
        float2 d = g_size.xy * (n < 2 ? float2(n ? 1 : -1, 1) : n < 3 ? float2(1, 0) : float2(0, 1));
        if (figure_at(uv + d * 2) || figure_at(uv - d * 2)) person = 2;
        if (lost_at(uv + d * 2) || lost_at(uv - d * 2)) lost = 1;
        if (person < 1 && (figure_at(uv + d * 3) || figure_at(uv - d * 3))) person = 1;
        // thin: a few pixels further it is far away on both sides
        if (n > 1 && max(1 / away_at(uv + d * 5), 1 / away_at(uv - d * 5)) * 1.1 < best) thin = 1;
    }
    if (own.z > 0.5 || person > 0) thin = 0;

    // There was something nearer at this place. Either it has moved on and what is seen now is new, or it is so thin (a
    // lamp post far away, a wire) that this picture has missed it. Then it has to move like this place does, and it
    // stays for a few pictures.
    float2 before = tex2Dlod(s4, float4(uv + way, 0, 0)).rg;
    float shown = 0, missing = 0;
    float edge = far_z > near_z * 1.1 + 0.2 ? 1 : 0;
    // A figure is gone from here, however close to the ground it was
    if (before.y < -0.5 && person < 0.5) shown = 1;
    else if (abs(before.x) < near_z * then_z / z * 0.93 - 0.1) {
        float unused;
        float2 other = way_of(uv - g_set.xy, abs(before.x), unused);
        float2 apart = (other - way) * g_size.zw;
        if (before.x > 0 && dot(apart, apart) < 0.6 && before.y < g_tune.z) {
            missing = before.y + 1;
            way = other;
            near_z = before.x;
            edge = 1;
            thin = 1;
        }
        else shown = 1;
    }
    // Its past lies somewhere else, and nobody knows where
    shown = max(shown, lost);
    float2 from = uv + way;

    float4 mid = tex2Dlod(s0, float4(uv, 0, 0));
    float3 mean = 0, square = 0, soft = 0;
    float2 dots = mid.a;
    float dark = 9, light = 0;
    [loop] for (int y = -1; y <= 1; ++y)
        [loop] for (int x = -1; x <= 1; ++x) {
            float4 c = tex2Dlod(s0, float4(uv + g_size.xy * float2(x, y), 0, 0));
            float3 t = to_tone(c.rgb);
            mean += t;
            square += t * t;
            soft += c.rgb * (x == 0 ? 2 : 1) * (y == 0 ? 2 : 1);
            dots = float2(min(dots.x, c.a), max(dots.y, c.a));
            dark = min(dark, t.x);
            light = max(light, t.x);
        }
    mean /= 9;
    soft /= 16;
    float3 spread = sqrt(max(square / 9 - mean * mean, 0));

    // Has something else come to this place? The new picture is compared with the past, both blurred. Its offset of half
    // a pixel moves an edge by up to a quarter of the contrast, only more than that is a change.
    float3 been = 0;
    float low = 9, high = 0;
    [loop] for (int j = 0; j < 4; ++j) {
        float3 c = tex2Dlod(s3, float4(from + g_size.xy * float2(j % 2 ? 0.5 : -0.5, j > 1 ? 0.5 : -0.5), 0, 0)).rgb;
        been += c * 0.25;
        low = min(low, luma(c));
        high = max(high, luma(c));
    }
    float3 gap = abs(soft - been);
    float contrast = max(light - dark, (high - low) * 1.3);
    float most = max(gap.r, max(gap.g, gap.b));
    float news = smoothstep(g_tune.x, g_tune.y, (most - 0.012) / (contrast + 0.03));
    // thin things come and go with the offset of the picture
    news = max(news * (1 - g_tune.w * edge), shown);
    float none = (g_set.z > 0.5 || any(from < 0) || any(from > 1)) ? 1 : 0;

    float4 old = past(from);
    float3 tone = to_tone(old.rgb);
    float3 room = spread * 1.1 + 0.004;
    float3 away = tone - mean;
    float3 part = abs(away) / room;
    float3 kept = mean + away / max(1, max(part.x, max(part.y, part.z)));
    tone = lerp(tone, kept, news);
    float want = lerp(old.a, clamp(old.a, dots.x, dots.y), news);

    float3 now = mid.rgb;
    float fresh = max(news, none);
    [branch] if (fresh > 0.05) now = lerp(now, smooth_edges(uv, now), fresh);
    // The longer the way, the more often the past was read between its pixels: rely on it less, it gets soft
    float pace = saturate(length(way * g_size.zw) / 40);
    float share = max(max(none, shown), lerp(g_set.w * (1 + pace), 0.45, news));
    sums o;
    o.all = float4(lerp(from_tone(tone), now, share), lerp(want, mid.a, share));
    o.near_z = float4(thin > 0.5 ? near_z : -near_z, person > 1.5 ? -1 : missing, 0, 0);
    return o;
}

// The finished picture: a little sharper, then the printed dots, which stay fixed to the screen.
// s0 sum, s1 glow, s2 wide glow
float4 ps_print(float2 uv : TEXCOORD0) : COLOR
{
    float2 px = g_size.xy;
    float4 m = tex2Dlod(s0, float4(uv, 0, 0));
    float3 c = m.rgb;
    [branch] if (g_print.x > 0) {
        float3 a = tex2Dlod(s0, float4(uv - float2(px.x, 0), 0, 0)).rgb, b = tex2Dlod(s0, float4(uv + float2(px.x, 0), 0, 0)).rgb;
        float3 d = tex2Dlod(s0, float4(uv - float2(0, px.y), 0, 0)).rgb, e = tex2Dlod(s0, float4(uv + float2(0, px.y), 0, 0)).rgb;
        float3 lo = min(c, min(min(a, b), min(d, e))), hi = max(c, max(max(a, b), max(d, e)));
        c = clamp(c + (c - (a + b + d + e) * 0.25) * g_print.x, lo, hi);
    }

    [branch] if (g_print.y > 0) {
        float3 glow = tex2Dlod(s1, float4(uv, 0, 0)).rgb * 0.7 + tex2Dlod(s2, float4(uv, 0, 0)).rgb * 0.9;
        float l = luma(c);
        float size = 7.0 * g_size.w / 1440.0;
        float2 p = uv * g_size.zw / size;
        float2 q = float2(p.x + p.y, p.x - p.y) * 0.70710678;
        float away = length(frac(q) - 0.5);
        float want = saturate(m.a * 2 - 1);
        float dots = smoothstep(0.06, -0.06, away - 0.46 * want);
        c = lerp(c, c * float3(0.72, 0.62, 0.86), saturate(dots * 0.75 * g_print.y) * smoothstep(0.01, 0.03, want));
        float lit_dots = smoothstep(0.06, -0.06, away - 0.5 * saturate(luma(glow) * 1.6)) * saturate(m.a * 2);
        c += glow * lit_dots * 0.35 * g_print.y * smoothstep(0.85, 0.35, l);
    }
    return float4(saturate(c), 1);
}
)hlsl";
