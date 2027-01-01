// Figures and shadows of the picture style.
//
// Figures: every person is drawn with one of eight small pixel shaders (USPerson, 0x8AF3D8-0x8AF5DF in USM.exe) and
// four skinning vertex shaders. While a style is on, both are replaced for the duration of the draw. The new pair
// reads the registers the game has set anyway and writes the normal, distance and light of the figure to a second
// target, so the picture passes know where a figure is.
//
// Shadows: the picture passes need to know what stands between a point and the sun, also outside the picture. Draws
// of solid world parts are remembered together with their position. Parts that stay at the same place are drawn
// from the sun into two maps (near, far), spread over several frames. Figures and moving parts get a map of their
// own, which is new in every frame. A finished map replaces the last one with a short cross-fade.

#include "look_scene.h"

#include "look_hdr.h"

#include "daytime.h"
#include "look_temporal.h"

#include "profile.h"
#include "battle_armor.h"
#include "battle_damage.h"
#include "battle_symbiote.h"
#include "suits.h"
#include "wardrobe.h"
#include "web_style.h"

#include "variable.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace look_scene {

const char *const SHADER_NAMES[S_COUNT] = {"vs_figure", "ps_figure", "vs_caster", "vs_caster_figure", "ps_caster", "vs_round", "ps_round",
                                             "vs_motion", "vs_motion_figure", "ps_motion",
                                             "vs_figure_torn", "ps_figure_torn", "vs_outline_torn", "ps_outline_torn", "vs_scrap", "ps_scrap",
                                             "ps_figure_armor", "ps_outline_armor", "ps_figure_parts", "vs_spark", "ps_spark",
                                             "ps_symbiote_torn", "ps_symbiote_outline", "vs_strand", "ps_strand", "ps_strand_line"};

namespace {

constexpr int REGISTERS = 92;       // the game never uses more
constexpr int MAP_SIZE = 2048;
constexpr float MAP_RADIUS[3] = {40.0f, 230.0f, 20.0f};  // half the width of a map in metres
constexpr float MAP_DEPTH = 700.0f;                      // half the depth
constexpr int DRAWS_PER_FRAME = 450;
constexpr size_t MAX_CASTERS = 16000;
constexpr size_t MAX_FIGURES = 96;          // that throw shadows
constexpr size_t MAX_MOVING_FIGURES = 256;  // whose motion is known
constexpr size_t MAX_MOVERS = 512;
constexpr int FRAMES_TO_SETTLE = 8;
constexpr DWORD KEEP_SMALL_MS = 60000;  // unseen small parts keep throwing shadows for this long, big ones stay
constexpr float KEEP_DISTANCE = 420.0f;  // unseen parts further away across the light are forgotten, the far map ends before
constexpr float FADE_MS = 300.0f;        // from one shadow map to the next
constexpr float FADE_FAST_MS = 100.0f;   // the same while the camera moves quickly
constexpr auto FOURCC_INTZ = static_cast<D3DFORMAT>(MAKEFOURCC('I', 'N', 'T', 'Z'));
constexpr auto FOURCC_NULL = static_cast<D3DFORMAT>(MAKEFOURCC('N', 'U', 'L', 'L'));

IDirect3DDevice9Vtbl g_original{};
settings g_settings;

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

template <typename T>
T *keep(T *object)
{
    if (object != nullptr) {
        object->lpVtbl->AddRef(object);
    }
    return object;
}

// ---------------------------------------------------------------------------------------------
// Shaders of the game

struct vertex_kind {
    int matrix = -1;      // first of the four clip matrix registers, if the position is used unchanged
    bool person = false;  // skinned body of a figure
    bool outline = false;  // black outline of a figure
};

struct pixel_kind {
    int person = -1;  // number in the table of the person shader: bit 0 light, bit 1 black areas, bit 2 highlights
    int street = -1;  // number of shadow textures
};

std::unordered_map<const void *, vertex_kind> g_vertex_kinds;
std::unordered_map<const void *, pixel_kind> g_pixel_kinds;
IDirect3DPixelShader9 *g_plain_street = nullptr;  // belongs to the game

// Length in DWORDs including the end mark
size_t code_length(const DWORD *code)
{
    size_t i = 1;
    while (i < 20000 && code[i] != 0x0000FFFF) {
        i += ((code[i] & 0xFFFF) == 0xFFFE ? 1 + ((code[i] >> 16) & 0x7FFF) : 1);
    }
    return i + 1;
}

bool same_code(const DWORD *code, uint32_t address)
{
    const auto *other = reinterpret_cast<const DWORD *>(address);
    return code == other || (code[0] == other[0] && std::memcmp(code, other, code_length(other) * sizeof(DWORD)) == 0);
}

// Looks for "dp4 oPos.x, position, cN" and the like in a vs_1_1 program. Anything else that happens to the position
// (bones, scaling, offsets) makes the draw unusable as a simple shadow caster.
int find_matrix(const DWORD *code)
{
    if (code[0] != 0xFFFE0101) {
        return -1;
    }

    const auto type_of = [](DWORD p) { return ((p >> 28) & 7) | ((p >> 8) & 0x18); };
    int input = -1;
    bool copies[32]{};  // temporary registers that hold the unchanged position
    int first = -1;
    int found = 0;
    const size_t length = code_length(code);
    for (size_t i = 1; i + 1 < length;) {
        const DWORD op = code[i] & 0xFFFF;
        if (op == 0xFFFE) {
            i += 1 + ((code[i] >> 16) & 0x7FFF);
            continue;
        }

        const DWORD *p = code + i + 1;
        size_t n = (op == 81 ? 5 : 0);
        if (op != 81) {
            while (i + 1 + n < length && (p[n] & 0x80000000u) != 0) {
                ++n;
            }
        }

        if (op == 31 && n == 2) {  // dcl
            if ((p[0] & 0x1F) == D3DDECLUSAGE_POSITION && ((p[0] >> 16) & 0xF) == 0) {
                input = static_cast<int>(p[1] & 0x7FF);
            }
        } else if (n >= 2) {
            const auto is_position = [&](DWORD s) {
                const auto number = s & 0x7FF;
                return (s & 0x0F000000) == 0 && ((type_of(s) == D3DSPR_INPUT && static_cast<int>(number) == input) ||
                                                (type_of(s) == D3DSPR_TEMP && number < 32 && copies[number]));
            };
            const auto target = type_of(p[0]);
            const auto number = p[0] & 0x7FF;
            const auto mask = (p[0] >> 16) & 0xF;
            if (target == D3DSPR_TEMP && number < 32) {
                if (op == 1 && mask != 8) {
                    copies[number] = is_position(p[1]) && (mask & 7) == 7;
                } else if (mask != 8) {
                    copies[number] = false;
                }
            } else if (target == D3DSPR_RASTOUT && number == 0) {
                if (op != 9 || n != 3 || !is_position(p[1]) || ((p[1] >> 16) & 0xFF) != 0xE4 ||
                    type_of(p[2]) != D3DSPR_CONST || (p[2] & 0x2000) != 0) {
                    return -1;
                }
                const int row = (mask == 1 ? 0 : mask == 2 ? 1 : mask == 4 ? 2 : 3);
                const int start = static_cast<int>(p[2] & 0x7FF) - row;
                if (start < 0 || (first >= 0 && start != first)) {
                    return -1;
                }
                first = start;
                ++found;
            }
        }
        i += 1 + n;
    }

    return (found == 4 && first + 4 <= REGISTERS ? first : -1);
}

// ---------------------------------------------------------------------------------------------
// What is set at the moment

struct current_t {
    float registers[REGISTERS][4]{};
    IDirect3DVertexShader9 *vertex = nullptr;
    IDirect3DPixelShader9 *pixel = nullptr;
    vertex_kind vertex_info;
    pixel_kind pixel_info;
    IDirect3DVertexDeclaration9 *declaration = nullptr;
    IDirect3DVertexBuffer9 *buffer = nullptr;
    UINT offset = 0;
    UINT stride = 0;
    IDirect3DIndexBuffer9 *indices = nullptr;
    IDirect3DBaseTexture9 *texture = nullptr;
    DWORD z_write = 1;
    DWORD blend = 0;
    DWORD alpha_test = 0;
    DWORD alpha_ref = 0;
    DWORD color_write = 0xF;
};

current_t g_now;

// ---------------------------------------------------------------------------------------------
// Shadow casters

struct geometry {
    IDirect3DVertexBuffer9 *buffer = nullptr;
    IDirect3DIndexBuffer9 *indices = nullptr;
    IDirect3DVertexDeclaration9 *declaration = nullptr;
    IDirect3DBaseTexture9 *texture = nullptr;  // only for parts with holes
    UINT offset = 0;
    UINT stride = 0;
    float alpha_ref = -1;
    draw_call call{};
    float world[3][4]{};  // object -> world
    float clip[4][4]{};   // object -> clip space, only with track_motion
};

struct link {
    int previous = -1;
    int next = -1;
};

struct caster {
    geometry g;
    uint32_t hash = 0;
    uint32_t last_frame = 0;
    int next = -1;
    link by_buffer;   // other parts with the same vertex buffer
    link by_indices;  // other parts with the same index buffer
    int hits = 0;
    bool used = false;
    bool fixed = false;
    DWORD last_seen = 0;
    uint32_t settled = 0;  // number of the near map that was in progress when the part became fixed
    float center[3]{};
    float radius = 0;
    float last_world[3][4]{};  // in the last picture, only with track_motion
    float last_clip[4][4]{};
};

struct figure {
    geometry g;
    float registers[REGISTERS][4]{};
    float place[3]{};  // of the first bone in the world
    bool taken = false;
    struct {
        const void *buffer, *indices;
        UINT start, count;
    } key{};
};

constexpr uint32_t TABLE_SIZE = 16384;
std::vector<caster> g_casters;

// Fixed parts once more in short form for quick comparisons, same numbers as g_casters. radius < 0: nothing
struct sphere {
    float center[3]{};
    float radius = -1;
};
std::vector<sphere> g_spheres;
std::vector<float> g_radii;   // radius and x of g_spheres once more, side by side for the search in remove_twins
std::vector<float> g_places;
std::vector<int> g_drawn;    // parts drawn in this frame, some of them possibly twice or removed again
std::vector<int> g_free;
int g_table[TABLE_SIZE];
std::unordered_map<const void *, int> g_buffer_parts;   // vertex buffer -> first part in g_casters
std::unordered_map<const void *, int> g_indices_parts;  // the same for index buffers
std::vector<figure> g_figures;
size_t g_figure_count = 0;

// Motion since the last picture. The pointers in the lists of the last picture are only compared
struct mover {
    geometry g;
    float before[4][4]{};
    bool known = false;  // before is valid
};
struct seen_part {
    uint32_t key = 0;
    float place[3]{};
    float clip[4][4]{};
};
bool g_track = false;
std::vector<mover> g_movers;
std::vector<seen_part> g_seen;         // parts that moved or are new
std::vector<seen_part> g_seen_before;
std::vector<figure> g_figures_before;
size_t g_figure_count_before = 0;
uint32_t g_frame = 1;
size_t g_sweep = 0;
size_t g_fixed_count = 0;
int g_measured = 0;  // boundaries measured in this frame
int g_waiting = 0;   // parts that stand still and are not measured yet, counted during one round through the list
int g_waiting_now = 0;
uint32_t g_rounds = 0;
uint32_t g_build_number = 1;  // counts the near maps

// Scene with the simplified city (city_lod::render, 0x540380): thousands of plain boxes in place of distant buildings
const void *g_box_scene = nullptr;

void __cdecl begin_box_scene(int type)
{
    reinterpret_cast<void(__cdecl *)(int)>(0x0076C970)(type);  // nglListBeginScene
    g_box_scene = var<const void *>(0x00971F00);
}

void watch_box_scene()
{
    constexpr uint32_t ADDRESS = 0x005403F5;
    auto *place = reinterpret_cast<uint8_t *>(ADDRESS);
    const uint32_t before = 0x0076C970 - ADDRESS - 5;
    const uint32_t after = reinterpret_cast<uint32_t>(&begin_box_scene) - ADDRESS - 5;
    DWORD old = 0;
    if (place[0] == 0xE8 && std::memcmp(place + 1, &before, 4) == 0 && VirtualProtect(place, 5, PAGE_EXECUTE_READWRITE, &old)) {
        std::memcpy(place + 1, &after, 4);
        VirtualProtect(place, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), place, 5);
    }
}

struct counters {
    int fixed = 0, transient = 0, figures = 0, cel = 0, builds = 0, frames = 0;
    int boxes = 0, twins = 0, far_away = 0, old = 0, rejected = 0;
    double ms = 0;
};
counters g_count;

float g_light_direction[3] = {-0.5588f, 0.7112f, -0.4267f};  // to the sun, as in the maps

// The game reuses vertex and index buffers of unloaded meshes. Writing to a buffer ends its shadows.
CRITICAL_SECTION g_write_lock;
std::vector<const void *> g_written;
std::atomic<bool> g_any_written{false};

void buffer_written(const void *buffer)
{
    EnterCriticalSection(&g_write_lock);
    if (g_written.size() < 4096 && (g_written.empty() || g_written.back() != buffer)) {
        g_written.push_back(buffer);
    }
    LeaveCriticalSection(&g_write_lock);
    g_any_written = true;
}

// Vertex and index buffers have the same function order, and Lock takes the same arguments.
using lock_t = HRESULT(WINAPI *)(void *, UINT, UINT, void **, DWORD);
struct patched_table {
    void **table;
    lock_t lock;
};
patched_table g_tables[8];
std::atomic<int> g_table_count{0};

HRESULT WINAPI lock_buffer(void *self, UINT offset, UINT size, void **data, DWORD flags)
{
    auto **table = *reinterpret_cast<void ***>(self);
    const int count = g_table_count;
    for (int i = 0; i < count; ++i) {
        if (g_tables[i].table == table) {
            if ((flags & (D3DLOCK_READONLY | D3DLOCK_DISCARD)) == 0) {
                buffer_written(self);
            }
            return g_tables[i].lock(self, offset, size, data, flags);
        }
    }

    return D3DERR_INVALIDCALL;
}

// True if writing to this buffer is noticed from now on
bool watch_buffer(void *buffer)
{
    constexpr int LOCK = 11;
    auto **table = *reinterpret_cast<void ***>(buffer);
    for (int i = 0; i < g_table_count; ++i) {
        if (g_tables[i].table == table) {
            return true;
        }
    }

    DWORD old = 0;
    if (g_table_count >= 8 || !VirtualProtect(table + LOCK, sizeof(void *), PAGE_EXECUTE_READWRITE, &old)) {
        return false;
    }

    g_tables[g_table_count] = {table, reinterpret_cast<lock_t>(table[LOCK])};
    ++g_table_count;
    table[LOCK] = reinterpret_cast<void *>(&lock_buffer);
    VirtualProtect(table + LOCK, sizeof(void *), old, &old);
    return true;
}

void keep_geometry(geometry &g)
{
    keep(g.buffer);
    keep(g.indices);
    keep(g.declaration);
    keep(g.texture);
}

void release_geometry(geometry &g)
{
    release(g.buffer);
    release(g.indices);
    release(g.declaration);
    release(g.texture);
}

// Chains of all parts that use the same buffer: a written buffer finds its parts without a search
void add_to_chain(std::unordered_map<const void *, int> &heads, link caster::*member, const void *buffer, int index)
{
    if (buffer == nullptr) {
        return;
    }

    auto &own = g_casters[static_cast<size_t>(index)].*member;
    const auto [it, first] = heads.try_emplace(buffer, index);
    own = {-1, first ? -1 : it->second};
    if (!first) {
        (g_casters[static_cast<size_t>(it->second)].*member).previous = index;
        it->second = index;
    }
}

void remove_from_chain(std::unordered_map<const void *, int> &heads, link caster::*member, const void *buffer, int index)
{
    if (buffer == nullptr) {
        return;
    }

    const auto own = g_casters[static_cast<size_t>(index)].*member;
    if (own.next >= 0) {
        (g_casters[static_cast<size_t>(own.next)].*member).previous = own.previous;
    }
    if (own.previous >= 0) {
        (g_casters[static_cast<size_t>(own.previous)].*member).next = own.next;
    } else if (own.next >= 0) {
        heads[buffer] = own.next;
    } else {
        heads.erase(buffer);
    }
}

void set_radius(size_t index, float radius)
{
    g_spheres[index].radius = radius;
    g_radii[index] = radius;
}

void remove_caster(int index)
{
    auto &c = g_casters[static_cast<size_t>(index)];
    if (!c.used) {
        return;
    }

    for (int *link = &g_table[c.hash % TABLE_SIZE]; *link >= 0; link = &g_casters[static_cast<size_t>(*link)].next) {
        if (*link == index) {
            *link = c.next;
            break;
        }
    }

    g_fixed_count -= c.fixed;
    remove_from_chain(g_buffer_parts, &caster::by_buffer, c.g.buffer, index);
    remove_from_chain(g_indices_parts, &caster::by_indices, c.g.indices, index);
    release_geometry(c.g);
    c = caster{};
    set_radius(static_cast<size_t>(index), -1);
    g_free.push_back(index);
}

void remove_all_casters()
{
    for (size_t i = 0; i < g_casters.size(); ++i) {
        remove_caster(static_cast<int>(i));
    }

    for (size_t i = 0; i < g_figure_count; ++i) {
        release_geometry(g_figures[i].g);
    }
    g_figure_count = 0;
    g_figure_count_before = 0;
    g_seen_before.clear();
    g_drawn.clear();
}

void drop_written_buffers()
{
    if (!g_any_written) {
        return;
    }

    static std::vector<const void *> s_list;
    EnterCriticalSection(&g_write_lock);
    s_list.swap(g_written);
    g_any_written = false;
    LeaveCriticalSection(&g_write_lock);

    for (const auto *buffer : s_list) {
        for (auto it = g_buffer_parts.find(buffer); it != g_buffer_parts.end(); it = g_buffer_parts.find(buffer)) {
            remove_caster(it->second);
        }
        for (auto it = g_indices_parts.find(buffer); it != g_indices_parts.end(); it = g_indices_parts.find(buffer)) {
            remove_caster(it->second);
        }
    }
    s_list.clear();
}

// Object -> world from the clip matrix. Depth and width of the clip space are enough, clip z would be too coarse.
void world_matrix(const float (*clip)[4], const camera &cam, float (*out)[4])
{
    for (int column = 0; column < 4; ++column) {
        const float last = (column == 3 ? 1.0f : 0.0f);
        const float x = clip[0][column] * cam.tan_x - cam.rows[3][0] * last;
        const float y = clip[1][column] * cam.tan_y - cam.rows[3][1] * last;
        const float z = clip[3][column] - cam.rows[3][2] * last;
        for (int axis = 0; axis < 3; ++axis) {
            out[axis][column] = cam.rows[axis][0] * x + cam.rows[axis][1] * y + cam.rows[axis][2] * z;
        }
    }
}

bool current_geometry(const draw_call &call, geometry &g)
{
    if (g_now.buffer == nullptr || g_now.declaration == nullptr || g_now.stride < 12 ||
        (call.indexed && g_now.indices == nullptr) ||
        (call.type != D3DPT_TRIANGLELIST && call.type != D3DPT_TRIANGLESTRIP)) {
        return false;
    }

    g.buffer = g_now.buffer;
    g.indices = (call.indexed ? g_now.indices : nullptr);
    g.declaration = g_now.declaration;
    g.offset = g_now.offset;
    g.stride = g_now.stride;
    g.call = call;
    if (g_now.alpha_test != 0 && g_now.texture != nullptr) {
        g.texture = g_now.texture;
        g.alpha_ref = std::max(static_cast<float>(g_now.alpha_ref & 0xFF) / 255.0f, 0.02f);
    }
    return true;
}

constexpr float TOLERANCE = 0.03f;  // metres

void add_mover(const geometry &g, uint32_t key, const float (*before)[4])
{
    if (g_movers.size() >= MAX_MOVERS) {
        return;
    }

    seen_part now;
    now.key = key;
    for (int axis = 0; axis < 3; ++axis) {
        now.place[axis] = g.world[axis][3];
    }
    std::memcpy(now.clip, g.clip, sizeof(now.clip));
    g_seen.push_back(now);

    if (before == nullptr) {
        float nearest = 2.5f * 2.5f;
        for (const auto &old : g_seen_before) {
            if (old.key == key) {
                float away = 0;
                for (int axis = 0; axis < 3; ++axis) {
                    away += (old.place[axis] - now.place[axis]) * (old.place[axis] - now.place[axis]);
                }
                if (away < nearest) {
                    nearest = away;
                    before = old.clip;
                }
            }
        }
    }

    auto &m = g_movers.emplace_back();
    m.g = g;
    m.known = before != nullptr;
    if (m.known) {
        std::memcpy(m.before, before, sizeof(m.before));
        keep_geometry(m.g);
    }
}

void forget_movers()
{
    for (auto &m : g_movers) {
        if (m.known) {
            release_geometry(m.g);
        }
    }
    g_movers.clear();
}

// Looks for a known part at the same place
bool refresh_part(uint32_t hash, const geometry &g, uint32_t key)
{
    for (int i = g_table[hash % TABLE_SIZE]; i >= 0; i = g_casters[static_cast<size_t>(i)].next) {
        auto &c = g_casters[static_cast<size_t>(i)];
        if (c.hash != hash || c.g.buffer != g.buffer || c.g.indices != g.indices || c.g.call.start != g.call.start ||
            c.g.call.base != g.call.base || c.g.call.count != g.call.count) {
            continue;
        }

        float moved = 0;
        float turned = 0;
        for (int row = 0; row < 3; ++row) {
            moved = std::max(moved, std::fabs(c.g.world[row][3] - g.world[row][3]));
            for (int column = 0; column < 3; ++column) {
                turned += std::fabs(c.g.world[row][column] - g.world[row][column]);
            }
        }

        if (moved < TOLERANCE && turned < 0.01f) {
            if (c.last_frame != g_frame) {
                if (g_track) {
                    // Slower than the tolerance is still motion. Below 4 mm it is the rounding of the matrices
                    if (c.last_frame + 1 == g_frame) {
                        float way = 0;
                        float turn = 0;
                        for (int row = 0; row < 3; ++row) {
                            way = std::max(way, std::fabs(c.last_world[row][3] - g.world[row][3]));
                            for (int column = 0; column < 3; ++column) {
                                turn = std::max(turn, std::fabs(c.last_world[row][column] - g.world[row][column]));
                            }
                        }
                        if (way > 0.004f || turn > 0.001f) {
                            add_mover(g, key, c.last_clip);
                        }
                    }
                    std::memcpy(c.last_world, g.world, sizeof(c.last_world));
                    std::memcpy(c.last_clip, g.clip, sizeof(c.last_clip));
                }
                ++c.hits;
                c.last_frame = g_frame;
                g_drawn.push_back(i);
            }
            c.last_seen = GetTickCount();
            return true;
        }
    }

    return false;
}

void remember_part(const draw_call &call, const camera &cam)
{
    geometry g;
    if (!current_geometry(call, g)) {
        return;
    }

    const auto mix = [](uint32_t h, uint32_t v) { return (h ^ v) * 0x9E3779B1u; };
    uint32_t hash = mix(0x811C9DC5u, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g.buffer)));
    hash = mix(hash, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g.indices)));
    hash = mix(hash, call.start);
    hash = mix(hash, static_cast<uint32_t>(call.base));
    hash = mix(hash, call.count);
    const uint32_t key = hash;

    // The place belongs to the key, otherwise hundreds of equal lamps would share one entry of the table. Close to
    // the edge of a cell the neighbour is searched as well.
    world_matrix(&g_now.registers[g_now.vertex_info.matrix], cam, g.world);
    if (g_track) {
        std::memcpy(g.clip, &g_now.registers[g_now.vertex_info.matrix], sizeof(g.clip));
    }
    const auto round_down = [](float v) {
        const int i = static_cast<int>(v);
        return i - (static_cast<float>(i) > v ? 1 : 0);
    };
    const auto cell = [&](const int *place) {
        uint32_t h = hash;
        for (int axis = 0; axis < 3; ++axis) {
            h = mix(h, static_cast<uint32_t>(place[axis]));
        }
        return h ^ (h >> 15);
    };

    int low[3];
    int high[3];
    int two = 0;  // axes with two different cells, rarely any
    for (int axis = 0; axis < 3; ++axis) {
        low[axis] = round_down(g.world[axis][3] - TOLERANCE);
        high[axis] = round_down(g.world[axis][3] + TOLERANCE);
        two |= (low[axis] != high[axis] ? 1 << axis : 0);
    }
    for (int corner = 0; corner < 8; ++corner) {
        if ((corner & ~two) != 0) {
            continue;
        }

        const int place[3] = {(corner & 1) != 0 ? high[0] : low[0], (corner & 2) != 0 ? high[1] : low[1],
                              (corner & 4) != 0 ? high[2] : low[2]};
        if (refresh_part(cell(place), g, key)) {
            return;
        }
    }
    const int middle[3] = {round_down(g.world[0][3]), round_down(g.world[1][3]), round_down(g.world[2][3])};
    hash = cell(middle);
    if (g_track) {
        add_mover(g, key, nullptr);
    }

    if (g_free.empty()) {
        if (g_casters.size() >= MAX_CASTERS) {
            ++g_count.rejected;
            return;
        }
        g_free.push_back(static_cast<int>(g_casters.size()));
        g_casters.emplace_back();
        g_spheres.emplace_back();
        g_radii.push_back(-1);
        g_places.push_back(0);
    }

    const int index = g_free.back();
    g_free.pop_back();
    auto &c = g_casters[static_cast<size_t>(index)];
    c = caster{};
    c.g = g;
    keep_geometry(c.g);
    c.hash = hash;
    c.used = true;
    c.hits = 1;
    c.last_frame = g_frame;
    std::memcpy(c.last_world, g.world, sizeof(c.last_world));
    std::memcpy(c.last_clip, g.clip, sizeof(c.last_clip));
    c.last_seen = GetTickCount();
    c.next = g_table[hash % TABLE_SIZE];
    g_table[hash % TABLE_SIZE] = index;
    g_drawn.push_back(index);
    add_to_chain(g_buffer_parts, &caster::by_buffer, g.buffer, index);
    add_to_chain(g_indices_parts, &caster::by_indices, g.indices, index);
}

// Measures a part that did not move. Only possible for the buffers of loaded meshes, which stay readable.
bool settle(caster &c)
{
    D3DVERTEXBUFFER_DESC desc{};
    if (FAILED(c.g.buffer->lpVtbl->GetDesc(c.g.buffer, &desc)) || !is_managed_pool(desc.Pool) ||
        (desc.Usage & (D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY)) != 0 || !watch_buffer(c.g.buffer) ||
        (c.g.indices != nullptr && !watch_buffer(c.g.indices))) {
        return false;
    }

    D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH + 1];
    UINT count = 0;
    if (FAILED(c.g.declaration->lpVtbl->GetDeclaration(c.g.declaration, elements, &count))) {
        return false;
    }

    UINT position = ~0u;
    for (UINT i = 0; i < count; ++i) {
        if (elements[i].Stream == 0 && elements[i].Usage == D3DDECLUSAGE_POSITION && elements[i].UsageIndex == 0 &&
            (elements[i].Type == D3DDECLTYPE_FLOAT3 || elements[i].Type == D3DDECLTYPE_FLOAT4)) {
            position = elements[i].Offset;
        }
    }

    const auto &call = c.g.call;
    const UINT vertices = (call.indexed ? call.vertices : call.count * 3 + 2);
    const auto first = static_cast<UINT>(call.indexed ? call.base + static_cast<INT>(call.min) : static_cast<INT>(call.start));
    const UINT begin = c.g.offset + first * c.g.stride;
    if (position == ~0u || begin >= desc.Size) {
        return false;
    }

    const UINT usable = std::min(vertices, (desc.Size - begin) / c.g.stride);
    void *data = nullptr;
    if (usable == 0 || FAILED(c.g.buffer->lpVtbl->Lock(c.g.buffer, begin, usable * c.g.stride, &data, D3DLOCK_READONLY))) {
        return false;
    }

    float low[3] = {1e30f, 1e30f, 1e30f};
    float high[3] = {-1e30f, -1e30f, -1e30f};
    for (UINT i = 0; i < usable; ++i) {
        float p[3];
        std::memcpy(p, static_cast<const uint8_t *>(data) + i * c.g.stride + position, sizeof(p));
        for (int k = 0; k < 3; ++k) {
            low[k] = std::min(low[k], p[k]);
            high[k] = std::max(high[k], p[k]);
        }
    }
    c.g.buffer->lpVtbl->Unlock(c.g.buffer);

    float scale = 0;
    float half = 0;
    for (int row = 0; row < 3; ++row) {
        c.center[row] = c.g.world[row][3];
        float length = 0;
        for (int k = 0; k < 3; ++k) {
            c.center[row] += c.g.world[row][k] * (low[k] + high[k]) * 0.5f;
            length += c.g.world[k][row] * c.g.world[k][row];
        }
        scale = std::max(scale, length);
        half += (high[row] - low[row]) * (high[row] - low[row]) * 0.25f;
    }
    c.radius = std::sqrt(scale * half);
    return std::isfinite(c.radius) && c.radius < 3000.0f;
}

// The same thing in another version: the next level of detail, or a district that was loaded again. The old version is
// not drawn any more and must not shade the new one, whose walls can be a hand's breadth behind.
void remove_twins(size_t index)
{
    const auto &s = g_spheres[index];
    const auto &c = g_casters[index];
    const float limit = std::max(s.radius * 0.12f, 0.05f);
    const float left = s.center[0] - limit;
    const float right = s.center[0] + limit;
    const float smallest = s.radius * 0.85f;
    const float *radii = g_radii.data();
    const float *places = g_places.data();
    constexpr size_t BLOCK = 16;
    for (size_t i = 0; i < g_spheres.size(); ++i) {
        // Most of the list is ruled out 16 at a time, the exact test below decides.
        while (i % BLOCK == 0 && i + BLOCK <= g_spheres.size()) {
            int found = 0;
            for (size_t k = 0; k < BLOCK; ++k) {
                found |= static_cast<int>(radii[i + k] >= smallest) & static_cast<int>(places[i + k] >= left) &
                         static_cast<int>(places[i + k] <= right);
            }
            if (found != 0) {
                break;
            }
            i += BLOCK;
        }
        if (i >= g_spheres.size()) {
            break;
        }

        const auto &o = g_spheres[i];
        if (o.radius < s.radius * 0.85f || o.radius * 0.85f > s.radius || i == index) {
            continue;
        }

        const float d[3] = {o.center[0] - s.center[0], o.center[1] - s.center[1], o.center[2] - s.center[2]};
        if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] < limit * limit && c.last_frame - g_casters[i].last_frame > 2 &&
            c.last_frame > g_casters[i].last_frame) {
            remove_caster(static_cast<int>(i));
            ++g_count.twins;
        }
    }
}

// Looks after a part of the list in every frame
void tidy(const camera &cam)
{
    float eye[3];
    for (int axis = 0; axis < 3; ++axis) {
        eye[axis] = -(cam.rows[axis][0] * cam.rows[3][0] + cam.rows[axis][1] * cam.rows[3][1] + cam.rows[axis][2] * cam.rows[3][2]);
    }

    // Close to the end of the list even near parts have to go: 20 s unseen, then less and less. Moving parts do not
    // count, they leave the list on their own.
    const float full = static_cast<float>(g_fixed_count) / static_cast<float>(MAX_CASTERS);
    const DWORD keep_big = (full < 0.75f ? 0xFFFFFFFFu : static_cast<DWORD>(20000 - 19000 * std::min((full - 0.75f) * 4.2f, 1.0f)));
    const DWORD keep_small = std::min(keep_big, KEEP_SMALL_MS);

    const DWORD now = GetTickCount();
    const size_t part = g_casters.size() / 8 + 1;
    g_measured = 0;
    for (size_t n = 0; n < part && !g_casters.empty(); ++n) {
        if (++g_sweep >= g_casters.size()) {
            g_sweep = 0;
            g_waiting = g_waiting_now;
            g_waiting_now = 0;
            ++g_rounds;
        }
        auto &c = g_casters[g_sweep];
        if (!c.used) {
            continue;
        }

        const uint32_t unseen = g_frame - c.last_frame;
        if (!c.fixed) {
            if (unseen > 2) {
                remove_caster(static_cast<int>(g_sweep));
            } else if (c.hits >= FRAMES_TO_SETTLE && g_measured < 80) {
                ++g_measured;
                c.fixed = settle(c);
                if (c.fixed) {
                    ++g_fixed_count;
                    c.settled = g_build_number;
                    auto &s = g_spheres[g_sweep];
                    std::memcpy(s.center, c.center, sizeof(s.center));
                    g_places[g_sweep] = c.center[0];
                    set_radius(g_sweep, c.radius);
                    remove_twins(g_sweep);
                } else {
                    c.hits = INT32_MIN;  // not again
                }
            } else if (c.hits > 1) {
                ++g_waiting_now;
            }
            continue;
        }

        if (unseen <= 20) {
            continue;
        }

        const DWORD away = now - c.last_seen;
        bool gone = away > (c.radius < 5 ? keep_small : keep_big);
        g_count.old += gone;
        if (!gone) {
            // Distance across the light: a tower far towards the sun can still reach the map
            float d[3];
            float along = 0;
            float square = 0;
            for (int k = 0; k < 3; ++k) {
                d[k] = c.center[k] - eye[k];
                along += d[k] * g_light_direction[k];
                square += d[k] * d[k];
            }
            const float limit = KEEP_DISTANCE + c.radius;
            gone = square - along * along > limit * limit;
            g_count.far_away += gone;
        }
        if (!gone && c.radius < 5) {
            // Small part, for example a parked car: should be visible but is not drawn any more
            float v[3];
            for (int k = 0; k < 3; ++k) {
                v[k] = cam.rows[0][k] * c.center[0] + cam.rows[1][k] * c.center[1] + cam.rows[2][k] * c.center[2] + cam.rows[3][k];
            }
            gone = v[2] > 2 && v[2] < 120 && std::fabs(v[0]) < v[2] * cam.tan_x * 0.85f && std::fabs(v[1]) < v[2] * cam.tan_y * 0.85f;
        }
        if (gone) {
            remove_caster(static_cast<int>(g_sweep));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Shadow maps

struct map_t {
    IDirect3DTexture9 *texture = nullptr;
    IDirect3DSurface9 *surface = nullptr;
    float light[3][4]{};  // world -> map, -1 to 1 and depth 0 to 1
    float center[3]{};
    uint32_t number = 0;
    bool ready = false;
};

// Three maps take turns: one is shown, the one before is faded out, the third is in progress. A map is shown only when
// every part is in it.
struct cascade_t {
    int shown = 0;
    int previous = 0;
    bool building = false;
    bool finished = false;  // waits for the end of the last fade
    size_t position = 0;
    double swapped = 0;
    float fade_ms = FADE_MS;
};

constexpr int FIGURE_MAP = 6;

struct shadows_t {
    map_t maps[FIGURE_MAP + 1];  // near and far three times each, figures
    cascade_t cascades[2];
    IDirect3DSurface9 *color = nullptr;
    IDirect3DTexture9 *mask = nullptr;
    IDirect3DSurface9 *mask_surface = nullptr;
    IUnknown *shaders[S_COUNT]{};
    float sun[3] = {-0.5588f, 0.7112f, -0.4267f};
    float built_sun[3]{};
    int turn = 0;
    double since = 0;     // when the shadows were switched on, 0: they are off
    double complete_since = 0;
    bool active = false;    // maps are allowed at the place of the hero
    bool complete = false;  // near, far and figures can be used
    bool interior = false;
    bool mask_used = false;
};

shadows_t g_maps;

void forget_maps()
{
    for (auto &map : g_maps.maps) {
        map.ready = false;
    }
    for (auto &cascade : g_maps.cascades) {
        cascade = cascade_t{};
    }
    g_maps.complete = false;
    g_maps.since = 0;
}

map_t &map_of(int which, int number)
{
    return g_maps.maps[which * 3 + number];
}

double milliseconds()
{
    static const double s_scale = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return 1000.0 / static_cast<double>(f.QuadPart);
    }();
    static const LONGLONG s_start = [] {
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        return t.QuadPart;
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart - s_start) * s_scale + 1;  // never 0, that means "off"
}

// 0 to 1: how far the shown map has replaced the one before
float fade_of(int which)
{
    const auto &cascade = g_maps.cascades[which];
    const auto t = static_cast<float>((milliseconds() - cascade.swapped) / static_cast<double>(cascade.fade_ms));
    return (map_of(which, cascade.previous).ready ? std::clamp(t, 0.0f, 1.0f) : 1.0f);
}

bool world_is_there()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 && *reinterpret_cast<const uint32_t *>(world + 0x230) != 0;
}

// Direction to the sun: the light of the city for this time of day, the same one the figures are lit with.
void find_sun()
{
    float sun[3] = {-0.5588f, 0.7112f, -0.4267f};
    const int time = var<int>(0x0091E000);
    if (time == 3) {
        sun[0] = -0.8455f, sun[1] = 0.3805f, sun[2] = -0.3699f;
    }

    if (g_settings.game_sun && world_is_there() && time >= 0 && time < 4) {
        auto light = var<uint32_t>(0x0095631C + static_cast<uint32_t>(time) * 4);
        if (light == 0) {
            light = var<uint32_t>(0x0095631C);
        }
        if (light != 0) {
            const auto type = *reinterpret_cast<const uint32_t *>(light + 0x68);
            const auto place = *reinterpret_cast<const uint32_t *>(light + 0x14);
            if (type != 0 && place != 0 && *reinterpret_cast<const int *>(type) == 2) {
                float d[3];
                std::memcpy(d, reinterpret_cast<const float *>(place) + 4, sizeof(d));  // y axis of the light
                const float length = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                if (length > 0.5f && length < 2.0f && d[1] > 0.05f * length) {
                    // not too flat, or every street is in the shade (the game itself limits to 0.7)
                    // slides with the share of the evening, in steps: every new direction builds the maps again
                    const float evening = std::round(daytime::now().weights[3] * 8) / 8;
                    const float up = std::max(d[1] / length, 0.58f - 0.16f * evening);
                    const float flat = std::sqrt(d[0] * d[0] + d[2] * d[2]);
                    const float across = std::sqrt(1 - up * up);
                    if (flat > 0.01f * length) {
                        sun[0] = d[0] / flat * across;
                        sun[1] = up;
                        sun[2] = d[2] / flat * across;
                    }
                }
            }
        }
    }

    std::memcpy(g_maps.sun, sun, sizeof(sun));
}

// Inside of buildings the roof would keep every bit of sun out.
bool hero_is_inside()
{
    if (!world_is_there()) {
        return false;
    }

    using region_t = const uint8_t *(__fastcall *)(void *, void *);  // __thiscall
    auto *hero = *reinterpret_cast<void *const *>(var<uint32_t>(0x0095C770) + 0x230);
    const auto *region = reinterpret_cast<region_t>(0x004C0760)(hero, nullptr);
    if (region == nullptr) {
        return false;
    }

    const auto flags = *reinterpret_cast<const uint32_t *>(region + 0x50);
    return (flags & 0x100) != 0 && (flags & 0x40000) != 0;
}

// World -> map around a point. The grid is fixed to the world, so shadow edges do not crawl with the camera.
void light_matrix(const float *center, float radius, float (*out)[4])
{
    const float *s = g_maps.built_sun;
    double x[3] = {s[2], 0, -s[0]};  // horizontal axis across the light
    const double length = std::sqrt(x[0] * x[0] + x[2] * x[2]);
    if (length < 1e-4) {
        x[0] = 1, x[2] = 0;
    } else {
        x[0] /= length, x[2] /= length;
    }
    const double y[3] = {s[1] * x[2] - s[2] * x[1], s[2] * x[0] - s[0] * x[2], s[0] * x[1] - s[1] * x[0]};
    const double step = 2.0 * radius / MAP_SIZE;
    const auto snap = [step](double v) { return std::floor(v / step) * step; };
    double cx = 0, cy = 0, cz = 0;
    for (int k = 0; k < 3; ++k) {
        cx += x[k] * center[k];
        cy += y[k] * center[k];
        cz -= static_cast<double>(s[k]) * center[k];
    }
    cx = snap(cx);
    cy = snap(cy);
    for (int k = 0; k < 3; ++k) {
        out[0][k] = static_cast<float>(x[k] / radius);
        out[1][k] = static_cast<float>(y[k] / radius);
        out[2][k] = -s[k] / (2 * MAP_DEPTH);
    }
    out[0][3] = static_cast<float>(-cx / radius);
    out[1][3] = static_cast<float>(-cy / radius);
    out[2][3] = static_cast<float>((MAP_DEPTH - cz) / (2.0 * MAP_DEPTH));
}

void place_map(map_t &map, const camera &cam, float radius, float ahead)
{
    float eye[3];
    float look[3];
    for (int axis = 0; axis < 3; ++axis) {
        eye[axis] = -(cam.rows[axis][0] * cam.rows[3][0] + cam.rows[axis][1] * cam.rows[3][1] + cam.rows[axis][2] * cam.rows[3][2]);
        look[axis] = cam.rows[axis][2];
    }
    const float center[3] = {eye[0] + look[0] * ahead, eye[1] + look[1] * ahead, eye[2] + look[2] * ahead};
    std::memcpy(map.center, center, sizeof(map.center));
    light_matrix(center, radius, map.light);
}

// Part of the light box? Parts between the box and the sun count as well, the box is deep enough for them.
bool in_map(const map_t &map, const float *center, float radius, float map_radius)
{
    const float limit = 1 + radius / map_radius;
    for (int k = 0; k < 2; ++k) {
        const auto &row = map.light[k];
        if (std::fabs(row[0] * center[0] + row[1] * center[1] + row[2] * center[2] + row[3]) > limit) {
            return false;
        }
    }
    return true;
}

struct last_set {
    IDirect3DVertexBuffer9 *buffer = nullptr;
    IDirect3DIndexBuffer9 *indices = nullptr;
    IDirect3DVertexDeclaration9 *declaration = nullptr;
    IDirect3DBaseTexture9 *texture = nullptr;
    UINT offset = 0;
    UINT stride = 0;
    float alpha_ref = -2;
};

void draw_geometry(IDirect3DDevice9 *dev, const map_t &map, const geometry &g, last_set &last)
{
    if (last.declaration != g.declaration) {
        g_original.SetVertexDeclaration(dev, g.declaration);
        last.declaration = g.declaration;
    }
    if (last.buffer != g.buffer || last.offset != g.offset || last.stride != g.stride) {
        g_original.SetStreamSource(dev, 0, g.buffer, g.offset, g.stride);
        last.buffer = g.buffer;
        last.offset = g.offset;
        last.stride = g.stride;
    }
    if (g.indices != nullptr && last.indices != g.indices) {
        g_original.SetIndices(dev, g.indices);
        last.indices = g.indices;
    }
    if (last.texture != g.texture) {
        g_original.SetTexture(dev, 0, g.texture);
        last.texture = g.texture;
    }
    if (std::fabs(last.alpha_ref - g.alpha_ref) > 0.001f) {
        const float ref[4] = {g.alpha_ref, 0, 0, 0};
        g_original.SetPixelShaderConstantF(dev, 7, ref, 1);
        last.alpha_ref = g.alpha_ref;
    }

    float matrix[3][4];
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 4; ++column) {
            matrix[row][column] = map.light[row][0] * g.world[0][column] + map.light[row][1] * g.world[1][column] +
                                  map.light[row][2] * g.world[2][column] + (column == 3 ? map.light[row][3] : 0.0f);
        }
    }
    g_original.SetVertexShaderConstantF(dev, 202, matrix[0], 3);
    if (g.call.indexed) {
        g_original.DrawIndexedPrimitive(dev, g.call.type, g.call.base, g.call.min, g.call.vertices, g.call.start, g.call.count);
    } else {
        g_original.DrawPrimitive(dev, g.call.type, g.call.start, g.call.count);
    }
}

void begin_map(IDirect3DDevice9 *dev, const map_t &map, bool clear)
{
    g_original.SetRenderTarget(dev, 0, g_maps.color);
    g_original.SetDepthStencilSurface(dev, map.surface);
    const D3DVIEWPORT9 view{0, 0, MAP_SIZE, MAP_SIZE, 0.0f, 1.0f};
    g_original.SetViewport(dev, &view);
    if (clear) {
        g_original.Clear(dev, 0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
    }
}

IDirect3DVertexShader9 *vertex_shader(shader_t which)
{
    return reinterpret_cast<IDirect3DVertexShader9 *>(g_maps.shaders[which]);
}

IDirect3DPixelShader9 *pixel_shader(shader_t which)
{
    return reinterpret_cast<IDirect3DPixelShader9 *>(g_maps.shaders[which]);
}

void show_map(int which, int number)
{
    auto &cascade = g_maps.cascades[which];
    const auto &from = map_of(which, cascade.shown);
    const auto &to = map_of(which, number);
    float way = 0;
    for (int k = 0; k < 3; ++k) {
        way += (from.center[k] - to.center[k]) * (from.center[k] - to.center[k]);
    }
    cascade.fade_ms = (way > MAP_RADIUS[which] * MAP_RADIUS[which] * 0.02f ? FADE_FAST_MS : FADE_MS);
    cascade.previous = cascade.shown;
    cascade.shown = number;
    cascade.swapped = milliseconds();
    cascade.building = false;
    cascade.finished = false;
    ++g_count.builds;
}

void build_fixed_maps(IDirect3DDevice9 *dev, const camera &cam)
{
    last_set last;
    int budget = DRAWS_PER_FRAME;
    g_original.SetVertexShader(dev, vertex_shader(S_CASTER_VS));
    // Two maps per frame at most: a small world is done quickly
    for (int round = 0; round < 2 && budget > 0; ++round) {
        // A map that was begun goes on first, then near and far take turns
        int which = g_maps.turn & 1;
        for (int i = 0; i < 2; ++i) {
            if (g_maps.cascades[i].building && !g_maps.cascades[i].finished) {
                which = i;
            }
        }
        if (g_maps.cascades[which].finished) {
            which ^= 1;
        }

        auto &cascade = g_maps.cascades[which];
        if (cascade.finished) {
            break;
        }

        int number = 0;
        while (number == cascade.shown || number == cascade.previous) {
            ++number;
        }
        auto &map = map_of(which, number);
        const float radius = MAP_RADIUS[which];
        const bool fresh = !cascade.building;
        if (fresh) {
            cascade.building = true;
            cascade.position = 0;
            map.ready = false;
            map.number = (which == 0 ? ++g_build_number : 0);
            place_map(map, cam, radius, radius * 0.45f);
            g_maps.turn = which ^ 1;
        }

        begin_map(dev, map, fresh);
        for (; cascade.position < g_casters.size() && budget > 0; ++cascade.position) {
            const auto &s = g_spheres[cascade.position];
            if (s.radius < 0 || (which == 1 && s.radius < 0.6f) || !in_map(map, s.center, s.radius, radius)) {
                continue;
            }

            draw_geometry(dev, map, g_casters[cascade.position].g, last);
            ++g_count.fixed;
            --budget;
        }

        if (cascade.position >= g_casters.size()) {
            map.ready = true;
            cascade.finished = true;
        }
    }
}

// 0 near, 1 far, 2 figures, 3 near and 4 far before the last change
const map_t &map_shown(int index)
{
    const auto &cascade = g_maps.cascades[index % 3];
    return (index == 2 ? g_maps.maps[FIGURE_MAP] : map_of(index % 3, index < 2 ? cascade.shown : cascade.previous));
}

// Shows finished maps as soon as the last fade is over
void swap_maps()
{
    for (int which = 0; which < 2; ++which) {
        auto &cascade = g_maps.cascades[which];
        if (cascade.finished && fade_of(which) >= 1) {
            int number = 0;
            while (number == cascade.shown || number == cascade.previous) {
                ++number;
            }
            show_map(which, number);
        }
    }
}

void build_figure_map(IDirect3DDevice9 *dev, const camera &cam)
{
    last_set last;
    auto &map = g_maps.maps[FIGURE_MAP];
    const float radius = MAP_RADIUS[2];
    place_map(map, cam, radius, radius * 0.65f);
    begin_map(dev, map, true);
    g_original.SetVertexShader(dev, vertex_shader(S_CASTER_VS));
    int budget = 200;
    const uint32_t shown = map_of(0, g_maps.cascades[0].shown).number;
    // Same order as in g_casters, it decides who is left out when there are too many.
    std::erase_if(g_drawn, [shown](int i) {
        const auto &c = g_casters[static_cast<size_t>(i)];
        return !c.used || c.last_frame != g_frame || (c.fixed && (c.radius >= 5 || c.settled < shown));
    });
    std::sort(g_drawn.begin(), g_drawn.end());
    g_drawn.erase(std::unique(g_drawn.begin(), g_drawn.end()), g_drawn.end());
    for (const int i : g_drawn) {
        const auto &c = g_casters[static_cast<size_t>(i)];
        // A car that has just parked stays here until it is in the near map
        if (!c.used || c.last_frame != g_frame || budget == 0 || (c.fixed && (c.radius >= 5 || c.settled < shown))) {
            continue;
        }

        const float center[3] = {c.g.world[0][3], c.g.world[1][3], c.g.world[2][3]};
        if (in_map(map, center, 3.0f, radius)) {
            draw_geometry(dev, map, c.g, last);
            ++g_count.transient;
            --budget;
        }
    }

    g_original.SetVertexShader(dev, vertex_shader(S_CASTER_FIGURE_VS));
    for (size_t i = 0; i < std::min(g_figure_count, MAX_FIGURES); ++i) {
        const auto &f = g_figures[i];
        g_original.SetVertexShaderConstantF(dev, 0, f.registers[0], REGISTERS);
        draw_geometry(dev, map, f.g, last);
        ++g_count.figures;
    }
    map.ready = true;
}

void write_log()
{
    static DWORD s_last = 0;
    ++g_count.frames;
    if (!g_settings.log || GetTickCount() - s_last < 5000) {
        return;
    }

    s_last = GetTickCount();
    char path[MAX_PATH]{};
    GetModuleFileNameA(nullptr, path, MAX_PATH - 1);
    if (char *slash = std::strrchr(path, '\\')) {
        std::snprintf(slash + 1, static_cast<size_t>(path + MAX_PATH - slash - 1), "usm_modern.log");
    }
    if (FILE *file = std::fopen(path, "a")) {
        const auto n = std::max(g_count.frames, 1);
        int fixed = 0;
        int seen = 0;
        for (const auto &c : g_casters) {
            fixed += (c.used && c.fixed);
            seen += (c.used && g_frame - c.last_frame < 3);
        }
        std::fprintf(file,
                     "%10lu [Look] shadows: %d parts known, %d seen, %zu of %zu slots, %d waiting, dropped %d far + %d old + %d replaced + %d no room, "
                     "%d city boxes left out, per frame %d fixed + %d moving + %d figure draws, "
                     "%.2f ms, %.1f maps/frame, %d figures shaded, sun %.2f %.2f %.2f%s\n",
                     GetTickCount(), fixed, seen, g_casters.size() - g_free.size(), MAX_CASTERS, g_waiting,
                     g_count.far_away, g_count.old, g_count.twins, g_count.rejected, g_count.boxes / n, g_count.fixed / n, g_count.transient / n, g_count.figures / n,
                     g_count.ms / n, static_cast<double>(g_count.builds) / n, g_count.cel / n,
                     static_cast<double>(g_maps.sun[0]), static_cast<double>(g_maps.sun[1]),
                     static_cast<double>(g_maps.sun[2]), g_maps.interior ? ", inside" : "");
        std::fclose(file);
    }
    g_count = counters{};
}

void draw_original_call(IDirect3DDevice9 *dev, const draw_call &call)
{
    if (call.indexed) {
        g_original.DrawIndexedPrimitive(dev, call.type, call.base, call.min, call.vertices, call.start, call.count);
    } else {
        g_original.DrawPrimitive(dev, call.type, call.start, call.count);
    }
}

void remember_figure(const draw_call &call, const camera &cam)
{
    if (g_figure_count >= (g_track ? MAX_MOVING_FIGURES : MAX_FIGURES)) {
        return;
    }

    geometry g;
    if (!current_geometry(call, g)) {
        return;
    }

    if (g_figures.size() <= g_figure_count) {
        g_figures.emplace_back();
    }
    auto &f = g_figures[g_figure_count++];
    f.g = g;
    keep_geometry(f.g);
    world_matrix(&g_now.registers[0], cam, f.g.world);
    std::memcpy(f.registers, g_now.registers, sizeof(f.registers));
    f.taken = false;
    f.key = {g.buffer, g.indices, call.start, call.count};
    for (int axis = 0; axis < 3; ++axis) {
        f.place[axis] = f.g.world[axis][3];
        for (int k = 0; k < 3; ++k) {
            f.place[axis] += f.g.world[axis][k] * f.registers[11 + k][3];
        }
    }
}

// --- Battle damage: the player's figure with openings in the costume, see battle_damage.h

const battle_damage::section_t *torn_section(const draw_call &call)
{
    if (g_maps.shaders[S_SCRAP_PS] == nullptr || g_now.offset != 0 || g_now.stride != 64 || (call.indexed && call.base != 0)) {
        return nullptr;
    }
    return battle_damage::section_of(g_now.buffer);
}

// The vertex format of the game with one more element: two floats of a second buffer, or the end of a longer vertex
IDirect3DVertexDeclaration9 *declaration_with(IDirect3DDevice9 *dev, bool scraps)
{
    static struct {
        const void *from = nullptr;
        IDirect3DVertexDeclaration9 *made = nullptr;
    } s_made[2];
    auto &own = s_made[scraps ? 1 : 0];
    if (own.from != g_now.declaration) {
        release(own.made);
        own.from = g_now.declaration;
        D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH + 2];
        UINT count = 0;
        if (g_now.declaration == nullptr || FAILED(IDirect3DVertexDeclaration9_GetDeclaration(g_now.declaration, nullptr, &count)) || count > MAXD3DDECLLENGTH ||
            FAILED(IDirect3DVertexDeclaration9_GetDeclaration(g_now.declaration, elements, &count)) || count == 0) {
            return nullptr;
        }
        const D3DVERTEXELEMENT9 end = elements[count - 1];
        elements[count - 1] = {static_cast<WORD>(scraps ? 0 : 1), static_cast<WORD>(scraps ? 64 : 0), static_cast<BYTE>(scraps ? D3DDECLTYPE_FLOAT4 : D3DDECLTYPE_FLOAT2),
                               D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1};
        elements[count] = end;
        if (FAILED(g_original.CreateVertexDeclaration(dev, elements, &own.made))) {
            own.made = nullptr;
        }
    }
    return own.made;
}

constexpr DWORD TORN_FIRST = 3;  // samplers 3 to 9, for mixed and armor up to 13

DWORD torn_samplers(const battle_damage::section_t &torn)
{
    return torn.strands ? 0 : torn.kind == battle_damage::MIXED || torn.kind == battle_damage::ARMOR ? battle_damage::PICTURE_COUNT : battle_damage::CLOTH_PICTURES;
}

bool is_metal(const battle_damage::section_t &torn)
{
    return torn.kind == battle_damage::MIXED || torn.kind == battle_damage::ARMOR;
}

// Constants of a kind: pixel shader c217-c219. Cloth needs none
void kind_constants(const battle_damage::section_t &torn, float (*out)[4])
{
    std::memset(out, 0, 3 * 4 * sizeof(float));
    if (is_metal(torn)) {
        std::memcpy(out, battle_armor::constants(), 3 * 4 * sizeof(float));
    }
    if (torn.kind == battle_damage::SYMBIOTE) {
        const auto &living = battle_symbiote::look(0);
        std::memcpy(out[0], living.mass, sizeof(living.mass));
        std::memcpy(out[1], living.gloss, sizeof(living.gloss));
        std::memcpy(out[2], living.living, sizeof(living.living));
    }
}

// The shaders of a kind. symbiote, mixed and armor get their own here
struct torn_shaders_t {
    shader_t vertex;
    shader_t pixel;
    shader_t line_vertex;
    shader_t line_pixel;
};

torn_shaders_t torn_shaders(const battle_damage::section_t &torn)
{
    if (is_metal(torn)) {
        return {torn.clothes ? S_FIGURE_VS : S_TORN_VS, torn.clothes ? S_ARMOR_PARTS_PS : S_ARMOR_PS, S_TORN_LINE_VS, S_ARMOR_LINE_PS};
    }
    if (torn.kind == battle_damage::SYMBIOTE) {
        return torn.strands ? torn_shaders_t{S_STRAND_VS, S_STRAND_PS, S_STRAND_VS, S_STRAND_LINE_PS} : torn_shaders_t{S_TORN_VS, S_LIVING_PS, S_TORN_LINE_VS, S_LIVING_LINE_PS};
    }
    return {S_TORN_VS, S_TORN_PS, S_TORN_LINE_VS, S_TORN_LINE_PS};
}

// Strands need a shader that makes them thin, as the mesh is they would be drawn in full. Until there is one: not at all
bool can_draw_strands()
{
    return g_maps.shaders[S_STRAND_LINE_PS] != nullptr;
}

// Constants of the vertex shader for strands of the piece that is set now
void strand_constants(IDirect3DDevice9 *dev, const camera &cam, UINT height)
{
    float tubes[battle_symbiote::MAX_STRANDS][4];
    const int count = battle_symbiote::stretch(g_now.buffer, battle_damage::version(), g_now.registers, tubes);
    if (count > 0) {
        g_original.SetVertexShaderConstantF(dev, 100, tubes[0], static_cast<UINT>(count));
    }
    const auto &living = battle_symbiote::look(2 * cam.tan_y / static_cast<float>(std::max(height, 1u)));
    g_original.SetVertexShaderConstantF(dev, 210, living.strands[0], 4);
}

// The same strands once more, a little thicker and only their far side: a black line around them
void draw_strand_outline(IDirect3DDevice9 *dev, const draw_call &call)
{
    constexpr float WIDTH[4] = {0.0028f, 0, 0, 0};
    DWORD cull = 0;
    g_original.GetRenderState(dev, D3DRS_CULLMODE, &cull);
    g_original.SetRenderState(dev, D3DRS_CULLMODE, D3DCULL_CW);
    g_original.SetVertexShaderConstantF(dev, 213, WIDTH, 1);
    g_original.SetPixelShader(dev, pixel_shader(S_STRAND_LINE_PS));
    draw_original_call(dev, call);
    g_original.SetRenderState(dev, D3DRS_CULLMODE, cull);
}
constexpr D3DSAMPLERSTATETYPE TORN_STATES[6] = {D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER, D3DSAMP_SRGBTEXTURE};
constexpr DWORD TORN_VALUES[6] = {D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_LINEAR, FALSE};

struct torn_state {
    IDirect3DBaseTexture9 *textures[battle_damage::PICTURE_COUNT]{};
    DWORD states[battle_damage::PICTURE_COUNT][6]{};
    IDirect3DVertexBuffer9 *stream = nullptr;
    UINT offset = 0;
    UINT stride = 0;
};

void begin_torn(IDirect3DDevice9 *dev, const battle_damage::section_t &torn, torn_state &old)
{
    for (DWORD i = 0; i < torn_samplers(torn); ++i) {
        g_original.GetTexture(dev, TORN_FIRST + i, &old.textures[i]);
        g_original.SetTexture(dev, TORN_FIRST + i, reinterpret_cast<IDirect3DBaseTexture9 *>(battle_damage::picture(static_cast<battle_damage::picture_t>(i), torn.clothes)));
        for (int k = 0; k < 6; ++k) {
            g_original.GetSamplerState(dev, TORN_FIRST + i, TORN_STATES[k], &old.states[i][k]);
            g_original.SetSamplerState(dev, TORN_FIRST + i, TORN_STATES[k], TORN_VALUES[k]);
        }
    }
    if (torn.clothes && is_metal(torn)) {
        // The coordinates of parts.mesh leave 0..1
        for (DWORD i = battle_damage::ARMOR_A; i <= battle_damage::ARMOR_WHEN; ++i) {
            g_original.SetSamplerState(dev, TORN_FIRST + i, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
            g_original.SetSamplerState(dev, TORN_FIRST + i, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        }
    }
    const auto &o = battle_damage::openings();
    const float values[4][4] = {{o.body[0], o.body[1], o.body[2], o.closing},
                                {o.head[0], o.head[1], o.head[2], torn.clothes ? -1.0f : 1.0f},  // clothes: everything as on the body
                                {0.70f, 0.13f, 0.12f, 1 / std::max(torn.tint, 0.1f)},
                                {0.21f, 0.23f, 0.66f, torn.lens ? 2.0f : torn.tooth ? 4.0f : torn.strands && battle_symbiote::look(0).carnage ? 5.0f : torn.own_cloth ? 3.0f : torn.blue ? 1.0f : 0.0f}};
    g_original.SetPixelShaderConstantF(dev, 212, values[0], 4);
    float more[3][4];
    kind_constants(torn, more);
    g_original.SetPixelShaderConstantF(dev, 217, more[0], 3);
    if (torn.kind == battle_damage::SYMBIOTE) {
        g_original.SetPixelShaderConstantF(dev, 216, battle_symbiote::look(0).mass_head, 1);
    }
    if (torn.strands) {
        return;
    }
    g_original.GetStreamSource(dev, 1, &old.stream, &old.offset, &old.stride);
    g_original.SetStreamSource(dev, 1, torn.spots, torn.spot_offset, torn.spot_stride);
    g_original.SetVertexDeclaration(dev, declaration_with(dev, false));
}

void end_torn(IDirect3DDevice9 *dev, const battle_damage::section_t &torn, torn_state &old)
{
    if (torn.strands) {
        return;
    }
    for (DWORD i = 0; i < torn_samplers(torn); ++i) {
        g_original.SetTexture(dev, TORN_FIRST + i, old.textures[i]);
        release(old.textures[i]);
        for (int k = 0; k < 6; ++k) {
            g_original.SetSamplerState(dev, TORN_FIRST + i, TORN_STATES[k], old.states[i][k]);
        }
    }
    g_original.SetStreamSource(dev, 1, old.stream, old.offset, old.stride);
    release(old.stream);
    g_original.SetVertexDeclaration(dev, g_now.declaration);
}

// The outline of the game would close the hole of the mask from behind
bool draw_torn_outline(IDirect3DDevice9 *dev, const draw_call &call)
{
    const auto *torn = battle_damage::face_open() ? torn_section(call) : nullptr;
    if (torn == nullptr || torn->clothes) {
        return false;
    }
    torn_state old;
    begin_torn(dev, *torn, old);
    g_original.SetVertexShader(dev, vertex_shader(torn_shaders(*torn).line_vertex));
    g_original.SetPixelShader(dev, pixel_shader(torn_shaders(*torn).line_pixel));
    draw_original_call(dev, call);
    end_torn(dev, *torn, old);
    g_original.SetVertexShader(dev, g_now.vertex);
    g_original.SetPixelShader(dev, g_now.pixel);
    return true;
}

struct start_t {
    float place[3][4]{};
    float last = 0;
};

// What comes off flies on from where the figure was at that moment. Sets everything for vs_scrap and ps_scrap but the buffer
void set_flight(IDirect3DDevice9 *dev, const camera &cam, start_t &from, float time, int level, bool metal)
{
    float world[3][4];
    world_matrix(&g_now.registers[0], cam, world);
    if (from.last <= 0 || time < from.last) {
        std::memcpy(from.place, world, sizeof(world));
    }
    from.last = time;

    // world -> clip space: back to the figure, then its own matrix, with the offset of the picture as the draw before
    float back[3][4];
    for (int i = 0; i < 3; ++i) {
        const float size = std::max(world[0][i] * world[0][i] + world[1][i] * world[1][i] + world[2][i] * world[2][i], 1e-6f);
        back[i][3] = 0;
        for (int k = 0; k < 3; ++k) {
            back[i][k] = world[k][i] / size;
            back[i][3] -= back[i][k] * world[k][3];
        }
    }
    float clip[4][4];
    for (int row = 0; row < 4; ++row) {
        const float *c = g_now.registers[row];
        for (int k = 0; k < 4; ++k) {
            clip[row][k] = c[0] * back[0][k] + c[1] * back[1][k] + c[2] * back[2][k] + (k == 3 ? c[3] : 0.0f);
        }
    }
    for (int k = 0; k < 4; ++k) {
        clip[0][k] += look_temporal::offset()[0] * clip[3][k];
        clip[1][k] += look_temporal::offset()[1] * clip[3][k];
    }
    const float flight[4] = {time, static_cast<float>(level), metal ? 1.0f : 0.0f, 0};
    const float *weights = daytime::now().weights;  // day, night, rain, sunset
    const float bright = weights[0] + weights[1] * 0.55f + weights[2] * 0.75f + weights[3] * 0.85f;
    const float light[4] = {bright, bright, bright, metal ? 1.0f : 0.0f};
    g_original.SetVertexShaderConstantF(dev, 202, from.place[0], 3);
    g_original.SetVertexShaderConstantF(dev, 205, clip[0], 4);
    g_original.SetVertexShaderConstantF(dev, 209, flight, 1);
    g_original.SetPixelShaderConstantF(dev, 216, light, 1);
    g_original.SetVertexDeclaration(dev, declaration_with(dev, true));
    g_original.SetVertexShader(dev, vertex_shader(S_SCRAP_VS));
    g_original.SetPixelShader(dev, pixel_shader(S_SCRAP_PS));
}

void draw_scraps(IDirect3DDevice9 *dev, const battle_damage::section_t &torn, const camera &cam)
{
    static start_t s_from;
    int level = 0;
    const float time = battle_damage::scraps(level);
    if (time <= 0) {
        s_from.last = 0;
        return;
    }
    set_flight(dev, cam, s_from, time, level, false);
    g_original.SetStreamSource(dev, 0, torn.scraps, 0, 80);
    constexpr DWORD WORN = 14;
    IDirect3DBaseTexture9 *before = nullptr;
    g_original.GetTexture(dev, WORN, &before);
    if (torn.worn != nullptr) {
        g_original.SetTexture(dev, WORN, reinterpret_cast<IDirect3DBaseTexture9 *>(torn.worn));
        for (int k = 0; k < 6; ++k) {
            g_original.SetSamplerState(dev, WORN, TORN_STATES[k], TORN_VALUES[k]);
        }
    }
    DWORD cull = 0;
    g_original.GetRenderState(dev, D3DRS_CULLMODE, &cull);
    g_original.SetRenderState(dev, D3DRS_CULLMODE, D3DCULL_NONE);
    g_original.DrawPrimitive(dev, D3DPT_TRIANGLELIST, 0, torn.scrap_count);
    g_original.SetRenderState(dev, D3DRS_CULLMODE, cull);
    g_original.SetTexture(dev, WORN, before);
    release(before);
    g_original.SetStreamSource(dev, 0, g_now.buffer, g_now.offset, g_now.stride);
    g_original.SetVertexDeclaration(dev, g_now.declaration);
}

// Splinters and sparks of armour
// Places on this side of the figure: their normal looks against the direction of the eye. As in vs_spark, which draws none on the far side
std::vector<int> seen_places(const battle_damage::section_t &torn)
{
    std::vector<int> seen;
    const auto *c = g_now.registers;
    const float *eye = c[3];
    const float length = std::sqrt(eye[0] * eye[0] + eye[1] * eye[1] + eye[2] * eye[2]);
    for (size_t i = 0; i < torn.spark_places->size(); ++i) {
        const float *v = torn.spark_vertices + i * 16;
        float n[3]{};
        for (int k = 0; k < 4; ++k) {
            const int bone = static_cast<int>(v[8 + k] * c[90][0] + c[90][1] + 0.25f);
            if (bone < 0 || bone + 2 >= static_cast<int>(REGISTERS)) {
                continue;
            }
            for (int row = 0; row < 3; ++row) {
                const float *r = c[bone + row];
                n[row] += v[12 + k] * (v[3] * r[0] + v[4] * r[1] + v[5] * r[2]);
            }
        }
        const float size = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) * length;
        if (size > 0 && (n[0] * eye[0] + n[1] * eye[1] + n[2] * eye[2]) / size < -0.25f) {
            seen.push_back((*torn.spark_places)[i]);
        }
    }
    return seen;
}

void draw_metal(IDirect3DDevice9 *dev, const battle_damage::section_t &torn, const camera &cam)
{
    static start_t s_from;
    if (torn.spark_places != nullptr && torn.spark_vertices != nullptr) {
        battle_armor::offer(torn.picture, seen_places(torn));
    }
    int level = 0;
    const float time = battle_armor::splinters(level);
    s_from.last = time <= 0 ? 0 : s_from.last;
    const auto *sparks = battle_armor::sparks();
    const bool shining = std::any_of(sparks, sparks + battle_armor::SPARKS, [](const battle_armor::spark_t &s) { return s.place >= 0; });
    if (time <= 0 && !shining) {
        return;
    }
    DWORD cull = 0;
    g_original.GetRenderState(dev, D3DRS_CULLMODE, &cull);
    g_original.SetRenderState(dev, D3DRS_CULLMODE, D3DCULL_NONE);
    g_original.SetStreamSource(dev, 0, torn.metal, 0, 80);
    if (time > 0 && torn.splinter_count > 0) {
        set_flight(dev, cam, s_from, time, level, true);
        float color[4]{};
        std::memcpy(color, battle_armor::piece_color(), 3 * sizeof(float));
        g_original.SetPixelShaderConstantF(dev, 219, color, 1);
        g_original.DrawPrimitive(dev, D3DPT_TRIANGLELIST, 0, torn.splinter_count);
    }
    if (shining && torn.spark_places != nullptr) {
        g_original.SetVertexDeclaration(dev, declaration_with(dev, true));
        g_original.SetVertexShader(dev, vertex_shader(S_SPARK_VS));
        g_original.SetPixelShader(dev, pixel_shader(S_SPARK_PS));
        D3DSURFACE_DESC desc{};
        IDirect3DSurface9_GetDesc(g_maps.mask_surface, &desc);
        for (int i = 0; i < battle_armor::SPARKS; ++i) {
            const auto &spark = sparks[i];
            const auto &places = *torn.spark_places;
            const auto it = std::find(places.begin(), places.end(), spark.place);
            if (spark.place < 0 || it == places.end()) {
                continue;
            }
            constexpr float UNITS = 2.4f;  // half the quad in the unit of the star, as in vs_spark
            const float pixel = 2 * std::fabs(g_now.registers[3][3]) * cam.tan_y / static_cast<float>(std::max(desc.Height, 1u));
            // from the camera of the game it has to stay a star, close up it does not grow with it
            const float size = std::clamp((26 + 8 * spark.seed) * pixel, 0.085f + 0.035f * spark.seed, 0.20f);
            const float shape[4] = {spark.seed, static_cast<float>(spark.phase), pixel / size, 0};
            const float vertex[4] = {spark.seed, size * UNITS, 0, 0};
            g_original.SetVertexShaderConstantF(dev, 210, vertex, 1);
            g_original.SetPixelShaderConstantF(dev, 217, shape, 1);
            g_original.DrawPrimitive(dev, D3DPT_TRIANGLELIST, torn.splinter_count + static_cast<UINT>(it - places.begin()) * 2, 2);
        }
    }
    g_original.SetRenderState(dev, D3DRS_CULLMODE, cull);
    g_original.SetStreamSource(dev, 0, g_now.buffer, g_now.offset, g_now.stride);
    g_original.SetVertexDeclaration(dev, g_now.declaration);
}

void draw_figure(IDirect3DDevice9 *dev, const draw_call &call, const camera &cam, int style)
{
    const auto *torn = torn_section(call);
    const int kind = g_now.pixel_info.person;
    const bool light = (kind & 1) != 0;
    float vertex[2][4] = {{cam.tan_x, cam.tan_y, static_cast<float>(style), light ? 1.0f : 0.0f}, {0, 0, 0, 0}};
    for (int k = 0; k < 3; ++k) {
        vertex[1][k] = cam.rows[0][k] * g_maps.sun[0] + cam.rows[1][k] * g_maps.sun[1] + cam.rows[2][k] * g_maps.sun[2];
    }
    const bool lamp = wardrobe_is_open();
    if (lamp) {
        constexpr float LAMP[4] = {-0.42f, 0.50f, -0.76f, 1};  // from the left, above and in front, in view space
        std::memcpy(vertex[1], LAMP, sizeof(LAMP));
    }

    D3DSURFACE_DESC desc{};
    IDirect3DSurface9_GetDesc(g_maps.mask_surface, &desc);
    // Suit with a shading of its own for every point, see suits.h
    IDirect3DBaseTexture9 *body = nullptr;
    IDirect3DBaseTexture9 *old_texture = nullptr;
    constexpr D3DSAMPLERSTATETYPE STATES[5] = {D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER, D3DSAMP_MIPFILTER};
    constexpr DWORD VALUES[5] = {D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTEXF_LINEAR};
    DWORD old_states[5]{};
    g_original.GetTexture(dev, 0, &body);
    auto *ink = suits::ink_map_for(body);
    release(body);
    if (ink != nullptr) {
        g_original.GetTexture(dev, 2, &old_texture);
        g_original.SetTexture(dev, 2, ink);
        for (int i = 0; i < 5; ++i) {
            g_original.GetSamplerState(dev, 2, STATES[i], &old_states[i]);
            g_original.SetSamplerState(dev, 2, STATES[i], VALUES[i]);
        }
    }

    const float pixel[3][4] = {
        {(kind & 2) != 0 ? 1.0f : 0.0f, (kind & 4) != 0 ? 1.0f : 0.0f, lamp ? 2.0f : light ? 1.0f : 0.0f, static_cast<float>(style)},
        {std::clamp(g_settings.cel, 0.0f, 1.0f), static_cast<float>(var<int>(0x0091E000)), static_cast<float>(desc.Width),
         static_cast<float>(desc.Height)},
        {cam.rows[1][0], cam.rows[1][1], cam.rows[1][2], ink != nullptr ? 1.0f : web_style::is_enemy_web() ? -1.0f : 0.0f}};
    g_original.SetVertexShaderConstantF(dev, 200, vertex[0], 2);
    g_original.SetPixelShaderConstantF(dev, 220, pixel[0], 3);
    g_original.SetPixelShaderConstantF(dev, 223, daytime::now().weights, 1);
    g_original.SetVertexShader(dev, vertex_shader(torn != nullptr ? torn_shaders(*torn).vertex : S_FIGURE_VS));
    g_original.SetPixelShader(dev, pixel_shader(torn != nullptr ? torn_shaders(*torn).pixel : S_FIGURE_PS));
    torn_state old_torn;
    if (torn != nullptr) {
        begin_torn(dev, *torn, old_torn);
    }
    if (torn != nullptr && torn->strands) {
        strand_constants(dev, cam, desc.Height);
    }
    const bool solid = (g_now.blend == 0 && g_now.z_write != 0);
    if (solid) {
        g_original.SetRenderTarget(dev, 1, g_maps.mask_surface);
        g_maps.mask_used = true;
    }
    draw_original_call(dev, call);
    if (torn != nullptr) {
        if (torn->strands && solid && g_now.registers[3][3] < 14) {
            draw_strand_outline(dev, call);
        }
        end_torn(dev, *torn, old_torn);
        if (solid && torn->scraps != nullptr) {
            draw_scraps(dev, *torn, cam);
        }
        if (solid && torn->metal != nullptr) {
            draw_metal(dev, *torn, cam);
        }
    }
    if (solid) {
        g_original.SetRenderTarget(dev, 1, nullptr);
    }
    g_original.SetVertexShader(dev, g_now.vertex);
    g_original.SetPixelShader(dev, g_now.pixel);
    if (ink != nullptr) {
        g_original.SetTexture(dev, 2, old_texture);
        release(old_texture);
        for (int i = 0; i < 5; ++i) {
            g_original.SetSamplerState(dev, 2, STATES[i], old_states[i]);
        }
    }
    ++g_count.cel;
}

// ---------------------------------------------------------------------------------------------
// Meshes with normals of their own. They are drawn by the game as always and then once more into the mask of the figures.

struct smooth_mesh {
    const void *vertices;
    IDirect3DVertexBuffer9 *normals;
    bool plain;
};

std::vector<smooth_mesh> g_smooth;
bool g_smooth_places[256]{};  // quick answer for all other buffers
IDirect3DVertexDeclaration9 *g_smooth_declaration = nullptr;
int g_smooth_allowed = -1;

size_t smooth_place(const void *buffer)
{
    return (reinterpret_cast<uintptr_t>(buffer) >> 5) & 255;
}

const smooth_mesh *current_smooth_mesh(const draw_call &call)
{
    if (!g_smooth_places[smooth_place(g_now.buffer)] || !call.indexed || g_now.offset != 0 || g_now.vertex_info.matrix < 0 ||
        g_now.z_write == 0 || g_now.blend != 0 || g_now.color_write == 0 || g_smooth_allowed == 0) {
        return nullptr;
    }
    const auto it = std::find_if(g_smooth.begin(), g_smooth.end(), [](const smooth_mesh &m) { return m.vertices == g_now.buffer; });
    if (it == g_smooth.end()) {
        return nullptr;
    }
    // Far away nobody sees single triangles
    const float distance = g_now.registers[g_now.vertex_info.matrix + 3][3];
    return it->plain || distance < 900 ? &*it : nullptr;
}

bool prepare_smooth(IDirect3DDevice9 *dev)
{
    if (g_smooth_allowed < 0) {
        D3DCAPS9 caps{};
        g_original.GetDeviceCaps(dev, &caps);
        constexpr D3DVERTEXELEMENT9 ELEMENTS[] = {
            {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
            {1, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
            D3DDECL_END()};
        g_smooth_allowed = (caps.PrimitiveMiscCaps & D3DPMISCCAPS_INDEPENDENTWRITEMASKS) != 0 &&
                           SUCCEEDED(g_original.CreateVertexDeclaration(dev, ELEMENTS, &g_smooth_declaration));
    }
    return g_smooth_allowed > 0 && g_maps.shaders[S_SMOOTH_VS] != nullptr && g_maps.shaders[S_SMOOTH_PS] != nullptr;
}

void draw_smooth(IDirect3DDevice9 *dev, const draw_call &call, const smooth_mesh &mesh)
{
    if (!prepare_smooth(dev)) {
        return;
    }

    // The same surface again: no depth is written, a small step to the front makes up for differences between the shaders.
    // Whatever is in front of it is recognized by its distance.
    const float slope = -1.0f;
    const float bias = -2.0e-7f;
    DWORD bits[2]{};
    std::memcpy(&bits[0], &slope, sizeof(DWORD));
    std::memcpy(&bits[1], &bias, sizeof(DWORD));
    const D3DRENDERSTATETYPE states[] = {D3DRS_ZWRITEENABLE, D3DRS_ALPHATESTENABLE, D3DRS_COLORWRITEENABLE, D3DRS_COLORWRITEENABLE1,
                                         D3DRS_ZFUNC, D3DRS_SLOPESCALEDEPTHBIAS, D3DRS_DEPTHBIAS};
    const DWORD values[] = {FALSE, FALSE, 0, 0xF, D3DCMP_LESSEQUAL, bits[0], bits[1]};
    DWORD old[std::size(states)]{};
    for (size_t i = 0; i < std::size(states); ++i) {
        g_original.GetRenderState(dev, states[i], &old[i]);
        g_original.SetRenderState(dev, states[i], values[i]);
    }
    IDirect3DVertexBuffer9 *old_stream = nullptr;
    UINT old_offset = 0;
    UINT old_stride = 0;
    g_original.GetStreamSource(dev, 1, &old_stream, &old_offset, &old_stride);

    const float code[4] = {mesh.plain ? 4.0f : 3.0f, 0, 0, 0};
    // The same offset as the draw before it
    float clip[4][4];
    std::memcpy(clip, g_now.registers[g_now.vertex_info.matrix], sizeof(clip));
    for (int k = 0; k < 4; ++k) {
        clip[0][k] += look_temporal::offset()[0] * clip[3][k];
        clip[1][k] += look_temporal::offset()[1] * clip[3][k];
    }
    g_original.SetVertexShaderConstantF(dev, 205, clip[0], 4);
    g_original.SetPixelShaderConstantF(dev, 220, code, 1);
    g_original.SetVertexDeclaration(dev, g_smooth_declaration);
    g_original.SetStreamSource(dev, 1, mesh.normals, 0, 12);
    g_original.SetVertexShader(dev, vertex_shader(S_SMOOTH_VS));
    g_original.SetPixelShader(dev, pixel_shader(S_SMOOTH_PS));
    g_original.SetRenderTarget(dev, 1, g_maps.mask_surface);
    g_maps.mask_used = true;
    draw_original_call(dev, call);
    g_original.SetRenderTarget(dev, 1, nullptr);
    g_original.SetVertexShader(dev, g_now.vertex);
    g_original.SetPixelShader(dev, g_now.pixel);
    g_original.SetStreamSource(dev, 1, old_stream, old_offset, old_stride);
    release(old_stream);
    g_original.SetVertexDeclaration(dev, g_now.declaration);
    for (size_t i = 0; i < std::size(states); ++i) {
        g_original.SetRenderState(dev, states[i], old[i]);
    }
}

} // namespace

// ---------------------------------------------------------------------------------------------

void add_smooth_mesh(IDirect3DVertexBuffer9 *vertices, IDirect3DVertexBuffer9 *normals, bool plain)
{
    g_smooth.push_back({vertices, keep(normals), plain});
    g_smooth_places[smooth_place(vertices)] = true;
}

void attach(const IDirect3DDevice9Vtbl &original, const settings &s)
{
    g_original = original;
    g_settings = s;
    InitializeCriticalSection(&g_write_lock);
    std::fill(std::begin(g_table), std::end(g_table), -1);
    watch_box_scene();
}

void change(const settings &s)
{
    g_settings = s;
}

void set_shader(shader_t which, IUnknown *shader)
{
    release(g_maps.shaders[which]);
    g_maps.shaders[which] = shader;
}

void vertex_shader_created(IDirect3DVertexShader9 *shader, const DWORD *code)
{
    vertex_kind kind;
    for (const uint32_t address : {0x008AE4A0u, 0x008AE6B0u, 0x008AE968u, 0x008AEC08u}) {
        kind.person = kind.person || same_code(code, address);
    }
    kind.outline = same_code(code, 0x008AEEF8);
    if (!kind.person) {
        kind.matrix = find_matrix(code);
    }
    g_vertex_kinds.insert_or_assign(shader, kind);
}

void pixel_shader_created(IDirect3DPixelShader9 *shader, const DWORD *code)
{
    pixel_kind kind;
    constexpr uint32_t PERSON[8] = {0x008AF3D8, 0x008AF404, 0x008AF430, 0x008AF478, 0x008AF4C0, 0x008AF508, 0x008AF550, 0x008AF598};
    constexpr uint32_t STREET[3] = {0x008B0368, 0x008B0398, 0x008B03E0};
    for (int i = 0; i < 8; ++i) {
        if (same_code(code, PERSON[i])) {
            kind.person = i;
        }
    }
    for (int i = 0; i < 3; ++i) {
        if (same_code(code, STREET[i])) {
            kind.street = i;
        }
    }
    if (kind.street == 0) {
        g_plain_street = shader;
    }
    g_pixel_kinds.insert_or_assign(shader, kind);
}

bool is_figure()
{
    return g_now.vertex_info.person || g_now.vertex_info.outline;
}

void vertex_shader_set(IDirect3DVertexShader9 *shader)
{
    g_now.vertex = shader;
    const auto it = g_vertex_kinds.find(shader);
    g_now.vertex_info = (it != g_vertex_kinds.end() ? it->second : vertex_kind{});
}

void pixel_shader_set(IDirect3DPixelShader9 *shader)
{
    g_now.pixel = shader;
    const auto it = g_pixel_kinds.find(shader);
    g_now.pixel_info = (it != g_pixel_kinds.end() ? it->second : pixel_kind{});
}

void declaration_set(IDirect3DVertexDeclaration9 *declaration)
{
    g_now.declaration = declaration;
}

void constants_set(UINT start, const float *data, UINT count)
{
    if (start < REGISTERS && data != nullptr) {
        std::memcpy(g_now.registers[start], data, std::min<UINT>(count, REGISTERS - start) * sizeof(float) * 4);
    }
}

void stream_set(UINT stream, IDirect3DVertexBuffer9 *buffer, UINT offset, UINT stride)
{
    if (stream == 0) {
        g_now.buffer = buffer;
        g_now.offset = offset;
        g_now.stride = stride;
    }
}

void indices_set(IDirect3DIndexBuffer9 *buffer)
{
    g_now.indices = buffer;
}

void texture_set(DWORD stage, IDirect3DBaseTexture9 *texture)
{
    if (stage == 0) {
        g_now.texture = texture;
    }
}

void state_set(D3DRENDERSTATETYPE state, DWORD value)
{
    switch (state) {
    case D3DRS_ZWRITEENABLE: g_now.z_write = value; break;
    case D3DRS_ALPHABLENDENABLE: g_now.blend = value; break;
    case D3DRS_ALPHATESTENABLE: g_now.alpha_test = value; break;
    case D3DRS_ALPHAREF: g_now.alpha_ref = value; break;
    case D3DRS_COLORWRITEENABLE: g_now.color_write = value; break;
    default: break;
    }
}

bool create_targets(IDirect3DDevice9 *dev, UINT width, UINT height)
{
    const auto texture = [dev](UINT w, UINT h, DWORD usage, D3DFORMAT format, IDirect3DTexture9 *&t, IDirect3DSurface9 *&s) {
        return SUCCEEDED(g_original.CreateTexture(dev, w, h, 1, usage, format, D3DPOOL_DEFAULT, &t, nullptr)) &&
               SUCCEEDED(IDirect3DTexture9_GetSurfaceLevel(t, 0, &s));
    };

    D3DCAPS9 caps{};
    g_original.GetDeviceCaps(dev, &caps);
    if (caps.NumSimultaneousRTs < 2 || (caps.PrimitiveMiscCaps & D3DPMISCCAPS_MRTINDEPENDENTBITDEPTHS) == 0 ||
        !texture(width, height, D3DUSAGE_RENDERTARGET, D3DFMT_A16B16G16R16F, g_maps.mask, g_maps.mask_surface)) {
        release(g_maps.mask);
        return false;
    }
    g_original.ColorFill(dev, g_maps.mask_surface, nullptr, 0);

    // Without shadow maps the short shadows inside the picture are left.
    bool ok = true;
    if (g_settings.shadows > 0) {
        for (auto &map : g_maps.maps) {
            ok = ok && texture(MAP_SIZE, MAP_SIZE, D3DUSAGE_DEPTHSTENCIL, FOURCC_INTZ, map.texture, map.surface);
        }
        ok = ok && (SUCCEEDED(g_original.CreateRenderTarget(dev, MAP_SIZE, MAP_SIZE, FOURCC_NULL, D3DMULTISAMPLE_NONE, 0,
                                                            FALSE, &g_maps.color, nullptr)) ||
                    SUCCEEDED(g_original.CreateRenderTarget(dev, MAP_SIZE, MAP_SIZE, D3DFMT_R5G6B5, D3DMULTISAMPLE_NONE, 0,
                                                            FALSE, &g_maps.color, nullptr)));
        if (!ok) {
            for (auto &map : g_maps.maps) {
                release(map.surface);
                release(map.texture);
            }
            release(g_maps.color);
        }
    }
    return true;
}

void release_targets()
{
    remove_all_casters();
    for (auto &map : g_maps.maps) {
        release(map.surface);
        release(map.texture);
    }
    release(g_maps.color);
    release(g_maps.mask_surface);
    release(g_maps.mask);
    forget_maps();
}

bool draw(IDirect3DDevice9 *dev, const draw_call &call, const camera &cam, const uint8_t *scene, int style)
{
    // Strands: only as a figure, no shadow, no movement for the smoothing and no outline of the game
    const auto *strands = torn_section(call);
    if (strands != nullptr && strands->strands) {
        if (g_now.vertex_info.person && g_now.pixel_info.person >= 0 && g_maps.mask_surface != nullptr && can_draw_strands()) {
            draw_figure(dev, call, cam, style);
        }
        return true;
    }

    if (g_maps.mask_surface == nullptr || g_maps.shaders[S_FIGURE_VS] == nullptr) {
        return false;
    }

    // The game's own hard building shadows and figure shadows are in the maps already, and better. The volumes
    // themselves never count as parts.
    if (*reinterpret_cast<const uint32_t *>(scene + 0x32C) == 0x0077C500) {
        return g_maps.complete;
    }

    // Boxes in place of distant buildings enclose the real walls, their shadow would cover all of them.
    if (scene == g_box_scene) {
        ++g_count.boxes;
        return false;
    }

    if (g_now.vertex_info.person) {
        if (g_now.pixel_info.person < 0) {
            return false;
        }

        if ((g_track || (g_maps.color != nullptr && g_maps.active)) && g_now.blend == 0 && g_now.z_write != 0) {
            remember_figure(call, cam);
        }
        if (g_settings.cel <= 0 && torn_section(call) == nullptr) {
            return false;
        }
        draw_figure(dev, call, cam, style);
        return true;
    }

    if (g_now.vertex_info.outline && draw_torn_outline(dev, call)) {
        return true;
    }

    if (g_maps.color != nullptr && g_maps.active && g_now.vertex_info.matrix >= 0 && g_now.z_write != 0 && g_now.blend == 0 &&
        (g_now.color_write & 7) != 0) {
        const profile::scope time{profile::P_PARTS};
        drop_written_buffers();
        remember_part(call, cam);
    }

    if (const auto *mesh = current_smooth_mesh(call); mesh != nullptr) {
        draw_original_call(dev, call);
        draw_smooth(dev, call, *mesh);
        return true;
    }

    if (g_maps.complete && g_now.pixel_info.street > 0 && g_plain_street != nullptr) {
        g_original.SetPixelShader(dev, g_plain_street);
        draw_original_call(dev, call);
        g_original.SetPixelShader(dev, g_now.pixel);
        return true;
    }

    return false;
}

void update_shadows(IDirect3DDevice9 *dev, const camera &cam)
{
    const profile::scope time{profile::P_SHADOWS};
    find_sun();
    g_maps.interior = hero_is_inside();
    g_maps.active = g_maps.color != nullptr && world_is_there() && !g_maps.interior;
    if (!g_maps.active || g_maps.shaders[S_CASTER_PS] == nullptr) {
        forget_maps();
        if (g_casters.size() != g_free.size()) {
            remove_all_casters();
        }
        write_log();
        return;
    }

    const double begin = milliseconds();
    const float *a = g_maps.sun;
    const float *b = g_maps.built_sun;
    if (a[0] * b[0] + a[1] * b[1] + a[2] * b[2] < 0.99995f) {
        // The shown maps keep their own light until the new ones are ready
        std::memcpy(g_maps.built_sun, g_maps.sun, sizeof(g_maps.sun));
        std::memcpy(g_light_direction, g_maps.sun, sizeof(g_maps.sun));
        for (auto &cascade : g_maps.cascades) {
            cascade.building = false;
            cascade.finished = false;
        }
    }
    if (g_maps.since <= 0) {
        g_maps.since = begin;
        g_rounds = 0;
    }

    drop_written_buffers();
    tidy(cam);

    for (const auto &[state, value] : {std::pair{D3DRS_ZENABLE, DWORD{TRUE}}, {D3DRS_ZWRITEENABLE, TRUE}, {D3DRS_ZFUNC, D3DCMP_LESSEQUAL},
                                       {D3DRS_ALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
                                       {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_FILLMODE, D3DFILL_SOLID},
                                       {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_COLORWRITEENABLE, 0}}) {
        g_original.SetRenderState(dev, state, value);
    }
    // keeps slanted surfaces from shading themselves
    const float slope = 1.5f;
    const float bias = 0.02f / (2 * MAP_DEPTH);
    DWORD bits = 0;
    std::memcpy(&bits, &slope, sizeof(bits));
    g_original.SetRenderState(dev, D3DRS_SLOPESCALEDEPTHBIAS, bits);
    std::memcpy(&bits, &bias, sizeof(bits));
    g_original.SetRenderState(dev, D3DRS_DEPTHBIAS, bits);

    for (DWORD i = 0; i < 7; ++i) {
        g_original.SetTexture(dev, i, nullptr);
    }
    g_original.SetStreamSourceFreq(dev, 0, 1);
    g_original.SetSamplerState(dev, 0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    g_original.SetSamplerState(dev, 0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
    g_original.SetSamplerState(dev, 0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    g_original.SetSamplerState(dev, 0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    g_original.SetSamplerState(dev, 0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
    g_original.SetPixelShader(dev, pixel_shader(S_CASTER_PS));
    // The first maps wait until the parts in view are known, otherwise the shadows would arrive in pieces
    if (g_maps.complete || (g_rounds >= 3 && g_waiting < 20) || begin - g_maps.since > 2500) {
        swap_maps();
        build_fixed_maps(dev, cam);
        swap_maps();
    }
    build_figure_map(dev, cam);
    g_original.SetRenderState(dev, D3DRS_SLOPESCALEDEPTHBIAS, 0);
    g_original.SetRenderState(dev, D3DRS_DEPTHBIAS, 0);
    g_original.SetTexture(dev, 0, nullptr);
    if (!g_maps.complete && map_of(0, g_maps.cascades[0].shown).ready && map_of(1, g_maps.cascades[1].shown).ready) {
        g_maps.complete = true;
        g_maps.complete_since = begin;
    }
    g_count.ms += milliseconds() - begin;
    write_log();
}

bool interior()
{
    return g_maps.interior;
}

bool has_sun()
{
    return g_maps.complete && map_shown(0).texture != nullptr && map_shown(1).texture != nullptr;
}

void set_constants(IDirect3DDevice9 *dev, const camera &cam, float dots, float offset)
{
    float c[19][4]{};
    c[0][0] = g_settings.cel;
    c[0][1] = g_settings.shadows;
    c[0][2] = dots;
    c[0][3] = offset;
    for (int k = 0; k < 3; ++k) {
        c[1][k] = cam.rows[0][k] * g_maps.sun[0] + cam.rows[1][k] * g_maps.sun[1] + cam.rows[2][k] * g_maps.sun[2];
    }
    c[1][3] = (g_maps.complete ? std::clamp(static_cast<float>((milliseconds() - g_maps.complete_since) / 500), 0.0f, 1.0f) : 0.0f);

    float eye[3];
    for (int axis = 0; axis < 3; ++axis) {
        eye[axis] = -(cam.rows[axis][0] * cam.rows[3][0] + cam.rows[axis][1] * cam.rows[3][1] + cam.rows[axis][2] * cam.rows[3][2]);
    }
    const int target[5] = {2, 5, 8, 12, 15};  // near, far, figures, near and far before the last change
    for (int i = 0; i < 5; ++i) {
        const auto &light = map_shown(i).light;
        for (int row = 0; row < 3; ++row) {
            float line[4];
            for (int k = 0; k < 3; ++k) {
                line[k] = light[row][0] * cam.rows[0][k] + light[row][1] * cam.rows[1][k] + light[row][2] * cam.rows[2][k];
            }
            line[3] = static_cast<float>(static_cast<double>(light[row][0]) * eye[0] + static_cast<double>(light[row][1]) * eye[1] +
                                         static_cast<double>(light[row][2]) * eye[2] + light[row][3]);
            // -1 to 1 -> texture, half a texel for the pixel centres of Direct3D 9
            const float scale = (row == 0 ? 0.5f : row == 1 ? -0.5f : 1.0f);
            const float shift = (row == 2 ? 0.0f : 0.5f + 0.5f / MAP_SIZE);
            for (int k = 0; k < 4; ++k) {
                c[target[i] + row][k] = line[k] * scale + (k == 3 ? shift : 0.0f);
            }
        }
    }
    for (int i = 0; i < 3; ++i) {
        c[11][i] = 2 * MAP_RADIUS[i] / MAP_SIZE;
    }
    c[18][0] = fade_of(0);
    c[18][1] = fade_of(1);
    c[11][3] = MAP_SIZE;
    g_original.SetPixelShaderConstantF(dev, 8, c[0], 19);
}

IDirect3DTexture9 *figure_mask()
{
    return g_maps.mask;
}

IDirect3DTexture9 *shadow_map(int index)
{
    return map_shown(index).texture;
}

void end_frame(IDirect3DDevice9 *dev)
{
    if (g_maps.mask_surface != nullptr && g_maps.mask_used) {
        g_maps.mask_used = false;
        g_original.SetRenderTarget(dev, 0, g_maps.mask_surface);
        g_original.Clear(dev, 0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);
    }

    for (size_t i = 0; i < g_figure_count; ++i) {
        release_geometry(g_figures[i].g);
    }
    if (g_track) {
        std::swap(g_figures, g_figures_before);
        g_figure_count_before = g_figure_count;
        std::swap(g_seen, g_seen_before);
        g_seen.clear();
        forget_movers();
    }
    g_figure_count = 0;
    g_box_scene = nullptr;
    g_drawn.clear();
    ++g_frame;
}

void track_motion(bool on)
{
    g_track = on;
}

void draw_motion(IDirect3DDevice9 *dev, const float *offset)
{
    if (!g_track || g_maps.shaders[S_MOTION_PS] == nullptr || (g_movers.empty() && g_figure_count == 0)) {
        return;
    }

    // Moving parts are the same surface once more, figures come a centimetre closer: that covers their outline too.
    // The finished depth of the world decides what is visible.
    const float slope = -1.0f;
    const float bias = -2.0e-7f;
    DWORD bits[2]{};
    std::memcpy(&bits[0], &slope, sizeof(DWORD));
    std::memcpy(&bits[1], &bias, sizeof(DWORD));
    for (const auto &[state, value] : {std::pair{D3DRS_ZENABLE, DWORD{TRUE}}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ZFUNC, D3DCMP_LESSEQUAL},
                                       {D3DRS_ALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
                                       {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_FILLMODE, D3DFILL_SOLID},
                                       {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_COLORWRITEENABLE, 15}, {D3DRS_FOGENABLE, FALSE},
                                       {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_SLOPESCALEDEPTHBIAS, bits[0]}, {D3DRS_DEPTHBIAS, bits[1]}}) {
        g_original.SetRenderState(dev, state, value);
    }
    g_original.SetTexture(dev, 0, nullptr);
    g_original.SetStreamSourceFreq(dev, 0, 1);
    g_original.SetPixelShader(dev, pixel_shader(S_MOTION_PS));
    const float shift[4] = {offset[0], offset[1], 0, 0};
    g_original.SetVertexShaderConstantF(dev, 210, shift, 1);

    const auto send = [dev](const geometry &g) {
        g_original.SetVertexDeclaration(dev, g.declaration);
        g_original.SetStreamSource(dev, 0, g.buffer, g.offset, g.stride);
        if (g.indices != nullptr) {
            g_original.SetIndices(dev, g.indices);
        }
        draw_original_call(dev, g.call);
    };

    g_original.SetVertexShader(dev, vertex_shader(S_MOTION_VS));
    for (const auto &m : g_movers) {
        if (m.known) {
            g_original.SetVertexShaderConstantF(dev, 211, m.g.clip[0], 4);
            g_original.SetVertexShaderConstantF(dev, 215, m.before[0], 4);
            send(m.g);
        }
    }

    g_original.SetVertexShader(dev, vertex_shader(S_MOTION_FIGURE_VS));
    for (size_t i = 0; i < g_figure_count; ++i) {
        const auto &f = g_figures[i];
        figure *before = nullptr;
        // Second try: some figures are drawn from another buffer in every picture. The same amount of the same kind of
        // data close by is the same part.
        for (int attempt = 0; attempt < 2 && before == nullptr; ++attempt) {
            float nearest = (attempt == 0 ? 3.0f * 3.0f : 1.0f);
            for (size_t k = 0; k < g_figure_count_before; ++k) {
                auto &o = g_figures_before[k];
                // The data of the last picture was released, its addresses still tell the same part
                const bool same = o.key.buffer == f.g.buffer && o.key.indices == f.g.indices && o.key.start == f.g.call.start;
                if (o.taken || o.key.count != f.g.call.count || (attempt == 0 && !same) || o.g.stride != f.g.stride ||
                    o.g.call.vertices != f.g.call.vertices || o.g.call.type != f.g.call.type) {
                    continue;
                }
                float away = 0;
                for (int axis = 0; axis < 3; ++axis) {
                    away += (o.place[axis] - f.place[axis]) * (o.place[axis] - f.place[axis]);
                }
                if (away < nearest) {
                    nearest = away;
                    before = &o;
                }
            }
        }
        if (before == nullptr) {
            continue;
        }
        before->taken = true;
        g_original.SetVertexShaderConstantF(dev, 0, f.registers[0], REGISTERS);
        g_original.SetVertexShaderConstantF(dev, 100, before->registers[11], REGISTERS - 11);
        g_original.SetVertexShaderConstantF(dev, 215, before->registers[0], 4);
        send(f.g);
    }
    g_original.SetRenderState(dev, D3DRS_SLOPESCALEDEPTHBIAS, 0);
    g_original.SetRenderState(dev, D3DRS_DEPTHBIAS, 0);
}

void rest()
{
    forget_movers();
    g_seen.clear();
    g_seen_before.clear();
    g_figure_count_before = 0;
    forget_maps();
    g_maps.active = false;
    if (g_casters.size() != g_free.size() || g_figure_count != 0) {
        remove_all_casters();
    }
}

} // namespace look_scene
