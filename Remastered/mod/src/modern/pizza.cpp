#include "pizza.h"

#include "city_pose.h"
#include "daytime.h"
#include "look_temporal.h"
#include "controller_ini.h"
#include "pizza_model.h"
#include "suits.h"
#include "ui_canvas.h"

#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace pizza_model;
using city_pose::length;

// ---------------------------------------------------------------------------------------------
// Access to the game

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename R, typename... Args>
R tcall(uint32_t address, uint32_t object, Args... args)
{
    using func_t = R(__fastcall *)(uint32_t, uint32_t, Args...);
    return reinterpret_cast<func_t>(address)(object, 0, args...);
}

uint32_t world()
{
    return var<uint32_t>(0x0095C770);
}

uint32_t hero()
{
    return world() != 0 && mem<int>(world() + 0x238) > 0 ? mem<uint32_t>(world() + 0x230) : 0;
}

uint32_t find(uint32_t handle)
{
    return handle != 0 && world() != 0 ? tcall<uint32_t>(0x00601660, reinterpret_cast<uint32_t>(&handle)) : 0;
}

frame place_of(uint32_t entity)
{
    if ((mem<uint32_t>(entity + 8) & 0x10000000) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    const auto &m = *mem<const city_pose::matrix *>(entity + 0x14);
    return {city_pose::axes(m), city_pose::position(m)};
}

uint32_t call_target(uint32_t address)
{
    int32_t distance = 0;
    std::memcpy(&distance, reinterpret_cast<const void *>(address + 1), 4);
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + static_cast<uint32_t>(distance) : 0;
}

// ---------------------------------------------------------------------------------------------
// Pizzerias: neon signs with the word PIZZA in the packs of the city

constexpr float SHOPS[][3] = {
    {197.5f, 8.0f, -1119.9f}, {380.1f, 4.7f, -1017.6f}, {-66.0f, 4.4f, -999.8f},    {367.5f, 5.9f, -695.1f}, {-894.9f, 4.6f, -537.1f},
    {354.9f, 4.2f, -475.5f},  {273.6f, 1.1f, -305.3f},  {-1304.9f, 4.6f, -438.4f},  {-874.8f, 5.5f, -285.2f}, {-165.1f, 4.6f, -92.7f},
    {271.8f, 4.6f, 901.4f},   {-240.1f, 4.8f, 1084.9f}, {309.4f, 3.5f, 613.0f},     {249.3f, 3.9f, 524.5f}};

// ---------------------------------------------------------------------------------------------
// Skeletons

struct body_t {
    const city_pose::skeleton *skeleton = nullptr;  // null = unknown, the arms stay as they are
    city_pose::matrix *bones = nullptr;
};

bool arms_fit(const city_pose::skeleton &s, const city_pose::matrix *m)
{
    const auto between = [m](int a, int b) { return length(city_pose::position(m[a]) - city_pose::position(m[b])); };
    return std::all_of(std::begin(s.arm), std::end(s.arm), [&](const city_pose::arm_bones &a) {
        const float upper = between(a.upper, a.fore), fore = between(a.fore, a.hand);
        return upper > 0.18f && upper < 0.36f && fore > 0.16f && fore < 0.36f && between(a.clavicle, a.upper) < 0.25f;
    });
}

body_t body_of(uint32_t actor)
{
    static const city_pose::skeleton PEOPLE[] = {people(0), people(1)};
    body_t b;
    auto *m = mem<city_pose::matrix *>(actor + 0xE0);
    const int count = mem<uint16_t>(actor + 0xE4);
    if (m == nullptr || count < 59) {
        return b;
    }
    // The game appends up to three bones of its own at the end, so the arms decide
    const city_pose::skeleton *const heroes[] = {&city_pose::SPIDER_MAN, &city_pose::PETER};
    const city_pose::skeleton *const persons[] = {&PEOPLE[0], &PEOPLE[1]};
    for (const auto *s : count >= 66 ? heroes : persons) {
        if (count >= s->bones && count <= s->bones + 4 && arms_fit(*s, m)) {
            b = {s, m};
            break;
        }
    }
    return b;
}

// ---------------------------------------------------------------------------------------------
// Boxes

enum holder { NOBODY, ON_BACK, ON_PALM, IN_HANDS };

struct box_t {
    holder from = NOBODY, to = NOBODY;
    uint32_t from_who = 0, to_who = 0;  // handles, 0 = the hero
    float part = 1;                     // of the way
    int number = 0;                     // in its stack
};

struct {
    std::vector<box_t> boxes;
    float time = 0;      // of the world, stands still with it
    float damage = 0;    // shown on the lids that are carried
    float speed = 0;     // of the hero
    bool show = false;
    IDirect3DTexture9 *print = nullptr;
    std::vector<vertex> vertices;
} g;

constexpr float WAY_SECONDS = 1.0f;

float world_time()
{
    return mem<float>(world() + 0x160);
}

bool wears_backpack()
{
    // Asked for every picture, so the answer is kept until the costume changes
    static uint32_t s_changes = ~0u;
    static bool s_answer = false;
    const auto &w = suits::wearing(suits::SPIDER);
    if (w.changes != s_changes) {
        s_changes = w.changes;
        s_answer = w.id.find("backpack") != std::string::npos;
    }
    return s_answer;
}

bool frame_of(holder how, uint32_t who, int number, frame &out)
{
    const auto entity = who == 0 ? hero() : find(who);
    if (entity == 0 || mem<uint32_t>(entity + 0x14) == 0) {
        return false;
    }
    const auto place = place_of(entity);
    const auto body = body_of(entity);
    const vec up{0, static_cast<float>(number) * STEP, 0};
    switch (how) {
    case ON_BACK: {
        back_t back;
        if (wears_backpack()) {
            back.behind = 0.29f;  // over the backpack
        }
        const auto box = on_back(back, number);
        out = (body.skeleton != nullptr ? box * posed_frame(body.bones[CHEST], CHEST_BIND) : box) * place;
        return true;
    }
    case ON_PALM:
        out = body.skeleton != nullptr ? on_palm(*body.skeleton, body.bones) : frame{{}, {0.38f, 0.55f, 0.14f}};
        out.at = out.at + up;
        out = out * place;
        return true;
    case IN_HANDS:
        out = body.skeleton != nullptr ? in_hands(*body.skeleton, body.bones) : frame{{}, {0, 0.15f, 0.42f}};
        out.at = out.at + up;
        out = out * place;
        return true;
    default:
        return false;
    }
}

vec bow(vec a, vec b, vec c, float t)
{
    return city_pose::mix(city_pose::mix(a, b, t), city_pose::mix(b, c, t), t);
}

// Between the back and somebody else the box goes round the right side of the hero
bool frame_of(const box_t &box, frame &out)
{
    if (box.part >= 1) {
        return frame_of(box.to, box.to_who, box.number, out);
    }
    frame a, b;
    if (!frame_of(box.from, box.from_who, box.number, a) || !frame_of(box.to, box.to_who, box.to == ON_BACK ? box.number : 0, b)) {
        return false;
    }
    const auto h = hero();
    if (h == 0) {
        return false;
    }
    const bool put_on = box.to == ON_BACK;
    if (put_on) {
        std::swap(a, b);
    }
    const float t = put_on ? 1 - box.part : box.part;  // 0 = back, 1 = the other one

    const auto place = place_of(h);
    const auto body = body_of(h);
    const auto front = (body.skeleton != nullptr ? offered(*body.skeleton, body.bones) : frame{{}, {0.14f, 0.25f, 0.46f}}) * place;
    if (t < 0.5f) {
        const float k = city_pose::smooth(t * 2);
        out = between(a, front, k);
        out.at = bow(a.at, place.point({0.75f, 0.35f, -0.10f}), front.at, k);
    } else {
        const float k = city_pose::smooth(t * 2 - 1);
        out = between(front, b, k);
        out.at.y += std::sin(k * 3.14159f) * std::min(length(b.at - front.at) * 0.12f, 0.5f);
    }
    return true;
}

void advance()
{
    const float now = world_time();
    const float dt = std::clamp(now - g.time, 0.0f, 0.1f);
    g.time = now;
    for (auto &box : g.boxes) {
        box.part = std::min(box.part + dt / WAY_SECONDS, 1.0f);
    }
}

// ---------------------------------------------------------------------------------------------
// Arms. Called for every figure as soon as its bone matrices are calculated; the next one in the chain finishes them

uint32_t g_next_pose = 0;

void hold(uint32_t actor)
{
    float both = 0, palm = 0, out = 0;
    const bool is_hero = actor == hero();
    for (const auto &box : g.boxes) {
        const bool on_way = box.part < 1;
        if (is_hero) {
            if (on_way && g.speed < 2.5f && (box.from == ON_BACK || box.to == ON_BACK)) {
                const float t = box.to == ON_BACK ? 1 - box.part : box.part;
                out = std::max(out, city_pose::ramp(0.20f, 0.45f, t) * (1 - city_pose::ramp(0.62f, 0.9f, t)));
            }
            continue;
        }
        if (box.to == ON_PALM && find(box.to_who) == actor) {
            palm = 1;
        } else if (on_way && box.from == ON_PALM && find(box.from_who) == actor) {
            palm = std::max(palm, 1 - city_pose::ramp(0.35f, 0.7f, box.part));
        } else if (box.to == IN_HANDS && find(box.to_who) == actor) {
            both = std::max(both, on_way ? city_pose::ramp(0.45f, 0.85f, box.part) : 1.0f);
        }
    }
    if (both + palm + out <= 0) {
        return;
    }
    const auto body = body_of(actor);
    if (body.skeleton == nullptr) {
        return;
    }
    const auto &s = *body.skeleton;
    city_pose::apply(s, body.bones, both > 0 ? hold_with_both(s, body.bones, both) : palm > 0 ? hold_on_palm(s, body.bones, palm)
                                                                                                : hold_out(s, body.bones, out));
}

void __fastcall pose_ready(uint32_t actor)
{
    if (!g.boxes.empty() && world() != 0) {
        hold(actor);
    }
    tcall<void>(g_next_pose, actor);
}

// ---------------------------------------------------------------------------------------------
// Picture

IDirect3DTexture9 *print_of(IDirect3DDevice9 *dev)
{
    static bool s_failed = false;
    if (g.print != nullptr || s_failed) {
        return g.print;
    }
    constexpr UINT LEVELS = 7;
    if (IDirect3DDevice9_CreateTexture(dev, PICTURE, PICTURE, LEVELS, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &g.print, nullptr) != D3D_OK) {
        g.print = nullptr;
        s_failed = true;
        return nullptr;
    }
    auto pixels = paint();
    int size = PICTURE;
    for (UINT level = 0; level < LEVELS; ++level) {
        D3DLOCKED_RECT rect;
        if (IDirect3DTexture9_LockRect(g.print, level, &rect, nullptr, 0) == D3D_OK) {
            for (int y = 0; y < size; ++y) {
                std::memcpy(static_cast<uint8_t *>(rect.pBits) + y * rect.Pitch, &pixels[static_cast<size_t>(y * size)], static_cast<size_t>(size) * 4);
            }
            IDirect3DTexture9_UnlockRect(g.print, level);
        }
        const int half = size / 2;
        for (int y = 0; y < half; ++y) {
            for (int x = 0; x < half; ++x) {
                const auto at = [&](int i, int k) { return pixels[static_cast<size_t>((y * 2 + k) * size + x * 2 + i)]; };
                uint32_t sum = 0xFF000000;
                for (const int shift : {0, 8, 16}) {
                    uint32_t part = 2;
                    for (const uint32_t p : {at(0, 0), at(1, 0), at(0, 1), at(1, 1)}) {
                        part += p >> shift & 0xFF;
                    }
                    sum |= part / 4 << shift;
                }
                pixels[static_cast<size_t>(y * half + x)] = sum;  // never read again: it lies in front of the four
            }
        }
        size = half;
    }
    return g.print;
}

// The look follows the shaders and the buffer that are set by their calls; what a state block gives back it does not see.
struct restore_t {
    IDirect3DDevice9 *dev;
    IDirect3DStateBlock9 *block = nullptr;
    IDirect3DVertexShader9 *vertex_shader = nullptr;
    IDirect3DPixelShader9 *pixel_shader = nullptr;
    IDirect3DVertexDeclaration9 *declaration = nullptr;
    IDirect3DVertexBuffer9 *buffer = nullptr;
    IDirect3DBaseTexture9 *texture = nullptr;
    UINT offset = 0, stride = 0;

    explicit restore_t(IDirect3DDevice9 *d) : dev(d)
    {
        if (IDirect3DDevice9_CreateStateBlock(dev, D3DSBT_ALL, &block) != D3D_OK) {
            block = nullptr;
            return;
        }
        IDirect3DDevice9_GetVertexShader(dev, &vertex_shader);
        IDirect3DDevice9_GetPixelShader(dev, &pixel_shader);
        IDirect3DDevice9_GetVertexDeclaration(dev, &declaration);
        IDirect3DDevice9_GetStreamSource(dev, 0, &buffer, &offset, &stride);
        IDirect3DDevice9_GetTexture(dev, 0, &texture);
    }

    ~restore_t()
    {
        if (block == nullptr) {
            return;
        }
        IDirect3DDevice9_SetVertexShader(dev, vertex_shader);
        IDirect3DDevice9_SetPixelShader(dev, pixel_shader);
        IDirect3DDevice9_SetTexture(dev, 0, texture);
        IDirect3DDevice9_SetStreamSource(dev, 0, buffer, offset, stride);
        if (declaration != nullptr) {
            IDirect3DDevice9_SetVertexDeclaration(dev, declaration);
        }
        IDirect3DStateBlock9_Apply(block);
        IDirect3DStateBlock9_Release(block);
        const auto release = [](auto *object) {
            if (object != nullptr) {
                object->lpVtbl->Release(object);
            }
        };
        release(vertex_shader);
        release(pixel_shader);
        release(declaration);
        release(buffer);
        release(texture);
    }

    restore_t(const restore_t &) = delete;
    restore_t &operator=(const restore_t &) = delete;
};

void draw_vertices(IDirect3DDevice9 *dev, uint32_t scene)
{
    auto *print = print_of(dev);
    if (print == nullptr || g.vertices.empty()) {
        return;
    }
    const restore_t restore{dev};
    if (restore.block == nullptr) {
        return;
    }
    constexpr std::pair<D3DRENDERSTATETYPE, DWORD> STATES[] = {
        {D3DRS_ZENABLE, D3DZB_TRUE}, {D3DRS_ZWRITEENABLE, TRUE}, {D3DRS_ZFUNC, D3DCMP_LESSEQUAL}, {D3DRS_ALPHABLENDENABLE, FALSE},
        {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE},
        {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_FOGENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_CLIPPLANEENABLE, 0},
        {D3DRS_CLIPPING, TRUE}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_SHADEMODE, D3DSHADE_GOURAUD}, {D3DRS_SPECULARENABLE, FALSE},
        {D3DRS_LIGHTING, FALSE}, {D3DRS_COLORVERTEX, TRUE}, {D3DRS_WRAP0, 0}, {D3DRS_VERTEXBLEND, D3DVBF_DISABLE},
        {D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE}, {D3DRS_COLORWRITEENABLE, 7}};
    for (const auto &[state, value] : STATES) {
        IDirect3DDevice9_SetRenderState(dev, state, value);
    }
    constexpr std::pair<D3DTEXTURESTAGESTATETYPE, DWORD> STAGES[] = {
        {D3DTSS_COLOROP, D3DTOP_MODULATE}, {D3DTSS_COLORARG1, D3DTA_TEXTURE}, {D3DTSS_COLORARG2, D3DTA_DIFFUSE},
        {D3DTSS_ALPHAOP, D3DTOP_SELECTARG1}, {D3DTSS_ALPHAARG1, D3DTA_DIFFUSE}, {D3DTSS_RESULTARG, D3DTA_CURRENT},
        {D3DTSS_TEXCOORDINDEX, 0}, {D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE}};
    for (const auto &[state, value] : STAGES) {
        IDirect3DDevice9_SetTextureStageState(dev, 0, state, value);
    }
    IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    constexpr std::pair<D3DSAMPLERSTATETYPE, DWORD> SAMPLERS[] = {
        {D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP}, {D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC},
        {D3DSAMP_MAGFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MIPFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MAXANISOTROPY, 4}, {D3DSAMP_SRGBTEXTURE, FALSE},
        {D3DSAMP_MIPMAPLODBIAS, 0}, {D3DSAMP_MAXMIPLEVEL, 0}};
    for (const auto &[state, value] : SAMPLERS) {
        IDirect3DDevice9_SetSamplerState(dev, 0, state, value);
    }

    // The vertices have the camera as origin and the matrix is moved there: exact far away from the middle of the city
    D3DMATRIX identity{};
    identity.m[0][0] = identity.m[1][1] = identity.m[2][2] = identity.m[3][3] = 1;
    D3DMATRIX clip;
    std::memcpy(&clip, reinterpret_cast<const void *>(scene + 0x18C), sizeof(clip));
    const auto *eye = &mem<float>(scene + 0x28C);
    for (int column = 0; column < 4; ++column) {
        double origin = static_cast<double>(clip.m[3][column]);
        for (int row = 0; row < 3; ++row) {
            origin += static_cast<double>(clip.m[row][column]) * static_cast<double>(eye[row]);
        }
        clip.m[3][column] = static_cast<float>(origin);
    }
    if (const auto *offset = look_temporal::offset(); offset != nullptr) {
        for (auto &row : clip.m) {
            row[0] += offset[0] * row[3];
            row[1] += offset[1] * row[3];
        }
    }
    IDirect3DDevice9_SetTransform(dev, D3DTS_WORLD, &identity);
    IDirect3DDevice9_SetTransform(dev, D3DTS_VIEW, &identity);
    IDirect3DDevice9_SetTransform(dev, D3DTS_PROJECTION, &clip);
    IDirect3DDevice9_SetTexture(dev, 0, reinterpret_cast<IDirect3DBaseTexture9 *>(print));
    IDirect3DDevice9_SetStreamSourceFreq(dev, 0, 1);
    IDirect3DDevice9_SetVertexShader(dev, nullptr);
    IDirect3DDevice9_SetPixelShader(dev, nullptr);
    IDirect3DDevice9_SetFVF(dev, D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, static_cast<UINT>(g.vertices.size() / 3), g.vertices.data(), sizeof(vertex));
}

light_t light_now()
{
    // day, night, rain, sunset
    static constexpr vec COLORS[4] = {{1, 1, 1}, {0.50f, 0.54f, 0.70f}, {0.74f, 0.77f, 0.84f}, {1.0f, 0.86f, 0.74f}};
    light_t light;
    const auto &now = daytime::now();
    vec sum;
    for (int i = 0; i < 4; ++i) {
        sum = sum + COLORS[i] * now.weights[i];
    }
    if (sum.x > 0.2f) {
        light.color = sum;
    }
    return light;
}

void __cdecl draw_boxes(void *)
{
    const auto scene = mem<uint32_t>(0x00971F00);
    auto *dev = ui::device();
    if (scene == 0 || dev == nullptr) {
        return;
    }
    const vec eye = mem<vec>(scene + 0x28C);
    g.vertices.clear();
    builder to{g.vertices, eye, light_now()};
    int on_back_now = 0;
    frame outermost;
    for (auto &box : g.boxes) {
        frame f;
        if (!frame_of(box, f)) {
            box.to = NOBODY;  // the figure is gone, and the box with it
            continue;
        }
        if (length(f.at - eye) > 160) {
            continue;
        }
        to.add_box(f, g.damage, box.number);
        if (box.to == ON_BACK && box.part >= 1) {
            ++on_back_now;
            outermost = f;
        }
    }
    std::erase_if(g.boxes, [](const box_t &b) { return b.to == NOBODY; });
    if (const auto h = hero(); on_back_now > 0 && h != 0) {
        vec anchors[4];
        const auto place = place_of(h);
        if (const auto body = body_of(h); body.skeleton != nullptr) {
            tie(body.bones, anchors);
            for (auto &a : anchors) {
                a = place.point(a);
            }
            to.add_net(outermost, anchors, on_back_now);
        }
    }
    draw_vertices(dev, scene);
}

uint32_t g_next_world_end = 0;

void __cdecl world_end()
{
    const auto scene = mem<uint32_t>(0x00971F00);
    if (!g.boxes.empty() && scene != 0 && mem<uint32_t>(scene + 0x32C) == 0 && world() != 0 && hero() != 0) {
        advance();
        using add_t = void(__cdecl *)(int, void(__cdecl *)(void *), void *);
        reinterpret_cast<add_t>(0x00769F50)(2, &draw_boxes, nullptr);
    }
    reinterpret_cast<void(__cdecl *)()>(g_next_world_end)();
}

// ---------------------------------------------------------------------------------------------
// Condition

pizza::state_t g_state;

struct {
    struct point {
        float time;
        vec at;
    };
    std::array<point, 64> points;  // the last ones, in a circle
    int count = 0;
    float health = -1;
    float knock = 0;       // what the present blow has cost already
    float knock_time = -10;
    float upside_down = 0;
    bool wet = false;
} g_watch;

void lose(float amount, pizza::trouble what, bool in_one_piece)
{
    if (amount <= 0) {
        return;
    }
    g_state.condition = std::max(g_state.condition - amount, 0.0f);
    g.damage = 1 - g_state.condition;
    // Shaking goes on quietly behind a blow that is still being shown
    if (in_one_piece || g_state.since > 1.5f) {
        g_state.what = what;
        g_state.since = 0;
        g_state.loss = in_one_piece ? amount : 0;
    }
}

// Average speed in the time between two moments of the past, false = not known
bool speed_between(float from, float to, float &speed)
{
    const int size = static_cast<int>(g_watch.points.size());
    const int known = std::min(g_watch.count, size);
    const decltype(g_watch.points)::value_type *a = nullptr, *b = nullptr;
    for (int i = 1; i <= known; ++i) {  // the latest first
        const auto &p = g_watch.points[static_cast<size_t>((g_watch.count - i) % size)];
        if (p.time <= to + 0.0001f && b == nullptr) {
            b = &p;
        }
        if (p.time <= from + 0.0001f) {
            a = &p;
            break;
        }
    }
    if (a == nullptr || b == nullptr || b->time - a->time < 0.01f) {
        return false;
    }
    speed = length(b->at - a->at) / (b->time - a->time);
    return true;
}

}  // namespace

// ---------------------------------------------------------------------------------------------

namespace pizza {

bool install(bool show)
{
    const auto pose = call_target(0x004A8A8D);
    const auto end = call_target(0x0054E56D);
    static constexpr uint8_t ADD_CALLBACK[] = {0x8B, 0x44, 0x24, 0x04, 0x83, 0xE8, 0x00, 0x74};
    const bool known = modern_ini::bytes_match(0x00769F50, ADD_CALLBACK, sizeof(ADD_CALLBACK)) || mem<uint8_t>(0x00769F50) == 0xE9;
    if (!show || pose == 0 || end == 0 || !known) {
        return false;
    }
    g_next_pose = pose;
    g_next_world_end = end;
    REDIRECT(0x004A8A8D, pose_ready);
    REDIRECT(0x0054E56D, world_end);
    g.show = true;
    return true;
}

bool nearest_shop(const float (&from)[3], float reach, float (&sign)[3])
{
    bool found = false;
    for (const auto &shop : SHOPS) {
        const float d = std::hypot(shop[0] - from[0], shop[2] - from[2]);
        if (d < reach) {
            reach = d;
            std::copy(std::begin(shop), std::end(shop), std::begin(sign));
            found = true;
        }
    }
    return found;
}

void serve(uint32_t owner, int boxes)
{
    clear();
    if (!g.show || world() == 0) {
        return;
    }
    g.time = world_time();
    for (int i = 0; i < std::clamp(boxes, 1, MOST_BOXES); ++i) {
        g.boxes.push_back({ON_PALM, ON_PALM, owner, owner, 1, i});
    }
}

void show_in_hands(uint32_t owner)
{
    clear();
    if (g.show && world() != 0) {
        g.time = world_time();
        g.boxes.push_back({IN_HANDS, IN_HANDS, owner, owner, 1, 0});
    }
}

void pick_up(int boxes)
{
    g_state = {};
    g.damage = 0;
    g_watch.health = -1;
    g_watch.wet = false;
    g_watch.upside_down = 0;
    jumped();
    if (!g.show || world() == 0) {
        return;
    }
    if (g.boxes.empty()) {  // the baker had none: they are simply there
        for (int i = 0; i < std::clamp(boxes, 1, MOST_BOXES); ++i) {
            g.boxes.push_back({ON_BACK, ON_BACK, 0, 0, 1, i});
        }
        return;
    }
    g.time = world_time();
    for (auto &box : g.boxes) {
        box.from = box.to;
        box.from_who = box.to_who;
        box.to = ON_BACK;
        box.to_who = 0;
        box.part = 0;
    }
}

bool hand_over(uint32_t receiver)
{
    box_t *last = nullptr;
    for (auto &box : g.boxes) {
        if (box.to == ON_BACK && (last == nullptr || box.number > last->number)) {
            last = &box;
        }
    }
    if (last == nullptr) {
        return false;
    }
    last->from = ON_BACK;
    last->from_who = 0;
    last->to = IN_HANDS;
    last->to_who = receiver;
    last->part = 0;
    g.time = world_time();
    return true;
}

void throw_away()
{
    std::erase_if(g.boxes, [](const box_t &b) { return b.to == ON_BACK; });
}

void clear()
{
    g.boxes.clear();
    g_state = {};
    g.damage = 0;
    g.speed = 0;
    jumped();
}

void jumped()
{
    g_watch.count = 0;
    g_watch.knock = 0;
}

const state_t &state()
{
    return g_state;
}

void watch(float health)
{
    const auto h = hero();
    if (h == 0) {
        return;
    }
    const float now = world_time();
    const auto place = place_of(h);
    const int size = static_cast<int>(g_watch.points.size());
    float dt = 0;
    if (g_watch.count > 0) {
        const auto &last = g_watch.points[static_cast<size_t>((g_watch.count - 1) % size)];
        dt = now - last.time;
        if (dt >= 0 && dt < 0.0005f) {
            return;  // the world stands still
        }
        // After a pause, a long picture or a journey nothing is known about the speed
        if (dt < 0 || dt > 0.12f || length(place.at - last.at) > 15) {
            jumped();
            dt = 0;
        }
    }
    g_watch.points[static_cast<size_t>(g_watch.count % size)] = {now, place.at};
    if (++g_watch.count >= size * 1000) {
        g_watch.count = size + g_watch.count % size;
    }
    g_state.since += dt;

    // Blows: the speed is suddenly gone. A jump from the street has about 9 m/s, a fall from a house 25
    constexpr float HARMLESS = 11.5f;
    float before = 0, after = 0;
    if (speed_between(now - 0.05f, now, after)) {
        g.speed = after;
        if (speed_between(now - 0.19f, now - 0.13f, before)) {
            if (now - g_watch.knock_time > 0.4f) {
                g_watch.knock = 0;
            }
            const float cost = std::clamp((before - after - HARMLESS) * 0.022f, 0.0f, 0.5f);
            if (cost > g_watch.knock + 0.005f) {
                const float more = cost - g_watch.knock;
                const bool same = g_watch.knock > 0;
                g_watch.knock = cost;
                g_watch.knock_time = now;
                lose(more, KNOCKED, true);
                if (same) {
                    g_state.loss = cost;
                }
            }
        }
        // Racing downwards and loops shake it a little
        const float wild = std::clamp((after - 36) / 12, 0.0f, 1.0f) * 0.035f;
        lose(wild * dt, SHAKEN, false);
    }

    const auto body = body_of(h);
    const auto chest = body.skeleton != nullptr ? posed_frame(body.bones[CHEST], CHEST_BIND) * place : place;
    g_watch.upside_down = chest.direction({0, 1, 0}).y < -0.35f ? g_watch.upside_down + dt : 0;
    if (g_watch.upside_down > 0.6f) {
        lose(0.05f * dt, SHAKEN, false);
    }

    if (health >= 0) {
        if (g_watch.health - health > 0.004f) {
            lose(0.04f + (g_watch.health - health) * 0.5f, HIT, true);
        }
        g_watch.health = health;
    }

    // Streets are above 0.2, the figure's middle is one metre higher
    if (place.at.y < -0.4f && !g_watch.wet) {
        lose(0.6f, WET, true);
        g_watch.wet = true;
    } else if (place.at.y > 0.8f) {
        g_watch.wet = false;
    }
}

int delivered()
{
    return suits::feat("pizzas");
}

int tours()
{
    return suits::feat("pizza_tours");
}

int perfect()
{
    return suits::feat("pizza_perfect");
}

int level()
{
    return std::clamp(tours(), 0, 8);
}

int best(int boxes)
{
    return suits::feat(("pizza_best_" + std::to_string(boxes)).c_str());
}

void count_delivery(bool as_new)
{
    suits::set_feat("pizzas", delivered() + 1);
    if (as_new) {
        suits::set_feat("pizza_perfect", perfect() + 1);
    }
}

bool count_tour(int boxes, int rating)
{
    suits::set_feat("pizza_tours", tours() + 1);
    if (rating <= best(boxes)) {
        return false;
    }
    suits::set_feat(("pizza_best_" + std::to_string(boxes)).c_str(), rating);
    return true;
}

}  // namespace pizza
