// New HUD in place of the original one, drawn with ui_canvas.
//
// IGOFrontEnd::Draw still runs. The calls that draw a replaced widget lead here, only its values are read then. The
// new picture lies in a scene of its own that is opened before the original HUD: above the finished world (after the
// picture style) and below menus, fades and all widgets that stay original.
// Until the canvas is ready, or if something is missing, the original HUD is drawn.

#include "hud.h"

#include "carnage_moves.h"
#include "dialog.h"
#include "focus.h"
#include "hud_portrait.h"
#include "language.h"
#include "look_hdr.h"
#include "liberty.h"
#include "menu_shared.h"
#include "rich_text.h"
#include "storm_race.h"
#include "symbiote_moves.h"
#include "travel.h"
#include "ui_canvas.h"

#include "func_wrapper.h"
#include "ngl.h"
#include "utility.h"
#include "variable.h"
#include "settings_reload.h"
#include "controller_ini.h"
#include "custom_jobs.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

using ui::vec2;
using ui::with_alpha;

// ---------------------------------------------------------------------------------------------
// Settings and helpers

struct config_t {
    int style;
    float scale;
    float opacity;
    float margin;      // percent of the picture height, below 0 = common margin of HUD and menus
    float max_aspect;  // 0 = whole picture
    int map_corner;    // 0 bottom right, 1 bottom left, 2 top right, 3 top left
    float map_range;   // metres from the middle to the rim
    float map_size;
    float health_size;  // 1 = as large as in the first version
    float health_bar;   // thickness of the bars, 1 = as in the first version
    bool suit_portrait;
    bool map_rotate;
    bool enemy_bars;
    bool motion;
    bool hud_centered;  // [Render], how the original HUD is placed
};

config_t g_cfg{};

std::string exe_dir()
{
    char path[MAX_PATH]{};
    GetModuleFileNameA(nullptr, path, MAX_PATH - 1);
    std::string result{path};
    const auto pos = result.find_last_of("\\/");
    return (pos == std::string::npos ? std::string{} : result.substr(0, pos + 1));
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Hud] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

void read_config()
{
    const auto number = [](const char *key, float def, float low, float high) {
        return std::clamp(modern_ini::get_float("Hud", key, def), low, high);
    };

    g_cfg.style = static_cast<int>(number("Style", 1, 0, 1));
    g_cfg.scale = number("Scale", 1, 0.5f, 2);
    g_cfg.opacity = number("Opacity", 1, 0.1f, 1);
    g_cfg.margin = number("Margin", -1, -1, 20);
    g_cfg.max_aspect = number("MaxAspect", 0, 0, 10);
    g_cfg.map_corner = static_cast<int>(number("MapCorner", 0, 0, 3));
    g_cfg.map_range = number("MapRange", 150, 50, 450);
    g_cfg.map_size = number("MapSize", 1, 0.5f, 2);
    g_cfg.health_size = number("HealthSize", 0.8f, 0.5f, 1.5f);
    g_cfg.health_bar = number("HealthBar", 0.65f, 0.4f, 1.5f);
    g_cfg.suit_portrait = number("SuitPortrait", 1, 0, 1) > 0.5f;
    g_cfg.map_rotate = number("MapRotate", 1, 0, 1) > 0.5f;
    g_cfg.enemy_bars = number("EnemyBars", 1, 0, 1) > 0.5f;
    g_cfg.motion = number("Motion", 1, 0, 1) > 0.5f;
    g_cfg.hud_centered = modern_ini::get_int("Render", "HudCentered", 0) != 0;
}

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

uint32_t ptr(uint32_t address)
{
    return mem<uint32_t>(address);
}

// thiscall: fastcall with an unused second register
template <typename R = void, typename... Args>
R tcall(uint32_t address, uint32_t object, Args... args)
{
    using func_t = R(__fastcall *)(uint32_t, uint32_t, Args...);
    return reinterpret_cast<func_t>(address)(object, 0, args...);
}

template <typename R, typename... Args>
R vcall(uint32_t object, uint32_t offset, Args... args)
{
    return tcall<R, Args...>(ptr(ptr(object) + offset), object, args...);
}

ui::canvas g_paint;

struct screen_area {
    float left, right, top, bottom;

    screen_area()
    {
        const float h = g_paint.height;
        const float w = (g_cfg.max_aspect > 0.1f ? std::min(g_paint.width, h * g_cfg.max_aspect) : g_paint.width);
        const float margin = (g_cfg.margin < 0 ? ui::standard_margin(w, h) : h * g_cfg.margin * 0.01f);
        left = (g_paint.width - w) * 0.5f + margin;
        right = (g_paint.width + w) * 0.5f - margin;
        // The common margin grows with the width. Above and below half of it is enough.
        top = (g_cfg.margin < 0 ? 48 * h / 1080 : margin);
        bottom = h - top;
    }
};

// How the original HUD coordinates (640 x 480) lie on the screen
struct virtual_space {
    float x0, kx, ky;

    virtual_space()
    {
        ky = g_paint.height / 480;
        kx = (g_cfg.hud_centered ? ky : g_paint.width / 640);
        x0 = (g_cfg.hud_centered ? g_paint.width * 0.5f - 320 * ky : 0);
    }

    vec2 to_screen(float x, float y) const { return {x0 + x * kx, y * ky}; }
};

// ---------------------------------------------------------------------------------------------
// Values of the widgets, collected while the original HUD draws

struct fader {
    bool seen = false;
    float v = 0;

    void step(float dt) { v = (g_cfg.motion ? std::clamp(v + (seen ? dt / 0.18f : -dt / 0.12f), 0.0f, 1.0f) : (seen ? 1.0f : 0.0f)); }
};

struct health_t : fader {
    int type = 0;
    float value = 0;
    float extra = -1;  // second small gauge, below 0 = none
    float trail = 0;
    float hold = 0;
    float flash = 0;
    const char *look = nullptr;  // picture of the model that is there, see look_of
};

enum { BOSS, HERO, THIRD };

struct marker_t {
    vec2 at;  // east, north in metres from the player
    int type;
    float distance;
};

struct tile_t {
    IDirect3DTexture9 *texture;
    float x0, z0, x1, z1;
};

struct enemy_t {
    vec2 at;
    float scale;
    float value;
    int kind;  // 0 bar, 1 beaten, 2 webbed
};

struct rampage_t : fader { float value = 0; bool active = false; bool wanted = false; };
struct timer_t_ : fader { float seconds = 0; };
struct score_t : fader { int value = 0; };
struct heat_t : fader { int value = 0; };
struct race_t : fader { float player = 0, other = 0; int icon = 0, opponent = 0; };
struct chase_t : fader { float value = 0; int icon = 0, type = 0; };
struct mission_t : fader { std::vector<rich_text::paragraph> text; int flavor = 0; };
struct map_t : fader {
    float x = 0, z = 0;
    vec2 view{0, 1};
    vec2 hero{0, 1};
    float side = 0;  // sign of the view direction, see map_draw
    std::vector<marker_t> markers;
    std::vector<tile_t> tiles;
};

struct {
    health_t health[3];
    rampage_t rampage;
    timer_t_ timer;
    score_t score;
    heat_t heat;
    race_t race;
    chase_t chase;
    mission_t mission;
    map_t map;
    std::vector<enemy_t> enemies;

    template <typename Func>
    void each(Func func)
    {
        for (auto &h : health) {
            func(h);
        }
        func(rampage);
        func(timer);
        func(score);
        func(heat);
        func(race);
        func(chase);
        func(mission);
        func(map);
    }
} g_state;

bool g_active = false;
int g_hero = -1;  // Held, -1 = as the game shows it
uint32_t g_front_end = 0;
uint32_t g_enemy = 0;         // current entry of the enemy list
std::vector<tile_t> g_tiles;  // copies, the game unloads its own

bool is_playing(uint32_t anim)
{
    return anim != 0 && mem<uint8_t>(anim + 0x2D) != 0;
}

bool is_on(uint32_t quad)
{
    return quad != 0 && (vcall<int>(quad, 0x44) & 0xFF) != 0;
}

uint32_t entity_of(uint32_t handle_address)
{
    return tcall<uint32_t>(0x00601660, handle_address);
}

// Health of an entity from 0 to 1, below 0 if it has none
float health_of(uint32_t entity)
{
    if (entity == 0 || (vcall<int>(entity, 0x114) & 0xFF) == 0) {
        return -1;
    }

    const auto damage = vcall<uint32_t>(entity, 0x118);
    if (damage == 0) {
        return -1;
    }

    const auto *f = &mem<float>(damage + 0x1FC);  // now, lowest, highest
    return (f[2] - f[1] > 0.001f ? std::clamp((f[0] - f[1]) / (f[2] - f[1]), 0.0f, 1.0f) : 0);
}

// Axes and position of an entity in the world
const float *matrix_of(uint32_t entity)
{
    if (((ptr(entity + 8) >> 28) & 1) != 0) {
        tcall<int>(0x004DB590, entity, 1);
    }

    return &mem<float>(ptr(entity + 0x14));
}

// Some persons have several models under one name: picture for the one that is there, null = the usual one
const char *look_of(uint32_t entity)
{
    constexpr const char *LOOKS[][2] = {{"ELECTRO_NOSUIT", "electro"}, {"ELECTRO_SUIT", "electro_suit"}, {"VENOM_SPIDER", "venom_spider"},
                                        {"PETER_HOODED", "peter_hooded"}, {"PETER_PARKER", "peter_parker"}, {"USM_BLACKSUIT", "usm_blacksuit"}};
    const auto mesh = (entity != 0 ? vcall<uint32_t>(entity, 0x1B0) : 0);
    const auto name = (mesh != 0 ? ptr(mesh) : 0);  // nglMesh::Name, hash and text
    if (name != 0) {
        for (const auto &look : LOOKS) {
            if (_strnicmp(reinterpret_cast<const char *>(name + 4), look[0], 28) == 0) {
                return look[1];
            }
        }
    }
    return nullptr;
}

void __fastcall health_draw(uint32_t widget)
{
    if (!g_active) {
        tcall(0x0061A3A0, widget);
        return;
    }

    const int type = mem<int>(widget + 0x38);
    if (type < 0 || type >= mem<int>(widget + 0x34)) {
        return;
    }

    const auto panel = ptr(widget + type * 4);
    if (panel == 0) {
        return;
    }

    const bool playing = is_playing(ptr(ptr(panel + 0x30)));
    const bool shown = mem<uint8_t>(widget + 0x54) != 0;
    if (!shown && !playing) {
        return;
    }

    // The original does this here as well: the opening animation is over.
    if (mem<uint8_t>(widget + 0x55) != 0 && !playing) {
        mem<uint8_t>(widget + 0x55) = 0;
    }

    const int slot = (widget == ptr(g_front_end + 8) ? BOSS : (widget == ptr(g_front_end + 0xC) ? HERO : THIRD));
    auto &h = g_state.health[slot];
    const float value = health_of(entity_of(widget + 0x30));
    if (h.v <= 0 || h.type != type) {
        h.trail = std::max(value, 0.0f);
        h.flash = 0;
        h.value = h.trail;
    } else if (value >= 0 && value < h.value - 0.002f) {
        h.flash = 1;
        h.hold = 0.45f;
    }

    h.seen = shown;
    h.type = type;
    h.look = (slot == HERO ? nullptr : look_of(entity_of(widget + 0x30)));
    if (value >= 0) {
        h.value = value;
    }

    h.extra = -1;
    if (is_on(ptr(widget + 0x44))) {
        h.extra = std::clamp(mem<float>(widget + 0x4C), 0.0f, 1.0f);
    } else if (is_on(ptr(widget + 0x48))) {
        h.extra = std::clamp(mem<float>(widget + 0x50), 0.0f, 1.0f);
    }
}

void __fastcall timer_draw(uint32_t widget)
{
    if (!g_active) {
        tcall(0x00615B90, widget);
        return;
    }

    if (ptr(widget + 4) != 0 && mem<uint8_t>(widget + 0x2A) != 0) {
        g_state.timer.seen = true;
        g_state.timer.seconds = std::max(mem<float>(widget + 0x24), 0.0f);
    }
}

void __fastcall score_draw(uint32_t panel)
{
    if (!g_active) {
        tcall(0x00616A60, panel);
        return;
    }

    const auto widget = ptr(g_front_end + 0x50);
    g_state.score.seen = mem<uint8_t>(widget + 5) == 0;
    g_state.score.value = mem<int>(widget + 8);
}

void __fastcall heat_draw(uint32_t widget)
{
    if (!g_active) {
        tcall(0x00628350, widget);
        return;
    }

    if (mem<uint8_t>(widget) != 0 && ptr(widget + 8) != 0) {
        g_state.heat.seen = mem<uint8_t>(widget + 1) == 0;
        g_state.heat.value = std::clamp(mem<int>(widget + 4), 0, 5);
    }
}

void __fastcall chase_draw(uint32_t panel)
{
    if (!g_active) {
        tcall(0x00616A60, panel);
        return;
    }

    const auto widget = ptr(g_front_end + 0x18);
    auto &c = g_state.chase;
    c.seen = mem<uint8_t>(widget + 0x6C) != 0;
    c.icon = mem<int>(widget + 0x24);
    c.type = mem<int>(widget + 0x28);
    const float from = mem<float>(widget + 0x3C);
    const float to = mem<float>(widget + 0x4C);
    c.value = (std::abs(to - from) > 0.001f ? std::clamp((mem<float>(widget + 0x5C) - from) / (to - from), 0.0f, 1.0f) : 0);
}

void __fastcall race_draw(uint32_t widget)
{
    if (!g_active) {
        tcall(0x0060CF40, widget);
        return;
    }

    if (ptr(widget) == 0 || (mem<uint8_t>(widget + 0xC0) == 0 && !is_playing(ptr(widget + 0x60)))) {
        return;
    }

    auto &r = g_state.race;
    r.seen = mem<uint8_t>(widget + 0xC0) != 0;
    r.icon = mem<int>(widget + 0x64);
    r.opponent = mem<int>(widget + 0x68);
    const float length = mem<float>(widget + 0x6C);
    if (std::abs(length) > 0.001f) {
        r.player = std::clamp((mem<float>(widget + 0xA0) - mem<float>(widget + 0x90)) / length, 0.0f, 1.0f);
        r.other = std::clamp((mem<float>(widget + 0xB0) - mem<float>(widget + 0x90)) / length, 0.0f, 1.0f);
    }
}

void __fastcall enemy_place(uint32_t widget, uint32_t, uint32_t entry)
{
    g_enemy = entry;
    tcall<void, uint32_t>(0x0061B570, widget, entry);
}

void __fastcall enemy_draw(uint32_t panel)
{
    if (!g_active || !g_cfg.enemy_bars) {
        tcall(0x00616A60, panel);
        return;
    }

    // Green, yellow, red bar, skull, web: one of them is switched on
    const auto widget = ptr(g_front_end + 0x28);
    for (int i = 0; i < 5; ++i) {
        const auto quad = ptr(widget + 8 + i * 4);
        if (!is_on(quad)) {
            continue;
        }

        float x[4]{};
        float y[4]{};
        vcall<void, float *, float *>(quad, 0xA4, x, y);
        const auto [x0, x1] = std::minmax_element(x, x + 4);
        const auto [y0, y1] = std::minmax_element(y, y + 4);
        enemy_t e{};
        e.at = virtual_space{}.to_screen((*x0 + *x1) * 0.5f, (*y0 + *y1) * 0.5f);
        e.scale = std::clamp((*y1 - *y0) / (i < 3 ? 64.0f : 100.0f), 0.4f, 1.2f);
        e.kind = (i < 3 ? 0 : i - 2);
        e.value = (g_enemy != 0 ? health_of(entity_of(g_enemy + 0x10)) : -1);
        if (e.kind != 0 || e.value >= 0) {
            g_state.enemies.push_back(e);
        }
        return;
    }
}

// ---------------------------------------------------------------------------------------------
// Moving what the original functions put into the draw list

struct list_mark {
    uint32_t scene = var<uint32_t>(0x00971F00);
    uint32_t solid = ptr(scene + 0x340);
    uint32_t clear = ptr(scene + 0x344);
};

// All new parts: x = x * sx + ox, y = y * sy + oy
void transform_new_nodes(const list_mark &mark, float sx, float ox, float sy, float oy)
{
    const std::pair<uint32_t, uint32_t> lists[] = {{ptr(mark.scene + 0x340), mark.solid}, {ptr(mark.scene + 0x344), mark.clear}};
    for (const auto &[head, end] : lists) {
        for (auto node = head; node != 0 && node != end; node = ptr(node + 4)) {
            if (ptr(node) == 0x008B9FB4) {  // nglQuadNode
                for (int i = 0; i < 4; ++i) {
                    auto *p = &mem<float>(node + 0xC + i * 0x14);
                    p[0] = p[0] * sx + ox;
                    p[1] = p[1] * sy + oy;
                }
            } else if (ptr(node) == 0x0088EBB4) {  // nglStringNode: x, y, z, scale x, scale y
                auto *p = &mem<float>(node + 0x14);
                p[0] = p[0] * sx + ox;
                p[1] = p[1] * sy + oy;
                p[3] *= sx;
                p[4] *= sy;
            }
        }
    }
}

// Widgets in the middle that stay original: not stretched on wide screens
template <uint32_t ORIGINAL>
void __fastcall middle_draw(uint32_t object)
{
    const list_mark mark;
    tcall(ORIGINAL, object);
    const virtual_space space;
    const float s = space.ky / space.kx;
    if (g_active && std::abs(s - 1) > 0.001f) {
        transform_new_nodes(mark, s, 320 * (1 - s), 1, 0);
    }
}

// Clock, score and mission box follow the size of the health bars, but only half as far: their text has to stay readable.
float side_unit()
{
    return g_paint.u * (0.5f + 0.5f * g_cfg.health_size);
}

float map_radius()
{
    return 128 * g_paint.u * g_cfg.map_size;
}

float map_space(int corner)
{
    return (g_cfg.map_corner == corner ? map_radius() * 2 + 60 * g_paint.u : 0);
}

// Speed gauge (original x up to 600) at the right edge
void __fastcall track_draw(uint32_t widget)
{
    const list_mark mark;
    tcall(0x0060E260, widget);
    if (g_active) {
        const virtual_space space;
        const float s = space.ky / space.kx;
        const float right = (screen_area{}.right - (g_state.map.v > 0 ? map_space(0) : 0) - space.x0) / space.kx;
        transform_new_nodes(mark, s, right - 600 * s, 1, 0);
    }
}

struct mission_place {
    float x, y, w, h;
    rich_text::layout text;

    explicit mission_place(const mission_t &m)
    {
        const screen_area area;
        const float u = side_unit();
        const float padding = 28 * u;
        const float widest = std::min(660 * u, (area.right - area.left) * 0.45f) - padding * 2;
        text = rich_text::arrange(g_paint, m.text, 28 * u, widest);
        w = std::max(text.width + padding * 2, 260 * u);
        h = text.height + 40 * u;
        x = area.left + 10 * u + map_space(1);
        y = area.bottom - 10 * u - h;
    }
};

void __fastcall mission_draw(uint32_t widget)
{
    if (!g_active) {
        tcall(0x0060D160, widget);
        return;
    }

    if (ptr(widget + 4) == 0) {
        return;
    }

    auto &m = g_state.mission;
    m.seen = mem<uint8_t>(widget + 0xB4) != 0;
    m.flavor = mem<int>(widget + 0xB0);
    if (m.seen) {
        auto *text = &mem<uint8_t>(ptr(widget + 0xA8));
        rich_text::refresh(text);
        m.text = rich_text::read(text);
        m.seen = !m.text.empty();
    }
}

// ---------------------------------------------------------------------------------------------
// Minimap

IDirect3DTexture9 *copy_texture(IDirect3DDevice9 *dev, IDirect3DTexture9 *source)
{
    D3DSURFACE_DESC desc{};
    if (FAILED(IDirect3DTexture9_GetLevelDesc(source, 0, &desc)) || !is_managed_pool(desc.Pool)) {
        return nullptr;
    }

    const DWORD levels = IDirect3DTexture9_GetLevelCount(source);
    IDirect3DTexture9 *copy = nullptr;
    if (FAILED(IDirect3DDevice9_CreateTexture(dev, desc.Width, desc.Height, levels, 0, desc.Format, D3DPOOL_MANAGED, &copy, nullptr))) {
        return nullptr;
    }

    const bool blocks = desc.Format == D3DFMT_DXT1 || desc.Format == D3DFMT_DXT3 || desc.Format == D3DFMT_DXT5;
    for (DWORD i = 0; i < levels; ++i) {
        D3DLOCKED_RECT from{};
        D3DLOCKED_RECT to{};
        IDirect3DTexture9_GetLevelDesc(source, i, &desc);
        if (FAILED(IDirect3DTexture9_LockRect(source, i, &from, nullptr, D3DLOCK_READONLY))) {
            IDirect3DTexture9_Release(copy);
            return nullptr;
        }

        if (SUCCEEDED(IDirect3DTexture9_LockRect(copy, i, &to, nullptr, 0))) {
            const UINT rows = (blocks ? (desc.Height + 3) / 4 : desc.Height);
            const auto bytes = static_cast<size_t>(std::min(from.Pitch, to.Pitch));
            for (UINT y = 0; y < rows; ++y) {
                std::memcpy(static_cast<uint8_t *>(to.pBits) + y * to.Pitch,
                            static_cast<const uint8_t *>(from.pBits) + y * from.Pitch, bytes);
            }
            IDirect3DTexture9_UnlockRect(copy, i);
        }
        IDirect3DTexture9_UnlockRect(source, i);
    }

    return copy;
}

void collect_tiles(uint32_t widget)
{
    auto &map = g_state.map;
    map.tiles.clear();
    bool copied = false;
    for (int i = 0; i < 12; ++i) {
        const auto *texture = mem<const nglTexture *>(widget + 0x24 + i * 0x30);
        if (texture == nullptr || texture->DXTexture == nullptr) {
            break;
        }

        const auto *low = &mem<float>(widget + 0x244 + i * 12);
        const auto *high = &mem<float>(widget + 0x2D4 + i * 12);
        tile_t tile{texture->DXTexture, low[0], low[2], high[0], high[2]};
        const auto same = [&tile](const tile_t &t) {
            return std::abs(t.x0 - tile.x0) + std::abs(t.z0 - tile.z0) + std::abs(t.x1 - tile.x1) + std::abs(t.z1 - tile.z1) < 1;
        };
        if (std::any_of(g_tiles.begin(), g_tiles.end(), same)) {
            continue;
        }

        // Every district once, one per picture. Then the map stays complete when the game unloads it.
        if (!copied && g_tiles.size() < 200) {
            copied = true;
            if (auto *copy = copy_texture(ui::device(), tile.texture)) {
                tile.texture = copy;
                g_tiles.push_back(tile);
                continue;
            }
        }

        map.tiles.push_back(tile);
    }

    map.tiles.insert(map.tiles.end(), g_tiles.begin(), g_tiles.end());
    if (const auto *own = liberty::map_picture(); own != nullptr) {
        map.tiles.push_back({own->texture, own->x0, own->z0, own->x1, own->z1});
    }
    const float reach = g_cfg.map_range * 1.05f;
    std::erase_if(map.tiles, [&](const tile_t &t) {
        const float dx = map.x - std::clamp(map.x, std::min(t.x0, t.x1), std::max(t.x0, t.x1));
        const float dz = map.z - std::clamp(map.z, std::min(t.z0, t.z1), std::max(t.z0, t.z1));
        return dx * dx + dz * dz > reach * reach;
    });
}

// Direction on the map (x = east, y = north) from a world direction. Keeps the old one if it points up or down.
constexpr int WAYPOINT = 20;  // own sign, see travel.cpp
constexpr int JOB = 21;       // own sign, see side_jobs.cpp
constexpr int STORM = 22;     // own sign, see storm_race.cpp
bool (*g_job_marker)(float &x, float &z) = nullptr;

void turn_to(vec2 &direction, float x, float z)
{
    const float length = std::hypot(x, z);
    if (length > 0.15f) {
        direction = {-x / length, -z / length};
    }
}

void __fastcall map_draw(uint32_t widget)
{
    if (!g_active) {
        // The game shows its map next to a text box, without the rest of the HUD.
        if (!modern_dialog_visible()) {
            tcall(0x00641990, widget);
        }
        return;
    }

    const auto world = var<uint32_t>(0x0095C770);
    if (mem<uint8_t>(widget + 0x3A8) == 0 || world == 0) {
        return;
    }

    // Like the original: none inside of buildings
    if (const auto hero = ptr(world + 0x230); hero != 0) {
        const auto region = tcall<uint32_t, const float *>(0x00523EC0, ptr(world + 0x1AC), matrix_of(hero) + 12);
        if (region != 0 && (ptr(region + 0x50) & 0x40100u) != 0) {
            return;
        }
    }

    const auto player = tcall<uint32_t>(0x0050D310, world);
    const auto camera = tcall<uint32_t, int>(0x0050D1F0, world, 0);
    if (player == 0 || camera == 0) {
        return;
    }

    auto &map = g_state.map;
    map.seen = true;
    const auto *p = matrix_of(player);
    const float height = p[13];
    map.x = p[12];
    map.z = p[14];
    turn_to(map.hero, p[8], p[10]);

    // The camera follows the player, so it looks towards him most of the time. That settles the sign of its axis.
    const auto *c = matrix_of(camera);
    const float towards = c[8] * (map.x - c[12]) + c[10] * (map.z - c[14]);
    if (std::abs(towards) > 1) {
        map.side = std::clamp(map.side + (towards > 0 ? 1.0f : -1.0f), -60.0f, 60.0f);
    }
    const float sign = (map.side < 0 ? -1.0f : 1.0f);
    turn_to(map.view, c[8] * sign, c[10] * sign);
    if (!g_cfg.map_rotate) {
        map.view = {0, 1};
    }

    tcall(0x00619690, widget);  // looks up the pictures of the loaded districts
    collect_tiles(widget);

    map.markers.clear();
    const auto first = ptr(widget + 0x368);
    const auto last = ptr(widget + 0x36C);
    const float highest = mem<float>(widget + 0x3AC);
    for (auto i = first; first != 0 && i < last; i += 4) {
        const auto dot = ptr(i);
        const int type = mem<int>(dot + 0x20);
        if (mem<uint8_t>(dot + 0x24) == 0 || type <= 0 || type > 19 || mem<uint8_t>(dot + 0x26) != 0 ||
            mem<float>(dot + 0x18) > highest) {
            continue;
        }

        const vec2 at{map.x - mem<float>(dot + 0x14), map.z - mem<float>(dot + 0x1C)};
        const float up = mem<float>(dot + 0x18) - height;
        map.markers.push_back({at, type, std::sqrt(at.x * at.x + at.y * at.y + up * up)});
    }

    if (float x = 0, z = 0; travel_waypoint(x, z)) {
        const vec2 at{map.x - x, map.z - z};
        map.markers.push_back({at, WAYPOINT, std::hypot(at.x, at.y)});
    }
    if (float x = 0, z = 0; g_job_marker != nullptr && g_job_marker(x, z)) {
        const vec2 at{map.x - x, map.z - z};
        map.markers.push_back({at, JOB, std::hypot(at.x, at.y)});
    }
    float jobs[CUSTOM_JOB_MARKERS][2];
    for (int i = 0, count = custom_jobs_markers(jobs); i < count; ++i) {  // the nearest first
        const vec2 at{map.x - jobs[i][0], map.z - jobs[i][1]};
        const float distance = std::hypot(at.x, at.y);
        if (custom_jobs_running() || distance < g_cfg.map_range || (i == 0 && distance < 600)) {
            map.markers.push_back({at, JOB, distance});
        }
    }
    float storm[4][2];
    for (int i = 0, count = storm_race_markers(storm); i < count; ++i) {
        const vec2 at{map.x - storm[i][0], map.z - storm[i][1]};
        map.markers.push_back({at, STORM, std::hypot(at.x, at.y)});
    }
    if (float x = 0, z = 0; storm_race_rival(x, z)) {
        const vec2 at{map.x - x, map.z - z};
        map.markers.push_back({at, 2, std::hypot(at.x, at.y)});
    }
}

// ---------------------------------------------------------------------------------------------
// Drawing of the single parts

constexpr uint32_t GREEN = 0xFF3FD07F;
constexpr uint32_t PURPLE = 0xFF9B5CF0;

struct person_t {
    language::phrase name;
    ui::symbol_id symbol;  // SYM_COUNT = first letter
    const char *picture = nullptr;  // mods\suits\_base\portrait_<picture>.dds, without it the symbol or the letter
    uint32_t bar = GREEN;
    uint32_t empty = 0xFF2F2A50;
    uint32_t back = 0xFF2A3F8F;
    uint32_t dots = 0xFF3D62C9;
};

// Bar of Carnage: dark red on black, bright red when it gets dangerous
constexpr uint32_t BLOOD = 0xFFB3122D;

constexpr person_t PETER = {names::PETER_PARKER, ui::SYM_PETER, "peter_parker"};
constexpr person_t CARNAGE = {names::CARNAGE, ui::SYM_CARNAGE, "carnage", BLOOD, 0xFF1C0710, 0xFF3A0A18, 0xFF8E1026};
constexpr person_t SPIDER_MAN = {names::SPIDER_MAN, ui::SYM_SPIDER, "spider"};
constexpr person_t VENOM = {names::VENOM, ui::SYM_VENOM, "venom", PURPLE, 0xFF1F1A33, 0xFF4A2475, 0xFF7C3DB3};
constexpr person_t BOSSES[12] = {{names::SPIDER_MAN, ui::SYM_SPIDER, "spider", ui::RED},
                                 VENOM,
                                 {names::BEETLE, ui::SYM_COUNT, "beetle", 0xFF7ED957},
                                 CARNAGE,
                                 {names::WOLVERINE, ui::SYM_COUNT, "wolverine", ui::YELLOW},
                                 {names::RHINO, ui::SYM_COUNT, "rhino", 0xFF8FA0BC},
                                 {names::SILVER_SABLE, ui::SYM_COUNT, "silver_sable", 0xFF9FB0E0},
                                 {names::GREEN_GOBLIN, ui::SYM_COUNT, "green_goblin", 0xFF8BE04E},
                                 {names::SHOCKER, ui::SYM_COUNT, "shocker", 0xFFFFB03A},
                                 {names::ELECTRO, ui::SYM_COUNT, "electro", 0xFF5ED0FF},
                                 {names::ELECTRO, ui::SYM_COUNT, "electro_suit", 0xFF5ED0FF},
                                 {names::MYSTIQUE, ui::SYM_COUNT, nullptr, 0xFF6F9BFF}};
constexpr person_t THIRDS[3] = {SPIDER_MAN, BOSSES[6], BOSSES[4]};
constexpr person_t CHASED[7] = {BOSSES[5], BOSSES[2], BOSSES[7], BOSSES[10], BOSSES[6], VENOM, {same_words<"?">, ui::SYM_COUNT}};

constexpr uint32_t EMPTY = 0xFF2F2A50;

// Text above the game picture always has an ink outline.
ui::text_style over_picture(float size, bool italic = true)
{
    return {std::max(size * 0.13f, 2.0f), ui::INK, (italic ? ui::TILT : 0.0f), 0};
}

// picture = what the player wears, null = the one of this person or else the drawn head. The heads look to the right.
void draw_face(const person_t &who, vec2 middle, float half, IDirect3DTexture9 *picture = nullptr, bool look_left = false)
{
    auto &p = g_paint;
    if (picture == nullptr && g_cfg.suit_portrait) {
        const auto face = hud_portrait::face(ui::device(), who.picture);
        if (face.waiting) {
            return;  // a few frames at most, better than a letter that is replaced at once
        }
        picture = face.texture;
    }
    if (picture != nullptr) {
        const float l = (look_left ? 1.0f : 0.0f);
        half *= 1.22f;  // fills the tile
        p.image(picture, {{middle.x - half, middle.y - half}, {middle.x + half, middle.y - half}, {middle.x - half, middle.y + half}, {middle.x + half, middle.y + half}},
                {{l, 0}, {1 - l, 0}, {l, 1}, {1 - l, 1}});
        return;
    }
    if (who.symbol != ui::SYM_COUNT) {
        p.symbol(who.symbol, middle, half);
        return;
    }

    const char *name = who.name.get();
    if (std::strncmp(name, "LE ", 3) == 0) {
        name += 3;
    }
    const char letter[2] = {name[0], '\0'};
    p.text(ui::FONT_TEXT, letter, middle.x, middle.y + half * 0.66f, half * 1.85f, ui::PAPER, 0.5f, over_picture(half * 1.85f));
}

// x = outer edge at the side of the screen
void draw_health(const health_t &h, const person_t &who, float x, float y, float width, bool right, float size,
                 IDirect3DTexture9 *picture = nullptr)
{
    auto &p = g_paint;
    const float u = p.u * size;
    const float now = static_cast<float>(GetTickCount() % 100000) * 0.001f;
    p.alpha = h.v * g_cfg.opacity;
    x += (1 - h.v) * (1 - h.v) * 60 * u * (right ? 1.0f : -1.0f);

    const float tile = 78 * u;
    const float bar_w = width - tile - 22 * u;
    const float bar_x = (right ? x - width : x + tile + 22 * u);
    const float bar_h = 24 * u * g_cfg.health_bar;
    const float bar_y = y + 50 * u - bar_h * 0.5f;
    const bool low = h.value < 0.25f;

    // Spider-Man: green, yellow below a half. Everybody: red when it gets dangerous. Paper = just lost.
    const uint32_t color = (low ? ui::RED : (who.bar == GREEN && h.value < 0.5f ? ui::YELLOW : who.bar));
    p.panel(bar_x, bar_y, bar_w, bar_h, ui::TILT, who.empty, true);
    if (h.trail > h.value) {
        p.bar(bar_x, bar_y, bar_w, bar_h, ui::TILT, h.trail, ui::PAPER, right);
    }
    p.bar(bar_x, bar_y, bar_w, bar_h, ui::TILT, h.value, color, right);
    if (low && g_cfg.motion) {
        p.bar(bar_x, bar_y, bar_w, bar_h, ui::TILT, h.value, with_alpha(0xFFFFFFFF, 0.2f + 0.2f * std::sin(now * 9)), right);
    }
    p.ticks(bar_x, bar_y, bar_w, bar_h, ui::TILT, 10, with_alpha(ui::INK, 0.45f));
    p.frame(bar_x, bar_y, bar_w, bar_h, ui::TILT, 5 * u, ui::INK);
    p.keyline(bar_x, bar_y, bar_w, bar_h, ui::TILT);

    if (h.extra >= 0) {
        const float w = bar_w * 0.6f;
        const float ex = (right ? bar_x + bar_w - w : bar_x) - 5 * u;
        p.frame(ex, bar_y + bar_h + 17 * u, w, 8 * u, ui::TILT, 4 * u, ui::INK);
        p.box(ex, bar_y + bar_h + 17 * u, w, 8 * u, ui::TILT, EMPTY);
        p.bar(ex, bar_y + bar_h + 17 * u, w, 8 * u, ui::TILT, h.extra, ui::YELLOW, right);
    }

    p.text(ui::FONT_TEXT, who.name.get(), (right ? bar_x + bar_w : bar_x + 2 * u), y + 50 * u - 12 * u * std::max(g_cfg.health_bar, 1.0f) - 14 * u + 4 * u * (1 - std::min(g_cfg.health_bar, 1.0f)), 25 * u, ui::PAPER,
           (right ? 1.0f : 0.0f), over_picture(25 * u));

    // The picture shakes when hit, its print slips out of place.
    const float hit = (g_cfg.motion ? h.flash : 0);
    const float tx = (right ? x - tile : x) + std::sin(now * 90) * hit * hit * 6 * u;
    const float ty = y + std::cos(now * 70) * hit * hit * 6 * u;
    p.misprint(tx - 8 * p.u, ty - 8 * p.u, tile + 16 * p.u, tile + 16 * p.u, ui::TILT, (4 + 5 * hit) * p.u);
    p.dots(tx, ty, tile, tile, ui::TILT, (hit > 0.5f ? ui::RED : who.back), (hit > 0.5f ? ui::RED_DARK : who.dots), 8 * u, false);
    p.frame(tx, ty, tile, tile, ui::TILT, 5 * u, ui::INK);
    p.keyline(tx, ty, tile, tile, ui::TILT);
    draw_face(who, {tx + tile * 0.5f, ty + tile * 0.5f + 2 * u}, 33 * u, picture, right);
}

constexpr uint32_t HUNGER = 0xFFA56BFF;

// Below the health bar of the player
void draw_rampage(const rampage_t &r, float x, float y, float width)
{
    auto &p = g_paint;
    const float u = p.u * g_cfg.health_size;
    const float now = static_cast<float>(GetTickCount() % 100000) * 0.001f;
    const float w = (width - 100 * u) * 0.72f;
    const float h = 12 * u * (0.5f + 0.5f * g_cfg.health_bar);
    const float pulse = (g_cfg.motion ? 0.5f + 0.5f * std::sin(now * 14) : 0.5f);
    const bool full = r.value > 0.995f;
    x += 100 * u;
    p.alpha = r.v * g_state.health[HERO].v * g_cfg.opacity;
    if (r.active) {
        p.misprint(x - 5 * u, y - 5 * u, w + 10 * u, h + 10 * u, ui::TILT, (3 + 4 * pulse) * u);
    }
    const bool venom = venom_hunger_shown();
    p.box(x, y, w, h, ui::TILT, venom ? VENOM.empty : CARNAGE.empty);
    p.bar(x, y, w, h, ui::TILT, r.value, venom ? HUNGER : ui::RED);
    if (r.active || full) {
        p.bar(x, y, w, h, ui::TILT, r.value, with_alpha(r.active ? ui::PAPER : ui::YELLOW, 0.25f + 0.5f * pulse));
    }
    p.frame(x, y, w, h, ui::TILT, 4 * u, ui::INK);
    p.symbol(ui::SYM_CLAW, {x + w + 34 * u, y + h * 0.5f}, 16 * u, (r.active || full ? ui::YELLOW : venom ? HUNGER : ui::RED));
    if (r.active || !full) {
        return;
    }

    // Ready: the buttons that start it
    const auto style = menu_shared::current_style();
    const auto keys = venom ? venom_hunger_keys(style) : carnage_rampage_keys(style);
    const float size = 24 * u;
    const float line = y + h * 0.5f + size * 0.35f;
    float left = x + w + 62 * u;
    for (size_t i = 0; i < keys.size(); ++i) {
        if (i > 0) {
            p.text(ui::FONT_TEXT, "+", left + 9 * u, line, size, ui::PAPER, 0.5f, {3 * u, ui::INK});
            left += 18 * u;
        }
        rich_text::draw_key(p, keys[i], left, line, size);
        left += rich_text::key_width(p, keys[i], size) + 6 * u;
    }
}

float track_width()
{
    const screen_area area;
    return std::min(460 * g_paint.u, (area.right - area.left) * 0.26f);
}

void draw_track(float value, float other, const person_t &runner, const person_t &opponent, float y,
                IDirect3DTexture9 *picture, bool facing)
{
    auto &p = g_paint;
    const float u = p.u;
    const float w = track_width();
    const float x = p.width * 0.5f - w * 0.5f;
    p.box(x, y, w, 8 * u, ui::TILT, EMPTY);
    p.bar(x, y, w, 8 * u, ui::TILT, value, ui::RED);
    p.frame(x, y, w, 8 * u, ui::TILT, 5 * u, ui::INK);
    draw_face(opponent, {x + w * other, y + 4 * u}, 20 * u, nullptr, facing);
    draw_face(runner, {x + w * value, y + 4 * u}, 20 * u, picture);
}

// Colours of the original signs, brighter ones for the dark map
constexpr uint32_t DOT_COLORS[23] = {0xFF527AB7, ui::YELLOW, 0xFFD0342F, 0xFFB18CFF, 0xFFB18CFF, 0xFFE589EB, 0xFFE05AC4,
                                     0xFFD9ED6C, ui::YELLOW, 0xFFB9A83A, 0xFF74C5C4, 0xFFFF8A2A, 0xFFFF8A2A, 0xFF35E037,
                                     0xFF35E037, ui::RED,    ui::RED,    ui::CYAN,   ui::CYAN,   0xFFE2D2D2,
                                     ui::CYAN,   ui::YELLOW, 0xFFFF7A1A};

// Importance: 3 main target, 2 urgent, 1 others, 0 things to collect
int rank_of(int type)
{
    switch (type) {
    case 1: return 3;
    case 15:
    case 16:
    case WAYPOINT:
    case JOB: return 2;
    case 3:
    case 4: return 0;
    default: return 1;  // STORM as well
    }
}

void draw_sign(int type, vec2 at, float shrink)
{
    auto &p = g_paint;
    const float u = p.u * shrink;
    const uint32_t color = DOT_COLORS[type];
    const int rank = rank_of(type);
    if (type == WAYPOINT || type == STORM) {
        p.disc(at, 17 * u, ui::INK);
        p.disc(at, 14 * u, color);
        p.symbol(ui::SYM_FLAG, at, 11 * u);
    } else if (type == JOB) {
        p.disc(at, 17 * u, ui::INK);
        p.disc(at, 14 * u, color);
        p.text(ui::FONT_TEXT, "!", at.x, at.y + 8 * u, 23 * u, ui::INK, 0.5f);
    } else if (rank == 0) {
        p.symbol(ui::SYM_GEM, at, 10 * u, color);
    } else if (type == 2) {
        p.symbol(ui::SYM_TRIANGLE, at, 11 * u, color);
    } else if (rank == 1) {
        p.symbol(ui::SYM_DOT, at, 10 * u, color);
    } else {
        p.symbol((rank == 3 ? ui::SYM_GEM : ui::SYM_DOT), at, (rank == 3 ? 21 : 16) * u, color);
        p.text(ui::FONT_TEXT, "!", at.x, at.y + 7 * u, 20 * u, (rank == 3 ? ui::INK : ui::PAPER), 0.5f);
    }
}

void draw_map()
{
    auto &p = g_paint;
    auto &map = g_state.map;
    const float u = p.u;
    const float r = map_radius();
    const screen_area area;
    const float gap = r + 8 * u;
    const bool left = g_cfg.map_corner == 1 || g_cfg.map_corner == 3;
    const bool top = g_cfg.map_corner >= 2;
    p.alpha = map.v * g_cfg.opacity;
    vec2 m{(left ? area.left + gap : area.right - gap), (top ? area.top + gap : area.bottom - gap)};
    m.x += (1 - map.v) * (1 - map.v) * 60 * u * (left ? -1.0f : 1.0f);

    p.disc({m.x - 6 * u, m.y + 5 * u}, r + 6 * u, ui::CYAN);
    p.disc({m.x + 6 * u, m.y + 6 * u}, r + 6 * u, ui::MAGENTA);
    p.disc(m, r + 9 * u, ui::INK);
    p.disc(m, r + 5 * u, ui::PAPER);
    p.disc(m, r + 2 * u, ui::INK);
    p.disc(m, r - 1 * u, 0xFF181D2C);

    const float zoom = r / g_cfg.map_range;
    const auto view = map.view;
    // metres east/north -> pixels from the middle
    const auto turn = [&](vec2 v) -> vec2 {
        return {(v.x * view.y - v.y * view.x) * zoom, -(v.x * view.x + v.y * view.y) * zoom};
    };
    const auto bearing = [&](vec2 direction) {
        const auto d = turn(direction);
        return std::atan2(d.x, -d.y);
    };

    for (const auto &t : map.tiles) {
        // u runs from the highest x to the lowest, v from the lowest z to the highest
        vec2 corners[4] = {turn({map.x - t.x1, map.z - t.z0}), turn({map.x - t.x0, map.z - t.z0}),
                           turn({map.x - t.x1, map.z - t.z1}), turn({map.x - t.x0, map.z - t.z1})};
        for (auto &c : corners) {
            c = {c.x + m.x, c.y + m.y};
        }
        p.map_tile(t.texture, corners, {{0, 0}, {1, 0}, {0, 1}, {1, 1}}, m, r - 1 * u);
    }

    if (g_cfg.map_rotate) {
        p.disc(m, r - 1 * u, with_alpha(0xFFFFFFFF, 0.3f), 0, 0.5f);
    }

    // North mark below the signs at the rim
    const float north = bearing({0, 1});
    const vec2 n{m.x + std::sin(north) * (r + 4 * u), m.y - std::cos(north) * (r + 4 * u)};
    p.disc(n, 16 * u, ui::INK);
    p.disc(n, 12.5f * u, ui::PAPER);
    p.text(ui::FONT_TEXT, tr<"N", "N", "N", "N", "N">(), n.x, n.y + 7 * u, 20 * u, ui::INK, 0.5f);

    // The most important and nearest last
    auto &markers = map.markers;
    std::sort(markers.begin(), markers.end(), [](const marker_t &a, const marker_t &b) {
        const int ra = rank_of(a.type);
        const int rb = rank_of(b.type);
        return (ra != rb ? ra < rb : a.distance > b.distance);
    });

    const auto count = static_cast<int>(markers.size());
    for (int pass = 0; pass < 2; ++pass) {  // inside, then at the rim
        for (int i = 0; i < count; ++i) {
            const auto &k = markers[i];
            const auto d = turn(k.at);
            const float distance = std::hypot(d.x, d.y);
            const bool outside = distance > r - 12 * u;
            const int rank = rank_of(k.type);
            if (outside != (pass == 1)) {
                continue;
            }
            if (!outside) {
                draw_sign(k.type, {m.x + d.x, m.y + d.y}, 1);
                continue;
            }

            // Only targets, of the lesser ones the nearest eight
            if (rank == 0 || k.type == 2 || (rank == 1 && count - i > 8)) {
                continue;
            }

            const vec2 way{d.x / distance, d.y / distance};
            const vec2 rim{m.x + way.x * (r + 4 * u), m.y + way.y * (r + 4 * u)};
            const float size = (rank == 3 ? 20.0f : (rank == 2 ? 15.0f : 10.0f)) * u;
            p.symbol(ui::SYM_POINTER, {rim.x + way.x * size * 0.6f, rim.y + way.y * size * 0.6f}, size, DOT_COLORS[k.type],
                     std::atan2(way.x, -way.y));
            draw_sign(k.type, rim, 0.92f);

            // Distance to the nearest two of the important ones
            if (rank >= 2 && count - i <= 2) {
                char text[16];
                if (k.distance < 1000) {
                    std::snprintf(text, sizeof(text), "%d m", static_cast<int>(k.distance + 0.5f));
                } else {
                    std::snprintf(text, sizeof(text), "%.1f km", static_cast<double>(k.distance) * 0.001);
                }

                const float half = p.text_width(ui::FONT_TEXT, text, 25 * u) * 0.5f;
                const float away = 34 * u;
                vec2 at{rim.x + way.x * (away + half), rim.y + way.y * away + 9 * u};
                if (at.x + half > p.width - 6 * u || at.x - half < 6 * u || at.y > p.height - 6 * u || at.y < 26 * u) {
                    at = {rim.x - way.x * (away + half), rim.y - way.y * away + 9 * u};
                }
                p.text(ui::FONT_TEXT, text, at.x, at.y, 25 * u, DOT_COLORS[k.type], 0.5f, over_picture(25 * u));
            }
        }
    }

    p.symbol(ui::SYM_ARROW, m, 20 * u, 0xFFFFFFFF, bearing(map.hero));
}

void draw_enemies()
{
    auto &p = g_paint;
    p.alpha = g_cfg.opacity;
    for (const auto &e : g_state.enemies) {
        const float u = p.u * e.scale;
        if (e.kind != 0) {
            p.symbol((e.kind == 1 ? ui::SYM_CROSS : ui::SYM_WEB), e.at, 18 * u, (e.kind == 1 ? ui::RED : ui::PAPER));
            continue;
        }

        const float w = 88 * u;
        const float h = 10 * u;
        const float x = e.at.x - w * 0.5f;
        const float y = e.at.y - h * 0.5f;
        p.box(x, y, w, h, ui::TILT, EMPTY);
        p.bar(x, y, w, h, ui::TILT, std::max(e.value, 0.03f), (e.value < 0.33f ? ui::RED : (e.value < 0.66f ? ui::YELLOW : GREEN)));
        p.frame(x, y, w, h, ui::TILT, 4 * u, ui::INK);
    }
}

void draw_timer(float middle, float y)
{
    auto &p = g_paint;
    const float u = side_unit();
    p.alpha = g_state.timer.v * g_cfg.opacity;
    p.panel(middle - 92 * u, y, 184 * u, 56 * u, ui::TILT, with_alpha(ui::NIGHT, 0.8f));
    p.keyline(middle - 92 * u, y, 184 * u, 56 * u, ui::TILT);
    const int tenths = static_cast<int>(g_state.timer.seconds * 10);
    const uint32_t color = (g_state.timer.seconds < 10 && tenths % 10 < 5 ? ui::RED : ui::PAPER);
    const ui::text_style lean{0, ui::INK, ui::TILT, 0};
    char text[16];
    std::snprintf(text, sizeof(text), "%d:%02d", tenths / 600, tenths / 10 % 60);
    p.symbol(ui::SYM_CLOCK, {middle - 62 * u, y + 28 * u}, 15 * u, ui::PAPER);
    p.text(ui::FONT_TEXT, text, middle + 38 * u, y + 43 * u, 44 * u, color, 1, lean);
    std::snprintf(text, sizeof(text), ".%d", tenths % 10);
    p.text(ui::FONT_TEXT, text, middle + 40 * u, y + 43 * u, 28 * u, ui::YELLOW, 0, lean);
}

void draw_mission()
{
    static constexpr language::phrase TITLES[] = {words<"MISSION", "MISSION", "MISSION", "MISIÓN", "MISSIONE">, same_words<"INFO">,
                                                  same_words<"BONUS">};
    constexpr uint32_t COLORS[] = {ui::RED, 0xFF2374C9, 0xFFD98A00};
    auto &p = g_paint;
    const float u = side_unit();
    const mission_place place{g_state.mission};
    p.alpha = g_state.mission.v * g_cfg.opacity;
    p.panel(place.x, place.y, place.w, place.h, 0, with_alpha(ui::NIGHT, 0.8f));
    p.keyline(place.x, place.y, place.w, place.h, 0);
    rich_text::draw(p, place.text, place.x + 28 * u, place.y + 22 * u, ui::PAPER);

    const int flavor = std::clamp(g_state.mission.flavor, 0, 2);
    const char *title = TITLES[flavor].get();
    const ui::text_style style{0, ui::INK, ui::TILT, 1.5f * u};
    const float w = p.text_width(ui::FONT_TEXT, title, 22 * u, style.spacing) + 28 * u;
    const float x = place.x + 12 * u;
    const float y = place.y - 27 * u;
    p.box(x - 9 * u, y + 5 * u, w + 5 * u, 34 * u, ui::TILT, ui::CYAN);
    p.box(x, y, w, 29 * u, ui::TILT, COLORS[flavor]);
    p.frame(x, y, w, 29 * u, ui::TILT, 5 * u, ui::INK);
    p.text(ui::FONT_TEXT, title, x + 14 * u, y + 22 * u, 22 * u, ui::PAPER, 0, style);
}

const char *name_of_hero()
{
    const auto world = mem<uint32_t>(0x0095C770);
    return (world != 0 ? mem<const char *>(world + 0x3E8) : nullptr);
}

const person_t &hero_of(int type)
{
    constexpr const person_t *HEROES[] = {&SPIDER_MAN, &PETER, &VENOM, &CARNAGE};  // order of Held
    if (g_hero >= 0) {
        return *HEROES[g_hero];
    }
    // In the arena Venom may have the bar of Spider-Man (type), so the name of the figure decides as well.
    const char *name = name_of_hero();
    return (type == 4 || (name != nullptr && _strnicmp(name, "venom", 5) == 0) ? VENOM : SPIDER_MAN);
}

IDirect3DTexture9 *portrait_of(const person_t &who)
{
    if (!g_cfg.suit_portrait) {
        return nullptr;
    }
    const auto figure = (who.symbol == ui::SYM_CARNAGE ? hud_portrait::CARNAGE : (who.symbol == ui::SYM_VENOM ? hud_portrait::VENOM :
                         (who.symbol == ui::SYM_PETER ? hud_portrait::PETER : hud_portrait::SPIDER)));
    return hud_portrait::get(ui::device(), figure, name_of_hero());
}

person_t as_seen(person_t who, const health_t &h)
{
    if (h.look != nullptr) {
        who.picture = h.look;
    }
    return who;
}

void (*g_layer)(ui::canvas &canvas, float y) = nullptr;  // hud_set_layer
std::vector<void (*)(ui::canvas &canvas, float y)> g_more_layers;  // hud_add_layer
void (*g_under_layer)(ui::canvas &canvas) = nullptr;                // hud_set_under_layer

void build_picture()
{
    auto &p = g_paint;
    auto &s = g_state;
    const float u = p.u;
    const screen_area area;
    const float middle = p.width * 0.5f;
    const float widest = (area.right - area.left) * 0.34f;

    const float size = g_cfg.health_size;
    const float third = 0.8f * size;
    IDirect3DTexture9 *picture = nullptr;

    if (g_under_layer != nullptr) {
        g_under_layer(p);
    }
    draw_enemies();

    float left_y = area.top + 10 * u;
    const float left_x = area.left + 16 * u + map_space(3);
    if (const auto &h = s.health[HERO]; h.v > 0) {
        const float longer = static_cast<float>(h.type < 4 ? std::max(h.type, 0) : 0) * 15 * u;
        const float width = std::min((500 * u + longer) * size, widest);
        const auto &who = hero_of(h.type);
        picture = portrait_of(who);
        draw_health(h, who, left_x, left_y, width, false, size, picture);
        left_y += 120 * u * size;
        if (s.rampage.v > 0) {
            const float down = (h.extra >= 0 ? 4 * u : -14 * u) * size;
            draw_rampage(s.rampage, left_x, left_y + down, width);
            left_y += down + 34 * u * size;
        }
        {
            const float down = (h.extra >= 0 ? 4 * u : -14 * u) * size;
            if (const float used = focus::draw(p, left_x, left_y + down, width, size, h.v * g_cfg.opacity, g_cfg.motion); used > 0) {
                left_y += down + used;
            }
        }
    }
    if (const auto &h = s.health[THIRD]; h.v > 0) {
        draw_health(h, as_seen(THIRDS[std::clamp(h.type, 0, 2)], h), left_x, left_y, std::min(380 * u * size, widest), false, third);
        left_y += 122 * u * third;
    }
    if (const auto &h = s.health[BOSS]; h.v > 0) {
        draw_health(h, as_seen(BOSSES[std::clamp(h.type, 0, 11)], h), area.right - 16 * u - map_space(2), area.top + 10 * u,
                    std::min(560 * u * size, widest), true, size);
    }

    if (s.heat.v > 0) {
        p.alpha = s.heat.v * g_cfg.opacity;
        draw_sign(15, {left_x + 12 * u, left_y + 7 * u}, 1);
        for (int i = 0; i < 5; ++i) {
            const float x = left_x + (40 + 32 * static_cast<float>(i)) * u;
            p.box(x, left_y, 22 * u, 14 * u, ui::TILT, (i < s.heat.value ? ui::RED : EMPTY));
            p.frame(x, left_y, 22 * u, 14 * u, ui::TILT, 4 * u, ui::INK);
        }
    }

    float y = area.top + 10 * u;
    if (s.timer.v > 0) {
        draw_timer(middle, y);
    }
    y += 24 * u + 74 * side_unit() * s.timer.v;

    const auto runner = [](int icon) -> const person_t & { return hero_of(icon == 1 ? 4 : 0); };
    if (s.race.v > 0) {
        static constexpr person_t TORCH = {words<"TORCH", "TORCHE", "FACKEL", "ANTORCHA", "TORCIA">, ui::SYM_COUNT, "johnny_storm"};
        p.alpha = s.race.v * g_cfg.opacity;
        draw_track(s.race.player, s.race.other, runner(s.race.icon),
                   (s.race.opponent == 1 ? TORCH : (s.race.opponent == 2 ? VENOM : SPIDER_MAN)), y, picture, false);
        p.symbol(ui::SYM_FLAG, {middle + track_width() * 0.5f + 34 * u, y - 4 * u}, 20 * u);
        y += 52 * u * s.race.v;
    }
    if (s.chase.v > 0) {
        p.alpha = s.chase.v * g_cfg.opacity;
        draw_track(s.chase.value, 1, runner(s.chase.icon), CHASED[std::clamp(s.chase.type, 0, 6)], y, picture, true);
        y += 52 * u * s.chase.v;
    }
    if (s.score.v > 0) {
        char text[16];
        std::snprintf(text, sizeof(text), "%d", s.score.value);
        p.alpha = s.score.v * g_cfg.opacity;
        p.text(ui::FONT_TEXT, text, middle, y + 14 * u, 36 * side_unit(), ui::YELLOW, 0.5f, over_picture(36 * side_unit()));
    }

    if (s.mission.v > 0) {
        draw_mission();
    }
    if (s.map.v > 0) {
        draw_map();
        if (g_layer != nullptr) {
            p.alpha = s.map.v * g_cfg.opacity;
            g_layer(p, y + (s.score.v > 0 ? 36 * u : 0));
        }
        for (const auto layer : g_more_layers) {
            p.alpha = s.map.v * g_cfg.opacity;
            layer(p, y + (s.score.v > 0 ? 36 * u : 0));
        }
    }
}

// ---------------------------------------------------------------------------------------------

float seconds_since_last()
{
    static LARGE_INTEGER s_frequency{};
    static LARGE_INTEGER s_last{};
    LARGE_INTEGER now{};
    if (s_frequency.QuadPart == 0) {
        QueryPerformanceFrequency(&s_frequency);
    }
    QueryPerformanceCounter(&now);
    const auto result = static_cast<float>(static_cast<double>(now.QuadPart - s_last.QuadPart) /
                                           static_cast<double>(s_frequency.QuadPart));
    s_last = now;
    return result;
}

struct message_t {  // hud_show_message
    std::vector<rich_text::paragraph> text;
    float left = 0;
};
message_t g_message;

void show_message(float passed)
{
    if (g_message.left <= 0 || !g_state.health[HERO].seen) {
        return;
    }
    g_message.left -= std::min(passed, 0.1f);
    g_state.mission.seen = true;
    g_state.mission.flavor = 2;
    g_state.mission.text = g_message.text;
}

void update_state(float dt)
{
    g_state.each([dt](auto &w) { w.step(dt); });
    for (auto &h : g_state.health) {
        h.flash = std::max(h.flash - dt * 4, 0.0f);
        h.hold = std::max(h.hold - dt, 0.0f);
        if (h.hold <= 0) {
            h.trail -= dt * 0.5f;
        }
        h.trail = std::max(h.trail, h.value);
    }
}

void __fastcall front_end_draw(uint32_t front_end)
{
    g_active = ui::ready(ui::device());
    if (!g_active) {
        tcall(0x006358F0, front_end);
        return;
    }

    g_front_end = front_end;
    const float passed = seconds_since_last();
    g_state.enemies.clear();
    g_state.each([passed](auto &w) {
        w.seen = false;
        if (passed > 0.5f) {
            w.v = 0;  // was away (menu, film): comes in again
        }
    });

    // The list is worked off after this function, so the canvas is filled later.
    g_paint.begin(g_cfg.scale);
    g_paint.add_own_scene();
    tcall(0x006358F0, front_end);
    g_state.rampage.seen = g_state.rampage.wanted && g_state.health[HERO].seen;
    show_message(passed);
    update_state(std::min(passed, 0.1f));
    build_picture();
    g_active = false;
}

// ---------------------------------------------------------------------------------------------
// Patching

template <typename Func>
bool hook_call(uint32_t address, uint32_t original, Func func)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    int32_t rel = 0;
    std::memcpy(&rel, code + 1, 4);
    if (code[0] != 0xE8 || address + 5 + static_cast<uint32_t>(rel) != original) {
        log_line("0x%08X: call does not lead to 0x%08X, hook skipped", static_cast<unsigned>(address),
                 static_cast<unsigned>(original));
        return false;
    }

    REDIRECT(address, func);
    return true;
}

template <typename Func>
void hook_table(uint32_t address, uint32_t original, Func func)
{
    DWORD old = 0;
    if (ptr(address) != original || !VirtualProtect(&mem<uint32_t>(address), 4, PAGE_EXECUTE_READWRITE, &old)) {
        log_line("0x%08X: unexpected table entry, hook skipped", static_cast<unsigned>(address));
        return;
    }

    set_vfunc(address, func);
    VirtualProtect(&mem<uint32_t>(address), 4, old, &old);
}

}  // namespace

void hud_set_hero(Held hero)
{
    g_hero = static_cast<int>(hero);
}

void hud_set_hero_auto()
{
    g_hero = -1;
}

void hud_set_rampage(float value, bool active)
{
    g_state.rampage.value = std::clamp(value, 0.0f, 1.0f);
    g_state.rampage.active = active;
    g_state.rampage.wanted = true;
}

void hud_hide_rampage()
{
    g_state.rampage.wanted = false;
}

void hud_show_message(const char *text, float seconds)
{
    g_message.text.assign(1, {});
    g_message.left = seconds;
    std::string word;
    for (const char *c = text;; ++c) {
        if (*c != ' ' && *c != '\n' && *c != '\0') {
            word += *c;
            continue;
        }
        if (!word.empty()) {
            auto &line = g_message.text.back();
            rich_text::piece piece;
            piece.text = word;
            piece.space = !line.empty();
            line.push_back(piece);
            word.clear();
        }
        if (*c == '\0') {
            break;
        }
        if (*c == '\n') {
            g_message.text.emplace_back();
        }
    }
}

void hud_add_layer(void (*draw)(ui::canvas &canvas, float y))
{
    g_more_layers.push_back(draw);
}

void hud_set_under_layer(void (*draw)(ui::canvas &canvas))
{
    g_under_layer = draw;
}

void hud_set_job_marker(bool (*place)(float &x, float &z))
{
    g_job_marker = place;
}

void hud_set_layer(void (*draw)(ui::canvas &canvas, float y))
{
    g_layer = draw;
}

float hud_hero_health()
{
    const auto &health = g_state.health[HERO];
    return (health.v > 0 ? health.value : -1.0f);
}

void modern_hud_patch()
{
    read_config();
    if (g_cfg.style == 0 || !hook_call(0x00640F01, 0x006358F0, front_end_draw)) {
        return;
    }

    ui::prepare();

    // Replaced
    for (const uint32_t address : {0x006359DFu, 0x006359EBu, 0x006359F7u}) {
        hook_call(address, 0x0061A3A0, health_draw);
    }
    hook_table(0x00894F54, 0x00615B90, timer_draw);
    hook_table(0x00895A08, 0x00641990, map_draw);
    hook_call(0x006359BC, 0x00616A60, score_draw);
    hook_call(0x006359A0, 0x00628350, heat_draw);
    hook_call(0x00635A37, 0x00616A60, chase_draw);
    hook_call(0x00635A43, 0x0060CF40, race_draw);
    hook_call(0x00635AAD, 0x0060D160, mission_draw);
    hook_call(0x0061BA1C, 0x0061B570, enemy_place);
    hook_call(0x0061BA24, 0x00616A60, enemy_draw);

    // Still original, but not stretched or at the new place
    hook_table(0x00893F30, 0x0060E260, track_draw);
    hook_call(0x00635946, 0x00616A60, middle_draw<0x00616A60>);
    hook_call(0x00635952, 0x006229A0, middle_draw<0x006229A0>);
    hook_call(0x0063596B, 0x00616A60, middle_draw<0x00616A60>);
    hook_call(0x00635993, 0x00616A60, middle_draw<0x00616A60>);
    hook_call(0x006359C8, 0x00627FD0, middle_draw<0x00627FD0>);
    hook_call(0x00635A57, 0x00616A60, middle_draw<0x00616A60>);
}

void reload::hud()
{
    const auto before = g_cfg;
    read_config();
    g_cfg.style = before.style;  // decides about the hooks
    g_cfg.hud_centered = before.hud_centered;
}
