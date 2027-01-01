#include "spider_moves.h"

#include "spider_combat.h"

#include "controller_ini.h"
#include "controller.h"
#include "finisher.h"
#include "focus.h"
#include "motion.h"
#include "race_times.h"
#include "string_hash.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

template <typename T>
T &mem(uint32_t address) { return *reinterpret_cast<T *>(address); }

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
double num(float v) { return static_cast<double>(v); }

uint32_t hero()
{
    const auto world = mem<uint32_t>(0x0095C770);
    return world != 0 ? mem<uint32_t>(world + 0x230) : 0;
}

// Test runs: "dump" writes all rules of the animations, "log" a line per frame
std::string test_words()
{
    char text[256]{};
    GetEnvironmentVariableA("USM_MOVES", text, sizeof(text));
    return text;
}

// mVector: ?, count, data
int size_of(uint32_t vector) { return mem<int>(vector + 4); }

void dump_rules(FILE *file, const char *kind, uint32_t list, bool explicit_ones)
{
    const auto count = size_of(list), data = mem<int>(list + 8);
    for (int i = 0; i < count && i < 500 && data != 0; ++i) {
        const auto rule = mem<uint32_t>(static_cast<uint32_t>(data) + static_cast<uint32_t>(i) * 4);
        std::fprintf(file, "    %s", kind);
        if (explicit_ones) {
            std::fprintf(file, " ask %08X", mem<uint32_t>(rule + 0x24));
        }
        const auto filters = mem<uint32_t>(rule + 8);
        for (int k = 0; k < size_of(rule); ++k) {
            const auto f = mem<uint32_t>(filters + static_cast<uint32_t>(k) * 4);
            std::fprintf(file, " [%u: %g..%g]", mem<uint32_t>(f), num(mem<float>(f + 4)), num(mem<float>(f + 8)));
        }
        std::fprintf(file, " -> %d %08X", mem<int>(rule + 0x14), mem<uint32_t>(rule + 0x1C));
        if (const auto to = mem<uint32_t>(rule + 0x18); to != 0) {
            for (int k = 0; k < size_of(to); ++k) {
                const auto d = mem<uint32_t>(mem<uint32_t>(to + 8) + static_cast<uint32_t>(k) * 4);
                std::fprintf(file, " %08X*%g", mem<uint32_t>(d), num(mem<float>(d + 4)));
            }
        }
        std::fprintf(file, "\n");
    }
}

void dump_groups(FILE *file, uint32_t basic)
{
    std::fprintf(file, " groups");
    for (int k = 0; k < size_of(basic) && k < 100; ++k) {
        std::fprintf(file, " %d", mem<int>(mem<uint32_t>(basic + 8) + static_cast<uint32_t>(k) * 4));
    }
    std::fprintf(file, "\n");
}

void dump(uint32_t als)
{
    FILE *file = std::fopen((modern_ini::exe_dir() + "als.txt").c_str(), "w");
    if (file == nullptr) {
        return;
    }
    const auto shared = mem<uint32_t>(mem<uint32_t>(als + 4) + 0x14);
    for (int i = 0; i < size_of(shared + 4); ++i) {
        const auto s = mem<uint32_t>(mem<uint32_t>(shared + 4 + 8) + static_cast<uint32_t>(i) * 4);
        std::fprintf(file, "STATE %08X cat %08X flags %04X vt %08X anim %08X", mem<uint32_t>(s + 4), mem<uint32_t>(s + 8), mem<uint16_t>(s + 12), mem<uint32_t>(s), mem<uint32_t>(s + 0x14));
        dump_groups(file, s + 0x18);
        dump_rules(file, "implicit", s + 0x28, false);
        dump_rules(file, "explicit", s + 0x3C, true);
        std::fflush(file);
    }
    for (int i = 0; i < size_of(shared + 0x18); ++i) {
        const auto s = mem<uint32_t>(mem<uint32_t>(shared + 0x18 + 8) + static_cast<uint32_t>(i) * 4);
        std::fprintf(file, "CATEGORY %08X flags %08X first %08X", mem<uint32_t>(s + 4), mem<uint32_t>(s + 8), mem<uint32_t>(s + 0x10));
        dump_groups(file, s + 0x2C);
        dump_rules(file, "implicit", s + 0x3C, false);
        dump_rules(file, "explicit", s + 0x50, true);
        dump_rules(file, "incoming", s + 0x64, false);
        std::fflush(file);
    }
    for (int i = 0; i < size_of(shared + 0x2C); ++i) {
        const auto s = mem<uint32_t>(mem<uint32_t>(shared + 0x2C + 8) + static_cast<uint32_t>(i) * 4);
        std::fprintf(file, "GROUP %d", i);
        dump_groups(file, s + 4);
        dump_rules(file, "implicit", s + 0x14, false);
        dump_rules(file, "explicit", s + 0x28, true);
        std::fflush(file);
    }
    std::fclose(file);
}

struct {
    bool log = false, dump = false;
    FILE *file = nullptr;
    float time = 0;
} g_test;

// ---------------------------------------------------------------------------------------------
// Values

struct config_t {
    bool enabled = true;
    bool wall_run = true;
    bool landing = true;
    bool variety = true;
    bool tricks = true;
    bool dive = true;
    bool dive_camera = true;
    bool sprint = true;
    int log = 0;
} g_cfg;

constexpr float UP_SECONDS = 4.0f, SIDE_SECONDS = 4.5f;  // the original stops after 1.5 s
constexpr float FALL_FOR_POSE = 12;    // metres. From 50 on the game lets him fall flat, that stays
constexpr float POSE_SECONDS = 4.5f;                     // he stays down while nobody moves him

constexpr uint32_t WALL_RUN = to_hash("Wall_Run"), LAND_IDLE = to_hash("StdJumpLandToIdl"), JUMP = to_hash("jump"), SWING = to_hash("SWING"), CRAWL = to_hash("crawl"), RUN = to_hash("RUN");

struct vec {
    float x = 0, y = 0, z = 0;
};
vec operator+(vec a, vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
vec operator-(vec a, vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
vec operator*(vec a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(vec a, vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
vec cross(vec a, vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float length(vec a) { return std::sqrt(dot(a, a)); }
vec unit(vec a, vec otherwise = {0, 0, 1})
{
    const float l = length(a);
    return l > 1e-4f ? a * (1 / l) : otherwise;
}
constexpr float PI = 3.14159265f;

void log_line(const char *format, ...)
{
    if (g_cfg.log == 0) {
        return;
    }
    char text[300];
    va_list list;
    va_start(list, format);
    std::vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a"); file != nullptr) {
        std::fprintf(file, "%10lu [Moves] %s\n", static_cast<unsigned long>(GetTickCount()), text);
        std::fclose(file);
    }
}

bool ray(vec from, vec to, vec &point, vec &normal)
{
    const auto a = mem<uint32_t>(0x00960070), b = mem<uint32_t>(0x00960064);
    if (a == 0 || b == 0) {
        return false;
    }
    uint32_t region = 0, entity = 0, box = 0;
    using ray_t = bool(__cdecl *)(vec *, vec *, uint32_t, uint32_t, vec *, vec *, uint32_t *, uint32_t *, uint32_t *, int);
    return reinterpret_cast<ray_t>(0x005C4DD0)(&from, &to, a, b, &point, &normal, &region, &entity, &box, 0);
}

struct hero_t {
    uint32_t actor = 0, node = 0, pad = 0, state = 0, als = 0;
    uint32_t name = 0;  // of the state
    vec at() const
    {
        const auto *m = &mem<float>(mem<uint32_t>(actor + 0x14));
        return {m[12], m[13], m[14]};
    }
    vec row(int r) const
    {
        const auto *m = &mem<float>(mem<uint32_t>(actor + 0x14)) + r * 4;
        return {m[0], m[1], m[2]};
    }
    vec velocity() const { return mem<vec>(mem<uint32_t>(mem<uint32_t>(node + 0x28) + 0x1C) + 0x20); }
    void set_velocity(vec v) const { tcall<void>(0x0068B0B0, mem<uint32_t>(node + 0x28), &v, 0); }
    vec stick() const { return mem<vec>(pad + 0x3E0); }
    bool down(uint32_t button) const { return (mem<uint16_t>(pad + button + 0x32) & 1) != 0; }
    uint32_t anim() const
    {
        const auto s = mem<uint32_t>(als + 0x18 + 0x30);
        return s != 0 ? mem<uint32_t>(s + 4) : 0;
    }
};
constexpr uint32_t SWING_BUTTON = 0x1B8;

void turn_to(const hero_t &h, vec z, vec y)
{
    const vec at = h.at();
    alignas(16) float matrix[16]{};
    tcall<void>(0x005BD050, reinterpret_cast<uint32_t>(matrix), &z, &y, &at);
    reinterpret_cast<void(__cdecl *)(uint32_t, void *)>(0x004E1100)(h.actor, matrix);
}

// ---------------------------------------------------------------------------------------------
// Rules of the animations. They belong to the loaded package of Spider-Man and are changed there, never in a file. Names as in
// the game: a rule leads from a state, a category or a group to another state while all its values are within their limits.

struct rules_t {
    uint32_t shared = 0;
    uint32_t end_a = 0, end_b = 0;       // filters "longer than 1.5 s" of Wall_Run: their lower limit
    uint32_t to_wall = 0, to_wall_time = 0;  // Air_To_Crawl -> Crawl_R: where it leads, and when
    uint32_t dive_roll = 0, dive_flat = 0;   // landing out of a dive
} g_rules;

uint32_t item(uint32_t vector, int i) { return mem<uint32_t>(mem<uint32_t>(vector + 8) + static_cast<uint32_t>(i) * 4); }

uint32_t entry(uint32_t list, uint32_t name)
{
    for (int i = 0; i < size_of(list); ++i) {
        if (const auto e = item(list, i); mem<uint32_t>(e + 4) == name) {
            return e;
        }
    }
    return 0;
}

// Filter with this value in a rule, or 0
uint32_t filter(uint32_t rule, uint32_t value)
{
    for (int i = 0; i < size_of(rule); ++i) {
        if (const auto f = item(rule, i); mem<uint32_t>(f) == value) {
            return f;
        }
    }
    return 0;
}

void find_rules(uint32_t als)
{
    const auto shared = mem<uint32_t>(mem<uint32_t>(als + 4) + 0x14);
    if (shared == g_rules.shared && (!g_cfg.wall_run || (g_rules.end_a != 0 && mem<float>(g_rules.end_a) > 1e6f))) {
        return;
    }
    g_rules = {};
    g_rules.shared = shared;
    if (const auto run = entry(shared + 4, WALL_RUN); run != 0 && g_cfg.wall_run) {
        for (int i = 0; i < size_of(run + 0x28); ++i) {
            const auto f = filter(item(run + 0x28, i), 91);
            if (f != 0 && mem<float>(f + 4) > 1.4f && mem<float>(f + 4) < 1.6f) {
                (g_rules.end_a == 0 ? g_rules.end_a : g_rules.end_b) = f + 4;
                mem<float>(f + 4) = 1e9f;
            }
        }
    }
    if (const auto fly = entry(shared + 4, to_hash("Air_To_Crawl")); fly != 0) {
        for (int i = 0; i < size_of(fly + 0x28); ++i) {
            const auto rule = item(fly + 0x28, i);
            const auto stick = filter(rule, 0), rest = filter(rule, 104);
            if (stick != 0 && rest != 0 && mem<float>(stick + 4) > 0) {
                g_rules.to_wall = rule + 0x1C;
                g_rules.to_wall_time = rest + 8;
            }
        }
    }
    if (const auto dive = entry(shared + 0x18, to_hash("Jump_Dive_Fall")); dive != 0) {
        for (int i = 0; i < size_of(dive + 0x50); ++i) {
            const auto rule = item(dive + 0x50, i);
            if (mem<uint32_t>(rule + 0x24) == to_hash("Idle_Walk_Run")) {
                const auto to = mem<uint32_t>(rule + 0x1C);
                (to == to_hash("DiveToRoll") ? g_rules.dive_roll : g_rules.dive_flat) = rule + 0x1C;
            }
        }
    }
    log_line("rules: wall run %d%d, to the wall %d, dive %d%d", g_rules.end_a != 0, g_rules.end_b != 0, g_rules.to_wall != 0, g_rules.dive_roll != 0, g_rules.dive_flat != 0);
}

// ---------------------------------------------------------------------------------------------
// Running on walls. The game has the run, its animations and its jumps already, but only for 1.5 s, straight up and from a few
// places. Here a swing that ends at a wall becomes a run up the wall, one along a wall a run beside it that slowly sinks. Crawling itself
// (surface, edges, corners) stays with the game, only the direction he looks to is given to it.

struct transition_t {
    int action;
    uint32_t state;
    int message;
    uint32_t param;
};

struct {
    bool wanted = false;  // ordered, not yet on the wall
    bool active = false;
    float time = 0, since = 9;  // since the last run
    float elevation = 0;  // direction on the wall: 90 = up, 0 = to the side
    float side = 1;       // 1 = to the right when one looks at the wall from outside
    float sideways = 0;   // seconds of running to the side
    float speed = 0;      // measured
    vec last, normal, heading;
    bool thrown = false;
    uint32_t before = 0;  // state in the picture before
    float in_state = 0;
    transition_t stays{1, 0, 0, 0};  // what the game answers while nothing changes
} g_run;

struct {
    bool on = false;
    float still = 0;      // seconds without the stick
    float away = 0;       // seconds in another state than running
    float pace = 1;       // how much faster than the run of the game
    float wall = 0;       // > 0: he has just hopped at a wall, no button needed
    bool jumped = false;
    vec last;
    float stuck = 0;
    float again = 0;      // seconds until the next hop at a wall
    float asked = 0;      // > 0: the button was pressed a moment before he ran
    const char *blocked = nullptr;  // why he does not hop, for the log
    vec hop;
    bool hopped = true;
} g_sprint;

bool wall_at(vec from, vec direction, float reach, vec &normal, float &distance)
{
    vec point, n;
    if (!ray(from, from + direction * reach, point, n) || std::abs(n.y) > 0.35f || dot(n, direction) > -0.2f) {
        return false;
    }
    const vec high = from + vec{0, 1.3f, 0};
    vec p2, n2;
    if (!ray(high, high + direction * (reach + 0.6f), p2, n2) || std::abs(n2.y) > 0.35f) {
        return false;
    }
    normal = unit({n.x, 0, n.z});
    distance = length(point - from);
    return true;
}

// From a swing, or from the air with the button for the web held: is there a wall to run on?
void look_for_wall(const hero_t &h, transition_t *result)
{
    if (!g_cfg.wall_run || result->action == 0 || g_run.since < 0.4f || g_run.in_state < 0.12f || !(h.down(SWING_BUTTON) || g_sprint.wall > 0) || g_rules.to_wall == 0 || spider_combat::kicks()) {
        return;
    }
    const vec v = h.velocity(), at = h.at(), stick = h.stick();
    // After a hop out of the sprint the way he wanted counts: a wall he touches already has taken his speed away
    const bool hops = g_sprint.wall > 0;
    const vec flat = hops ? vec{g_sprint.hop.x, 0, g_sprint.hop.z} : vec{v.x, 0, v.z};
    const float speed = length(flat);
    if (speed < 7.0f || length(stick) < 0.4f) {
        return;
    }
    const vec way = flat * (1 / speed), right{way.z, 0, -way.x};
    vec n;
    float distance = 0;
    const bool ahead = wall_at(at, way, 1.3f + speed * 0.034f, n, distance);
    if (!ahead && !wall_at(at, right, 1.0f, n, distance) && !wall_at(at, right * -1, 1.0f, n, distance)) {
        return;
    }
    if (g_sprint.wall > 0 && ahead && distance > 0.8f) {
        return;  // from further away the game loses the wall again while he turns to it: 0.72 to 0.81 m held in every test, 0.84 m and more never
    }
    const float into = -dot(flat, n), towards = -dot(stick, n) / length(stick);
    const vec along = flat + n * into;
    const bool beside = length(along) > into * 1.3f;
    if (towards < (beside ? 0.2f : 0.35f)) {
        return;  // he only runs where the stick points at the wall
    }
    vec point, normal;
    if (g_sprint.wall <= 0 && ray(at, at - vec{0, 2.2f, 0}, point, normal)) {
        return;
    }
    const auto id = mem<uint32_t>(h.name == SWING ? 0x00958454 : 0x009584A8);
    if (!tcall<bool>(0x006B0EB0, h.node, id, false)) {
        log_line("wall %.2f m away, but the game refuses it (%s)", num(distance), h.name == SWING ? "swing" : "air");
        return;
    }
    const vec outside_right = cross({0, 1, 0}, n * -1);
    g_run.wanted = true;
    g_run.time = 0;
    g_run.sideways = 0;
    g_run.normal = n;
    g_run.side = dot(along, outside_right) >= 0 ? 1.0f : -1.0f;
    g_run.elevation = beside ? std::clamp(std::atan2(v.y, length(along)) * 180 / PI, 0.0f, 25.0f) : 90;
    log_line("%s, wall %.2f m, %.1f m/s, into %.1f, along %.1f", beside ? "runs beside the wall" : "runs up the wall", num(distance), num(speed), num(into), num(length(along)));
    result->action = 0;
    result->state = mem<uint32_t>(0x00958364);
    result->message = 0x4B;
    result->param = 0;
}

bool find_hero(uint32_t self, hero_t &h)
{
    h.actor = mem<uint32_t>(self + 0x18);
    if (h.actor == 0 || h.actor != hero()) {
        return false;
    }
    const auto core = vcall<uint32_t>(h.actor, 0x48);
    h.node = core != 0 ? tcall<uint32_t>(0x006A3390, core, static_cast<uint32_t>(to_hash("hero")), 0) : 0;
    const auto machine = mem<uint32_t>(self + 0x0C);
    h.state = machine != 0 ? mem<uint32_t>(machine + 0x10) : 0;
    h.pad = mem<uint32_t>(h.actor + 0x8C);
    if (h.node == 0 || h.state == 0 || h.pad == 0 || mem<int>(h.pad + 0x420) == 2) {  // 2 = Venom or Carnage
        return false;
    }
    h.als = mem<uint32_t>(mem<uint32_t>(h.node + 0x20) + 0x1C);
    tcall<uint32_t>(0x006BD4D0, h.state, &h.name);
    return h.als != 0;
}

float approach(float value, float goal, float most) { return value + std::clamp(goal - value, -most, most); }

using wallrun_t = void(__fastcall *)(uint32_t, uint32_t, float);
wallrun_t g_wallrun = nullptr;

// Instead of plr_loco_crawl_state::update_wallrun. It measures how far he has turned from where he began (+0x38) and how long he
// runs (+0x1C), slows him down with the time and ends the run by that. Both get other values for the length of the call.
void __fastcall update_wallrun(uint32_t self, uint32_t, float dt)
{
    hero_t h;
    h.actor = tcall<uint32_t>(0x006BD4B0, self);
    if (!g_run.active || h.actor == 0 || h.actor != hero()) {
        g_wallrun(self, 0, dt);
        return;
    }
    auto &time = mem<float>(self + 0x1C);
    auto &start = mem<vec>(self + 0x38);
    const float real = time;
    const vec z = h.row(2), y = h.row(1);
    const float most = g_run.elevation > 50 ? UP_SECONDS : SIDE_SECONDS;
    const bool over = g_run.time > most;
    start = over ? unit(cross(y, z)) : z;
    // The factor of the speed falls from 1 to 0.7 with the time; a long run ends slower than it began
    const float tired = std::clamp((g_run.time - most * 0.55f) / (most * 0.45f), 0.0f, 1.0f);
    time = real > 0.12f ? std::max(0.13f, tired * 1.2f) : real;
    mem<float>(self + 0x34) = 0;
    g_wallrun(self, 0, dt);
    time = real;
}

// Where the camera looks, flat
bool view(vec &front, vec &right)
{
    const auto camera = tcall<uint32_t>(0x00514A50, mem<uint32_t>(0x009682E0), 0);
    if (camera == 0 || mem<uint32_t>(camera + 0x14) == 0) {
        return false;
    }
    const auto *m = &mem<float>(mem<uint32_t>(camera + 0x14));
    front = {m[8], 0, m[10]};
    if (length(front) < 0.2f) {
        return false;
    }
    front = unit(front);
    right = {front.z, 0, -front.x};
    return true;
}

void steer(const hero_t &h, float dt)
{
    const vec n = h.row(1), at = h.at();
    if (std::abs(n.y) > 0.5f) {
        g_run.active = false;  // on the roof or below a ledge
        return;
    }
    const vec up = unit(vec{0, 1, 0} - n * n.y), right = cross(up, n * -1);
    const vec stick = h.stick();
    const float size = length(stick);
    if (size > 0.3f) {
        // On a wall the game turns the stick into it: away from the player is up. Beside the wall it means the street, as before
        float into = dot(stick, up) / size, along = dot(stick, right) / size;
        if (vec front, aside; g_run.elevation < 50 && view(front, aside)) {
            const vec world = front * into + aside * along;
            into = -dot(world, n);
            along = dot(world, right);
        }
        const float angle = std::atan2(std::max(into, 0.0f), std::abs(along)) * 180 / PI;
        const bool goes_up = angle > (g_run.elevation > 50 ? 42.0f : 62.0f);
        if (!goes_up && std::abs(along) > 0.25f) {
            const float side = along > 0 ? 1.0f : -1.0f;
            if (g_run.elevation > 50) {
                g_run.side = side;
            } else if (side * g_run.side < 0) {
                g_run.side = side;  // turns round on the wall
            }
        }
        if (goes_up) {
            g_run.elevation = approach(g_run.elevation, 90, 200 * dt);
        } else {
            // A bow: up a little, level, then he sinks more and more
            g_run.sideways += dt;
            const float bow = 14 - 16 * std::min(g_run.sideways, 2.6f);
            g_run.elevation = approach(g_run.elevation, std::max(bow, -26.0f) + angle * 0.25f, 170 * dt);
        }
    }
    const float e = g_run.elevation * PI / 180;
    const vec heading = unit(right * (std::cos(e) * g_run.side) + up * std::sin(e));
    g_run.heading = heading;
    g_run.normal = n;
    turn_to(h, heading, n);
    g_run.speed += (length(at - g_run.last) / std::max(dt, 0.001f) - g_run.speed) * std::min(dt * 8, 1.0f);
    g_run.last = at;
}

// After the jump off the wall: on along the street, so that the next web catches him in full flight
void throw_off(const hero_t &h)
{
    const bool beside = g_run.elevation < 50;
    const vec flat = unit({g_run.heading.x, 0, g_run.heading.z}, {});
    const vec n = unit({g_run.normal.x, 0, g_run.normal.z});
    const vec speed = beside ? flat * 14 + n * 6.5f + vec{0, 11, 0} : n * 7 + vec{0, 14, 0};  // the game makes it half as much again
    h.set_velocity(speed);
    if (beside) {
        turn_to(h, unit(flat * 0.92f + n * 0.4f), {0, 1, 0});
    }
    log_line("jumps off the wall after %.2f s, %s, %.1f m/s on the wall", num(g_run.time), beside ? "beside" : "up", num(g_run.speed));
}

void run_on_walls(const hero_t &h, transition_t *result, float dt)
{
    g_run.since += dt;
    g_run.in_state = h.name == g_run.before ? g_run.in_state + dt : 0;
    const bool on_wall = h.name == CRAWL;
    if (g_run.active && !on_wall) {
        g_run.active = false;
        g_run.since = 0;
        if (h.name == JUMP) {
            throw_off(h);
        }
    }
    g_run.before = h.name;
    if (result->action != 0) {
        g_run.stays = *result;
    } else if (on_wall && g_run.in_state < 0.25f && (g_run.wanted || g_run.active) && result->state != JUMP) {
        // From the ground to the wall he turns within a few pictures. Half way the game takes him for standing and lets go
        log_line("stays on the wall, not to %08X message %d", result->state, result->message);
        *result = g_run.stays;
    }
    if (on_wall) {
        const auto anim = h.anim();
        if (g_run.wanted) {
            g_run.time += dt;
            if (anim == WALL_RUN) {
                g_run.wanted = false;
                g_run.active = true;
                g_run.time = 0;
                g_run.last = h.at();
            } else if (g_run.time > 0.4f) {
                g_run.wanted = false;
                log_line("the run did not begin, animation %08X", anim);
            }
        } else if (anim != WALL_RUN) {
            if (g_run.active) {
                log_line("the run ends after %.2f s, %.1f m/s", num(g_run.time), num(g_run.speed));
                g_run.active = false;
                g_run.since = 0;
            }
        } else if (!g_run.active) {  // begun by the game itself
            g_run.active = true;
            g_run.time = 0;
            g_run.sideways = 0;
            g_run.elevation = 90;
            g_run.last = h.at();
        }
        if (g_run.active && dt > 0) {
            g_run.time += dt;
            steer(h, dt);
        }
    } else if (h.name == SWING || h.name == JUMP) {
        if (!g_run.wanted) {
            look_for_wall(h, result);
        } else if ((g_run.time += dt) > 0.3f) {
            g_run.wanted = false;
        }
    } else {
        g_run.wanted = false;
    }
    // The way from the air to the wall leads at once into the run while one is wanted
    if (g_rules.to_wall != 0) {
        mem<uint32_t>(g_rules.to_wall) = g_run.wanted ? WALL_RUN : to_hash("Crawl_R");
        mem<float>(g_rules.to_wall_time) = g_run.wanted ? 1e9f : 0.0f;
    }
}

// ---------------------------------------------------------------------------------------------
// The landing of a hero. After a high fall the original lets him roll, from 50 m on he falls flat on his belly. The pose takes the place of the roll only.

struct {
    float top = 0;      // where the fall began
    bool falls = false;
    bool ready = false;
    float down = 0;     // speed of the fall
} g_fall;

void hero_landing(const hero_t &h)
{
    const vec at = h.at(), v = h.velocity();
    const float stick = length(h.stick());
    if (h.name == JUMP) {
        if (!g_fall.falls || v.y > 0.5f) {  // exactly 0 in the step in which he touches the ground
            g_fall.top = at.y;
        }
        g_fall.falls = true;
        g_fall.down = v.y;
        const float deep = g_fall.top - at.y;
        g_fall.ready = g_cfg.landing && deep > FALL_FOR_POSE && stick < 0.2f;
    } else {
        if (g_fall.falls && g_fall.ready && h.name == RUN && g_fall.top - at.y > FALL_FOR_POSE) {
            const auto anim = h.anim();
            const bool plain = anim == LAND_IDLE;
            if (plain && motion::land_like_a_hero(POSE_SECONDS)) {
                const vec z = h.row(2), x = h.row(0), fist = at + x * 0.16f + z * 0.46f;
                const float ground = at.y - 0.8f;
                spider_combat::stagger(at.x, at.y, at.z);
                finisher::dust(fist.x, ground + 0.05f, fist.z, 13, 5.5f, 0.27f);
                if (const float loud = static_cast<float>(modern_ini::get_int("SpiderMoves", "LandingSound", 100)) / 100; loud > 0) {  // a dull thud
                    finisher::play_sound(to_hash("IMP_Bodyfall_3"), 0.9f * loud, 0.7f);
                    finisher::play_sound(to_hash("IMP_Bodyfall_2"), 1.2f * loud, 0.8f);
                }
                log_line("lands like a hero after %.1f m, %.1f m/s", num(g_fall.top - at.y), num(g_fall.down));
            } else {
                log_line("no pose: animation %08X", anim);
            }
        }
        if (g_fall.falls) {
            log_line("end of the fall: from %.1f to %.1f m, ready %d (%d), state %08X, animation %08X, stick %.2f", num(g_fall.top), num(at.y), g_fall.ready, g_cfg.landing, h.name, h.anim(), num(stick));
        }
        g_fall.falls = g_fall.ready = false;
    }
    if (g_rules.dive_roll != 0) {
        mem<uint32_t>(g_rules.dive_roll) = g_fall.ready ? LAND_IDLE : static_cast<uint32_t>(to_hash("DiveToRoll"));
    }
}

// ---------------------------------------------------------------------------------------------

// ---------------------------------------------------------------------------------------------
// Swinging and flying. The game picks the way he leaves a web by the angle alone, so in the same rhythm it is always the same
// somersault. Which one an angle leads to is dealt anew for every web, never the same twice, and his legs take another posture.
// The tricks on the buttons are only drawn (motion.cpp): speed and height stay as they are, so no race gets easier.

struct {
    uint32_t flips[3]{}, normal = 0, second = 0;  // where the rules lead
    uint32_t shared = 0;
} g_exits;

struct {
    uint32_t seed = 0;
    float swing = 0;       // seconds on this web
    int legs = -1;
    int last_exit = -1, last_trick = -1;
    bool on_web = false;
    bool down[4]{};
    std::string pads[4];
    int keys[4]{};
    float air = 0;
} g_show;

float chance()
{
    if (g_show.seed == 0) {
        g_show.seed = GetTickCount() | 1;
    }
    g_show.seed = g_show.seed * 1664525 + 1013904223;
    return static_cast<float>(g_show.seed >> 8 & 0xFFFF) / 65536.0f;
}

constexpr uint32_t FLIPS[]{to_hash("JumpFromSwingFlip1"), to_hash("JumpFromSwingFlip2"), to_hash("JumpFromSwingFlip3")};

void find_exits()
{
    if (g_exits.shared == g_rules.shared) {
        return;
    }
    g_exits = {};
    g_exits.shared = g_rules.shared;
    if (const auto leave = entry(g_rules.shared + 0x18, to_hash("Jump_From_Swing")); leave != 0) {
        int n = 0;
        for (int i = 0; i < size_of(leave + 0x64); ++i) {
            const auto rule = item(leave + 0x64, i);
            const auto to = mem<uint32_t>(rule + 0x1C);
            if (n < 3 && (to == FLIPS[0] || to == FLIPS[1] || to == FLIPS[2])) {
                g_exits.flips[n++] = rule + 0x1C;
            } else if (to == to_hash("JumpFromSwingNormal2")) {
                g_exits.normal = rule + 0x1C;
            }
        }
    }
    if (const auto twice = entry(g_rules.shared + 0x18, to_hash("Jump_Double")); twice != 0 && size_of(twice + 0x64) > 0) {
        g_exits.second = item(twice + 0x64, 0) + 0x1C;
    }
    log_line("exits: %d%d%d %d, second jump %d", g_exits.flips[0] != 0, g_exits.flips[1] != 0, g_exits.flips[2] != 0, g_exits.normal != 0, g_exits.second != 0);
}

void deal_exit()
{
    if (g_exits.flips[2] == 0) {
        return;
    }
    // One for all angles, another one than last time; the flat exit stays in one of three cases
    const int next = (g_show.last_exit + 1 + static_cast<int>(chance() * 2)) % 3;
    g_show.last_exit = next;
    for (const auto rule : g_exits.flips) {
        mem<uint32_t>(rule) = FLIPS[next];
    }
    if (g_exits.normal != 0) {
        mem<uint32_t>(g_exits.normal) = chance() < 0.34f ? static_cast<uint32_t>(to_hash("JumpFromSwingNormal2")) : FLIPS[next];
    }
    if (g_exits.second != 0) {
        mem<uint32_t>(g_exits.second) = chance() < 0.5f ? to_hash("LaunchDoubleJump") : to_hash("LaunchDoubleJumpRev");
    }
}

bool room_below(const hero_t &h, float metres)
{
    vec point, normal;
    const vec at = h.at();
    return !ray(at, at - vec{0, metres, 0}, point, normal);
}

void show(const hero_t &h, float dt)
{
    if (g_cfg.variety) {
        find_exits();
        if (h.name == SWING) {
            if (!g_show.on_web) {
                g_show.on_web = true;
                g_show.swing = 0;
                deal_exit();
                g_show.legs = (g_show.legs + 1 + static_cast<int>(chance() * 4)) % 5;  // 4 = the legs of the game
            }
            g_show.swing += dt;
            const auto anim = h.anim();
            static constexpr uint32_t PLAIN[]{to_hash("Swing_Cycle_A"), to_hash("ForwardToSwing"), to_hash("FrontRightSideToSwing"), to_hash("FrontLeftSideToSwing"), to_hash("RightSideToSwing"), to_hash("LeftSideToSwing")};
            const bool plain = std::find(std::begin(PLAIN), std::end(PLAIN), anim) != std::end(PLAIN);
            const float fast = std::clamp((length(h.velocity()) - 6) / 14, 0.0f, 1.0f);
            const float in = std::clamp((g_show.swing - 0.35f) / 0.35f, 0.0f, 1.0f);
            if (const float bend = spider_combat::loop_bend(); bend >= 0) {
                motion::loop_legs(bend);
            } else {
                motion::swing_legs(g_show.legs < 4 ? g_show.legs : -1, plain && g_show.legs < 4 ? 0.8f * in * fast : 0.0f);
            }
        } else {
            if (g_show.on_web) {
                motion::swing_legs(-1, 0);
            }
            g_show.on_web = false;
        }
    }

    // Tricks: only in a free flight
    const bool flies = h.name == JUMP && mem<uint8_t>(h.state + 0x84) == 0 && !focus::in_fight();
    g_show.air = flies ? g_show.air + dt : 0;
    const bool front = GetForegroundWindow() != nullptr && [] { DWORD p = 0; GetWindowThreadProcessId(GetForegroundWindow(), &p); return p == GetCurrentProcessId(); }();
    bool any = false;
    for (int i = 0; i < 4; ++i) {
        const bool down = (!g_show.pads[i].empty() && gamepad_button_down(g_show.pads[i].c_str())) || (front && g_show.keys[i] != 0 && (GetAsyncKeyState(g_show.keys[i]) & 0x8000) != 0);
        any = any || down;
        if (down && !g_show.down[i] && g_cfg.tricks && flies && g_show.air > 0.05f && mem<bool>(h.pad + 0x3DC)) {
            const float fall = -h.velocity().y;
            if (room_below(h, 4 + std::max(fall, 0.0f) * 0.8f) && motion::trick(i)) {
                log_line("trick %d", i);
            }
        }
        g_show.down[i] = down;
    }
    if (motion::trick_running()) {
        if (!any) {
            motion::trick_hold(false);
        }
        const float fall = -h.velocity().y;
        if (!flies || h.down(0x80) || (fall > 0 && !room_below(h, 1.5f + fall * 0.3f))) {
            motion::trick_stop();
        }
    }
}

// ---------------------------------------------------------------------------------------------
// The dive, only on a button. The game has the animation for one case: he drops off an edge without a jump. That one stays as it is.
// Who dives for long enough takes a little of the speed into the next swing.

constexpr float DIVE_PULL = 11, DIVE_FASTEST = 58;      // m/s2 on top of the fall, only when asked for
constexpr float DIVE_COUNTS = 0.9f, DIVE_FULL = 2.2f;   // seconds of diving for the first bit of push, for all of it
constexpr float DIVE_GIVES = 9, DIVE_LIMIT = 46;        // m/s

struct {
    bool on = false;
    float time = 0;
    float away = 9;       // seconds since it ended
    float push = 0;       // m/s still to be given to the swing
    bool down = false;    // the button
    std::string pad;
    int key = 0;
} g_dive;

bool game_is_in_front()
{
    DWORD p = 0;
    return GetForegroundWindow() != nullptr && GetWindowThreadProcessId(GetForegroundWindow(), &p) != 0 && p == GetCurrentProcessId();
}

void end_dive(const char *why)
{
    if (g_dive.on) {
        log_line("dive ends after %.2f s: %s", num(g_dive.time), why);
        g_dive.on = false;
        g_dive.away = 0;
    }
}

// The camera of the game stays far behind in a fall. This one keeps close above him; the player still turns it
void dive_camera(const hero_t &h, float fall)
{
    static vec front;
    if (vec now, right; view(now, right)) {
        front = now;  // steep from above it has no direction, then the last one stays
    }
    if (!g_cfg.dive_camera || g_dive.time < 0.18f || length(front) < 0.5f || !room_below(h, 3 + fall * 0.4f)) {
        return;
    }
    const float away = 2.9f + std::clamp((fall - 12) / 30, 0.0f, 1.0f) * 0.5f;
    const vec at = h.at(), back = unit(front * -0.8f + vec{0, 0.6f, 0});
    vec point, normal;
    const float room = ray(at, at + back * (away + 0.6f), point, normal) ? length(point - at) - 0.6f : away;
    if (room < 1.8f) {
        return;  // a wall right behind him
    }
    const vec eye = at + back * std::min(room, away), to = at + front * 0.35f - vec{0, 0.7f, 0};
    finisher::show_from(&eye.x, &to.x);
}

void dive(const hero_t &h, bool pressed, float dt)
{
    auto &d = g_dive;
    const vec v = h.velocity();
    d.away += dt;
    const auto anim = mem<uint32_t>(h.als + 0x18 + 0x30);
    const bool own = anim != 0 && mem<uint32_t>(anim + 8) == to_hash("Jump_Dive_Fall");  // the dive of the game
    const bool flies = h.name == JUMP && mem<uint8_t>(h.state + 0x84) == 0;
    if (!d.on) {
        const bool can = flies && !motion::trick_running() && !focus::in_fight() && mem<bool>(h.pad + 0x3DC);
        if (pressed && can && v.y < 9 && room_below(h, 7)) {
            d.on = true;
            d.time = 0;
            if (!own) {  // it also decides about the landing
                mem<uint8_t>(h.state + 0x81) = 1;
                tcall<void>(0x00689D80, mem<uint32_t>(h.node + 0x20), static_cast<uint32_t>(to_hash("Jump_Dive_Fall")), 0u, 1u, 0u, 0u);
            }
            h.set_velocity({v.x, std::min(v.y - 5, -7.0f), v.z});
            finisher::play_sound(to_hash("SPI_Leap_Long_1"), 0.8f, 0.9f);
            log_line("dive%s, %.1f m/s down", own ? " after an edge" : "", num(-v.y));
        }
    } else if (!flies) {
        if (h.name == SWING && d.time > DIVE_COUNTS) {
            d.push = DIVE_GIVES * std::clamp(0.35f + 0.65f * (d.time - DIVE_COUNTS) / (DIVE_FULL - DIVE_COUNTS), 0.0f, 1.0f);
            log_line("the swing gets %.1f m/s", num(d.push));
        }
        end_dive(h.name == SWING ? "web" : "ground");
    } else {
        d.time += dt;
        if (v.y > -DIVE_FASTEST) {
            h.set_velocity({v.x, v.y - DIVE_PULL * dt, v.z});
        }
        const float fall = -v.y;
        if (v.y > 1 || motion::trick_running()) {
            end_dive("flies up");
        } else {
            dive_camera(h, fall);
        }
    }
    // Not at once: while the web carries him through the bow
    if (d.push > 0) {
        if (h.name != SWING) {
            d.push = 0;
        } else if (g_show.swing > 0.2f) {
            const float speed = length(v), give = std::min(d.push, DIVE_GIVES * dt / 0.55f);
            if (speed > 4 && speed < DIVE_LIMIT) {
                h.set_velocity(v * ((speed + give) / speed));
            }
            d.push = d.push - give < 0.01f ? 0.0f : d.push - give;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// The sprint: one press while he runs, on until he stops. The run of the game goes faster (its own clock for this figure), the drawn
// one is another (motion.cpp). A wall in front of him does not stop him: he runs on up it.

constexpr float SPRINT_PACE = 1.5f;

// The clock of one figure, as the scripts of the game change it
void set_pace(uint32_t actor, float pace)
{
    if (!vcall<bool>(actor, 0x10C)) {
        if (pace <= 1) {
            return;
        }
        tcall<void>(0x004DBA10, actor);
    }
    const auto clock = vcall<uint32_t>(actor, 0x110);
    static float s_mine = 1;
    if (clock == 0) {
        return;
    }
    auto &value = mem<float>(clock + 0x0C);
    if (std::abs(value - s_mine) < 0.001f || std::abs(value - 1) < 0.001f) {  // someone else's slow motion goes first
        value = s_mine = pace;
    }
}

void end_sprint(const hero_t &h, const char *why)
{
    if (g_sprint.on) {
        log_line("sprint ends: %s", why);
    }
    g_sprint.on = false;
    g_sprint.pace = 1;
    set_pace(h.actor, 1);
    motion::sprint(false);
}

void sprint(const hero_t &h, bool pressed, transition_t *result, float dt)
{
    auto &p = g_sprint;
    const vec stick = h.stick();
    const bool runs = h.name == RUN;
    p.wall = std::max(p.wall - dt, 0.0f);
    p.again = std::max(p.again - dt, 0.0f);
    // Pressed together with the stick or while he still gets up: it counts as soon as he runs
    p.asked = h.name == JUMP || h.name == SWING || h.name == CRAWL ? 0.0f : pressed ? 0.35f : std::max(p.asked - dt, 0.0f);
    if (!p.on) {
        if (p.asked > 0 && runs && length(stick) > 0.5f && !focus::in_fight() && mem<bool>(h.pad + 0x3DC)) {
            p.on = true;
            p.still = p.away = 0;
            p.pace = 1;
            p.jumped = false;
            p.asked = p.again = p.stuck = 0;
            p.blocked = nullptr;
            p.last = {};
            finisher::play_sound(to_hash("SPI_Leap_Short_1"), 0.7f, 0.9f);
            log_line("sprint");
        } else {
            return;
        }
    }
    p.still = length(stick) < 0.3f ? p.still + dt : 0;
    p.away = runs ? 0 : p.away + dt;
    if (p.still > 0.18f && runs) {
        return end_sprint(h, "stands");
    }
    if (h.name == SWING || focus::in_fight() || p.away > 1.6f) {
        return end_sprint(h, h.name == SWING ? "web" : p.away > 1.6f ? "somewhere else" : "fight");
    }
    if (!runs) {
        set_pace(h.actor, 1);
        motion::sprint(false);
        if (h.name == JUMP && p.wall > 0 && !p.hopped) {
            p.hopped = p.jumped = true;
            h.set_velocity(p.hop);
        }
        if (h.name == JUMP && !p.jumped && p.wall <= 0) {  // what he has he takes along
            p.jumped = true;
            const vec v = h.velocity(), way = unit({stick.x, 0, stick.z}, h.row(2));
            if (const float speed = dot(v, way); speed > 2 && speed < 12.5f) {
                h.set_velocity(v + way * (12.5f - speed));
            }
        }
        return;
    }
    p.jumped = false;
    const vec here = h.at();
    p.stuck = dt > 0 && length(here - p.last) < 2.5f * dt ? p.stuck + dt : 0;
    p.last = here;
    if (p.stuck > 0.9f) {  // longer than the pause between two hops: a wall gets a second try
        p.stuck = 0;
        return end_sprint(h, "something in the way");
    }
    p.pace = approach(p.pace, SPRINT_PACE, dt * 1.6f);
    set_pace(h.actor, p.pace);
    motion::sprint(true);
    if (!g_cfg.wall_run || result->action == 0) {
        return;
    }
    vec n;
    float distance = 0;
    const vec at = h.at(), ahead = unit({h.row(2).x, 0, h.row(2).z});
    if (p.again <= 0 && wall_at(at, ahead, 2.3f, n, distance) && dot(ahead, n) < -0.5f && dot(stick, n) < -0.35f * length(stick)) {
        vec point, normal;
        // Half a metre in front of the wall, also when he comes at an angle
        if (const vec foot = at + ahead * distance + n * 0.5f; ray(foot, foot + vec{0, 6, 0}, point, normal)) {
            if (p.blocked == nullptr) {
                p.blocked = "a roof above";
                log_line("sprint: no hop, %s %.1f m up, wall %.2f m", p.blocked, num(point.y - at.y), num(distance));
            }
            return;  // a roof above the door
        }
        p.blocked = nullptr;
        // One hop off the ground, look_for_wall does the rest: on the ground the game lets go of the wall at once
        p.wall = 0.45f;
        p.again = 0.7f;
        p.stuck = 0;
        p.hop = ahead * 10 + vec{0, 6.5f, 0};
        p.hopped = false;
        // As dodge.cpp does it from the ground
        if (const auto combat = mem<uint32_t>(h.node + 0x2C); combat != 0) {
            vcall<void>(combat, 0xBC);  // the chosen next attack
        }
        tcall<void>(0x0068A7F0, h.node, 2, 0);
        mem<uint8_t>(h.node + 0x7C) = 0;
        result->action = 0;
        result->state = JUMP;
        result->message = 0x4B;
        result->param = 0;
        log_line("sprint: up the wall, %.2f m away", num(distance));
    }
}

void dive_and_sprint(const hero_t &h, transition_t *result, float dt)
{
    const bool down = (!g_dive.pad.empty() && gamepad_button_down(g_dive.pad.c_str())) || (g_dive.key != 0 && game_is_in_front() && (GetAsyncKeyState(g_dive.key) & 0x8000) != 0);
    const bool pressed = down && !g_dive.down;
    g_dive.down = down;
    if (g_cfg.dive) {
        dive(h, pressed, dt);
    }
    if (g_cfg.sprint) {
        sprint(h, pressed, result, dt);
    }
}

// ---------------------------------------------------------------------------------------------

using transition_fn = transition_t *(__fastcall *)(uint32_t, uint32_t, transition_t *, float);
transition_fn g_transition = nullptr;

transition_t *__fastcall check_transition(uint32_t self, uint32_t, transition_t *out, float dt)
{
    auto *result = g_transition(self, 0, out, dt);
    const auto actor = mem<uint32_t>(self + 0x18);
    if (actor == 0 || actor != hero() || !std::isfinite(dt)) {
        return result;
    }
    if (hero_t h; g_cfg.enabled && find_hero(self, h)) {
        find_rules(h.als);
        run_on_walls(h, result, dt);
        hero_landing(h);
        show(h, dt);
        dive_and_sprint(h, result, dt);
        race_times::step();
        spider_combat::step(h.name, h.node, h.pad, dt, result);
    }
    const auto core = vcall<uint32_t>(actor, 0x48);
    const auto node = core != 0 ? tcall<uint32_t>(0x006A3390, core, static_cast<uint32_t>(to_hash("hero")), 0) : 0;
    const auto machine = mem<uint32_t>(self + 0x0C);
    const auto state = machine != 0 ? mem<uint32_t>(machine + 0x10) : 0;
    if (node == 0 || state == 0) {
        return result;
    }
    const auto als = mem<uint32_t>(mem<uint32_t>(node + 0x20) + 0x1C);
    if (g_test.dump) {
        g_test.dump = false;
        dump(als);
    }
    if (g_test.log) {
        if (g_test.file == nullptr) {
            g_test.file = std::fopen((modern_ini::exe_dir() + "moves.csv").c_str(), "w");
            std::fprintf(g_test.file, "t,dt,state,als,cat,x,y,z,vx,vy,vz,ux,uy,uz,fx,fy,fz,sx,sy,sz,jump,loco,dev\n");
        }
        uint32_t name = 0;
        tcall<uint32_t>(0x006BD4D0, state, &name);
        g_test.time += dt;
        const auto als_state = mem<uint32_t>(als + 0x18 + 0x30);
        const auto *m = &mem<float>(mem<uint32_t>(actor + 0x14));
        const auto *v = &mem<float>(mem<uint32_t>(mem<uint32_t>(node + 0x28) + 0x1C) + 0x20);
        const auto pad = mem<uint32_t>(actor + 0x8C);
        const auto *stick = &mem<float>(pad + 0x3E0);
        std::fprintf(g_test.file, "%.3f,%.4f,%08X,%08X,%08X,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%d,%.3f\n", num(g_test.time), num(dt), name, als_state != 0 ? mem<uint32_t>(als_state + 4) : 0,
                     als_state != 0 ? mem<uint32_t>(als_state + 8) : 0, num(m[12]), num(m[13]), num(m[14]), num(v[0]), num(v[1]), num(v[2]), num(m[4]), num(m[5]), num(m[6]), num(m[8]), num(m[9]), num(m[10]), num(stick[0]), num(stick[1]), num(stick[2]),
                     mem<int>(node + 0x50), mem<int>(pad + 0xC), name == static_cast<uint32_t>(to_hash("crawl")) ? num(mem<float>(state + 0x34)) : -9.0);
        std::fflush(g_test.file);
    }
    return result;
}

template <typename Function>
bool wrap_slot(uint32_t address, Function replacement, Function &original)
{
    auto *slot = reinterpret_cast<Function *>(address);
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
        return false;
    }
    original = *slot;
    *slot = replacement;
    VirtualProtect(slot, sizeof(*slot), old, &old);
    return true;
}

}  // namespace

void spider_moves_patch()
{
    const auto words = test_words();
    g_test.log = words.find("log") != std::string::npos;
    g_test.dump = words.find("dump") != std::string::npos;
    g_cfg.enabled = modern_ini::get_int("SpiderMoves", "Enabled", 1) != 0;
    g_cfg.wall_run = modern_ini::get_int("SpiderMoves", "WallRun", 1) != 0;
    g_cfg.landing = modern_ini::get_int("SpiderMoves", "HeroLanding", 1) != 0;
    g_cfg.variety = modern_ini::get_int("SpiderMoves", "Variety", 1) != 0;
    g_cfg.tricks = modern_ini::get_int("SpiderMoves", "Tricks", 1) != 0;
    g_cfg.dive = modern_ini::get_int("SpiderMoves", "Dive", 1) != 0;
    g_cfg.dive_camera = modern_ini::get_int("SpiderMoves", "DiveCamera", 1) != 0;
    g_cfg.sprint = modern_ini::get_int("SpiderMoves", "Sprint", 1) != 0;
    g_cfg.log = modern_ini::get_int("SpiderMoves", "Log", 0);
    g_dive.pad = modern_ini::get_string("SpiderMoves", "DiveSprintButton", "l3");
    if (const auto key = modern_ini::get_string("SpiderMoves", "DiveSprintKey", "3"); key.size() == 1 && std::isalnum(static_cast<unsigned char>(key[0])) != 0) {
        g_dive.key = std::toupper(static_cast<unsigned char>(key[0]));
    }
    constexpr const char *NAMES[]{"TrickFlip", "TrickBack", "TrickLeft", "TrickRight"}, *PADS[]{"dpad_up", "dpad_down", "dpad_left", "dpad_right"}, *KEYS[]{"G", "K", "J", "H"};
    for (int i = 0; i < 4; ++i) {
        g_show.pads[i] = modern_ini::get_string("SpiderMoves", (std::string{NAMES[i]} + "Button").c_str(), PADS[i]);
        const auto key = modern_ini::get_string("SpiderMoves", (std::string{NAMES[i]} + "Key").c_str(), KEYS[i]);
        g_show.keys[i] = key.size() == 1 && std::isalnum(static_cast<unsigned char>(key[0])) != 0 ? std::toupper(static_cast<unsigned char>(key[0])) : 0;
    }
    if (!g_cfg.enabled && words.empty()) {
        return;
    }
    race_times_patch();
    wrap_slot(0x00877560, &check_transition, g_transition);
    if (g_cfg.enabled && g_cfg.wall_run) {
        wrap_slot(0x00875E10, &update_wallrun, g_wallrun);
    }
}
