#include "suit_flame.h"

#include "city_pose.h"
#include "controller_ini.h"
#include "daytime.h"
#include "look.h"
#include "look_temporal.h"
#include "render_choice_api.h"
#include "ui_canvas.h"

#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <utility>
#include <vector>

// Tongues rise from the skull. Everything of a tongue follows from its number and the time, only the speed of the head is
// remembered: a jump of the hero, a new costume or a loaded game cannot leave anything behind.
//
// Shapes: mods\suits\_base\flame.dds, 4 x 2 cells, grey = heat, alpha = outline, drawn by work\ultra\flame\tools\shapes.js.
// The colour is mixed by the texture stage: heat between the colour of the edge (of the vertex) and that of the core.

namespace {

using city_pose::cross;
using city_pose::dot;
using city_pose::length;
using city_pose::unit;
using city_pose::vec;

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

uint32_t call_target(uint32_t address)
{
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + mem<uint32_t>(address + 1) : 0;
}

constexpr float PI = 3.14159265f;

// The standing figure as the bone of the head sees it: rows for x (left), y (up), z (forward), then the origin
struct skull_t {
    int bone;
    float bind[4][3];
    vec middle, size;  // of the skull, in the standing figure
    vec eye;           // the left one
};
constexpr skull_t SPIDER{5,
                         {{0, -1, 0}, {-0.95227f, 0, 0.30524f}, {-0.30524f, 0, -0.95227f}, {0.5520f, 0, -0.09918f}},
                         {0, 0.672f, 0.103f},
                         {0.102f, 0.126f, 0.112f},
                         {0.040f, 0.655f, 0.196f}};

struct head_t {
    const void *key = nullptr;
    suit_flame::style_t style;
    IDirect3DTexture9 *picture = nullptr;
    vec at, x, y, z;     // middle of the skull, axes of the head in the world
    vec eye[2];
    vec size, jaw;       // half sizes; corner of the jaw as seen from the middle, only with a head of its own
    bool fresh = false;  // belongs to the picture that is being made
    vec speed;           // smoothed
    float seen = 0;      // time of the last step
    bool known = false;
};

struct vertex {
    float x, y, z;
    D3DCOLOR color;
    float u, v;
};

struct {
    bool installed = false;
    bool log = false;
    int64_t shaping = 0;   // ticks for the shapes alone, for the log
    head_t heads[2];
    float clock = 0;       // seconds, stands still with the world
    float last_time = 0;
    // Corners and what they are joined to. The light first, then the flames
    std::vector<vertex> glow, flames;
    std::vector<uint16_t> glow_index, flame_index;
} g;

float world_time()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 ? mem<float>(world + 0x160) : 0;
}

float noise(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu;
    h = (h ^ h >> 15) * 0x2C1B3C6Du;
    h = (h ^ h >> 12) * 0x297A2D39u;
    return static_cast<float>((h ^ h >> 15) & 0xFFFFFF) / 16777216.0f;
}

float ramp(float from, float to, float x)
{
    x = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return x * x * (3 - 2 * x);
}

D3DCOLOR color_of(uint32_t a, uint32_t b, float t, float alpha)
{
    uint32_t out = static_cast<uint32_t>(std::clamp(alpha, 0.0f, 1.0f) * 255) << 24;
    for (const int shift : {0, 8, 16}) {
        const float x = static_cast<float>(a >> shift & 0xFF), y = static_cast<float>(b >> shift & 0xFF);
        out |= static_cast<uint32_t>(x + (y - x) * t) << shift;
    }
    return out;
}

// Soft round light towards the camera
void add_glow(vec at, vec eye, float size, uint32_t color, float strength)
{
    constexpr int CORNERS = 20, RINGS = 4;
    static const auto s_circle = [] {
        std::array<std::pair<float, float>, CORNERS> out;
        for (int i = 0; i < CORNERS; ++i) {
            const float a = static_cast<float>(i) / CORNERS * 2 * PI;
            out[static_cast<size_t>(i)] = {std::cos(a), std::sin(a)};
        }
        return out;
    }();
    const vec out = unit(eye - at), right = unit(cross({0, 1, 0}, out), {1, 0, 0}), up = cross(out, right);
    const vec middle = at - eye;
    const auto first = static_cast<int>(g.glow.size());
    g.glow.push_back({middle.x, middle.y, middle.z, color_of(color, color, 0, strength), 0, 0});
    for (int ring = 1; ring <= RINGS; ++ring) {
        const float r = static_cast<float>(ring) / RINGS;
        const D3DCOLOR shade = color_of(color, color, 0, strength * (1 - r) * (1 - r));
        for (const auto &[x, y] : s_circle) {
            const vec p = middle + (right * x + up * y) * (size * r);
            g.glow.push_back({p.x, p.y, p.z, shade, 0, 0});
        }
    }
    const auto add = [first](int a, int b, int c) {
        for (const int i : {a, b, c}) {
            g.glow_index.push_back(static_cast<uint16_t>(first + i));
        }
    };
    for (int i = 0; i < CORNERS; ++i) {
        const int next = (i + 1) % CORNERS;
        add(0, 1 + i, 1 + next);
        for (int ring = 0; ring + 1 < RINGS; ++ring) {
            const int a = 1 + ring * CORNERS, b = a + CORNERS;
            add(a + i, b + i, b + next);
            add(a + i, b + next, a + next);
        }
    }
}

struct tongue_t {
    vec root, flow;
    float far_away;
    float height, width, alpha, rise, wave;
    int cell;
    bool mirrored;
    float lean;
    bool bed;  // of the low layer: broad, follows the skull
};

// Pushes a place inside the skull out to its surface
vec hug(vec p, const head_t &h)
{
    const vec d = p - h.at;
    const float x = dot(d, h.x) / (h.size.x * 1.05f), y = dot(d, h.y) / (h.size.y * 1.05f), z = dot(d, h.z) / (h.size.z * 1.05f);
    const float far_out = std::sqrt(x * x + y * y + z * z);
    return far_out >= 1 || far_out < 0.01f ? p : h.at + d * (1 / far_out);
}

constexpr int PARTS = 8;
constexpr float OVER_THE_EDGE = 0.045f;

// along: place in the drawing for every row, the same for all tongues of a head
void add_tongue(const tongue_t &t, vec eye, const head_t &h, vec outward, const float (&along)[PARTS + 1])
{
    const auto &style = h.style;
    vec line[PARTS + 1];
    vec p = t.root + t.flow * (t.rise * t.height);
    const vec to_eye = unit(eye - t.root), side = unit(cross(t.flow, to_eye), {1, 0, 0});
    for (int i = 0; i <= PARTS; ++i) {
        const float s = static_cast<float>(i) / PARTS;
        // It leaves the skull outwards and bends into the stream
        const vec run = unit(outward * (t.lean * (1 - s) * (1 - s)) + t.flow, t.flow);
        line[i] = p + side * (std::sin(t.wave - s * 5.5f) * 0.085f * s * t.height);
        p = p + run * (t.height / PARTS);
        if (t.bed) {
            line[i] = hug(line[i], h);
            p = hug(p, h);
        }
    }
    const float left = static_cast<float>(t.cell % 4) * 0.25f + 0.002f, right = left + 0.246f;
    const float top = static_cast<float>(t.cell / 4) * 0.5f + 0.002f;
    const auto first = static_cast<int>(g.flames.size());
    for (int i = 0; i <= PARTS; ++i) {
        const float s = static_cast<float>(i) / PARTS;
        // Mostly the side of the whole tongue: a part that points at the camera cannot twist it
        const vec across = unit(cross(line[std::min(i + 1, PARTS)] - line[std::max(i - 1, 0)], eye - line[i]), side);
        const vec wide = unit(side + across * 0.8f, side) * (t.width * 0.5f);
        const D3DCOLOR color = color_of(style.edge, style.tip, ramp(0.22f, 0.78f, t.bed ? s * 0.42f : s), t.alpha);
        const float v = top + along[i] * 0.496f;
        for (const bool second : {false, true}) {
            // A little nearer to the camera at the same place of the picture: the fire reaches over the edge of the skull and its ink line
            vec at = line[i] + (second ? wide : wide * -1.0f) - eye;
            at = at * (1 - std::min(OVER_THE_EDGE / std::max(length(at), 0.01f), 0.3f));
            g.flames.push_back({at.x, at.y, at.z, color, second != t.mirrored ? right : left, v});
        }
    }
    for (int i = 0; i < PARTS; ++i) {
        const int a = first + i * 2;
        for (const int corner : {a, a + 1, a + 3, a, a + 3, a + 2}) {
            g.flame_index.push_back(static_cast<uint16_t>(corner));
        }
    }
}

void add_head(const head_t &h, vec eye)
{
    // First the bed: low broad flames from the jaw to the crown. Then the tall ones, which grow out of it
    constexpr uint32_t BALL = 76, NAPE = 88, BED = 100, TALL = 32;
    const auto &size = h.size;
    const bool own = h.style.own_head;
    const float fast = length(h.speed);
    vec flow = unit(vec{0, 1.7f, 0} - h.speed * 0.42f);
    // Seen along the stream (the camera behind a runner) the tongues would only show their ends: at least three quarters
    // of their length stay visible
    const vec to_eye = unit(eye - h.at);
    const float along_view = dot(flow, to_eye);
    const vec seen = flow - to_eye * along_view;
    if (length(seen) < 0.75f) {
        const vec upwards = vec{0, 1, 0} - to_eye * to_eye.y;
        flow = unit(unit(seen + upwards * 0.05f, h.y) * 0.75f + to_eye * (along_view < 0 ? -0.66f : 0.66f));
    }
    const float longer = 1 + std::min(fast * 0.045f, 0.9f), quicker = 1 + std::min(fast * 0.03f, 0.5f), wind = ramp(1, 7, fast);

    // At speed the roots lie across the skull and would show as knobs: the clear start of the drawing is left out, its point
    // pulled longer
    float drawn[PARTS + 1];
    for (int i = 0; i <= PARTS; ++i) {
        drawn[i] = (1 - wind * 0.09f) * (1 - std::pow(static_cast<float>(i) / PARTS, 1 + wind * 0.45f));
    }

    static std::vector<std::pair<tongue_t, vec>> tongues;
    tongues.clear();
    for (uint32_t i = 0; i < BED + TALL; ++i) {
        const bool bed = i < BED;
        // Each one has a pace of its own, and another place, shape and height in every round
        const float pace = bed ? 0.8f + 0.7f * noise(i, 1) : 0.95f + 1.05f * noise(i, 1);
        const float rounds = g.clock * pace + noise(i, 2) * 7;
        const auto round = static_cast<uint32_t>(rounds);
        const float t = rounds - std::floor(rounds);
        const auto any = [&](uint32_t what) { return noise(i * 64 + what, round); };

        // Spread evenly over a ball, with some disorder. The tall ones stand on its upper part,
        // the last of the low ones close the back of the head
        const bool back = bed && i >= BALL && i < NAPE, temple = bed && i >= NAPE;
        const auto number = static_cast<float>(bed ? i : i - BED);
        const float part = back ? (static_cast<float>(i - BALL) + any(0)) / static_cast<float>(NAPE - BALL) : (number + 0.2f + 0.6f * any(0)) / static_cast<float>(bed ? BALL : TALL);
        const float up = back ? 0.40f - 0.95f * part : 1 - (bed ? 1.86f : 0.85f) * part;
        const float around = back ? (any(1) - 0.5f) * 1.5f - PI / 2 : number * 2.39996f + any(1) * (bed ? 0.5f : 0.9f);
        const float flat = std::sqrt(std::max(1 - up * up, 0.0f));
        vec n{flat * std::cos(around), up, flat * std::sin(around)};
        if (temple) {  // small ones between hair line and socket
            n = unit({i % 2 == 0 ? 0.88f : -0.88f, -0.10f + 0.70f * any(0), 0.24f + 0.20f * any(1)});
        }
        vec from{n.x * size.x, n.y * size.y, n.z * size.z};
        if (own && temple) {  // down the sides of the jaw, behind the cheek
            const float side = i % 2 == 0 ? 1.0f : -1.0f, down = any(0);
            from = city_pose::mix(vec{size.x * 0.96f, -0.02f, h.jaw.z}, h.jaw, down);
            from = {from.x * side, from.y, from.z - 0.015f * any(1)};
            n = unit({0.85f * side, -0.10f, -0.35f});
        } else if (own && back) {  // from the back of the skull to the neck
            from = {(any(1) - 0.5f) * size.x * 1.3f, h.jaw.y * part * 0.9f, -size.z * (0.95f - 0.45f * part)};
            n = unit({from.x * 5, 0, -1});
        }
        // The face stays free as far as behind the brow, and so does the front of the neck. At speed the roots begin further back
        const float free = temple ? (own ? 0.72f + 0.25f * any(3) : 0.50f + 0.15f * any(3)) : 1 - ramp(0, 0.16f, n.z - (up > 0 ? 0.26f - 0.14f * up : 0.26f + 0.10f * up) + 0.10f * wind * std::max(up, 0.0f));
        const float alpha = ramp(0, 0.10f, t) * (1 - ramp(0.88f, 1.0f, t));
        if (free < 0.25f || alpha < 0.02f) {
            continue;
        }
        const vec outward = h.x * n.x + h.y * n.y + h.z * n.z;
        const float along = ramp(-0.6f, 0.9f, dot(outward, flow)), deep = bed ? 1.0f : 0.8f;
        tongue_t tongue;
        tongue.bed = bed;
        tongue.lean = (bed ? 0.30f : 0.42f) * (1 - 0.75f * wind);
        tongue.root = h.at + h.x * (from.x * deep) + h.y * (from.y * deep) + h.z * (from.z * deep);
        tongue.flow = flow;
        if (bed) {
            tongue.height = 0.175f * h.style.height * (0.84f + 0.16f * along) * (0.80f + 0.40f * any(2)) * (0.40f + 0.60f * ramp(0, 0.35f, t)) * free;
            tongue.width = tongue.height * (0.62f + 0.16f * any(4)) * (1 - 0.55f * ramp(0.6f, 1, t));
            tongue.height *= 0.5f + 0.5f * longer;
        } else {
            // Neighbours are of about the same height, so none stands alone
            const float field = 0.5f + 0.25f * std::sin(around * 2 + g.clock * 2.3f) + 0.25f * std::sin(n.z * 5 - g.clock * 3.1f);
            tongue.height = 0.300f * h.style.height * (0.55f + 0.45f * ramp(0.1f, 1, up)) * (0.70f + 0.30f * field + 0.16f * any(2)) * (0.45f + 0.55f * ramp(0, 0.45f, t)) * free;
            tongue.width = std::min(tongue.height * 0.46f, (0.115f + 0.045f * any(4)) * (1 - 0.7f * ramp(0.5f, 1, t))) / std::sqrt(longer);
            tongue.height *= longer;
        }
        tongue.alpha = alpha;
        tongue.rise = (bed ? 0.25f : 0.45f) * std::max(t - 0.42f, 0.0f) * quicker - 0.05f;
        tongue.wave = g.clock * (9 + 4 * any(5)) * quicker + any(6) * 6.3f;
        tongue.cell = static_cast<int>(any(7) * 8) & 7;
        tongue.mirrored = any(8) < 0.5f;
        // Lower flames lie over the roots of those above them
        tongue.far_away = length(tongue.root - eye) + 0.8f * dot(tongue.root - h.at, flow);
        tongues.emplace_back(tongue, outward);
    }
    std::sort(tongues.begin(), tongues.end(), [](const auto &a, const auto &b) { return a.first.far_away > b.first.far_away; });
    for (const auto &[tongue, outward] : tongues) {
        add_tongue(tongue, eye, h, outward, drawn);
    }

    // Light: around the head, on skull and shoulders, in the sockets
    const float night = std::clamp(daytime::now().night + daytime::now().rain * 0.4f, 0.0f, 1.0f);
    const float flicker = 0.90f + 0.06f * std::sin(g.clock * 17) + 0.04f * std::sin(g.clock * 29.3f + 1);
    const vec out = unit(eye - h.at);
    add_glow(h.at + flow * 0.10f - out * 0.05f, eye, 0.42f * std::sqrt(h.style.height), h.style.edge, (0.15f + 0.13f * night) * flicker);
    add_glow(h.at - h.y * 0.10f + out * 0.24f, eye, 0.36f, h.style.edge, (0.05f + 0.09f * night) * flicker);
    for (const vec &socket : h.eye) {
        const float seen = ramp(0.15f, 0.6f, dot(h.z, unit(eye - socket)));
        if (seen > 0) {
            // An open socket has its glow in the depth, a lens on its surface
            add_glow(socket + h.z * (h.style.own_head ? -0.012f : 0.02f), eye, h.style.own_head ? 0.032f : 0.045f, h.style.edge, (0.14f + 0.14f * night) * flicker * seen);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Picture

constexpr std::pair<D3DRENDERSTATETYPE, DWORD> STATES[] = {
    {D3DRS_ZENABLE, D3DZB_TRUE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ZFUNC, D3DCMP_LESSEQUAL}, {D3DRS_ALPHABLENDENABLE, TRUE},
    {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_ONE}, {D3DRS_BLENDOP, D3DBLENDOP_ADD},
    {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
    {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_FOGENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE},
    {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_CLIPPING, TRUE}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_SHADEMODE, D3DSHADE_GOURAUD},
    {D3DRS_SPECULARENABLE, FALSE}, {D3DRS_LIGHTING, FALSE}, {D3DRS_COLORVERTEX, TRUE}, {D3DRS_WRAP0, 0},
    {D3DRS_VERTEXBLEND, D3DVBF_DISABLE}, {D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE}, {D3DRS_COLORWRITEENABLE, 7},
    {D3DRS_TEXTUREFACTOR, 0xFFFFFFFF}};

constexpr std::pair<D3DSAMPLERSTATETYPE, DWORD> SAMPLERS[] = {
    {D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP}, {D3DSAMP_MINFILTER, D3DTEXF_LINEAR},
    {D3DSAMP_MAGFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MIPFILTER, D3DTEXF_LINEAR}, {D3DSAMP_SRGBTEXTURE, FALSE},
    {D3DSAMP_MIPMAPLODBIAS, 0}, {D3DSAMP_MAXMIPLEVEL, 0}};

constexpr D3DTEXTURESTAGESTATETYPE STAGE[] = {
    D3DTSS_COLOROP, D3DTSS_COLORARG0, D3DTSS_COLORARG1, D3DTSS_COLORARG2, D3DTSS_ALPHAOP, D3DTSS_ALPHAARG1, D3DTSS_ALPHAARG2,
    D3DTSS_RESULTARG, D3DTSS_TEXCOORDINDEX, D3DTSS_TEXTURETRANSFORMFLAGS};

constexpr D3DTRANSFORMSTATETYPE TRANSFORMS[] = {D3DTS_WORLD, D3DTS_VIEW, D3DTS_PROJECTION};

// Gives back exactly what is changed here. A state block of everything for every picture costs far more
struct restore_t {
    IDirect3DDevice9 *dev;
    bool ready = false;
    IDirect3DVertexShader9 *vertex_shader = nullptr;
    IDirect3DPixelShader9 *pixel_shader = nullptr;
    IDirect3DVertexDeclaration9 *declaration = nullptr;
    IDirect3DVertexBuffer9 *buffer = nullptr;
    IDirect3DIndexBuffer9 *indices = nullptr;
    IDirect3DBaseTexture9 *texture = nullptr;
    UINT offset = 0, stride = 0, often = 1;
    DWORD states[std::size(STATES)]{}, samplers[std::size(SAMPLERS)]{}, stage[std::size(STAGE)]{}, second[2]{};
    D3DMATRIX transforms[std::size(TRANSFORMS)]{};

    explicit restore_t(IDirect3DDevice9 *d) : dev(d)
    {
        // A device that cannot be asked (original way of the game) gets no flames
        for (size_t i = 0; i < std::size(STATES); ++i) {
            if (IDirect3DDevice9_GetRenderState(dev, STATES[i].first, &states[i]) != D3D_OK) {
                return;
            }
        }
        for (size_t i = 0; i < std::size(SAMPLERS); ++i) {
            IDirect3DDevice9_GetSamplerState(dev, 0, SAMPLERS[i].first, &samplers[i]);
        }
        for (size_t i = 0; i < std::size(STAGE); ++i) {
            IDirect3DDevice9_GetTextureStageState(dev, 0, STAGE[i], &stage[i]);
        }
        IDirect3DDevice9_GetTextureStageState(dev, 1, D3DTSS_COLOROP, &second[0]);
        IDirect3DDevice9_GetTextureStageState(dev, 1, D3DTSS_ALPHAOP, &second[1]);
        for (size_t i = 0; i < std::size(TRANSFORMS); ++i) {
            IDirect3DDevice9_GetTransform(dev, TRANSFORMS[i], &transforms[i]);
        }
        IDirect3DDevice9_GetVertexShader(dev, &vertex_shader);
        IDirect3DDevice9_GetPixelShader(dev, &pixel_shader);
        IDirect3DDevice9_GetVertexDeclaration(dev, &declaration);
        IDirect3DDevice9_GetStreamSource(dev, 0, &buffer, &offset, &stride);
        IDirect3DDevice9_GetStreamSourceFreq(dev, 0, &often);
        IDirect3DDevice9_GetIndices(dev, &indices);
        IDirect3DDevice9_GetTexture(dev, 0, &texture);
        ready = true;
    }

    ~restore_t()
    {
        if (!ready) {
            return;
        }
        for (size_t i = 0; i < std::size(STATES); ++i) {
            IDirect3DDevice9_SetRenderState(dev, STATES[i].first, states[i]);
        }
        for (size_t i = 0; i < std::size(SAMPLERS); ++i) {
            IDirect3DDevice9_SetSamplerState(dev, 0, SAMPLERS[i].first, samplers[i]);
        }
        for (size_t i = 0; i < std::size(STAGE); ++i) {
            IDirect3DDevice9_SetTextureStageState(dev, 0, STAGE[i], stage[i]);
        }
        IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_COLOROP, second[0]);
        IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_ALPHAOP, second[1]);
        for (size_t i = 0; i < std::size(TRANSFORMS); ++i) {
            IDirect3DDevice9_SetTransform(dev, TRANSFORMS[i], &transforms[i]);
        }
        IDirect3DDevice9_SetVertexShader(dev, vertex_shader);
        IDirect3DDevice9_SetPixelShader(dev, pixel_shader);
        IDirect3DDevice9_SetTexture(dev, 0, texture);
        IDirect3DDevice9_SetStreamSource(dev, 0, buffer, offset, stride);
        IDirect3DDevice9_SetStreamSourceFreq(dev, 0, often);
        IDirect3DDevice9_SetIndices(dev, indices);
        if (declaration != nullptr) {
            IDirect3DDevice9_SetVertexDeclaration(dev, declaration);
        }
        const auto release = [](auto *object) {
            if (object != nullptr) {
                object->lpVtbl->Release(object);
            }
        };
        release(vertex_shader);
        release(pixel_shader);
        release(declaration);
        release(buffer);
        release(indices);
        release(texture);
    }

    restore_t(const restore_t &) = delete;
    restore_t &operator=(const restore_t &) = delete;
};

// What is needed to draw later, when the scene is gone
struct camera_t {
    D3DMATRIX clip;
    vec eye;
};

// Vertices have the camera as origin and the matrix is moved there: exact far away from the middle of the city
camera_t camera_of(uint32_t scene)
{
    camera_t out;
    std::memcpy(&out.clip, reinterpret_cast<const void *>(scene + 0x18C), sizeof(out.clip));
    out.eye = mem<vec>(scene + 0x28C);
    const auto *eye = &mem<float>(scene + 0x28C);
    for (int column = 0; column < 4; ++column) {
        double origin = static_cast<double>(out.clip.m[3][column]);
        for (int row = 0; row < 3; ++row) {
            origin += static_cast<double>(out.clip.m[row][column]) * static_cast<double>(eye[row]);
        }
        out.clip.m[3][column] = static_cast<float>(origin);
    }
    return out;
}

void set_stage(IDirect3DDevice9 *dev, bool flames)
{
    // color = heat * core + (1 - heat) * edge; the light is the plain colour of the vertices
    const std::pair<D3DTEXTURESTAGESTATETYPE, DWORD> stages[] = {
        {D3DTSS_COLOROP, flames ? D3DTOP_LERP : D3DTOP_SELECTARG1},
        {D3DTSS_COLORARG0, D3DTA_TEXTURE},
        {D3DTSS_COLORARG1, flames ? D3DTA_TFACTOR : D3DTA_DIFFUSE},
        {D3DTSS_COLORARG2, D3DTA_DIFFUSE},
        {D3DTSS_ALPHAOP, flames ? D3DTOP_MODULATE : D3DTOP_SELECTARG2},
        {D3DTSS_ALPHAARG1, D3DTA_TEXTURE},
        {D3DTSS_ALPHAARG2, D3DTA_DIFFUSE},
        {D3DTSS_RESULTARG, D3DTA_CURRENT},
        {D3DTSS_TEXCOORDINDEX, 0},
        {D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE}};
    for (const auto &[state, value] : stages) {
        IDirect3DDevice9_SetTextureStageState(dev, 0, state, value);
    }
    IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

void draw_list(IDirect3DDevice9 *dev, const std::vector<vertex> &corners, const std::vector<uint16_t> &index)
{
    if (!index.empty()) {
        IDirect3DDevice9_DrawIndexedPrimitiveUP(dev, D3DPT_TRIANGLELIST, 0, static_cast<UINT>(corners.size()), static_cast<UINT>(index.size() / 3), index.data(),
                                                D3DFMT_INDEX16, corners.data(), sizeof(vertex));
    }
}

void draw_heads(IDirect3DDevice9 *dev, const camera_t &camera)
{
    // The shapes first: without any the device is left alone
    const vec at = camera.eye;
    head_t *shown[std::size(g.heads)]{};
    size_t count = 0;
    for (auto &h : g.heads) {
        if (h.fresh && length(h.at - at) <= 120) {
            shown[count++] = &h;
        }
        h.fresh = false;
    }
    if (count == 0) {
        return;
    }
    const restore_t restore{dev};
    if (!restore.ready) {
        g.installed = false;  // the parts of the costume come back
        return;
    }
    for (const auto &[state, value] : STATES) {
        IDirect3DDevice9_SetRenderState(dev, state, value);
    }
    for (const auto &[state, value] : SAMPLERS) {
        IDirect3DDevice9_SetSamplerState(dev, 0, state, value);
    }
    D3DMATRIX identity{};
    identity.m[0][0] = identity.m[1][1] = identity.m[2][2] = identity.m[3][3] = 1;
    IDirect3DDevice9_SetTransform(dev, D3DTS_WORLD, &identity);
    IDirect3DDevice9_SetTransform(dev, D3DTS_VIEW, &identity);
    IDirect3DDevice9_SetTransform(dev, D3DTS_PROJECTION, &camera.clip);
    IDirect3DDevice9_SetStreamSourceFreq(dev, 0, 1);
    IDirect3DDevice9_SetVertexShader(dev, nullptr);
    IDirect3DDevice9_SetPixelShader(dev, nullptr);
    IDirect3DDevice9_SetFVF(dev, D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);

    for (size_t i = 0; i < count; ++i) {
        const auto &h = *shown[i];
        g.glow.clear();
        g.glow_index.clear();
        g.flames.clear();
        g.flame_index.clear();
        LARGE_INTEGER before, after;
        QueryPerformanceCounter(&before);
        add_head(h, at);
        QueryPerformanceCounter(&after);
        g.shaping += after.QuadPart - before.QuadPart;
        IDirect3DDevice9_SetTexture(dev, 0, nullptr);
        set_stage(dev, false);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_DESTBLEND, D3DBLEND_ONE);
        draw_list(dev, g.glow, g.glow_index);
        IDirect3DDevice9_SetTexture(dev, 0, reinterpret_cast<IDirect3DBaseTexture9 *>(h.picture));
        set_stage(dev, true);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        IDirect3DDevice9_SetRenderState(dev, D3DRS_TEXTUREFACTOR, 0xFF000000u | h.style.core);
        draw_list(dev, g.flames, g.flame_index);
    }
}

// [Suits] Log=1: what the flames cost on the processor, every 10 seconds
void measure(int64_t ticks)
{
    static int64_t s_sum = 0, s_most = 0, s_next = 0, s_frequency = 0;
    static int s_pictures = 0, s_slow = 0;
    LARGE_INTEGER now;
    if (s_frequency == 0) {
        QueryPerformanceFrequency(&now);
        s_frequency = now.QuadPart;
    }
    QueryPerformanceCounter(&now);
    s_sum += ticks;
    s_most = std::max(s_most, ticks);
    ++s_pictures;
    s_slow += ticks * 2000 > s_frequency;
    if (s_next == 0) {
        s_next = now.QuadPart + s_frequency * 10;
    } else if (now.QuadPart > s_next) {
        const double ms = 1000.0 / static_cast<double>(s_frequency);
        if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
            std::fprintf(file, "%10lu [Suits] flames: %d pictures, %.3f ms each (shapes %.3f), %.3f ms at most, %d above 0.5 ms, %u triangles\n", GetTickCount(), s_pictures,
                         static_cast<double>(s_sum) * ms / s_pictures, static_cast<double>(g.shaping) * ms / s_pictures, static_cast<double>(s_most) * ms, s_slow,
                         static_cast<unsigned>((g.glow_index.size() + g.flame_index.size()) / 3));
            std::fclose(file);
        }
        s_sum = s_most = 0;
        s_pictures = s_slow = 0;
        g.shaping = 0;
        s_next = now.QuadPart + s_frequency * 10;
    }
}

// The scene has one place for something drawn at its end, others want it as well (city_people.cpp, finisher.cpp)
void(__cdecl *g_other_objects)(void *) = nullptr;
void *g_other_data = nullptr;

// The picture style takes everything for what lies behind it by the depth: lines of the street would run across the flames, lit
// windows shine through them. So they are drawn after it. The camera waits here until then
camera_t g_waiting;
bool g_waits = false;

void draw_and_measure(IDirect3DDevice9 *dev, const camera_t &camera)
{
    LARGE_INTEGER before, after;
    QueryPerformanceCounter(&before);
    draw_heads(dev, camera);
    QueryPerformanceCounter(&after);
    if (g.log) {
        measure(after.QuadPart - before.QuadPart);
    }
}

void __cdecl draw_objects(void *)
{
    if (g_other_objects != nullptr) {
        g_other_objects(g_other_data);
    }
    const auto scene = mem<uint32_t>(0x00971F00);
    auto *dev = ui::device();
    if (dev == nullptr || scene == 0) {
        return;
    }
    auto camera = camera_of(scene);
    const auto *view = &mem<float>(scene + 0x364);
    if (view[0] < -0.99f && view[1] < -0.99f && view[2] > 0.99f && view[3] > 0.99f && modern_look_follows()) {
        g_waiting = camera;
        g_waits = true;
        return;
    }
    if (const auto *offset = look_temporal::offset(); offset != nullptr) {
        for (auto &row : camera.clip.m) {
            row[0] += offset[0] * row[3];
            row[1] += offset[1] * row[3];
        }
    }
    draw_and_measure(dev, camera);
}

uint32_t g_original_world_end = 0;

void __cdecl world_end()
{
    const auto scene = mem<uint32_t>(0x00971F00);
    reinterpret_cast<void(__cdecl *)()>(g_original_world_end)();
    const bool needed = std::any_of(std::begin(g.heads), std::end(g.heads), [](const head_t &h) { return h.fresh; });
    if (scene != 0 && needed) {
        g_other_objects = mem<void(__cdecl *)(void *)>(scene + 0x32C);
        g_other_data = mem<void *>(scene + 0x330);
        mem<void(__cdecl *)(void *)>(scene + 0x32C) = &draw_objects;
        mem<void *>(scene + 0x330) = nullptr;
    }
}

}  // namespace

namespace suit_flame {

void after_look(IDirect3DDevice9 *dev)
{
    if (g_waits) {
        g_waits = false;
        if (usm_city_frame()->hero == 0) {  // else the new renderer drew the figure with its flames
            draw_and_measure(dev, g_waiting);
        }
    }
}

style_t parse(const char *text)
{
    style_t s;
    unsigned core = 0, edge = 0, tip = 0;
    float height = 1;
    const int count = std::sscanf(text, "%6x %6x %6x %f", &core, &edge, &tip, &height);
    s.on = count >= 1 && !(count == 1 && core == 0);
    if (count >= 3) {
        s.core = core;
        s.edge = edge;
        s.tip = tip;
    }
    s.height = count == 4 && std::isfinite(height) ? std::clamp(height, 0.3f, 2.5f) : 1;
    return s;
}

void parse_head(style_t &style, const char *text)
{
    int count = 0;
    for (; count < 11; ++count) {
        char *end = nullptr;
        const float value = std::strtof(text, &end);
        if (end == text || !std::isfinite(value) || std::fabs(value) > 2 || (count >= 2 && count <= 4 && value < 0.02f)) {
            break;
        }
        style.head[count] = value;
        text = end;
    }
    style.own_head = count == 11;
}

bool install()
{
    constexpr uint32_t WORLD_END = 0x0054E56D;
    const auto end = call_target(WORLD_END);
    if (end == 0) {
        return false;
    }
    g_original_world_end = end;
    REDIRECT(WORLD_END, world_end);
    g.log = modern_ini::get_int("Suits", "Log", 0) != 0;
    g.installed = true;
    return true;
}

bool is_installed()
{
    return g.installed;
}

void show(const style_t &style, int figure, const float *bones, int bone_count, bool world_bones, const float *place, IDirect3DTexture9 *picture, const void *key)
{
    if (!g.installed || !style.on || figure != 0 || bones == nullptr || place == nullptr || picture == nullptr || bone_count <= SPIDER.bone) {
        return;
    }
    const float now = world_time();
    if (const float passed = now - g.last_time; std::fabs(passed) > 0) {
        g.last_time = now;
        g.clock += std::clamp(passed, 0.0f, 0.1f);
        if (g.clock > 4096) {
            g.clock -= 4096;
        }
    }
    auto *h = std::find_if(std::begin(g.heads), std::end(g.heads), [key](const head_t &e) { return e.key == key; });
    if (h == std::end(g.heads)) {
        h = !g.heads[0].fresh ? &g.heads[0] : &g.heads[1];
        *h = {};
        h->key = key;
    }

    const auto turn = [](const float *m, vec v, float w) {
        return vec{v.x * m[0] + v.y * m[4] + v.z * m[8] + w * m[12], v.x * m[1] + v.y * m[5] + v.z * m[9] + w * m[13],
                   v.x * m[2] + v.y * m[6] + v.z * m[10] + w * m[14]};
    };
    const float *bone = bones + SPIDER.bone * 16;
    const auto &b = SPIDER.bind;
    const auto posed = [&](vec v, float w) {
        const vec local{v.x * b[0][0] + v.y * b[1][0] + v.z * b[2][0] + w * b[3][0], v.x * b[0][1] + v.y * b[1][1] + v.z * b[2][1] + w * b[3][1],
                        v.x * b[0][2] + v.y * b[1][2] + v.z * b[2][2] + w * b[3][2]};
        // With flag 4 the bones stand in the world already (conglomerate::render hands over abs_po)
        const vec at = turn(bone, local, w);
        return world_bones ? at : turn(place, at, w);
    };
    const float *own = style.own_head ? style.head : nullptr;
    const vec middle = own != nullptr ? vec{0, own[0], own[1]} : SPIDER.middle, eye = own != nullptr ? vec{own[5], own[6], own[7]} : SPIDER.eye;
    const vec at = posed(middle, 1);
    if (!std::isfinite(at.x + at.y + at.z)) {
        return;
    }
    // Speed, smoothed. A cut or a jump is no movement
    const float dt = now - h->seen;
    if (!h->known || dt < 0 || dt > 0.5f || length(at - h->at) > std::max(1.5f, dt * 90)) {
        h->speed = {};
        h->seen = now;
        h->known = true;
    } else if (dt > 0.0005f) {
        const vec speed = (at - h->at) * (1 / dt);
        h->speed = city_pose::mix(h->speed, speed, 1 - std::exp(-dt / 0.11f));
        h->seen = now;
    }
    h->at = at;
    h->x = unit(posed({1, 0, 0}, 0));
    h->y = unit(posed({0, 1, 0}, 0));
    h->z = unit(posed({0, 0, 1}, 0));
    h->eye[0] = posed(eye, 1);
    h->eye[1] = posed({-eye.x, eye.y, eye.z}, 1);
    h->size = own != nullptr ? vec{own[2], own[3], own[4]} : SPIDER.size;
    h->jaw = own != nullptr ? vec{own[8], own[9] - middle.y, own[10] - middle.z} : vec{};
    h->style = style;
    h->picture = picture;
    h->fresh = true;
}

}  // namespace suit_flame
