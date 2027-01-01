#pragma once

// Shaders of the simplified city with simple facades (city_boxes.cpp, [Render] FarFacades), compiled at start with
// d3dcompiler_47.dll. The vertex part gives the same places and colours as the shaders without facades.
//
// The pattern is computed from the place on the wall: floors of about 3.5 m, columns of 2 to 4 m, four kinds of facades.
// Every edge is a pulse averaged over the width of the pixel, so nothing flickers: far away the pattern turns into its
// mean, and it is built such that this mean is exactly the colour of the box. Only lit windows add light.
//
// Constants of the vertex shaders: c96-c99 view, c100-c103 brightness by height, c104 its scale, c105 walls, c106 roof,
// c107 dots (or unused), c108 + boxes. Parts of landmarks: c108 anchor - eye, c109 anchor and number, c110 dots.
// Pixel shaders: c210 = share of night, share of lit windows, brightness of lit windows, strength.
inline constexpr const char *CITY_FACADES_HLSL = R"hlsl(
float4 clip_rows[4] : register(c96);
float4 shades[4] : register(c100);
float4 shade_scale : register(c104);
float4 wall_color : register(c105);
float4 roof_color : register(c106);
float4 facade : register(c210);

struct varying {
    float4 place : POSITION;
    float4 color : TEXCOORD0;  // w = roof
    float4 wall : TEXCOORD1;   // x, z, height in metres inside of the box, number of the building
    float4 size : TEXCOORD2;   // half width x, half width z, height
    float4 dots : TEXCOORD3;
};

float4 shade_at(float height)
{
    float level = clamp((height + shade_scale.y) * shade_scale.x * shade_scale.z, 0, shade_scale.w);
    return shades[(int)floor(level + 0.0001)];
}

float4 to_view(float3 p)
{
    float4 q = float4(p, 1);
    return float4(dot(q, clip_rows[0]), dot(q, clip_rows[1]), dot(q, clip_rows[2]), dot(q, clip_rows[3]));
}

float4 dot_place(float4 view, float4 scale, float limit)
{
    return float4(view.x * scale.x + view.y * scale.y, view.x * scale.z + view.y * scale.w, view.w, limit);
}

#ifdef DOTS
#define STEP 4
#define REGISTERS 144
#else
#define STEP 3
#define REGISTERS 147
#endif
float4 boxes[REGISTERS] : register(c108);
float4 dots_scale : register(c107);

varying vs_box(float3 at : POSITION, float2 info : TEXCOORD0)
{
    varying o;
    int i = (int)(info.x / 3 * STEP + 0.5);
    float4 a = boxes[i];
    float4 turn = boxes[i + 1];
    float4 c = boxes[i + 2];
    float3 p = a.xyz + float3(at.x * turn.x + at.z * turn.z, at.y * c.x, at.x * turn.y + at.z * turn.w);
    o.place = to_view(p);

    float number = floor(a.w / 4);
    float3 tint = float3(a.w - number * 4, c.yz);
    float3 walls = (shade_at(at.y * c.x + c.w) * wall_color).rgb * tint;
    o.color = info.y > 0.5 ? float4(roof_color.rgb, 1) : float4(walls, 0);

    float2 half_size = float2(length(turn.xy), length(turn.zw));
    o.wall = float4(at.x * half_size.x, at.z * half_size.y, (at.y + 1) * c.x, number);
    o.size = float4(half_size * abs(at.xz), 2 * c.x, 0);
#ifdef DOTS
    o.dots = dot_place(o.place, dots_scale, boxes[i + 3].x);
#else
    o.dots = 0;
#endif
    return o;
}

float4 anchor_eye : register(c108);
float4 anchor : register(c109);       // xyz, number of the building (negative: no windows)
float4 part_dots : register(c110);
float4 part_limit : register(c111);

varying vs_part(float3 at : POSITION)
{
    varying o;
    o.place = to_view(at - anchor.xyz + anchor_eye.xyz);
    o.color = float4((shade_at(at.y) * wall_color).rgb, 0);
    o.wall = float4(at - anchor.xyz, anchor.w);
    o.size = float4(anchor.y, 0, 0, 0);
#ifdef DOTS
    o.dots = dot_place(o.place, part_dots, part_limit.x);
#else
    o.dots = 0;
#endif
    return o;
}

// Share of the pixel around x (width w) that lies between a and b of every unit
float pulse(float x, float a, float b, float w)
{
    w = max(w, 0.001);
    float2 t = float2(x - w * 0.5, x + w * 0.5);
    float2 f = floor(t) * (b - a) + clamp(frac(t) - a, 0, b - a);
    return saturate((f.y - f.x) / w);
}

float noise(float3 p)
{
    p = frac(p * float3(0.1031, 0.1130, 0.0973));
    p += dot(p, p.yzx + 33.33);
    return frac((p.x + p.y) * p.z);
}

// uv: columns and floors, w: width of the pixel in both, kind 0-3
float3 with_windows(float3 color, float2 uv, float2 w, float kind, float number, float strength)
{
    // open part of a column and of a floor
    float4 open = kind < 1 ? float4(0.20, 0.80, 0.26, 0.80)    // single windows
                : kind < 2 ? float4(0.02, 0.98, 0.34, 0.86)    // bands
                : kind < 3 ? float4(0.24, 0.80, 0.08, 0.92)    // upright strips
                           : float4(0.10, 0.94, 0.14, 0.94);   // glass front
    float across = pulse(uv.x, open.x, open.y, w.x);
    float glass = across * pulse(uv.y, open.z, open.w, w.y);
    float shade = across * pulse(uv.y, open.w - 0.12, open.w, w.y);
    float glass_mean = (open.y - open.x) * (open.w - open.z);
    float shade_mean = (open.y - open.x) * 0.12;

    // Panes reflect the sky, the wall around them gets darker by as much: the mean stays.
    float light = dot(color, float3(0.3, 0.5, 0.2));
    float3 pane = lerp(color, float3(0.50, 0.86, 1.42) * light, 0.5) * (kind < 1 ? 0.80 : 1.22);
    float3 change = (pane - color * (kind < 1 ? 1.12 : 0.70)) * (glass - glass_mean) - color * 0.45 * (shade - shade_mean);

    // Single windows are lit at night. Where they are too small to be seen, their mean remains.
    float share = facade.y * (0.6 + 0.8 * frac(number * 0.37));
    float2 cell = floor(uv);
    float chance = noise(float3(cell + 7.5, number + 3));
    float seen = saturate(1.6 - 2 * max(w.x, w.y));
    float lit = lerp(share, step(chance, share), seen);
    float3 lamp = lerp(float3(1.0, 0.70, 0.34), float3(1.0, 0.92, 0.66), frac(chance * 91.7));
    return color + (change + lamp * (lit * glass * facade.z)) * strength;
}

float4 finish(float3 color, float4 dots)
{
#ifdef DOTS
    float2 p = frac(dots.xy / dots.z) - 0.5;
    clip(dots.w - dot(p, p));
#endif
    return float4(saturate(color), 1);
}

float4 ps_box(varying i) : COLOR
{
    // The wall is the one of the four that this place is nearer to. Derivatives before the choice: no seams.
    float2 widths = float2(length(float2(ddx(i.wall.x), ddy(i.wall.x))), length(float2(ddx(i.wall.y), ddy(i.wall.y))));
    float high = length(float2(ddx(i.wall.z), ddy(i.wall.z)));
    float2 left = i.size.xy - abs(i.wall.xy);
    bool side = left.x < left.y;  // wall towards x
    float along = side ? i.wall.y : i.wall.x;
    float width = side ? widths.y : widths.x;
    float reach = side ? i.size.y : i.size.x;

    float number = floor(i.wall.w + 0.5);
    float kind = floor(frac(number * 0.618) * 4);
    float columns = max(1, floor(2 * reach / (2.6 + 1.4 * frac(number * 0.29)) + 0.5));
    float floors = max(1, floor(i.size.z / 3.5 + 0.5));
    float2 uv = float2((along / (2 * reach) + 0.5) * columns, i.wall.z / i.size.z * floors);
    float2 w = float2(width / (2 * reach) * columns, high / i.size.z * floors);

    float strength = facade.w * (1 - i.color.w) * saturate((i.size.z - 5) / 4) * saturate((2 * reach - 3) / 3);
    float3 color = with_windows(i.color.rgb, uv, w, kind, number + (side ? 40 : 0), strength);
    return finish(color, i.dots);
}

float4 ps_part(varying i) : COLOR
{
    float3 dx = ddx(i.wall.xyz);
    float3 dy = ddy(i.wall.xyz);
    float3 n = abs(normalize(cross(dx, dy) + float3(0, 1e-9, 0)));
    bool side = n.x > n.z;
    float number = floor(i.wall.w + 0.5);
    float bay = 2.6 + 1.4 * frac(abs(number) * 0.29);
    float2 uv = float2((side ? i.wall.z : i.wall.x) / bay, (i.wall.y + i.size.x) / 3.5);
    float2 w = float2(side ? length(float2(dx.z, dy.z)) : length(float2(dx.x, dy.x)), length(float2(dx.y, dy.y))) / float2(bay, 3.5);
    float kind = floor(frac(abs(number) * 0.618) * 4);
    float strength = facade.w * saturate((0.75 - n.y) * 8) * (number >= 0 ? 1 : 0);
    return finish(with_windows(i.color.rgb, uv, w, kind, abs(number), strength), i.dots);
}
)hlsl";
