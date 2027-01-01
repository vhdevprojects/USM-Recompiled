#pragma once

// Battle damage of the living suits (kind symbiote): Venom, Carnage and the black suits. look.cpp appends this text to
// look_shader.h, it uses skin(), vs_figure(), shade_figure() and openings() from there. The pictures come from
// mods\suits\_base\damage_venom, damage_carnage and damage_symbiote_black, made by work\bd-symbiote\tools\bake.js.
inline constexpr char SYMBIOTE_HLSL[] = R"hlsl(
// The distance from four neighbours: the steps of the compressed picture made the edge jagged where the skin is stretched
float soft_distance(sampler2D s, float2 spot)
{
    const float4 STEP = float4(0.9, 0.9, -0.9, 0.9) / 2048;
    return (tex2D(s, spot + STEP.xy).r + tex2D(s, spot - STEP.xy).r + tex2D(s, spot + STEP.zw).r + tex2D(s, spot - STEP.zw).r) * 0.25;
}

tear living_openings(float2 spot, float3 place, float3 open)
{
    tear r;
    float4 grow = tex2D(s7, spot);
    float3 d = (float3(soft_distance(s3, spot), soft_distance(s4, spot), soft_distance(s5, spot)) - 0.5) * 0.04;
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

float4 f_mass : register(c217);     // colour of the living mass as it is painted, w: width of the swollen lip in metres
float4 f_mass_head : register(c216); // the same for the head, w: size of the bind pose against the pictures (Carnage 1.8)
float4 f_gloss : register(c218);    // colour of its highlights, w: 1 = light mass (Anti-Venom): soft shading, no black ink
float4 f_living : register(c219);   // HeadFrom, HeadSide (99 = none), phase of the trembling (radians), size of the trembling (metres)
float4 v_strand_body : register(c210);  // openings of the body, w: phase of the swinging (radians)
float4 v_strand_head : register(c211);  // openings of the head, w: size of the swinging (share of the length)
float4 v_strand_more : register(c212);  // HeadFrom, HeadSide, swing of the free strands (1, 2 in Carnage's rampage), smallest radius / distance
float4 v_strand_line : register(c213);  // x: outline in metres, 0 = the strand itself
float4 v_tube[96] : register(c100);     // for every strand of the piece, x: how far it is stretched, 1 = as in the bind pose

// Distance to the openings that show the inside. x: all levels, y: level 2 and 3 only
float2 living_edge(tear r, float2 spot, float3 open)
{
    float2 hi = (float2(tex2D(s4, spot).r, tex2D(s5, spot).r) - 0.5) * 0.04;
    float2 grow = tex2D(s7, spot).gb;
    float2 front = (grow - open.yz * 1.06 + 0.02) / (max(fwidth(grow), 0.004) / (r.px * 1.4));
    front = open.yz > 0.995 ? -1 : (open.yz < 0.004 ? 1 : front);
    hi = max(hi, front);
    hi.x += saturate(open.z * 2 - 1) * 0.04;
    // slow life of the edge. It must not open what is closed
    float live = f_living.w * sin(f_living.z + r.wide * 25);
    float2 d = float2(r.d, min(hi.x, hi.y));
    return d < 0.02 ? d + live * saturate(open.x * 4) : d;
}

bool in_head(float3 place) { return place.y > f_living.x && abs(place.x) < f_living.y; }

figure_pixel ps_symbiote_torn(torn_out v, float2 px : VPOS)
{
    float4 t = tex2D(s0, v.f.uv);
    float4 m = tex2D(s1, v.f.sphere.xy);
    bool eye = abs(f_cloth_b.w - 2) < 0.5;     // f_cloth_b.w: 2 = eyes, 4 = teeth and gums, both belong to the head
    bool tooth = f_cloth_b.w > 3.5;
    bool head = in_head(v.place) || eye || tooth;
    v.place /= f_mass_head.w;
    v.f.view /= f_mass_head.w;  // only for the slope, put back below
    float3 open = head ? f_open_head.xyz : f_open_body.xyz;
    tear r = living_openings(v.spot, v.place, open);
    float2 e = living_edge(r, v.spot, open);
    float d = e.x;
    float aa = clamp(fwidth(d) * 0.7, r.px * 0.25, r.px * 1.5);

    // The slope from smaller pictures: the steps of the compressed distance would make it restless
    float ds = d;
    if (all(saturate(open - 0.004) * saturate(0.995 - open) <= 0)) {
        float3 near_by = (float3(tex2Dbias(s3, float4(v.spot, 0, 2.5)).r, tex2Dbias(s4, float4(v.spot, 0, 2.5)).r, tex2Dbias(s5, float4(v.spot, 0, 2.5)).r) - 0.5) * 0.04;
        near_by = open > 0.5 ? near_by : 1;
        near_by.x += saturate(open.y * 2 - 1) * 0.04;
        near_by.y += saturate(open.z * 2 - 1) * 0.04;
        ds = min(near_by.x, min(near_by.y, near_by.z));
    }
    float3 px_x = ddx(v.place), px_y = ddy(v.place), across = cross(px_x, px_y);
    float3 slope = (ddx(ds) * cross(px_y, across) + ddy(ds) * cross(across, px_x)) / max(dot(across, across), 1e-16);
    slope /= max(length(slope), 0.6);
    // the same in view space, for the round lip
    float3 vx = ddx(v.f.view), vy = ddy(v.f.view), va = cross(vx, vy);
    float3 bend = (ddx(ds) * cross(vy, va) + ddy(ds) * cross(va, vx)) / max(dot(va, va), 1e-16);
    bend /= max(length(bend), 0.6);

    float4 a = tex2D(s8, v.spot), b = tex2D(s9, v.spot);
    float2 come = saturate((open.yz - 0.42) / 0.55);
    come.x *= saturate(1 - open.z * 1.7);
    float2 seen = smoothstep(0.35, 0.65, float2(a.g, b.g)) * (float2(a.b, b.b) <= come * 1.02) * (come > 0.001);
    float4 top = seen.y >= seen.x ? b : a;
    float cover = max(seen.x, seen.y);
    int kind = (int)(top.r * 5 + 0.5);         // 0 mass, 2 vein on the skin, 4 shadow on the skin

    // the head is really open: face.mesh lies below. Teeth go as a whole, they have a strip of their own in the pictures
    if (head && open.y > 0) clip(e.y + 0.0022);

    float to_paint = f_cloth_a.w;
    float3 mass = head ? f_mass_head.rgb : f_mass.rgb;
    float lip = f_mass.w * (0.75 + 0.6 * r.wide);
    float ink_width = max(0.0013, r.px * 0.6);
    float3 paint = 0;
    float painted = 0, living = 0, round = 0, bare = 0;

    // --- outside: the swollen lip, folds and highlights of the mass
    if (!tooth) {
        living = 1 - smoothstep(lip * 0.85, lip * 1.35, ds);
        float x = (ds / lip - 0.42) / 0.42;
        round = 2 * x * exp(-x * x) * 1.45 * living;
        if (cover > 0.5 && kind == 0 && d >= 0 && !eye) {
            if (top.a < 0.25) { paint = 0.02; painted = 1; }
            else if (top.a > 0.75) { paint = lerp(mass * 1.4, f_gloss.rgb, 0.55); painted = 1; }
            else living = 1;
        }
    }

    // --- inside
    if (d < 0 && !tooth) {
        painted = 1;
        float muscle = tex2D(s6, v.spot).r;
        if (e.y > 0) {
            // level 1: the mass has only parted, strands lie side by side in the slit
            float at = (v.place.x * 0.35 + v.place.y + v.place.z * 0.3 + 0.007 * sin(v.place.x * 60) + 0.005 * sin(v.place.y * 75)) / 0.034 + r.wide * 1.2 + 0.5 * sin(v.place.x * 47 + v.place.y * 31);
            float strand = abs(frac(at) - 0.5) * 2;
            bool gap = strand > 0.34;
            paint = gap || d > -0.0022 ? mass * 0.13 : mass * 1.5;
            // In the middle the skin shines through, otherwise the slit is lost from a distance
            if (gap && d < -0.0036 && strand > 0.46 && !head) paint = lerp(float3(0.300, 0.180, 0.150), float3(0.560, 0.385, 0.305), smoothstep(0.30, 0.80, muscle)), bare = 1;
        } else {
            // lit: as the skin in face.dds. The game doubles its light, brighter colours turn white
            paint = lerp(float3(0.420, 0.270, 0.220), float3(0.590, 0.405, 0.318), smoothstep(0.60, 0.90, muscle));
            paint = lerp(float3(0.165, 0.072, 0.080), paint, smoothstep(0.10, 0.42, muscle));
            if (cover > 0.5 && kind == 4) paint *= float3(0.62, 0.50, 0.58);
            if (cover > 0.5 && kind == 2) paint = float3(0.050, 0.028, 0.058);
            // thickness of the mass, seen from inside
            float wall = 0.0022 + 0.0035 * r.wide + 0.0045 * max(0, dot(slope, float3(-0.5, 0.86, 0)));
            bare = d <= -wall;
            if (d > -wall) paint = mass * (d > -wall * 0.45 ? 0.45 : 0.12);
        }
    }
    float ink = tooth ? 0 : 1 - smoothstep(ink_width * 0.6 - aa, ink_width * 0.6 + aa, abs(d));
    paint = lerp(paint, 0.02, ink);
    painted = max(painted, ink);
    living *= 1 - painted;

    // The light contains the tint of the material and is cut off at 1: take it out there, as for the cloth
    bool lit_by_game = f_kind.z > 0.5;
    float own = max(painted, living);
    float factor = lit_by_game ? 1 : to_paint;
    v.f.view *= f_mass_head.w;
    figure_out f = v.f;
    if (lit_by_game) {
        float k = lerp(1, to_paint, own);
        f.full.rgb *= k;
        f.ambient *= k;
    }
    t.rgb = lerp(lerp(t.rgb, mass * factor, living), paint * factor, painted);
    if (living > 0.01) {
        // The mass takes the light like the figure: bent normal, black ink of the suit
        float3 n = normalize(v.f.normal) + bend * round;
        f.normal = normalize(n);
        f.sphere.xy += (f.normal.xy - normalize(v.f.normal).xy) * float2(0.5, -0.5);
        m = tex2D(s1, f.sphere.xy);
        t.a = lerp(t.a, f_gloss.w > 0.5 ? 0.5 : 0, living);
    }
    if (painted > 0.5) t.a = 1;
    figure_pixel o = shade_figure(f, px, t, m, painted);
    // Skin in the sun stays skin: warm light on it would turn yellow, then white. Paler than painted, because the
    // colours of the finished picture are raised (otherwise it is orange)
    float glow = luma(o.color.rgb);
    float3 skin_tone = paint / max(luma(paint), 0.02);
    float3 calm = lerp(o.color.rgb, skin_tone * float3(1.06, 1.31, 1.40) * min(glow, 0.46), smoothstep(0.26, 0.46, glow));
    o.color.rgb = lerp(o.color.rgb, calm, bare * (1 - ink));
    // hard comic highlight, only on the round lip: flat faces would light up as a whole
    float shine = dot(normalize(f.normal), normalize(float3(-0.40, 0.60, -1.2)));
    float bright = lit_by_game ? saturate(0.35 + luma(f.full.rgb)) : 1;
    bright *= 0.85 - 0.35 * f_time.y;
    o.color.rgb = lerp(o.color.rgb, f_gloss.rgb * bright, smoothstep(0.955, 0.970, shine) * living * (abs(round) > 0.25));
    return o;
}

// Outline of the game with the hole of the mask
float4 ps_symbiote_outline(torn_out v) : COLOR
{
    float3 open = f_open_head.xyz;
    tear r = living_openings(v.spot, v.place / f_mass_head.w, open);
    bool head = in_head(v.place) || abs(f_cloth_b.w - 2) < 0.5 || f_cloth_b.w > 3.5;
    clip(head && open.y > 0 && living_edge(r, v.spot, open).y < 0 ? -1 : 1);
    return f_line;
}

// Strands (strands.mesh, work\bd-sym-code\tools\geo.js). uv.x: number of the strand in its piece + way along it 0..0.999,
// uv.y: (level - 1 + f) / 3, length of the normal = radius
struct strand_out {
    figure_out f;
    float3 way : TEXCOORD7;     // way along the strand, thickness 0..1, 1 = head
};

strand_out vs_strand(figure_in v)
{
    float y = v.uv.y * 3, f = frac(y), x = saturate(frac(v.uv.x) / 0.999);
    float stretch = v_tube[(int)floor(v.uv.x)].x;
    int level = (int)min(floor(y), 2);
    bool head = v.pos.y > v_strand_more.x && abs(v.pos.x) < v_strand_more.y;
    float3 open = head ? v_strand_head.xyz : v_strand_body.xyz;
    float p = level == 0 ? open.x : (level == 1 ? open.y : open.z), next = level == 0 ? open.y : (level == 1 ? open.z : 0);
    // what reaches across waits until something is open below it
    float thick = saturate((f < 0.25 ? p : p - 0.25) * 6) * (1 - saturate(next * 2.2)), middle = 1 - abs(2 * x - 1), swing = 0;
    if (f < 0.25) {                                  // whips and drops: grow out of the edge
        thick *= saturate((p * 1.25 - x) / 0.25);
        swing = x * x;
    } else {
        if (f < 0.5) {                               // stretched across for good, thicker at first
            thick *= 1 + 0.7 * (1 - p);
            swing = middle * 0.3;
        } else {                                     // tears while the opening grows, both ends run back
            float snap = 0.40 + (f - 0.5) * 1.1, back = saturate((p - snap) / 0.14);
            thick *= p < 0.995 ? saturate((1 - middle - back * 1.02 + (back > 0 ? 0 : 0.3)) / 0.25) * (1.25 - 0.8 * saturate(p / snap) * middle) : 0;
        }
        // An arm or a leg pulls it long: thinner, then it tears in the middle
        float torn = saturate((stretch - 1.55) / 0.40);
        thick *= saturate((1 - middle - torn * 1.02 + (torn > 0 ? 0 : 0.3)) / 0.25) / sqrt(max(stretch, 1));
    }
    if (v_strand_more.z > 1.5 && f >= 0.25) thick = 0;  // the whole suit with his whips out
    float radius = length(v.normal);
    float3 out_dir = v.normal / max(radius, 1e-6);
    float3 middle_line = v.pos.xyz - v.normal;
    float phase = v_strand_body.w + f * 40;
    middle_line += float3(sin(phase - x * 4), 0.4 * sin(phase * 0.83 + 1), cos(phase * 0.91 - x * 3)) * swing * v_strand_head.w * 0.12 * (f < 0.25 ? v_strand_more.z : 1);
    // never thinner than a pixel or so, else it flickers
    float4 at;
    float3 n;
    v.normal = out_dir;
    skin(v, at, n);
    float least = min(v_strand_more.w * max(dot(at, v_reg[3]), 0.1), 0.006) * saturate(thick * 4);
    v.pos.xyz = middle_line + out_dir * (max(radius * thick, least) + v_strand_line.x);
    strand_out o;
    o.f = vs_figure(v);
    if (thick < 0.03) o.f.pos = float4(2, 2, 2, 1);  // nothing to draw
    o.way = float3(x, thick, head ? 1 : 0);
    return o;
}

figure_pixel ps_strand(strand_out v, float2 px : VPOS)
{
    clip(v.way.y - 0.03);
    float4 t = float4(v.way.z > 0.5 ? f_mass_head.rgb : f_mass.rgb, f_gloss.w > 0.5 ? 0.5 : 0);
    // Carnage: dark stripes along the whip (f_cloth_b.w = 5 for him, otherwise 0)
    if (f_cloth_b.w > 4.5 && sin(v.way.x * 26) > 0.55) t.rgb *= 0.25;
    if (f_kind.z > 0.5) {
        v.f.full.rgb *= f_cloth_a.w;
        v.f.ambient *= f_cloth_a.w;
    } else {
        t.rgb *= f_cloth_a.w;
    }
    figure_pixel o = shade_figure(v.f, px, t, tex2D(s1, v.f.sphere.xy), 0);
    float shine = dot(normalize(v.f.normal), normalize(float3(-0.40, 0.60, -1.2)));
    float bright = f_kind.z > 0.5 ? saturate(0.35 + luma(v.f.full.rgb)) : 1;
    bright *= 0.85 - 0.35 * f_time.y;
    o.color.rgb = lerp(o.color.rgb, f_gloss.rgb * bright, smoothstep(0.955, 0.970, shine));
    return o;
}

float4 ps_strand_line(strand_out v) : COLOR
{
    clip(v.way.y - 0.03);
    return float4(0.012, 0.010, 0.016, 1);
}
)hlsl";
