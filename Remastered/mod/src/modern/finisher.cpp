// Finishing attacks with their own choreography.
//
// The original has only a few moves in which two figures play together, and they are locked to one distance and one enemy.
// Here both figures get finished poses from a table (finisher_*.inc, made by work/finisher/tools/bake.js out of pieces
// of the animations of the game in a new order, with their own timing, way and contacts):
// What there is for each hero stands in finisher_spider.cpp, finisher_venom.cpp and finisher_carnage.cpp, see
// finisher_moves.h.
//   - The rotations of all bones are written over the finished matrices of a figure before they are drawn, the lengths of
//     the bones stay those of the figure. The same table serves all enemies with the same build.
//   - The figure itself stays on the ground below the pose, so that camera, shadow, streaming and physics see nothing odd.
//   - Table: hero at the origin, looks along +z, the enemy stands at z = 2.6. Real distance and direction are corrected
//     while a web pulls or during a leap, never while feet stand on the ground.
//   - Beaten enemies keep the last pose until the game removes them.
//
// Not touched: missions, scripts, the moves of the game, savegames.

#include "finisher.h"
#include "finisher_moves.h"

#include "carnage.h"
#include "city_pose.h"
#include "controller.h"
#include "controller_ini.h"
#include "daytime.h"
#include "look_temporal.h"
#include "photo.h"
#include "test_copy.h"
#include "travel.h"
#include "ui_canvas.h"

#include "func_wrapper.h"
#include "string_hash.h"
#include "utility.h"
#include "web_style.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace finisher;

using city_pose::rotation;
using city_pose::smooth;

constexpr const char *SECTION = "Finisher";
constexpr float PI = 3.14159265f;
constexpr float RATE = 50;       // steps of the tables per second
constexpr float FOE_START = 2.6f;    // distance at the beginning
constexpr float REACH = 5.5f;    // farther away the correction would look like sliding

struct config_t {
    bool enabled;
    bool camera;
    bool slow;
    bool effects;
    float volume;
    int key;
    float test_auto;
    std::string test_move;
    std::string test_ending;
    int test_view;
    float test_break;
    bool capture;
    int log;
};
config_t g_cfg{};

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (g_cfg.log == 0) {
        return;
    }
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Finisher] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double num(float value) { return static_cast<double>(value); }

void load_config()
{
    using namespace modern_ini;
    auto &c = g_cfg;
    c.enabled = get_int(SECTION, "Enabled", 1) != 0;
    c.camera = get_int(SECTION, "Camera", 1) != 0;
    c.slow = get_int(SECTION, "SlowMotion", 1) != 0;
    c.effects = get_int(SECTION, "Effects", 1) != 0;
    c.volume = std::clamp(get_float(SECTION, "Volume", 1), 0.0f, 1.0f);
    c.key = static_cast<int>(std::strtol(get_string(SECTION, "TestKey", "0").c_str(), nullptr, 0));
    c.test_auto = std::max(get_float(SECTION, "TestAuto", 0), 0.0f);
    c.test_move = get_string(SECTION, "TestMove", "");
    c.test_ending = get_string(SECTION, "TestEnding", "");
    c.test_view = get_int(SECTION, "TestView", 0);
    c.test_break = get_float(SECTION, "TestBreak", 0);
    c.capture = get_int(SECTION, "TestCapture", 0) != 0 && test_copy_active();
    c.log = get_int(SECTION, "Log", 0);
}

// ---------------------------------------------------------------------------------------------
// Access to the game

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename R, typename... Args>
R tcall(uint32_t address, uint32_t self, Args... args)
{
    return reinterpret_cast<R(__fastcall *)(uint32_t, uint32_t, Args...)>(address)(self, 0, args...);
}

template <typename R, typename... Args>
R vcall(uint32_t self, uint32_t offset, Args... args)
{
    return tcall<R>(mem<uint32_t>(mem<uint32_t>(self) + offset), self, args...);
}

template <typename R, typename... Args>
R ccall(uint32_t address, Args... args)
{
    return reinterpret_cast<R(__cdecl *)(Args...)>(address)(args...);
}

uint32_t world() { return mem<uint32_t>(0x0095C770); }
uint32_t hero() { return world() != 0 ? mem<uint32_t>(world() + 0x230) : 0; }
uint32_t controller() { return hero() != 0 ? mem<uint32_t>(hero() + 0x8C) : 0; }
uint32_t handle_of(uint32_t entity) { return entity != 0 ? mem<uint32_t>(entity + 0x1C) : 0; }
uint32_t find(uint32_t handle) { return handle != 0 ? tcall<uint32_t>(0x00601660, reinterpret_cast<uint32_t>(&handle)) : 0; }

struct place {
    rotation axes;
    vec at;
};

bool place_of(uint32_t entity, place &out)
{
    if (entity == 0) {
        return false;
    }
    if ((mem<uint32_t>(entity + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    const auto *m = mem<const float *>(entity + 0x14);
    if (m == nullptr) {
        return false;
    }
    out.axes = {{{m[0], m[1], m[2]}, {m[4], m[5], m[6]}, {m[8], m[9], m[10]}}};
    out.at = {m[12], m[13], m[14]};
    return true;
}

void put(uint32_t entity, float yaw, vec at)
{
    alignas(16) float m[16]{};
    const auto r = city_pose::about({0, 1, 0}, yaw);
    for (int i = 0; i < 3; ++i) {
        m[i * 4] = r.r[i].x, m[i * 4 + 1] = r.r[i].y, m[i * 4 + 2] = r.r[i].z;
    }
    m[12] = at.x, m[13] = at.y, m[14] = at.z, m[15] = 1;
    tcall<void>(0x0048C5C0, entity, static_cast<const float *>(m));
}

float yaw_of(vec direction) { return std::atan2(direction.x, direction.z); }
vec to_world(const place &p, vec v) { return v * p.axes + p.at; }

bool hit_between(vec from, vec to, vec &point, vec *normal_out = nullptr)
{
    const auto a = mem<uint32_t>(0x00960070), b = mem<uint32_t>(0x00960064);
    if (a == 0 || b == 0) {
        return false;
    }
    vec normal;
    uint32_t region = 0, entity = 0, box = 0;
    const bool hit = ccall<bool>(0x005C4DD0, &from, &to, a, b, &point, &normal, &region, &entity, &box, false);
    if (hit && normal_out != nullptr) {
        *normal_out = normal;
    }
    return hit;
}

bool ground_below(vec from, float depth, float &y)
{
    vec point;
    if (!hit_between(from, from - vec{0, depth, 0}, point)) {
        return false;
    }
    y = point.y;
    return true;
}

bool chase_camera_is_on();

// A scene of the story that needs the whole screen: it stops the world (0x16A) or has a camera of its own. The small
// pictures the story shows at the edge while the player goes on do neither, a finishing attack may run beside them.
bool scene_has_the_screen()
{
    const auto player = ccall<uint32_t>(0x007411C0);
    return player != 0 && (mem<bool>(player + 0xE1) || mem<bool>(player + 0xE2)) &&
           (mem<bool>(mem<uint32_t>(0x009682E0) + 0x16A) || !chase_camera_is_on());
}

bool in_play()
{
    const auto game = mem<uint32_t>(0x009682E0);
    if (game == 0 || !mem<bool>(game + 0x168) || controller() == 0) {
        return false;
    }
    for (const uint32_t flag : {0x16Cu, 0x16Du, 0x172u, 0x161u, 0x162u, 0x164u, 0x165u, 0x166u, 0x167u}) {
        if (mem<bool>(game + flag)) {
            return false;
        }
    }
    return !photo_is_active() && !travel_covered() && !scene_has_the_screen();
}

uint32_t chase_camera() { return mem<uint32_t>(0x00959A70); }

bool chase_camera_is_on()
{
    const auto camera = chase_camera();
    return camera != 0 && mem<uint32_t>(camera + 0x14) != 0 && tcall<uint32_t>(0x00514A50, mem<uint32_t>(0x009682E0), 0) == camera;
}

uint32_t damage_of(uint32_t actor)
{
    return actor != 0 && (vcall<int>(actor, 0x114) & 0xFF) != 0 ? vcall<uint32_t>(actor, 0x118) : 0;
}

float health_of(uint32_t damage) { return damage != 0 ? mem<float>(damage + 0x1FC) : 0; }

uint32_t combat_of(uint32_t actor)
{
    const auto core = actor != 0 ? vcall<uint32_t>(actor, 0x48) : 0;
    return core != 0 ? tcall<uint32_t>(0x006A3390, core, mem<uint32_t>(0x009583F8), 0) : 0;
}

void hurt(uint32_t actor, float amount, vec direction, bool react)
{
    const auto damage = damage_of(actor);
    if (damage == 0) {
        return;
    }
    using damage_t = int(__fastcall *)(uint32_t, uint32_t, uint32_t, float, uint32_t, const void *, const vec *, uint32_t, const vec *, const vec *,
                                       const vec *, uint32_t, const void *, uint32_t, uint32_t);
    const vec none{}, along = direction, against = direction * -1;
    const auto *no_name = reinterpret_cast<const void *>(0x0096BB58);
    mem<uint32_t>(actor + 8) &= ~0x4000u;
    reinterpret_cast<damage_t>(0x004FDBD0)(damage, 0, hero(), amount, 1, no_name, &none, 0, &against, &none, &along, 0, no_name, 0x11, react ? 0 : 1);
}

template <typename Function>
void for_all_fighters(Function function)
{
    const auto list = mem<uint32_t>(0x0095A660);
    if (list == 0) {
        return;
    }
    for (auto p = mem<uint32_t>(list + 4); p != 0 && p < mem<uint32_t>(list + 8); p += 4) {
        const auto damage = mem<uint32_t>(p);
        const auto owner = damage != 0 ? mem<uint32_t>(damage + 4) : 0;
        if (owner != 0 && combat_of(owner) != 0) {
            function(owner, damage);
        }
    }
}

// Sounds of the game by the hash of their name, over the loudspeakers without a place: the camera is always close
void play(uint32_t name, float volume, float pitch = 1)
{
    if (name != 0 && g_cfg.volume > 0) {
        uint32_t id = 0;
        ccall<void>(0x0060B960, &id, name, volume * g_cfg.volume, pitch);
        if (g_cfg.log >= 2) {
            log_line("plays %08X: %s", name, id != 0 ? "yes" : "no");
        }
    }
}

uint32_t g_seed = 1;
float random01()
{
    g_seed = g_seed * 1664525u + 1013904223u;
    return static_cast<float>(g_seed >> 8) / 16777216.0f;
}

// ---------------------------------------------------------------------------------------------
// Tables

struct quat {
    float x = 0, y = 0, z = 0, w = 1;
};

quat unit(quat q)
{
    const float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return l > 1e-6f ? quat{q.x / l, q.y / l, q.z / l, q.w / l} : quat{};
}

quat mix(quat a, quat b, float t)
{
    const float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    float u = 1 - t, v = t;
    if (const float c = std::abs(d); c < 0.999f) {
        const float angle = std::acos(c), s = std::sin(angle);
        u = std::sin(u * angle) / s;
        v = std::sin(v * angle) / s;
    }
    v = d < 0 ? -v : v;
    return unit({a.x * u + b.x * v, a.y * u + b.y * v, a.z * u + b.z * v, a.w * u + b.w * v});
}

rotation to_rotation(quat q)
{
    const float x = q.x, y = q.y, z = q.z, w = q.w;
    return {{{1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)},
             {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)},
             {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)}}};
}

quat to_quat(const rotation &m)
{
    const float r[3][3]{{m.r[0].x, m.r[0].y, m.r[0].z}, {m.r[1].x, m.r[1].y, m.r[1].z}, {m.r[2].x, m.r[2].y, m.r[2].z}};
    const float trace = r[0][0] + r[1][1] + r[2][2];
    if (trace > 0) {
        const float s = std::sqrt(trace + 1) * 2;
        return unit({(r[1][2] - r[2][1]) / s, (r[2][0] - r[0][2]) / s, (r[0][1] - r[1][0]) / s, s / 4});
    }
    const int i = r[0][0] > r[1][1] && r[0][0] > r[2][2] ? 0 : r[1][1] > r[2][2] ? 1 : 2;
    const int j = (i + 1) % 3, k = (i + 2) % 3;
    const float s = std::sqrt(std::max(1 + r[i][i] - r[j][j] - r[k][k], 1e-6f)) * 2;
    float v[3];
    v[i] = s / 4;
    v[j] = (r[i][j] + r[j][i]) / s;
    v[k] = (r[i][k] + r[k][i]) / s;
    return unit({v[0], v[1], v[2], (r[j][k] - r[k][j]) / s});
}

constexpr who_t BOTH[]{HERO, FOE};
constexpr int FOE_BONES = FOE_TABLE_BONES;
constexpr int MOST_BONES = 96;
constexpr int MOST_MOVES = 16;
constexpr const set_t *ALL_SETS[]{&SPIDER_SET, &PETER_SET, &VENOM_SET, &CARNAGE_SET};

const table &part_of(const move_t &m, who_t who) { return who == HERO ? m.hero : m.foe; }
const float (&fix_of(const move_t &m, who_t who))[2] { return who == HERO ? m.fix_hero : m.fix_foe; }

float length_of(const move_t &m) { return m.release; }

vec way_in_table(const move_t &m, who_t who, float t)
{
    const float f = std::clamp(t * RATE, 0.0f, static_cast<float>(m.steps - 1));
    const int i = std::min(static_cast<int>(f), m.steps - 2);
    const float *p = part_of(m, who).way + i * 3;
    return city_pose::mix(vec{p[0], p[1], p[2]}, vec{p[3], p[4], p[5]}, f - static_cast<float>(i));
}

// In a narrow place the enemy does not fly as far
float g_squeeze = 1;

vec way_at(const move_t &m, who_t who, float t)
{
    vec at = way_in_table(m, who, t);
    if (who == FOE && t > m.contact && g_squeeze < 1) {
        const float z = way_in_table(m, who, m.contact).z;
        at.z = z + (at.z - z) * g_squeeze;
    }
    return at;
}

quat turn_at(const move_t &m, who_t who, float t, int bone)
{
    const auto &part = part_of(m, who);
    const float f = std::clamp(t * RATE, 0.0f, static_cast<float>(m.steps - 1));
    const int i = std::min(static_cast<int>(f), m.steps - 2);
    const auto read = [&](int step) {
        const int16_t *q = part.turn + (step * part.bones + bone) * 4;
        return quat{static_cast<float>(q[0]), static_cast<float>(q[1]), static_cast<float>(q[2]), static_cast<float>(q[3])};
    };
    return mix(unit(read(i)), unit(read(i + 1)), f - static_cast<float>(i));
}

// The build of an enemy: 0 = as in the table, 1 = without the second bone of the head, -1 = another one. The game appends
// up to three bones of its own at the end, so the lengths of the arms and legs decide
// Silver Sable, 73 bones: not made for the tables. She keeps the pose of the game and is only held in her place
constexpr int OWN_POSE = 3, SABLE_BONES = 73;
// The hero as Peter Parker: one more bone than his table, city_pose::NECK_ROOT, which goes with the chest
constexpr int PETER_BUILD = 4, NOT_IN_TABLE = -1;

int build_of(uint32_t actor)
{
    const int count = mem<uint16_t>(actor + 0xE4);
    const auto *m = mem<const city_pose::matrix *>(actor + 0xE0);
    if (m == nullptr || (count != SABLE_BONES && (count < FOE_BONES - 2 || count > FOE_BONES + 3))) {
        return -1;
    }
    const auto between = [m](int a, int b, float low, float high) {
        const float l = length(city_pose::position(m[a]) - city_pose::position(m[b]));
        return l > low && l < high;
    };
    if (count == SABLE_BONES) {
        return between(14, 15, 0.2f, 0.34f) && between(15, 16, 0.25f, 0.42f) && between(36, 37, 0.2f, 0.34f) && between(37, 38, 0.25f, 0.42f) && between(58, 59, 0.38f, 0.62f) &&
                       between(59, 60, 0.38f, 0.62f) && between(62, 63, 0.38f, 0.62f)
                   ? OWN_POSE
                   : -1;
    }
    for (const int s : {2, 1, 0}) {
        if (count >= FOE_BONES - s && between(10 - s, 11 - s, 0.2f, 0.34f) && between(11 - s, 12 - s, 0.2f, 0.36f) && between(26 - s, 27 - s, 0.2f, 0.34f) &&
            between(27 - s, 28 - s, 0.2f, 0.36f) && between(41 - s, 42 - s, 0.38f, 0.62f) && between(42 - s, 43 - s, 0.38f, 0.62f) &&
            between(45 - s, 46 - s, 0.38f, 0.62f)) {
            return s;
        }
    }
    return -1;
}

int table_bone(int shift, int bone)
{
    if (shift == PETER_BUILD) {
        return bone < city_pose::NECK_ROOT ? bone : bone == city_pose::NECK_ROOT ? NOT_IN_TABLE : bone - 1;
    }
    return bone >= 9 - shift ? bone + shift : bone;
}
int figure_bone(int shift, int bone)
{
    if (shift == PETER_BUILD) {
        return bone < city_pose::NECK_ROOT ? bone : bone + 1;
    }
    if (shift != OWN_POSE) {
        return bone > 8 ? bone - shift : bone;
    }
    if (bone < 10) {
        return bone < 4 ? bone : 4;  // spine and neck, her head is not known
    }
    return bone < 26 ? std::min(bone, 12) + 4 : bone < 41 ? std::min(bone, 28) + 10 : bone < 45 ? std::min(bone, 43) + 17 : std::min(bone, 47) + 17;
}

// ---------------------------------------------------------------------------------------------
// The running one

struct body {
    uint32_t handle = 0;
    float yaw = 0;            // where the figure looks
    float yaw_from = 0;
    float yaw_to = 0;
    vec at;                   // of the figure
    vec correction;           // real place - place in the table, along the stage
    float ground = 0;
    float stand = 0.9f;       // origin of the figure above the ground
    int shift = 0;            // of the bones, see build_of
    float fit = 1;            // legs compared with the table
    vec anchor;               // of the lines he hangs on
    float weight = 0;         // of the pose over the one of the game
    bool dead = false;
    float time = 0;           // in the table
    float age = 0;            // seconds since the end
    const move_t *move = nullptr;
    float stage_yaw = 0;
    std::array<vec, MOST_BONES> bone_at{};           // in the world, by the bones of the figure
    std::array<rotation, MOST_BONES> bone_axes{};
    float health = 0;
};

struct dust_t {
    vec at, speed;
    float size = 0, age = 0, life = 0;
};

struct burst_t {
    vec at;
    float age = 0, strength = 1;
};

struct {
    bool on = false;
    const move_t *move = nullptr;
    vec origin;               // of the stage, height of the ground
    float yaw = 0;
    float time = 0;           // in the table
    float real = 0;           // since the start
    float freeze = 0;
    float slow_left = 0;
    float speed = 1;
    bool hit = false;
    bool tied = false;
    float damage = 0;
    void (*paid)() = nullptr;
    body who[2];
    float side = 1;
    float camera_part = 1;    // of the distance
    float camera_lift = 0;    // metres higher, to look over somebody or a bench
    bool camera = false;
    bool hud_off = false;     // by this file
    bool hero_was_safe = false;
    float world_speed = -1;   // what was set, -1 = nothing
    bool landed_news = false;
    finisher::outcome news = finisher::outcome::over;
    float burst = 9;          // seconds since the last hit
    float knock = 1;          // strength of it
    vec anchor;               // wall or post
    payer who_pays = payer::test;
} g;

std::vector<body> g_left;     // beaten ones and heroes on the way back to the pose of the game
std::vector<dust_t> g_dust;
std::vector<burst_t> g_bursts;

struct scratch_t {
    vec from, to;
    float width = 0, age = 0, life = 1;
};
std::vector<scratch_t> g_scratches;
const move_t *g_last_move = nullptr;

struct {
    bool active = false;
    uint32_t camera = 0;
    float matrix[16]{};       // of the game
    float weight = 0;
    vec eye, to;              // last picture
    float turn = 0;           // from the camera of the game to the own one
    bool fresh = true;
    bool asked = false, guest = false;  // show_from: asked for in this step, and it was the last one who had the camera
    float seconds = 0.55f;
    vec from_hero, to_hero;             // of the guest, relative to the hero
} g_view;

vec stage_to_world(vec v)
{
    return v * city_pose::about({0, 1, 0}, g.yaw) + g.origin;
}

vec place_of_point(const point_t &p)
{
    if (p.who == STAGE) {
        return stage_to_world(p.at);
    }
    if (p.who == ANCHOR) {
        return g.anchor + p.at * city_pose::about({0, 1, 0}, g.yaw);
    }
    const auto &b = g.who[p.who];
    const auto i = static_cast<size_t>(std::clamp(figure_bone(b.shift, p.bone), 0, MOST_BONES - 1));
    return b.bone_at[i] + p.at * b.bone_axes[i];
}

// Writes the pose over the finished matrices of a figure
void pose(who_t who, body &b, uint32_t actor)
{
    const int count = mem<uint16_t>(actor + 0xE4);
    auto *m = mem<city_pose::matrix *>(actor + 0xE0);
    if (b.shift == OWN_POSE) {
        const place here{city_pose::about({0, 1, 0}, b.yaw), b.at};
        for (int i = 0; m != nullptr && i < std::min(count, MOST_BONES); ++i) {
            b.bone_at[static_cast<size_t>(i)] = to_world(here, city_pose::position(m[i]));
            b.bone_axes[static_cast<size_t>(i)] = city_pose::axes(m[i]) * here.axes;
        }
        return;
    }
    const auto &part = part_of(*b.move, who);
    if (m == nullptr || b.weight <= 0 || count < part.bones - (b.shift == PETER_BUILD ? -1 : b.shift) || count > MOST_BONES) {
        return;
    }
    rotation old_axes[MOST_BONES], axes[MOST_BONES];
    vec old_at[MOST_BONES], at[MOST_BONES];
    for (int i = 0; i < count; ++i) {
        old_axes[i] = city_pose::axes(m[i]);
        old_at[i] = city_pose::position(m[i]);
    }
    const auto to_figure = city_pose::about({0, 1, 0}, b.stage_yaw - b.yaw);
    const float w = smooth(b.weight);
    for (int i = 0; i < count; ++i) {
        const int own = table_bone(b.shift, i);
        if (own == NOT_IN_TABLE) {
            constexpr int CHEST = city_pose::PETER.spine[2];
            const auto back = city_pose::inverse(old_axes[CHEST]);
            axes[i] = old_axes[i] * back * axes[CHEST];
            at[i] = (old_at[i] - old_at[CHEST]) * back * axes[CHEST] + at[CHEST];
            continue;
        }
        if (own >= part.bones) {  // things a figure has on top of it: go on with the hip
            const auto back = city_pose::inverse(old_axes[0]);
            axes[i] = old_axes[i] * back * axes[0];
            at[i] = (old_at[i] - old_at[0]) * back * axes[0] + at[0];
            continue;
        }
        const int up = part.parent[own] < 0 ? -1 : figure_bone(b.shift, part.parent[own]);
        auto turn = turn_at(*b.move, who, b.time, own);
        if (up < 0) {
            turn = to_quat(to_rotation(turn) * to_figure);
            const auto old = to_quat(old_axes[i]);
            axes[i] = to_rotation(w < 1 ? mix(old, turn, w) : turn);
            const vec place{0, way_at(*b.move, who, b.time).y * b.fit - b.stand, 0};
            at[i] = city_pose::mix(old_at[i], place, w);
            continue;
        }
        const auto back = city_pose::inverse(old_axes[up]);
        if (w < 1) {
            turn = mix(to_quat(old_axes[i] * back), turn, w);
        }
        axes[i] = to_rotation(turn) * axes[up];
        at[i] = (old_at[i] - old_at[up]) * back * axes[up] + at[up];
    }
    for (int i = 0; i < count; ++i) {
        for (int k = 0; k < 3; ++k) {
            m[i][k * 4] = axes[i].r[k].x, m[i][k * 4 + 1] = axes[i].r[k].y, m[i][k * 4 + 2] = axes[i].r[k].z;
        }
        m[i][12] = at[i].x, m[i][13] = at[i].y, m[i][14] = at[i].z;
    }
    const place here{city_pose::about({0, 1, 0}, b.yaw), b.at};
    for (int i = 0; i < count; ++i) {
        b.bone_at[static_cast<size_t>(i)] = to_world(here, at[i]);
        b.bone_axes[static_cast<size_t>(i)] = axes[i] * here.axes;
    }
}

uint32_t g_original_pose = 0;

void __fastcall pose_ready(uint32_t actor)
{
    if (g.on || !g_left.empty()) {
        const auto handle = handle_of(actor);
        if (g.on && handle == g.who[HERO].handle) {
            pose(HERO, g.who[HERO], actor);
        } else if (g.on && handle == g.who[FOE].handle) {
            pose(FOE, g.who[FOE], actor);
        } else {
            for (auto &b : g_left) {
                if (b.handle == handle) {
                    pose(actor == hero() ? HERO : FOE, b, actor);
                }
            }
        }
    }
    tcall<void>(g_original_pose, actor);
}

// Puts both figures where the table wants them
void place_bodies(float dt)
{
    for (const auto who : BOTH) {
        auto &b = g.who[who];
        const auto actor = find(b.handle);
        if (actor == 0) {
            continue;
        }
        const auto &fix = fix_of(*g.move, who);
        const float left = 1 - city_pose::ramp(fix[0], fix[1], g.time);
        vec at = stage_to_world(way_at(*g.move, who, g.time));
        at.x += b.correction.x * left;
        at.z += b.correction.z * left;
        float ground = b.ground;
        if (ground_below({at.x, b.ground + 1.2f, at.z}, 3, ground)) {
            b.ground += (ground - b.ground) * std::min(1.0f, dt * 14);
        }
        at.y = b.ground + b.stand;
        b.yaw = b.yaw_from + std::remainder(b.yaw_to - b.yaw_from, 2 * PI) * city_pose::ramp(0, 0.14f, g.time);
        b.time = g.time;
        b.at = at;
        put(actor, b.yaw, at);
    }
}

void set_world_speed(float speed)
{
    auto &now = mem<float>(world() + 0x158);
    if (!g_cfg.slow || (g.world_speed < 0 && std::abs(now - 1) > 0.001f) || (g.world_speed >= 0 && std::abs(now - g.world_speed) > 0.001f)) {
        g.world_speed = -1;  // somebody else has it
        return;
    }
    if (speed >= 0.999f) {
        now = 1;
        g.world_speed = -1;
    } else {
        now = g.world_speed = speed;
    }
}

void keep_safe(bool on)
{
    const auto actor = hero();
    if (actor == 0) {
        return;
    }
    if (const auto combat = combat_of(actor); combat != 0) {
        mem<uint8_t>(combat + 0x81) = on ? 1 : 0;
    }
    if (g.hero_was_safe) {
        return;
    }
    auto &flags = mem<uint32_t>(actor + 8);
    flags = on ? flags | 0x4000u : flags & ~0x4000u;
}

// One shot of any gun, called at five places. Who is held in a finishing attack does not go on shooting: his weapon would
// point anywhere, as his animation runs on underneath
constexpr uint32_t SHOT = 0x005007B0, SHOT_CALLS[] = {0x0050119F, 0x005011E3, 0x0050122C, 0x005012C1, 0x0050132F};

void __fastcall shot(uint32_t gun, int, uint32_t owner, uint32_t move)
{
    if (g.on && mem<uint32_t>(gun + 0x104) == g.who[FOE].handle) {
        log_line("no shot of %08X, he is held", g.who[FOE].handle);
        return;
    }
    if (g_cfg.log >= 2) {
        log_line("shot of %08X", mem<uint32_t>(gun + 0x104));
    }
    tcall<void>(SHOT, gun, owner, move);
}

// Without health they only lie for some seconds and get up again. Beaten for good, also for scripts, is who is subdued as
// well, as by webs. The game shows him wrapped up as soon as that is more than a trace
void tie_up()
{
    constexpr float TRACE = 0.01f;
    const bool beaten_only = g_cfg.test_ending.empty() ? g.move->finish == ending::beaten : g_cfg.test_ending == "beaten";
    const auto damage = damage_of(find(g.who[FOE].handle));
    if (g.hit && !g.tied && damage != 0 && !(health_of(damage) > 0)) {
        tcall<void>(0x004C8AF0, damage, hero(), beaten_only ? TRACE : 100000.0f);
    }
    g.tied = true;
}

void end(finisher::outcome how, const char *why)
{
    if (!g.on) {
        return;
    }
    tie_up();
    log_line("%s ends after %.2f s: %s", g.move->name, num(g.real), why);
    g.on = false;
    if (g.hud_off) {
        mem<bool>(0x0095C879) = false;
    }
    g.news = how;
    keep_safe(false);
    if (world() != 0) {
        set_world_speed(1);
    }
    for (const auto who : BOTH) {
        auto b = g.who[who];
        const auto actor = find(b.handle);
        if (actor != 0) {
            b.age = 0;
            b.dead = who == FOE && b.shift != OWN_POSE && !(health_of(damage_of(actor)) > 0);
            g_left.push_back(b);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Start

struct plan {
    vec hero_at, foe_at;
    float hero_ground = 0, foe_ground = 0;
    float yaw = 0, distance = 0, squeeze = 1;
    vec anchor;
    vec origin;             // of the stage, if there is a wall
    bool at_wall = false;
};

const set_t &moves_of_hero()
{
    constexpr uint32_t SPIDEY_COMBAT = 0x0087D700, VENOM_COMBAT = 0x0087BD00;
    static constexpr set_t NONE{nullptr, 0};
    const auto combat = combat_of(hero());
    const auto kind = combat != 0 ? mem<uint32_t>(combat) : 0;
    if (kind == VENOM_COMBAT) {
        return carnage::is_active() ? CARNAGE_SET : VENOM_SET;
    }
    if (kind != SPIDEY_COMBAT) {
        return NONE;
    }
    for (int i = 0; !g_cfg.test_move.empty() && i < PETER_SET.count; ++i) {  // to see his in a fight with the suit
        if (_stricmp(g_cfg.test_move.c_str(), PETER_SET.moves[i].name) == 0) {
            return PETER_SET;
        }
    }
    const auto *name = mem<const char *>(world() + 0x3E8);
    return name != nullptr && _strnicmp(name, "peter", 5) == 0 && PETER_SET.count > 0 ? PETER_SET : SPIDER_SET;
}

// He goes on fighting after it
bool survives(uint32_t foe, float damage) { return health_of(damage_of(foe)) > damage || build_of(foe) == OWN_POSE; }

const char *why_not(uint32_t foe, plan &p)
{
    place h, f;
    const auto keys = controller();
    const int kind = keys != 0 ? mem<int>(keys + 0x420) : 0;  // 1 Spider-Man, 2 Venom and Carnage, 3 Peter
    if (!g_cfg.enabled || g.on || !in_play() || keys == 0 || kind < 1 || kind > 3 || moves_of_hero().count == 0) {
        return "not now";
    }
    if (const auto damage = damage_of(hero()); damage != 0 && !(health_of(damage) > 0)) {
        return "the hero is beaten";
    }
    if (!mem<bool>(keys + 0x3DC)) {
        return "controls are locked";
    }
    if (mem<uint16_t>(hero() + 0xE4) > MOST_BONES || !place_of(hero(), h) || !place_of(foe, f)) {
        return "figure";
    }
    if (!(health_of(damage_of(foe)) > 0) || combat_of(foe) == 0 || build_of(foe) < 0) {
        return "no such enemy";
    }
    p.hero_at = h.at, p.foe_at = f.at;
    const vec d{f.at.x - h.at.x, 0, f.at.z - h.at.z};
    p.distance = length(d);
    p.yaw = p.distance > 0.1f ? yaw_of(d) : yaw_of(h.axes.r[2]);
    if (p.distance > REACH || std::abs(f.at.y - h.at.y) > 0.9f) {
        return "too far away";
    }
    if (h.axes.r[1].y < 0.8f || !ground_below(h.at, 1.25f, p.hero_ground) || !ground_below(f.at, 1.5f, p.foe_ground)) {
        return "not on the ground";
    }
    return nullptr;
}

// Is there room for it? The stage begins at the hero, or for a leap over him at the enemy
vec origin_of(const move_t &m, const plan &p)
{
    if (p.at_wall) {
        return p.origin;
    }
    const vec along{std::sin(p.yaw), 0, std::cos(p.yaw)};
    const bool at_hero = m.fix_hero[1] < m.fix_foe[1];
    vec o = at_hero ? p.hero_at : p.foe_at - along * FOE_START;
    o.y = at_hero ? p.hero_ground : p.foe_ground;
    return o;
}

const char *g_refused = "";
float g_refused_at[2]{};

bool refuse(const char *why, float a, float b)
{
    g_refused = why;
    g_refused_at[0] = a;
    g_refused_at[1] = b;
    return false;
}

bool has_room(const move_t &m, const plan &p, float squeeze)
{
    const float contact = way_in_table(m, FOE, m.contact).z;
    const float free_way = contact + (m.free_way - contact) * squeeze;
    const vec along{std::sin(p.yaw), 0, std::cos(p.yaw)}, across{along.z, 0, -along.x};
    const vec o = origin_of(m, p);
    vec point;
    if (m.compact) {
        const vec up{0, 1.3f, 0}, low{0, 0.7f, 0}, hero_at{p.hero_at.x, p.hero_ground, p.hero_at.z}, foe_at{p.foe_at.x, p.foe_ground, p.foe_at.z};
        if (hit_between(hero_at + up, foe_at + up, point) || hit_between(hero_at + low, foe_at + low, point)) {
            return refuse("something between them", 0, 0);
        }
        return std::abs(p.hero_ground - p.foe_ground) < 0.6f || refuse("ground not even", 0, p.foe_ground - p.hero_ground);
    }
    // Benches and kerbs on the way do no harm, only where he lands it has to be even
    constexpr float LOW = 0.75f;
    for (const float side : {-0.35f, 0.35f}) {
        for (const float y : {LOW, 1.5f}) {
            const vec from = p.hero_at + across * side + vec{0, p.hero_ground + y - p.hero_at.y, 0};
            const vec to = o + along * free_way + across * side + vec{0, y, 0};
            if (hit_between(from, to, point)) {
                return refuse("something in the way", y, side);
            }
        }
    }
    for (const float z : {1.0f, FOE_START, free_way * 0.6f, free_way - 0.8f}) {
        const vec at = o + along * z;
        float y = 0;
        if (!ground_below(at + vec{0, 1, 0}, 1.8f, y)) {
            return refuse("no ground", z, 0);
        }
        if (std::abs(y - o.y) > (z > free_way - 1 ? 0.3f : 0.65f)) {
            return refuse("ground not even", z, y - o.y);
        }
        if (hit_between(at + vec{0, LOW, 0}, at + vec{0, m.height, 0}, point)) {
            return refuse("something above", z, point.y - o.y);
        }
    }
    for (const float side : {-m.width, m.width}) {
        const vec middle = o + along * FOE_START, at = middle + across * side;
        float y = 0;
        if (m.width > 0 && (hit_between(middle + vec{0, 0.6f, 0}, at + vec{0, 0.6f, 0}, point) || hit_between(middle + vec{0, 1.8f, 0}, at + vec{0, 1.8f, 0}, point) ||
                            !ground_below(at + vec{0, 1, 0}, 1.8f, y) || std::abs(y - o.y) > 0.45f)) {
            return refuse("too narrow", 0, 0);
        }
    }
    if (m.around > 0) {
        constexpr int SIDES = 12;
        const vec hero_way = way_in_table(m, HERO, 0), middle = o + along * hero_way.z + across * hero_way.x;
        for (const float part : {0.0f, 0.5f, 1.0f}) {
            const vec from = middle + vec{0, 1.5f + std::max(m.height - 0.8f - 1.5f, 0.0f) * part, 0};
            const auto corner = [&](int i) {
                const float angle = static_cast<float>(i % SIDES) * 2 * PI / SIDES;
                return from + vec{std::sin(angle), 0, std::cos(angle)} * m.around;
            };
            for (int i = 0; i < SIDES; ++i) {
                if (hit_between(from, corner(i), point) || hit_between(corner(i), corner(i + 1), point)) {
                    return refuse("too narrow", 0, 0);
                }
            }
        }
    }
    return true;
}

// The place as it is, then with a shorter flight, then turned
bool find_room(const move_t &m, plan &p)
{
    if (p.at_wall) {
        p.squeeze = 1;
        return has_room(m, p, 1);
    }
    const float straight = p.yaw;
    for (const float turn : {0.0f, -0.5f, 0.5f, -1.0f, 1.0f}) {
        p.yaw = straight + turn * m.turn * PI / 180;
        for (p.squeeze = 1; p.squeeze >= m.squeeze; p.squeeze -= 0.2f) {
            if (has_room(m, p, p.squeeze)) {
                return true;
            }
        }
    }
    p.yaw = straight;
    p.squeeze = 1;
    return false;
}

// A wall or a post near the enemy that goes straight up to the height of the hook, with nothing in the way before it.
// The stage is turned so that it stands before it
bool find_anchor(const move_t &m, plan &p)
{
    constexpr float NEAREST = 0.9f, FARTHEST = 4.4f, MOST_TURN = 100 * PI / 180, STEP = 2.5f * PI / 180;
    const vec foe{p.foe_at.x, p.foe_ground, p.foe_at.z}, from = foe + vec{0, 1.5f, 0};
    const float yaw = p.yaw;
    float best = 1e9f;
    int met = 0, upright = 0;
    bool post = false;
    for (float turn = -MOST_TURN; turn <= MOST_TURN; turn += STEP) {
        float look = yaw + turn;
        vec along{std::sin(look), 0, std::cos(look)}, point, normal;
        if (!hit_between(from, from + along * FARTHEST, point, &normal) || std::abs(normal.y) > 0.15f) {
            continue;
        }
        ++met;
        float distance = city_pose::dot(point - from, along);
        const vec across{along.z, 0, -along.x};
        vec left, right;
        const bool wall = hit_between(from - across * 0.4f, from - across * 0.4f + along * (distance + 1), left) &&
                          hit_between(from + across * 0.4f, from + across * 0.4f + along * (distance + 1), right);
        if (wall) {
            look = yaw_of(normal * -1.0f);
            if (std::abs(std::remainder(look - yaw, 2 * PI)) > MOST_TURN) {
                continue;
            }
            along = {std::sin(look), 0, std::cos(look)};
            distance = city_pose::dot(point - from, along);
        }
        // A short way and a small turn are the best
        const float cost = distance + std::abs(std::remainder(look - yaw, 2 * PI)) * 1.2f;
        if (distance < NEAREST || cost >= best) {
            continue;
        }
        bool even = true;
        for (const float y : {0.4f, 2.6f, 3.6f, 4.5f, m.hook}) {
            const vec start = foe + vec{0, y, 0};
            vec there;
            even = even && hit_between(start, start + along * (distance + 0.3f), there) && std::abs(city_pose::dot(there - start, along) - distance) < 0.3f;
            for (const float side : {-0.4f, 0.4f}) {
                const vec beside = start + vec{along.z, 0, -along.x} * side;
                even = even && !hit_between(beside, beside + along * (distance - 0.3f), there);
            }
        }
        if (even) {
            ++upright;
            best = cost;
            post = !wall;
            p.yaw = look;
            p.origin = foe + along * (distance - WALL_Z);
            p.anchor = foe + along * (distance - 0.06f) + vec{0, m.hook, 0};
            p.at_wall = true;
        }
    }
    if (g_cfg.log > 1) {
        log_line("%s: %d looks meet something, %d high enough, %s, turn %.0f", m.name, met, upright, upright == 0 ? "none" : post ? "a post" : "a wall",
                 num(std::remainder(p.yaw - yaw, 2 * PI) * 180 / PI));
    }
    return upright > 0;
}

std::string g_reasons;  // why not, for the log

const move_t *choose(plan &chosen, bool survives)
{
    const auto &set = moves_of_hero();
    const int all = std::min(set.count, MOST_MOVES), bones = mem<uint16_t>(hero() + 0xE4);
    const plan p = chosen;
    plan found[MOST_MOVES];
    int fitting[MOST_MOVES], count = 0;
    g_reasons.clear();
    for (int i = 0; i < all; ++i) {
        const auto &m = set.moves[i];
        const bool wanted = g_cfg.test_move.empty() || _stricmp(g_cfg.test_move.c_str(), m.name) == 0;
        found[i] = p;
        g_refused = "not for him";
        if (wanted && bones >= m.hero.bones && (m.whom & (survives ? HEAVY : NORMAL)) != 0 && (m.needs == need::nothing || find_anchor(m, found[i])) &&
            find_room(m, found[i])) {
            fitting[count++] = i;
        } else if (wanted) {
            char text[96];
            std::snprintf(text, sizeof text, " %s: %s %.1f %.1f;", m.name, g_refused, num(g_refused_at[0]), num(g_refused_at[1]));
            g_reasons += text;
        }
    }
    // Those for a narrow place only if there is no other
    if (std::any_of(fitting, fitting + count, [&](int i) { return !set.moves[i].compact; })) {
        count = static_cast<int>(std::remove_if(fitting, fitting + count, [&](int i) { return set.moves[i].compact && g_cfg.test_move.empty(); }) - fitting);
    }
    if (count > 1) {  // never the same twice in a row
        count = static_cast<int>(std::remove_if(fitting, fitting + count, [&](int i) { return &set.moves[i] == g_last_move; }) - fitting);
    }
    if (count == 0) {
        return nullptr;
    }
    const int i = fitting[std::min(static_cast<int>(random01() * static_cast<float>(count)), count - 1)];
    chosen = found[i];
    return &set.moves[i];
}

vec camera_target(float t);

vec camera_eye(float t)
{
    if (g_cfg.test_view == 1) {  // from the side, for pictures
        const float z = city_pose::mix(way_at(*g.move, HERO, t), way_at(*g.move, FOE, t), 0.5f).z;
        return stage_to_world({g.side * 4.6f, 1.2f, z});
    }
    const float part = smooth(t / length_of(*g.move));
    vec e = city_pose::mix(g.move->eye[0], g.move->eye[1], part);
    e.x *= g.camera_part;
    // Far enough away that both stay in the picture, and in the middle between them then
    const vec h = way_at(*g.move, HERO, t), f = way_at(*g.move, FOE, t);
    const float apart = std::abs(h.z - f.z), least = apart * 0.5f + 1.3f;
    e.x = std::max(e.x, least);
    e.z += ((h.z + f.z) * 0.5f - e.z) * smooth((apart - 2.5f) / 2.5f) * 0.6f;
    e.x *= g.side;
    e.y += g.camera_lift;
    return stage_to_world(e);
}

vec camera_target(float t)
{
    const vec h = way_at(*g.move, HERO, t), f = way_at(*g.move, FOE, t);
    return stage_to_world(city_pose::mix(h, f, g.move->look_at_foe) + vec{0, 0.12f, 0});
}

// The side of the player first, then the other one, then from higher up or closer. None: the camera of the game stays
bool find_camera()
{
    if (!g_cfg.camera || !chase_camera_is_on()) {
        return false;
    }
    place c;
    place_of(chase_camera(), c);
    const vec across = vec{1, 0, 0} * city_pose::about({0, 1, 0}, g.yaw);
    std::vector<vec> others;
    for_all_fighters([&](uint32_t actor, uint32_t) {
        if (place o; actor != hero() && handle_of(actor) != g.who[FOE].handle && place_of(actor, o)) {
            others.push_back(o.at);
        }
    });
    for (const auto &b : g_left) {
        others.push_back(b.at);
    }
    const float near_side = dot(c.at - g.origin, across) < 0 ? -1.0f : 1.0f;
    float best = 1000, best_side = 1, best_part = 1, best_lift = 0;
    struct view_t {
        float part, lift, cost;
    };
    for (const auto &[part, lift, cost] : {view_t{1, 0, 0}, view_t{1, 0.9f, 0.4f}, view_t{1, 1.7f, 0.8f}, view_t{0.75f, 0, 0.6f}, view_t{0.75f, 0.9f, 0.9f}}) {
        for (const float side : {near_side, -near_side}) {
            g.camera_lift = lift;
            g.side = side;
            g.camera_part = part;
            float score = cost + (side * near_side < 0 ? 0.5f : 0);
            for (int i = 0; i <= 6; ++i) {
                const float t = length_of(*g.move) * static_cast<float>(i) / 6;
                const vec eye = camera_eye(t), to = camera_target(t), d = to - eye;
                vec point;
                if (hit_between(to, eye - unit(d) * 0.4f, point)) {
                    score += 1000;
                }
                for (const auto who : BOTH) {  // a lamp post or a tree in front of one of them
                    const vec at = stage_to_world(way_at(*g.move, who, t));
                    score += hit_between(at, eye, point) ? 1.2f : hit_between(at - vec{0, 0.45f, 0}, eye, point) ? 0.5f : 0;
                }
                for (const vec &o : others) {  // somebody stands or lies in the picture
                    const float along = std::clamp(dot(o - eye, d) / dot(d, d), 0.0f, 0.8f);
                    score += 2.2f * std::max(0.0f, 1 - length(o - eye - d * along) / 1.3f) * (1 - along);
                }
            }
            if (score < best) {
                best = score, best_side = side, best_part = part, best_lift = lift;
            }
        }
    }
    g.side = best_side;
    g.camera_part = best_part;
    g.camera_lift = best_lift;
    return best < 1000;
}

float leg_length(uint32_t actor, int thigh)
{
    const auto *m = mem<city_pose::matrix *>(actor + 0xE0);
    const auto between = [m](int a, int b) { return length(city_pose::position(m[a]) - city_pose::position(m[b])); };
    return between(thigh, thigh + 1) + between(thigh + 1, thigh + 2);
}

bool begin(uint32_t foe, float damage, void (*paid)(), payer who_pays)
{
    plan p;
    if (const char *why = why_not(foe, p); why != nullptr) {
        log_line("not possible: %s", why);
        return false;
    }
    const move_t *chosen = choose(p, survives(foe, damage));
    if (chosen == nullptr) {
        log_line("none that fits, distance %.1f:%s", num(p.distance), g_reasons.c_str());
        return false;
    }
    g = {};
    g.on = true;
    g.move = g_last_move = chosen;
    g.who_pays = who_pays;
    g.anchor = p.anchor;
    g.damage = damage;
    g.paid = paid;
    g.news = finisher::outcome::going_on;
    g.yaw = p.yaw;
    g_squeeze = p.squeeze;
    g.origin = origin_of(*g.move, p);
    g.hero_was_safe = (mem<uint32_t>(hero() + 8) & 0x4000u) != 0;
    const uint32_t actors[]{hero(), foe};
    for (const auto who : BOTH) {
        auto &b = g.who[who];
        place at;
        place_of(actors[who], at);
        b.handle = handle_of(actors[who]);
        b.move = g.move;
        b.anchor = p.anchor;
        b.stage_yaw = g.yaw;
        b.yaw_from = yaw_of(at.axes.r[2]);
        b.yaw_to = who == HERO ? g.yaw : g.yaw + PI;
        b.ground = who == HERO ? p.hero_ground : p.foe_ground;
        b.stand = std::clamp(at.at.y - b.ground, 0.5f, 1.4f);
        b.correction = at.at - stage_to_world(way_at(*g.move, who, 0));
        b.health = health_of(damage_of(actors[who]));
        g_left.erase(std::remove_if(g_left.begin(), g_left.end(), [&](const body &o) { return o.handle == b.handle; }), g_left.end());
    }
    constexpr float LEGS = 0.95f;  // of the table
    g.who[HERO].shift = city_pose::is_peter(mem<const city_pose::matrix *>(hero() + 0xE0), mem<uint16_t>(hero() + 0xE4)) ? PETER_BUILD : 0;
    g.who[FOE].shift = build_of(foe);
    const int thigh = figure_bone(g.who[FOE].shift, 41);
    g.who[FOE].fit = std::clamp(leg_length(foe, thigh) / LEGS, 0.8f, 1.3f);
    g.camera = find_camera();
    if (const auto combat = combat_of(hero()); combat != 0) {
        vcall<void>(combat, 0xBC);  // the chosen next attack
    }
    log_line("%s begins: distance %.2f, stands %.2f and %.2f, legs %.2f, bones %d, health %.0f, camera %s %.0f x%.2f +%.1f", g.move->name, num(p.distance),
             num(g.who[HERO].stand), num(g.who[FOE].stand), num(g.who[FOE].fit), mem<uint16_t>(foe + 0xE4), num(g.who[FOE].health),
             g.camera ? "own" : "of the game", num(g.side), num(g.camera_part), num(g.camera_lift));
    return true;
}

// ---------------------------------------------------------------------------------------------
// Course

void add_dust(vec at, int count, float speed, float size)
{
    for (int i = 0; i < count; ++i) {
        const float a = (static_cast<float>(i) + random01() * 0.7f) / static_cast<float>(count) * 2 * PI;
        const float s = speed * (0.6f + random01() * 0.7f);
        g_dust.push_back({at + vec{std::sin(a) * 0.5f, 0.08f, std::cos(a) * 0.5f}, {std::sin(a) * s, 0.3f + random01() * 1.1f, std::cos(a) * s},
                          size * (0.6f + random01() * 0.7f), 0, 0.45f + random01() * 0.35f});
    }
}

// The living ones close to the place step back
void stagger_others(vec at)
{
    const auto list = mem<uint32_t>(0x0095A660);
    if (list == 0) {
        return;
    }
    std::vector<uint32_t> near_by;
    for (auto p = mem<uint32_t>(list + 4); p != 0 && p < mem<uint32_t>(list + 8); p += 4) {
        const auto damage = mem<uint32_t>(p);
        const auto owner = damage != 0 ? mem<uint32_t>(damage + 4) : 0;
        place there;
        if (owner != 0 && owner != hero() && handle_of(owner) != g.who[FOE].handle && health_of(damage) > 0 && combat_of(owner) != 0 && place_of(owner, there) &&
            length(there.at - at) < 4.5f) {
            near_by.push_back(handle_of(owner));
        }
    }
    for (const auto handle : near_by) {
        const auto actor = find(handle);
        place there;
        if (actor != 0 && place_of(actor, there)) {
            hurt(actor, 1, unit(vec{there.at.x - at.x, 0, there.at.z - at.z}), true);
            log_line("another one at %.1f m, reaction %d", num(length(there.at - at)), mem<int>(combat_of(actor) + 0x88));
        }
    }
    log_line("%u others near by", static_cast<unsigned>(near_by.size()));
}

void contact()
{
    g.hit = true;
    g.landed_news = true;
    g.freeze = g.move->freeze;
    g.slow_left = g.move->slow_time;
    g.burst = 0;
    g.knock = 1;
    const auto foe = find(g.who[FOE].handle);
    vec at = place_of_point(g.move->mark);
    if (g.paid != nullptr) {
        g.paid();
    }
    hurt(foe, g.damage, vec{std::sin(g.yaw), 0, std::cos(g.yaw)}, false);
    log_line("hits: %08X, health %.0f -> %.0f", g.who[FOE].handle, num(g.who[FOE].health), num(health_of(damage_of(foe))));
    gamepad_pulse(1, 0.8f, 0.22);
    if (g.move->slam) {
        at.y = g.who[FOE].ground + 0.15f;
        add_dust({at.x, g.who[FOE].ground, at.z}, 16, 5.2f, 0.17f);
        add_dust({g.who[HERO].at.x, g.who[HERO].ground, g.who[HERO].at.z}, 8, 3.4f, 0.12f);
        stagger_others(at);
    }
    g_bursts.push_back({at, 0, 1});
}

void tap(const tap_t &t)
{
    const vec at = place_of_point(t.where);
    if (t.ground) {
        float y = at.y;
        ground_below(at + vec{0, 0.8f, 0}, 2, y);
        add_dust({at.x, y, at.z}, 6 + static_cast<int>(8 * t.strength), 2.5f + 2.5f * t.strength, 0.1f + 0.06f * t.strength);
    } else {
        g_bursts.push_back({at, 0, t.strength});
    }
    g.burst = 0;
    g.knock = t.strength;
    gamepad_pulse(t.strength, t.strength * 0.7f, 0.12);
}

// Before the step of the game: its figures calculate their bones in there
void advance(float dt)
{
    for (auto &d : g_dust) {
        d.age += dt;
        d.at = d.at + d.speed * dt;
        d.speed = d.speed * std::exp(-dt * 5.5f);
    }
    for (auto &b : g_bursts) {
        b.age += dt;
    }
    g_bursts.erase(std::remove_if(g_bursts.begin(), g_bursts.end(), [](const burst_t &b) { return b.age > 0.3f; }), g_bursts.end());
    for (auto &s : g_scratches) {
        s.age += dt;
    }
    g_scratches.erase(std::remove_if(g_scratches.begin(), g_scratches.end(), [](const scratch_t &s) { return s.age >= s.life; }), g_scratches.end());
    g_dust.erase(std::remove_if(g_dust.begin(), g_dust.end(), [](const dust_t &d) { return d.age >= d.life; }), g_dust.end());

    for (auto &b : g_left) {
        b.age += dt;
        b.weight = b.dead ? 1 : 1 - b.age / 0.28f;
        b.time += dt;
        const auto actor = find(b.handle);
        if (g_cfg.log != 0 && b.dead && static_cast<int>(b.age * 0.5f) != static_cast<int>((b.age - dt) * 0.5f)) {
            const auto web = actor != 0 ? mem<uint32_t>(actor + 0x88) : 0;
            const auto damage = damage_of(actor);
            log_line("%08X lies: health %.0f, reaction %d, web %.3f, cocoon %d", b.handle, num(health_of(damage)), actor != 0 ? mem<int>(combat_of(actor) + 0x88) : -9,
                     num(damage != 0 ? mem<float>(damage + 0x21C) : -1), web != 0 ? mem<int>(web + 0x18) : -1);
        }
        if (actor == 0 || b.age > (b.move != nullptr && b.move->hangs ? 600 : 60)) {
            b.weight = 0;
        } else if (b.dead) {
            put(actor, b.yaw, b.at);
        } else if (place p; place_of(actor, p)) {
            b.at = p.at;
            b.yaw = yaw_of(p.axes.r[2]);
        }
    }
    g_left.erase(std::remove_if(g_left.begin(), g_left.end(), [](const body &b) { return b.weight <= 0; }), g_left.end());

    if (!g.on) {
        return;
    }
    if (g_cfg.test_break > 0 && g.time > g_cfg.test_break) {
        end(finisher::outcome::failed, "test: broken off");
        return;
    }
    const auto foe = find(g.who[FOE].handle);
    if (!in_play() || hero() == 0 || handle_of(hero()) != g.who[HERO].handle) {
        end(finisher::outcome::failed, "the game does something else");
        return;
    }
    if (foe == 0) {
        end(g.hit ? finisher::outcome::over : finisher::outcome::failed, "the enemy is gone");
        return;
    }
    if (!g.hit && !(health_of(damage_of(foe)) > 0)) {
        end(finisher::outcome::failed, "the enemy is beaten already");
        return;
    }

    g.real += dt;
    float speed = 1;
    if (g.freeze > 0) {
        g.freeze -= dt;
        speed = 0.02f;
    } else if (g.slow_left > 0) {
        g.slow_left -= dt;
        speed = city_pose::mix({g.move->slow, 0, 0}, {1, 0, 0}, smooth(1 - g.slow_left / g.move->slow_time)).x;
    }
    if (!g_cfg.slow) {
        speed = g.freeze > 0 ? 0.02f : 1;
    }
    float step = dt * speed;
    if (!g.hit && g.time + step >= g.move->contact) {
        step = g.move->contact - g.time + 0.0001f;  // exactly at the contact, at any frame rate
    }
    for (const auto &sound : g.move->sounds) {
        if (sound.at >= g.time && sound.at < g.time + step) {
            play(sound.name, sound.volume, sound.pitch);
        }
    }
    const float before = g.time;
    g.time += step;
    g.burst += dt;
    for (auto &b : g.who) {
        b.weight = std::min(1.0f, g.real / 0.12f);
    }
    keep_safe(true);
    if (g.camera && !g.hud_off && !mem<bool>(0x0095C879)) {
        g.hud_off = mem<bool>(0x0095C879) = true;
    }
    set_world_speed(speed);
    place_bodies(dt);
    if (!g.hit && g.time >= g.move->contact) {
        contact();
    }
    for (const auto &t : g.move->taps) {
        if (t.strength > 0 && t.at >= before && t.at < g.time) {
            tap(t);
        }
    }
    if (g.time >= g.move->tie) {
        tie_up();
    }
    if (g.time >= length_of(*g.move)) {
        end(finisher::outcome::over, "finished");
    }
}

// ---------------------------------------------------------------------------------------------
// Camera. The one of the game goes on calculating, its place is put back before every step

void refresh_view(uint32_t camera)
{
    tcall<void>(mem<uint32_t>(mem<uint32_t>(camera) + 0x298), camera, false);
}

void give_camera_back()
{
    if (g_view.active && chase_camera() == g_view.camera && mem<float *>(g_view.camera + 0x14) != nullptr) {
        std::memcpy(mem<float *>(g_view.camera + 0x14), g_view.matrix, sizeof(g_view.matrix));
    }
    g_view.active = false;
}

void move_camera(float dt)
{
    const bool wanted = g.on && g.camera && g.time < length_of(*g.move) - 0.3f;
    const bool asked = g_view.asked && !g.on;
    g_view.asked = false;
    g_view.guest = asked || (g_view.guest && !g.on && g_view.weight > 0);
    if (g_view.guest) {
        g_view.weight = std::clamp(g_view.weight + (asked ? dt / g_view.seconds : -dt / (g_view.seconds < 0.5f ? 0.45f : 0.8f)), 0.0f, 1.0f);
    } else {
        g_view.weight = std::clamp(g_view.weight + (wanted ? dt / 0.22f : -dt / 0.5f), 0.0f, 1.0f);
    }
    if (g_view.weight <= 0) {
        g_view.fresh = true;
        return;
    }
    place p;
    if (!chase_camera_is_on() || !in_play() || !place_of(chase_camera(), p)) {
        g_view.weight = 0;
        g_view.fresh = true;
        return;
    }
    if (g.on) {
        const vec eye = camera_eye(g.time), to = camera_target(g.time);
        const float follow = g.real < 0.05f ? 1 : 1 - std::exp(-dt * 13);
        g_view.eye = eye;
        g_view.to = g_view.to + (to - g_view.to) * follow;
    } else if (place him; g_view.guest && place_of(hero(), him)) {
        if (asked) {
            g_view.from_hero = g_view.eye - him.at;
            g_view.to_hero = g_view.to - him.at;
        } else {
            g_view.eye = him.at + g_view.from_hero;
            g_view.to = him.at + g_view.to_hero;
        }
    }
    const auto camera = chase_camera();
    auto *m = mem<float *>(camera + 0x14);
    std::memcpy(g_view.matrix, m, sizeof(g_view.matrix));
    g_view.camera = camera;
    g_view.active = true;

    const float w = smooth(g_view.weight);
    // Swings around the figures the short way, neither through them nor over them: the point it looks at, the distance and
    // both angles change evenly from one camera to the other
    place h;
    const vec own = g_view.to - g_view.eye, game = p.axes.r[2];
    const float game_away = place_of(hero(), h) ? std::max(dot(h.at - p.at, game), 1.0f) : 4.0f;
    const vec middle = city_pose::mix(p.at + game * game_away, g_view.to, w);
    const float away = game_away * (1 - w) + length(own) * w;
    float turn = yaw_of(own) - yaw_of(game);
    // Keeps to its way round. While only the own one is seen, the way back may be chosen anew: the short one
    const float before = g_view.fresh || (g_view.guest && g_view.weight >= 1) ? 0 : g_view.turn;
    turn -= std::round((turn - before) / 6.2831853f) * 6.2831853f;
    g_view.turn = turn;
    g_view.fresh = false;
    const float yaw = yaw_of(game) + turn * w;
    const float pitch = std::asin(std::clamp(game.y, -1.0f, 1.0f)) * (1 - w) + std::asin(std::clamp(unit(own).y, -1.0f, 1.0f)) * w;
    const vec front{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
    vec eye = middle - front * away;
    if (g.on && g.burst < 0.25f) {  // a short knock
        const float k = (1 - g.burst / 0.25f) * 0.05f * g.knock;
        eye = eye + vec{std::sin(g.burst * 90) * k, std::cos(g.burst * 77) * k, 0};
    }
    if (vec point; hit_between(middle, eye - front * 0.3f, point)) {
        eye = point + front * 0.3f;
    }
    const vec right = unit(cross({0, 1, 0}, front)), up = cross(front, right);
    m[0] = right.x, m[1] = right.y, m[2] = right.z;
    m[4] = up.x, m[5] = up.y, m[6] = up.z;
    m[8] = front.x, m[9] = front.y, m[10] = front.z;
    m[12] = eye.x, m[13] = eye.y, m[14] = eye.z;
    refresh_view(camera);
    if (g_cfg.log >= 3) {
        log_line("view %.3f yaw %.4f pitch %.4f eye %.2f %.2f %.2f game yaw %.3f pitch %.3f", num(w), num(yaw), num(pitch), num(eye.x), num(eye.y), num(eye.z), num(yaw_of(game)), num(game.y));
    }
}

// ---------------------------------------------------------------------------------------------
// Test: key, by itself, and pictures with a fixed time for each one

struct {
    float pause = 0;
    int warm = -1;          // steps before the start with a fixed time
    float after = 0;
    bool filming = false;
    bool fresh = false;     // a step since the last picture
    int film = 0, picture = 0;
} g_test;

uint32_t nearest_enemy(float within = REACH)
{
    const auto list = mem<uint32_t>(0x0095A660);
    place h;
    uint32_t best = 0;
    float best_distance = within;
    if (list == 0 || !place_of(hero(), h)) {
        return 0;
    }
    for (auto p = mem<uint32_t>(list + 4); p != 0 && p < mem<uint32_t>(list + 8); p += 4) {
        const auto damage = mem<uint32_t>(p);
        const auto owner = damage != 0 ? mem<uint32_t>(damage + 4) : 0;
        place f;
        if (owner == 0 || owner == hero() || !(health_of(damage) > 0) || build_of(owner) < 0 || combat_of(owner) == 0 || !place_of(owner, f)) {
            continue;
        }
        const float distance = length(f.at - h.at) - dot(unit(f.at - h.at), h.axes.r[2]);
        if (distance < best_distance) {
            best_distance = distance;
            best = owner;
        }
    }
    return best;
}

void advance_test(float dt)
{
    if (!in_play()) {
        g_test.pause = 0;
        return;
    }
    static bool s_down = false;
    const bool down = g_cfg.key > 0 && (GetAsyncKeyState(g_cfg.key) & 0x8000) != 0;
    const bool pressed = down && !std::exchange(s_down, down);
    s_down = down;
    g_test.pause += dt;
    if (g_test.filming && !g.on && g_test.warm < 0 && (g_test.after += dt) > 1.2f) {
        g_test.filming = false;
        ++g_test.film;
        log_line("film %d: %d pictures", g_test.film, g_test.picture);
    }
    if (g.on || g_test.filming) {
        g_test.pause = 0;
    }
    if (g_test.warm > 0 && --g_test.warm > 0) {
        return;
    }
    const bool now = g_test.warm == 0;
    g_test.warm = now ? -1 : g_test.warm;
    if (!now && !pressed && !(g_cfg.test_auto > 0 && g_test.pause > g_cfg.test_auto)) {
        return;
    }
    g_test.pause = 0;
    static const float s_damage = modern_ini::get_float(SECTION, "TestDamage", 5000);  // below 0: only for the big ones
    const auto foe = nearest_enemy();
    const float test_damage = s_damage > 0 ? s_damage : foe != 0 && build_of(foe) >= 2 ? -s_damage : 5000;
    plan p;
    if (foe == 0) {
        place h, f;
        if (const auto distant = pressed ? 0 : nearest_enemy(150); distant != 0 && place_of(hero(), h) && place_of(distant, f)) {
            const vec d = unit(vec{h.at.x - f.at.x, 0, h.at.z - f.at.z}, {0, 0, 1});
            vec to = f.at + d * 2.7f;
            ccall<void>(0x0064D280, &to, 1);
            g_test.pause = std::max(g_cfg.test_auto - 0.7f, 0.0f);
            log_line("test: goes to the enemy, %.0f m", num(length(h.at - f.at)));
        }
        return;
    }
    if (g_cfg.test_ending == "plain") {  // to compare: beaten and wrapped up by calls of the game only, nothing of ours
        hurt(foe, 5000, {0, 0, 1}, true);
        if (const auto damage = damage_of(foe); damage != 0) {
            tcall<void>(0x004C8AF0, damage, hero(), 100000.0f);
        }
        log_line("test: beaten without a finishing attack");
        return;
    }
    if (g_cfg.capture && !now) {
        const char *why = why_not(foe, p);
        const bool left = survives(foe, test_damage);
        log_line("test, bones %d %d: %s%s", mem<uint16_t>(hero() + 0xE4), mem<uint16_t>(foe + 0xE4), why != nullptr ? why : choose(p, left) != nullptr ? "films" : "no room", g_reasons.c_str());
        if (why == nullptr && choose(p, left) != nullptr) {
            g_test.warm = 8;
            g_test.filming = true;
            g_test.after = 0;
            g_test.picture = 0;
        }
        return;
    }
    if (!begin(foe, test_damage, nullptr, payer::test) && g_test.filming) {
        g_test.after = 1;
    }
}

bool save_picture(IDirect3DDevice9 *dev, const std::string &path)
{
    IDirect3DSurface9 *back = nullptr, *memory = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) {
        return false;
    }
    D3DSURFACE_DESC desc{};
    IDirect3DSurface9_GetDesc(back, &desc);
    D3DLOCKED_RECT lock{};
    bool ok = SUCCEEDED(IDirect3DDevice9_CreateOffscreenPlainSurface(dev, desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &memory, nullptr)) &&
              SUCCEEDED(IDirect3DDevice9_GetRenderTargetData(dev, back, memory)) && SUCCEEDED(IDirect3DSurface9_LockRect(memory, &lock, nullptr, D3DLOCK_READONLY));
    if (ok) {
        if (FILE *file = std::fopen(path.c_str(), "wb")) {
            BITMAPFILEHEADER head{};
            BITMAPINFOHEADER info{};
            head.bfType = 0x4D42;
            head.bfOffBits = sizeof(head) + sizeof(info);
            head.bfSize = head.bfOffBits + desc.Width * desc.Height * 4;
            info.biSize = sizeof(info);
            info.biWidth = static_cast<LONG>(desc.Width);
            info.biHeight = -static_cast<LONG>(desc.Height);
            info.biPlanes = 1;
            info.biBitCount = 32;
            std::fwrite(&head, sizeof(head), 1, file);
            std::fwrite(&info, sizeof(info), 1, file);
            for (UINT y = 0; y < desc.Height; ++y) {
                std::fwrite(static_cast<const uint8_t *>(lock.pBits) + y * static_cast<UINT>(lock.Pitch), 4, desc.Width, file);
            }
            std::fclose(file);
        }
        IDirect3DSurface9_UnlockRect(memory);
    }
    if (memory != nullptr) {
        IDirect3DSurface9_Release(memory);
    }
    IDirect3DSurface9_Release(back);
    return ok;
}

uint32_t g_original_picture = 0;

void __cdecl finish_picture()
{
    reinterpret_cast<void(__cdecl *)()>(g_original_picture)();
    auto *dev = ui::device();
    if (!g_test.filming || dev == nullptr || !std::exchange(g_test.fresh, false)) {
        return;
    }
    static const std::string folder = modern_ini::exe_dir() + "film\\";
    CreateDirectoryA(folder.c_str(), nullptr);
    char name[48];
    std::snprintf(name, sizeof(name), "f%d-%03d.bmp", g_test.film, g_test.picture++);
    save_picture(dev, folder + name);
}

uint32_t g_original_step = 0;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    const auto game = mem<uint32_t>(0x009682E0);
    if ((g.on || (g_view.guest && g_view.weight > 0)) && game != 0 && (mem<bool>(game + 0x16C) || photo_is_active())) {  // pause menu, photo mode: goes on afterwards
        tcall<void>(g_original_step, self, dt);
        return;
    }
    const bool busy = g.on || !g_left.empty() || !g_dust.empty() || !g_bursts.empty() || !g_scratches.empty() || g_view.weight > 0;
    if (g_test.filming) {
        dt = 1 / 30.0f;
        g_test.fresh = true;
    }
    const float passed = std::clamp(dt, 0.0f, 0.1f);
    if (g_cfg.key > 0 || g_cfg.test_auto > 0) {
        advance_test(passed);
    }
    for (const auto *set : ALL_SETS) {
        if (set->step != nullptr) {
            set->step(passed);
        }
    }
    if (busy || g.on) {
        give_camera_back();
        advance(passed);
    }
    tcall<void>(g_original_step, self, dt);
    if (g.on) {  // whatever the game has moved
        for (const auto &b : g.who) {
            if (const auto actor = find(b.handle); actor != 0) {
                put(actor, b.yaw, b.at);
            }
        }
    }
    if (g.on || g_view.weight > 0 || g_view.asked) {
        move_camera(passed);
    }
}

// ---------------------------------------------------------------------------------------------
// Webs, dust and strokes, drawn at the end of the world so that everything in front hides them

struct vertex {
    float x, y, z, w;
    D3DCOLOR color;
};
std::vector<vertex> g_vertices;

struct camera_t {
    float m[4][4]{};
    vec eye;
    D3DVIEWPORT9 view{};
    bool known = false;

    bool project(vec p, float (&out)[4]) const  // relative to the camera: exact far away from the middle of the city
    {
        p = p - eye;
        for (int c = 0; c < 4; ++c) {
            out[c] = m[c][0] * p.x + m[c][1] * p.y + m[c][2] * p.z + m[c][3];
        }
        if (!known || out[3] < 0.3f) {
            return false;
        }
        out[0] = static_cast<float>(view.X) + (out[0] / out[3] * 0.5f + 0.5f) * static_cast<float>(view.Width);
        out[1] = static_cast<float>(view.Y) + (0.5f - out[1] / out[3] * 0.5f) * static_cast<float>(view.Height);
        out[2] = view.MinZ + out[2] / out[3] * (view.MaxZ - view.MinZ);
        return true;
    }
} g_camera;

void read_camera()
{
    const auto scene = mem<uint32_t>(0x00971F00);
    auto *dev = ui::device();
    g_camera.known = false;
    if (scene == 0 || dev == nullptr || IDirect3DDevice9_GetViewport(dev, &g_camera.view) != D3D_OK) {
        return;
    }
    const auto *clip = &mem<float>(scene + 0x18C);
    const auto *eye = &mem<float>(scene + 0x28C);
    for (int column = 0; column < 4; ++column) {
        double origin = static_cast<double>(clip[12 + column]);
        for (int row = 0; row < 3; ++row) {
            g_camera.m[column][row] = clip[row * 4 + column];
            origin += static_cast<double>(clip[row * 4 + column]) * static_cast<double>(eye[row]);
        }
        g_camera.m[column][3] = static_cast<float>(origin);
    }
    g_camera.eye = {eye[0], eye[1], eye[2]};
    g_camera.known = true;
    if (const auto *offset = look_temporal::offset(); offset != nullptr) {
        for (int i = 0; i < 4; ++i) {
            g_camera.m[0][i] += offset[0] * g_camera.m[3][i];
            g_camera.m[1][i] += offset[1] * g_camera.m[3][i];
        }
    }
}

void triangle(vec a, vec b, vec c, D3DCOLOR color)
{
    vertex v[3];
    const vec corners[]{a, b, c};
    for (int i = 0; i < 3; ++i) {
        float q[4];
        if (!g_camera.project(corners[i], q)) {
            return;
        }
        v[i] = {q[0], q[1], q[2], 1 / q[3], color};
    }
    g_vertices.insert(g_vertices.end(), {v[0], v[1], v[2]});
}

// Flat stroke that faces the camera, wide in the middle or not at all pointed
void stroke(vec a, vec b, float from, float to, D3DCOLOR color)
{
    const vec side = unit(cross(b - a, g_camera.eye - a));
    triangle(a - side * from, a + side * from, b + side * to, color);
    triangle(a - side * from, b + side * to, b - side * to, color);
}

// The webs of the finishers are strokes of their own, in the colour and shape of all others (web_style.h)
void web_line(vec from, vec to, float slack)
{
    constexpr int PARTS = 24;
    const auto web = web_style::now();
    const bool living = web.shape == web_style::shape_t::symbiote, plain = web.shape == web_style::shape_t::original;
    const int threads = living || plain ? 1 : web.shape == web_style::shape_t::organic ? 6 : 3;
    const vec along = unit(to - from, {0, 0, 1}), side = unit(cross(along, {0, 1, 0}), {1, 0, 0}), over = cross(side, along);
    const vec nearer = unit(g_camera.eye - from) * 0.012f;
    const float size = length(to - from);
    const D3DCOLOR ink = 0xE6000000 | (web.ink & 0xFFFFFF);
    const auto point = [&](float t, int k) {
        const float bow = std::sin(t * PI);
        vec at = city_pose::mix(from, to, t) + (side * std::sin(t * 11 + g.time * 30) + vec{0, -0.6f, 0}) * (slack * bow);
        if (threads > 1) {  // they turn around each other and meet at both ends
            const float a = t * size * (2.6f + 0.7f * static_cast<float>(k)) + static_cast<float>(k) * 2.1f;
            const float out = (threads == 3 ? 0.022f : 0.034f) * std::min(1.0f, bow * 4);
            at = at + side * (std::sin(a) * out) + over * (std::cos(a * 0.9f) * out);
        }
        return at;
    };
    const auto half = [&](float t) {
        if (!living) {
            return plain ? 0.015f : threads == 3 ? 0.0085f : 0.005f;
        }
        const float x = t * size;
        return 0.024f * (1 + 0.32f * std::sin(x * 5.1f) + 0.2f * std::sin(x * 11.7f + 2) + 0.07f * std::sin(g.time * 7 - x * 3));
    };
    const float rim = living ? 0.012f : plain ? 0.011f : 0.006f;
    const auto each = [&](auto &&draw) {
        for (int k = 0; k < threads; ++k) {
            for (int i = 0; i < PARTS; ++i) {
                draw(k, i, static_cast<float>(i) / PARTS, static_cast<float>(i + 1) / PARTS);
            }
        }
    };
    each([&](int k, int, float t, float next) { stroke(point(t, k), point(next, k), half(t) + rim, half(next) + rim, ink); });
    each([&](int k, int i, float t, float next) {
        const vec a = point(t, k) + nearer, b = point(next, k) + nearer;
        stroke(a, b, half(t), half(next), living || k % 2 == 0 ? web.body : web.light);
        if (living && i % 5 != 3) {  // wet light on one side, broken off here and there
            const vec up = unit(cross(b - a, g_camera.eye - a)) * (half(t) * -0.38f) + nearer;
            stroke(a + up, b + up, half(t) * 0.2f, half(next) * 0.2f, web.light);
        }
    });
    if (!living) {
        return;
    }
    for (const float t : {0.22f, 0.47f, 0.81f}) {  // drops
        const vec a = point(t, 0), b = a + vec{0, -0.05f - 0.09f * std::sin(t * 17) * std::sin(t * 17), 0}, c = b + vec{0, -0.03f, 0};
        stroke(a, b, half(t) * 0.7f + rim, 0.006f + rim, ink);
        stroke(b, c, 0.006f + rim, 0.011f + rim, ink);
        stroke(a + nearer, b + nearer, half(t) * 0.7f, 0.006f, web.body);
        stroke(b + nearer, c + nearer, 0.006f, 0.011f, web.body);
    }
}

// A living rope: thick at the root, pointed, never quite still. Flat bands that face the camera, as drawn with a brush
void tentacle(vec from, vec to, const link_t &link)
{
    constexpr int PARTS = 22;
    const bool red = link.kind == line_t::tendril;
    const float thick = link.thick > 0 ? link.thick : red ? 0.075f : 0.13f;
    const float restless = red ? 1.6f : 1.0f, size = length(to - from);
    const vec along = unit(to - from, {0, 0, 1}), side = unit(cross(along, {0, 1, 0}), {1, 0, 0}), over = cross(side, along);
    const float sway = std::min(size * 0.06f, 0.16f) * restless;
    std::array<vec, PARTS + 1> at, wide;
    std::array<float, PARTS + 1> half{};
    for (size_t i = 0; i <= PARTS; ++i) {
        const float t = static_cast<float>(i) / PARTS, free = std::sin(t * PI);
        const float a = t * 9 * restless - g.time * 13 * restless + link.begin * 20;
        at[i] = city_pose::mix(from, to, t) + side * (std::sin(a) * sway * free + link.bow * free) + over * (std::cos(a * 0.8f) * sway * free);
        half[i] = thick * 0.5f * (1 - 0.72f * t) * (1 + 0.1f * std::sin(t * 26 - g.time * 9));
    }
    for (size_t i = 0; i <= PARTS; ++i) {
        const vec run = at[std::min<size_t>(i + 1, PARTS)] - at[i > 0 ? i - 1 : 0];
        wide[i] = unit(cross(run, g_camera.eye - at[i]), side);
    }
    const auto band = [&](float grow, float shift, float narrow, float nearer, D3DCOLOR color) {
        const auto corner = [&](size_t i, float s) {
            const float h = half[i] * narrow + grow;
            return at[i] + wide[i] * (s * h + shift * half[i]) + unit(g_camera.eye - at[i]) * nearer;
        };
        for (size_t i = 0; i < PARTS; ++i) {
            triangle(corner(i, -1), corner(i, 1), corner(i + 1, 1), color);
            triangle(corner(i, -1), corner(i + 1, 1), corner(i + 1, -1), color);
        }
    };
    band(0.014f, 0, 1, 0, red ? 0xFF14050A : 0xFF050508);
    band(0, 0, 1, 0.012f, red ? 0xFF8C101A : 0xFF1A1826);
    band(0, -0.42f, 0.2f, 0.024f, red ? 0xFFE8503C : 0xFF6C7090);
    band(0, 0.5f, 0.12f, 0.024f, red ? 0xFF4A0810 : 0xFF343650);
}

void draw_link(const link_t &link, float grown)
{
    const vec from = place_of_point(link.from), to = city_pose::mix(from, place_of_point(link.to), std::clamp(grown, 0.0f, 1.0f));
    if (link.kind == line_t::web) {
        web_line(from, to, link.bow + 0.07f * (1 - city_pose::ramp(0.05f, 0.14f, g.time - link.begin)));
    } else if (length(to - from) > 0.05f) {
        tentacle(from, to, link);
    }
}

class world_painter final : public painter {
public:
    vec place(const point_t &p) const override { return place_of_point(p); }
    vec eye() const override { return g_camera.eye; }
    void triangle(vec a, vec b, vec c, uint32_t argb) override { ::triangle(a, b, c, argb); }
    void stroke(vec a, vec b, float half_from, float half_to, uint32_t argb) override { ::stroke(a, b, half_from, half_to, argb); }
    void line(const link_t &link, float grown) override { draw_link(link, grown); }
};

void puff(const dust_t &d)
{
    const float t = d.age / d.life;
    const float size = d.size * (0.45f + 0.9f * std::sqrt(t));
    const auto alpha = static_cast<D3DCOLOR>(130 * (1 - t * t));
    const float light = 1 - 0.55f * std::clamp(daytime::now().night + daytime::now().rain * 0.6f, 0.0f, 1.0f);
    const auto tone = [light](float v) { return static_cast<D3DCOLOR>(v * light); };
    const auto grey = [&](float v) { return tone(v) << 16 | tone(v * 0.97f) << 8 | tone(v * 0.94f + (1 - light) * 60); };
    const vec out = unit(g_camera.eye - d.at), right = unit(cross({0, 1, 0}, out)), up = cross(out, right);
    const auto disc = [&](float r, vec shift, D3DCOLOR color) {
        constexpr int CORNERS = 12;
        for (int i = 0; i < CORNERS; ++i) {
            const auto corner = [&](int k) {
                const float a = static_cast<float>(k) / CORNERS * 2 * PI;
                const float wave = r * (1 + 0.12f * std::cos(a * 4 + d.life * 40));
                return d.at + shift + (right * std::sin(a) + up * std::cos(a)) * wave;
            };
            triangle(d.at + shift, corner(i), corner((i + 1) % CORNERS), color);
        }
    };
    // An outline of ink, a flat tone and a lighter part, as printed
    disc(size + 0.014f, {}, alpha << 24 | 0x1A1A20);
    disc(size, out * 0.01f, alpha << 24 | grey(186));
    disc(size * 0.62f, out * 0.02f + (up + right * -0.6f) * (size * 0.22f), alpha << 24 | grey(222));
}

// Pointed strokes around the contact, ink behind white
void burst(vec at, float age, float strength)
{
    constexpr float LIFE = 0.15f;
    if (age >= LIFE) {
        return;
    }
    const float t = age / LIFE;
    const vec out = unit(g_camera.eye - at), right = unit(cross({0, 1, 0}, out)), up = cross(out, right);
    const vec middle = at + out * 0.35f;
    constexpr int COUNT = 13;
    for (int i = 0; i < COUNT; ++i) {
        const float a = (static_cast<float>(i) + 0.35f * std::sin(static_cast<float>(i) * 5.3f)) / COUNT * 2 * PI;
        const float reach = (0.45f + 0.35f * std::abs(std::sin(static_cast<float>(i) * 2.7f))) * (0.5f + 0.5f * strength);
        const vec d = right * std::sin(a) + up * std::cos(a);
        const vec from = middle + d * (0.3f + reach * 0.8f * t), to = middle + d * (0.42f + reach * std::min(1.0f, 0.55f + t));
        const float wide = 0.036f * (1 - t);
        stroke(from, to, wide + 0.014f, 0.006f, 0xF0101018);
        stroke(from + out * 0.01f, city_pose::mix(from, to, 0.86f) + out * 0.01f, wide, 0, 0xFFFFFFFF);
    }
}

void draw_vertices(IDirect3DDevice9 *dev)
{
    IDirect3DStateBlock9 *saved = nullptr;
    if (g_vertices.empty() || IDirect3DDevice9_CreateStateBlock(dev, D3DSBT_ALL, &saved) != D3D_OK || saved == nullptr) {
        return;
    }
    // The look follows the shaders by their calls; what a state block gives back it does not see
    IDirect3DVertexShader9 *vertex_shader = nullptr;
    IDirect3DPixelShader9 *pixel_shader = nullptr;
    IDirect3DDevice9_GetVertexShader(dev, &vertex_shader);
    IDirect3DDevice9_GetPixelShader(dev, &pixel_shader);
    constexpr std::pair<D3DRENDERSTATETYPE, DWORD> STATES[] = {
        {D3DRS_CLIPPING, TRUE}, {D3DRS_ZENABLE, D3DZB_TRUE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ZFUNC, D3DCMP_LESSEQUAL},
        {D3DRS_ALPHABLENDENABLE, TRUE}, {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA},
        {D3DRS_BLENDOP, D3DBLENDOP_ADD}, {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE},
        {D3DRS_STENCILENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_SCISSORTESTENABLE, FALSE},
        {D3DRS_FOGENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_CLIPPLANEENABLE, 0},
        {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_SHADEMODE, D3DSHADE_GOURAUD}, {D3DRS_SPECULARENABLE, FALSE},
        {D3DRS_LIGHTING, FALSE}, {D3DRS_WRAP0, 0}, {D3DRS_COLORWRITEENABLE, 7}};
    for (const auto &[state, value] : STATES) {
        IDirect3DDevice9_SetRenderState(dev, state, value);
    }
    constexpr std::pair<D3DTEXTURESTAGESTATETYPE, DWORD> STAGES[] = {
        {D3DTSS_COLOROP, D3DTOP_SELECTARG1}, {D3DTSS_COLORARG1, D3DTA_DIFFUSE}, {D3DTSS_ALPHAOP, D3DTOP_SELECTARG1},
        {D3DTSS_ALPHAARG1, D3DTA_DIFFUSE}, {D3DTSS_RESULTARG, D3DTA_CURRENT}};
    for (const auto &[state, value] : STAGES) {
        IDirect3DDevice9_SetTextureStageState(dev, 0, state, value);
    }
    IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetTextureStageState(dev, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetTexture(dev, 0, nullptr);
    IDirect3DDevice9_SetStreamSourceFreq(dev, 0, 1);
    IDirect3DDevice9_SetVertexShader(dev, nullptr);
    IDirect3DDevice9_SetPixelShader(dev, nullptr);
    IDirect3DDevice9_SetFVF(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, static_cast<UINT>(g_vertices.size() / 3), g_vertices.data(), sizeof(vertex));
    IDirect3DDevice9_SetVertexShader(dev, vertex_shader);
    IDirect3DDevice9_SetPixelShader(dev, pixel_shader);
    IDirect3DStateBlock9_Apply(saved);
    IDirect3DStateBlock9_Release(saved);
    if (vertex_shader != nullptr) {
        IDirect3DVertexShader9_Release(vertex_shader);
    }
    if (pixel_shader != nullptr) {
        IDirect3DPixelShader9_Release(pixel_shader);
    }
}

void(__cdecl *g_other_objects)(void *) = nullptr;
void *g_other_data = nullptr;

void __cdecl draw_objects(void *)
{
    if (g_other_objects != nullptr) {
        g_other_objects(g_other_data);
    }
    read_camera();
    g_vertices.clear();
    if (g.on) {
        for (const auto &link : g.move->links) {
            if (g.time >= link.begin && g.time < link.end) {
                const bool web = link.kind == line_t::web;
                const float out = (g.time - link.begin) / (web ? 0.06f : 0.1f), back = web ? 1 : (link.end - g.time) / 0.12f;
                draw_link(link, std::min({1.0f, out, back}));
            }
        }
        if (g.move->draw != nullptr) {
            world_painter to;
            g.move->draw(to, *g.move, g.time);
        }
    }
    for (const auto &b : g_left) {
        if (b.dead && b.move != nullptr && b.move->hangs) {
            for (const int bone : {FOE_FOOT_L, FOE_FOOT_R}) {
                web_line(b.anchor, b.bone_at[static_cast<size_t>(figure_bone(b.shift, bone))], 0);
            }
        }
    }
    for (const auto &b : g_bursts) {
        burst(b.at, b.age, b.strength);
    }
    for (const auto &s : g_scratches) {
        const float left = 1 - s.age / s.life;
        const auto alpha = static_cast<D3DCOLOR>(225 * std::min(1.0f, left * 2.5f));
        stroke(s.from, s.to, s.width, s.width * 0.25f, alpha << 24 | 0x14100F);
    }
    for (const auto &d : g_dust) {
        puff(d);
    }
    if (auto *dev = ui::device(); dev != nullptr) {
        draw_vertices(dev);
    }
}

uint32_t g_original_world_end = 0;

void __cdecl world_end()
{
    const auto scene = mem<uint32_t>(0x00971F00);
    reinterpret_cast<void(__cdecl *)()>(g_original_world_end)();
    if (scene != 0 && g_cfg.effects && (g.on || !g_left.empty() || !g_dust.empty() || !g_bursts.empty() || !g_scratches.empty())) {
        g_other_objects = mem<void(__cdecl *)(void *)>(scene + 0x32C);
        g_other_data = mem<void *>(scene + 0x330);
        mem<void(__cdecl *)(void *)>(scene + 0x32C) = &draw_objects;
        mem<void *>(scene + 0x330) = nullptr;
    }
}

// ---------------------------------------------------------------------------------------------

uint32_t call_target(uint32_t address)
{
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + mem<uint32_t>(address + 1) : 0;
}

bool starts_with(uint32_t address, std::initializer_list<uint8_t> bytes)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    if (code[0] == 0xE9 || std::equal(bytes.begin(), bytes.end(), code)) {
        return true;
    }
    log_line("unexpected code at %08X", address);
    return false;
}

// Test: names of all sounds the game starts

void __cdecl note_sound(uint32_t type, uint32_t name)
{
    log_line("sound %08X type %u", name, type);
}

[[gnu::naked, gnu::noipa]] void sound_starts()
{
    asm("pushad\n\t"
        "mov eax, dword ptr [esp + 0x2C]\n\t"
        "mov ecx, dword ptr [esp + 0x28]\n\t"
        "push eax\n\t"
        "push ecx\n\t"
        "call %P0\n\t"
        "add esp, 8\n\t"
        "popad\n\t"
        "sub esp, 8\n\t"
        "push esi\n\t"
        "push ecx\n\t"
        "mov ecx, dword ptr [esp + 0x1C]\n\t"  // SET_JUMP needs six bytes
        "push 0x005561D9\n\t"
        "ret"
        :: "i"(note_sound));
}

// Test: what the game itself says about its hits
uint32_t g_damage_on = 0;

void __cdecl note_damage(uint32_t self, const uint32_t *a)
{
    const auto name = [](uint32_t p) { return p > 0x10000 ? mem<uint32_t>(p) : p; };
    const auto actor = mem<uint32_t>(self + 4);
    log_line("damage to %08X: from %08X, %.1f, a3 %u, a4 %08X, a6 %08X, a11 %08X, a12 %u, a13 %u, health %.1f", handle_of(actor), handle_of(a[0]),
             num(mem<float>(reinterpret_cast<uint32_t>(a + 1))), a[2], name(a[3]), a[5], name(a[10]), a[11], a[12], num(health_of(self)));
}

[[gnu::naked, gnu::noipa]] void damage_starts()
{
    asm("pushad\n\t"
        "lea eax, dword ptr [esp + 0x24]\n\t"
        "push eax\n\t"
        "push ecx\n\t"
        "call %P0\n\t"
        "add esp, 8\n\t"
        "popad\n\t"
        "jmp %1\n\t"
        :: "i"(note_damage), "m"(g_damage_on));
}

}  // namespace

namespace finisher {

bool can_start(void *target, float damage)
{
    plan p;
    return target != nullptr && why_not(reinterpret_cast<uint32_t>(target), p) == nullptr && choose(p, survives(reinterpret_cast<uint32_t>(target), damage)) != nullptr;
}

bool has_moves_for(void *target) { return target != nullptr && build_of(reinterpret_cast<uint32_t>(target)) >= 0; }

bool start(void *target, float damage, void (*paid)(), payer who)
{
    return target != nullptr && begin(reinterpret_cast<uint32_t>(target), damage, paid, who);
}

bool is_running() { return g.on; }

outcome poll(payer who)
{
    if (who != g.who_pays) {
        return outcome::over;
    }
    return std::exchange(g.landed_news, false) ? outcome::landed : g.on ? outcome::going_on : g.news;
}

now_t playing() { return g.on ? now_t{g.move, g.time, hero()} : now_t{}; }

vec place(const point_t &p) { return place_of_point(p); }

void cancel(const char *why) { end(outcome::failed, why); }

void play_sound(uint32_t name, float volume, float pitch) { play(name, volume, pitch); }
void show_from(const float *eye, const float *to, float seconds)
{
    if (!g.on) {
        g_view.eye = {eye[0], eye[1], eye[2]};
        g_view.to = {to[0], to[1], to[2]};
        g_view.asked = true;
        g_view.seconds = seconds;
    }
}

void dust(float x, float y, float z, int count, float speed, float size)
{
    if (g_dust.size() < 120) {
        add_dust({x, y, z}, count, speed, size);
    }
}

void scratch(const float *from, const float *to, float width, float seconds)
{
    if (g_scratches.size() < 160) {
        g_scratches.push_back({{from[0], from[1], from[2]}, {to[0], to[1], to[2]}, width, 0, seconds});
    }
}

}  // namespace finisher

void finisher_patch()
{
    load_config();
    if (!g_cfg.enabled) {
        return;
    }
    if (!std::all_of(std::begin(ALL_SETS), std::end(ALL_SETS), [](const set_t *set) { return set->load == nullptr || set->load(); })) {
        g_cfg.enabled = false;  // a file of the mod is missing, the log names it
        return;
    }
    g_original_pose = call_target(0x004A8A8D);
    g_original_step = call_target(0x005D70B8);
    g_original_picture = call_target(0x0076E999);
    g_original_world_end = call_target(0x0054E56D);
    if (g_original_pose == 0 || g_original_step == 0 || g_original_picture == 0 || g_original_world_end == 0 ||
        !starts_with(0x004FDBD0, {0x83, 0xEC, 0x10, 0x53}) || !starts_with(0x004C8AF0, {0xD9, 0x44, 0x24, 0x08}) || !starts_with(0x0060B960, {0x51, 0xA1, 0xE0, 0x82})) {
        log_line("unexpected code, off");
        g_cfg.enabled = false;
        return;
    }
    g_seed = GetTickCount() | 1u;
    for (const auto *set : ALL_SETS) {
        if (set->patch != nullptr) {
            set->patch();
        }
    }
    REDIRECT(0x004A8A8D, pose_ready);
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0054E56D, world_end);
    if (std::all_of(std::begin(SHOT_CALLS), std::end(SHOT_CALLS), [](uint32_t at) { return call_target(at) == SHOT; })) {
        for (const auto at : SHOT_CALLS) {
            REDIRECT(at, shot);
        }
    }
    if (g_cfg.capture) {
        REDIRECT(0x0076E999, finish_picture);
    }
    if (g_cfg.log >= 2 && starts_with(0x005561D0, {0x83, 0xEC, 0x08, 0x56, 0x51})) {
        SET_JUMP(0x005561D0, sound_starts);
    }
    if (g_cfg.log >= 2 && mem<uint8_t>(0x004FDBD0) == 0xE9) {
        g_damage_on = 0x004FDBD0 + 5 + mem<uint32_t>(0x004FDBD1);
        SET_JUMP(0x004FDBD0, damage_starts);
    }
}
