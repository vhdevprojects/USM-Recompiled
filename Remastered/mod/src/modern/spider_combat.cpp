#include "spider_combat.h"

#include "controller.h"
#include "controller_ini.h"
#include "finisher.h"
#include "motion.h"
#include "string_hash.h"
#include "utility.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>


namespace {

template <typename T>
T &mem(uint32_t address) { return *reinterpret_cast<T *>(address); }
double num(float v) { return static_cast<double>(v); }

void log_line(const char *format, ...)
{
    char text[600];
    va_list list;
    va_start(list, format);
    std::vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a"); file != nullptr) {
        std::fprintf(file, "%10lu [Combat] %s\n", static_cast<unsigned long>(GetTickCount()), text);
        std::fclose(file);
    }
}

struct {
    bool enabled = true, swing_kick = true, kick_camera = true, loop = true, loop_camera = true, flow = true, stagger = true;
    int log = 0;
} g_cfg;

template <typename R, typename... A>
R tcall(uint32_t address, uint32_t self, A... a) { return reinterpret_cast<R(__fastcall *)(uint32_t, uint32_t, A...)>(address)(self, 0, a...); }
template <typename R, typename... A>
R vcall(uint32_t self, uint32_t slot, A... a) { return tcall<R>(mem<uint32_t>(mem<uint32_t>(self) + slot), self, a...); }

struct vec {
    float x = 0, y = 0, z = 0;
};
vec operator+(vec a, vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
vec operator-(vec a, vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
vec operator*(vec a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(vec a, vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(vec a) { return std::sqrt(dot(a, a)); }
vec flat(vec a) { return {a.x, 0, a.z}; }
vec unit(vec a)
{
    const float l = length(a);
    return l > 1e-4f ? a * (1 / l) : vec{0, 0, 1};
}

// ---------------------------------------------------------------------------------------------
// Figures

enum : uint32_t { MOVE_NAME = 8, MOVE_MAX_DISTANCE = 0xA4 };
enum : uint32_t { C_TARGET = 0x1C, C_NEXT_TARGET = 0x20, C_TARGETS = 0x2C, C_MOVE = 0x40, C_NEXT = 0x44, C_REQUEST = 0x7C, C_REACTION = 0x88 };
constexpr uint32_t ATTACKS[]{0x80, 0xB4};  // game_button of punch and kick in the controller, "held" and the edges are at +0x32
constexpr int PASSER_BY = 14;

uint32_t hero()
{
    const auto world = mem<uint32_t>(0x0095C770);
    return world != 0 ? mem<uint32_t>(world + 0x230) : 0;
}
uint32_t find(uint32_t handle) { return handle != 0 ? tcall<uint32_t>(0x00601660, reinterpret_cast<uint32_t>(&handle)) : 0; }
uint32_t handle_of(uint32_t entity) { return entity != 0 ? mem<uint32_t>(entity + 0x1C) : 0; }
uint32_t core_of(uint32_t actor) { return actor != 0 ? vcall<uint32_t>(actor, 0x48) : 0; }
uint32_t node_of(uint32_t actor, uint32_t name)
{
    const auto core = core_of(actor);
    return core != 0 ? tcall<uint32_t>(0x006A3390, core, name, 0) : 0;
}
uint32_t combat_of(uint32_t actor) { return node_of(actor, mem<uint32_t>(0x009583F8)); }
uint32_t damage_of(uint32_t actor) { return actor != 0 && (vcall<int>(actor, 0x114) & 0xFF) != 0 ? vcall<uint32_t>(actor, 0x118) : 0; }
float &health_of(uint32_t damage) { return mem<float>(damage + 0x1FC); }

vec row(uint32_t entity, int r)
{
    if ((mem<uint32_t>(entity + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    const auto *m = mem<const float *>(entity + 0x14) + r * 4;
    return {m[0], m[1], m[2]};
}
vec place_of(uint32_t entity) { return row(entity, 3); }

int team_of(uint32_t actor)
{
    const auto core = core_of(actor);
    uint32_t name = mem<uint32_t>(0x0096C470), team = 0;
    if (core == 0 || !tcall<bool>(0x006CE130, core + 0x50, name)) {
        return -1;
    }
    tcall<uint32_t>(0x006CDCE0, core + 0x50, &team, name);
    return reinterpret_cast<int(__cdecl *)(const uint32_t *)>(0x006BDB80)(&team);
}

bool ray(vec from, vec to, vec &point)
{
    const auto a = mem<uint32_t>(0x00960070), b = mem<uint32_t>(0x00960064);
    if (a == 0 || b == 0) {
        return false;
    }
    vec normal;
    uint32_t region = 0, entity = 0, box = 0;
    using ray_t = bool(__cdecl *)(vec *, vec *, uint32_t, uint32_t, vec *, vec *, uint32_t *, uint32_t *, uint32_t *, int);
    return reinterpret_cast<ray_t>(0x005C4DD0)(&from, &to, a, b, &point, &normal, &region, &entity, &box, 0);
}
bool free_way(vec from, vec to)
{
    vec point;
    return !ray(from, to, point);
}

// The game's own table of who is against whom, or he is after the hero already
bool is_enemy(uint32_t me, uint32_t actor)
{
    const int mine = team_of(me), team = team_of(actor);
    if (mine < 0 || team < 0 || team == PASSER_BY || team > PASSER_BY || mine > PASSER_BY) {
        return false;
    }
    const auto ask = [mine, team](uint32_t address) { return (reinterpret_cast<int(__cdecl *)(int, int)>(address)(mine, team) & 0xFF) != 0; };
    if (ask(0x006BDB30)) {  // a friend
        return false;
    }
    const auto combat = combat_of(actor), targets = combat != 0 ? mem<uint32_t>(combat + C_TARGETS) : 0;
    return ask(0x006BDB10) || (targets != 0 && mem<uint32_t>(targets + 0x34) == handle_of(me));
}

// All enemies who still stand
template <typename Function>
void for_all_enemies(Function function)
{
    const auto list = mem<uint32_t>(0x0095A660), me = hero();
    if (list == 0 || me == 0) {
        return;
    }
    uint32_t found[96];
    size_t count = 0;
    for (auto p = mem<uint32_t>(list + 4); p != 0 && p < mem<uint32_t>(list + 8) && count < std::size(found); p += 4) {
        const auto damage = mem<uint32_t>(p);
        const auto owner = damage != 0 ? mem<uint32_t>(damage + 4) : 0;
        if (owner != 0 && owner != me && health_of(damage) > 0 && combat_of(owner) != 0) {
            found[count++] = owner;
        }
    }
    for (size_t i = 0; i < count; ++i) {
        if (is_enemy(me, found[i])) {
            function(found[i]);
        }
    }
}

// The blow of the game with a given direction, "reaction" = category the victim plays
void strike(uint32_t target, float amount, vec direction, uint32_t reaction)
{
    const auto damage = damage_of(target), node = node_of(target, to_hash("damage_inode"));
    if (damage == 0) {
        return;
    }
    using damage_t = int(__fastcall *)(uint32_t, uint32_t, uint32_t, float, uint32_t, const void *, const vec *, uint32_t, const uint32_t *, const vec *, const vec *, uint32_t,
                                       const void *, uint32_t, uint32_t);
    const vec none{};
    const auto *no_name = reinterpret_cast<const void *>(0x00958080);
    mem<uint32_t>(target + 8) &= ~0x4000u;
    reinterpret_cast<damage_t>(0x004FDBD0)(damage, 0, hero(), amount, 2, no_name, &direction, 0, &reaction, &none, &none, 0, no_name, 0x11, 0);
    if (const auto world = mem<uint32_t>(0x0095C770); world != 0 && node != 0) {
        mem<uint32_t>(node + 0x1C) = mem<uint32_t>(world + 0x164);
        mem<uint32_t>(node + 0x20) = mem<uint32_t>(world + 0x160);
    }
}

// ---------------------------------------------------------------------------------------------
// Kick out of the swing: both feet in front, he stays on the web and swings on. In a jump the same with the button of the web held: he
// swings at the enemy at once. Only with an enemy ahead, otherwise the button does what it always did. He never gets faster by it.

constexpr float KICK_FAR = 30, KICK_DEEP = 18, KICK_SLOWEST = 14, KICK_REACH = 1.25f, KICK_LONGEST = 1.8f;
constexpr uint32_t WEB_LENGTH = 0x009581A4, WEB_SLACK = 0x009581D8;  // of the web he hangs on
constexpr uint32_t SWING = to_hash("SWING"), JUMP = to_hash("jump"), AIR_ATTACK = 0xEF04C956;  // the last one: the blow of the game out of a jump

struct transition_t {
    int action;  // 0 = change
    uint32_t state;
    int message;
    uint32_t param;
};

struct {
    int phase = 0;  // 1 = towards the enemy, 2 = on after the blow
    uint32_t target = 0;
    float t = 0, speed = 0;
    vec along;
    bool kept = false, back = false;
    vec start;        // of the way to the enemy
    float bend = 0;   // how far in front of the enemy the way becomes level, in metres
    float done = 0;   // part of the way, 0..1
    vec chest;        // of the enemy, last seen
    float out = 0;    // side of the camera, 0 = no room for it
} g_kick;
bool g_pressed_before = false;
float g_since_press = 9;

bool pressed(uint32_t pad)
{
    return std::any_of(std::begin(ATTACKS), std::end(ATTACKS), [pad](uint32_t b) { return (mem<uint16_t>(pad + b + 0x32) & 1) != 0; });
}
void forget_buttons(uint32_t pad)
{
    for (const auto b : ATTACKS) {
        mem<uint16_t>(pad + b + 0x32) = 0;
    }
}

uint32_t enemy_ahead(vec at, vec way, bool around = false)  // around: from a jump also beside and behind him, but only near ones
{
    const vec along = unit(flat(way));
    uint32_t best = 0;
    float best_cost = 1e9f;
    for_all_enemies([&](uint32_t actor) {
        const vec to = place_of(actor) - at;
        const float away = length(to), side = away > 0.1f ? dot(unit(flat(to)), along) : 0;
        const bool ahead = side > (away < 12 ? 0.45f : 0.7f) && length(flat(to)) > 1.3f && to.y > -2.2f * length(flat(to));
        if (away > KICK_FAR || !(ahead || (around && away < 13)) || to.y > 3 || to.y < -KICK_DEEP) {
            return;
        }
        const float cost = away * (2 - side);
        const vec there = place_of(actor) + vec{0, 0.5f, 0}, aside = vec{to.z, 0, -to.x} * (0.55f / std::max(length(flat(to)), 0.1f));
        if (cost < best_cost && free_way(at, there) && free_way(at + aside, there + aside) && free_way(at - aside, there - aside)) {
            best = actor;
            best_cost = cost;
        }
    });
    return best;
}

// The way to the enemy is the one of a swing: down first, level at the bottom, feet ahead into his chest. In a straight line from above he
// would come down on the head, folded in the middle.
constexpr float KICK_CHEST = 0.4f, KICK_LOOKS = 0.55f, KICK_LEVEL = 0.12f;

vec on_arc(vec from, vec to, float bend, float s)
{
    const vec low = to - g_kick.along * bend + vec{0, std::min(bend * KICK_LEVEL, std::max(from.y - to.y, 0.0f)), 0};
    return from * ((1 - s) * (1 - s)) + low * (2 * s * (1 - s)) + to * (s * s);
}
float arc_bend(vec from, vec to)
{
    const float away = length(flat(to - from)), deep = from.y - to.y;
    if (deep < away * 0.3f) {
        return away * 0.5f;  // flat enough as it is
    }
    for (const float bend : {std::max(away * 0.8f, std::min(deep * 0.8f, 4.0f)), away * 0.8f, away * 0.5f}) {
        vec before = from;
        bool free = true;
        for (int i = 1; i <= 6 && free; ++i) {
            const vec next = on_arc(from, to, bend, static_cast<float>(i) / 6);
            free = free_way(before, next);
            before = next;
        }
        if (free) {
            return bend;
        }
    }
    return away * 0.3f;
}

// In a jump the camera of the game hangs high above him and looks steeply down. This one goes low, behind him and to one side, so that both
// he and the enemy are seen
vec kick_eye(vec at, float out)
{
    const auto &k = g_kick;
    const float up = k.phase == 2 ? std::clamp(k.t / 0.3f, 0.0f, 1.0f) : 0.0f;  // afterwards up with him
    const float low = std::max(at.y * 0.35f + (k.chest.y + 0.5f) * 0.65f, at.y - 2.2f) * (1 - up) + (at.y + 0.9f) * up;
    return vec{at.x, low, at.z} - k.along * 2.3f + vec{k.along.z, 0, -k.along.x} * (2.9f * out);
}
void find_kick_camera(vec at)
{
    auto &k = g_kick;
    const auto camera = tcall<uint32_t>(0x00514A50, mem<uint32_t>(0x009682E0), 0);
    float side = 1;
    if (camera != 0 && mem<uint32_t>(camera + 0x14) != 0) {
        side = dot(mem<vec>(mem<uint32_t>(camera + 0x14) + 0x30) - at, vec{k.along.z, 0, -k.along.x}) < 0 ? -1.0f : 1.0f;
    }
    const vec last = k.chest - k.along;
    for (const float out : {side, -side, side * 0.65f, side * -0.65f, side * 0.25f}) {
        if (free_way(at, kick_eye(at, out)) && free_way(last, kick_eye(last, out)) && free_way(kick_eye(at, out), kick_eye(last, out))) {
            k.out = out;
            return;
        }
    }
}
void kick_camera(vec at)
{
    const auto &k = g_kick;
    if (g_cfg.kick_camera && k.phase == 1 && std::abs(k.out) < 0.1f && length(k.chest - at) < k.speed * 0.5f) {
        find_kick_camera(at);  // there was no room further away
    }
    if (!g_cfg.kick_camera || std::abs(k.out) < 0.1f || (k.phase == 1 && length(k.chest - at) > k.speed * 0.75f)) {
        return;
    }
    const float stays = k.phase == 1 ? 1.0f : std::clamp(1 - k.t / 0.3f, 0.0f, 1.0f);
    const vec eye = kick_eye(at, k.out), there = k.chest - at, to = at + there * (std::min(0.4f, 2.5f / std::max(length(there), 0.1f)) * stays);
    if (stays > 0 && free_way(at, at + (eye - at) * 1.15f)) {
        finisher::show_from(&eye.x, &to.x, 0.32f);
    }
}

void stop_kick(const char *why)
{
    if (g_kick.phase != 0 && g_cfg.log != 0) {
        log_line("swing kick ends: %s after %.2f s", why, num(g_kick.t));
    }
    g_kick.phase = 0;
    motion::strike(0, false);
}

struct {
    int phase = 0;  // 1 = round on the web, 2 = he has let go
    float held = 0, t = 0, angle = 0, from = 0, radius = 0, wanted_radius = 0, side = 0, wanted_side = 0, speed = 0, most = 0;
    vec along, pivot;
    vec stand;                           // of the camera, from the middle of the circle; 0 = the one of the game
    bool still = false;  // still = the button has been down since the loop began
} g_loop;

void hold_web(vec at, float gives)
{
    vec pivot;
    tcall<void>(0x004DF780, 0x00958188, &pivot);  // where the web hangs, the result goes to the pointer
    const float l = std::max(length(pivot - at), 3.0f);
    if (!(l < 150)) {
        return;
    }
    mem<float>(WEB_LENGTH) = l + gives;  // or it would pull him up and round the enemy
    mem<float>(WEB_SLACK) = l + gives;
}

transition_t g_stays{1, 0, 0, 0};  // what the game answers while nothing changes

// The game lets go of the web by itself, for example when he is steep above it. Not during the kick
void stay_on_web(uint32_t state_name, uint32_t pad, transition_t *result)
{
    if (result == nullptr) {
        return;
    }
    if (result->action != 0) {
        g_stays = *result;
    } else if ((g_kick.phase != 0 || g_loop.phase == 1) && state_name == SWING && (mem<uint16_t>(pad + 0x1B8 + 0x32) & 1) != 0) {
        if (g_cfg.log != 0 && !g_kick.kept) {
            g_kick.kept = true;
            log_line("stays on the web, not to %08X message %d, idle %d", result->state, result->message, g_stays.action);
        }
        *result = g_stays;
    } else if (g_kick.phase == 1 && state_name == JUMP && result->state == AIR_ATTACK) {
        *result = g_stays;
    }
}

// Upright, looking along the way, a little more in every picture
void turn_towards(uint32_t actor, vec way, float share)
{
    const vec front = unit(flat(row(actor, 2))), goal = unit(flat(way));
    const vec aside = dot(front, goal) < -0.9f ? vec{front.z, 0, -front.x} * 0.5f : vec{};
    const vec z = unit(front + (goal + aside - front) * share);
    const vec y{0, 1, 0}, at = place_of(actor);
    alignas(16) float matrix[16]{};
    tcall<void>(0x005BD050, reinterpret_cast<uint32_t>(matrix), &z, &y, &at);
    reinterpret_cast<void(__cdecl *)(uint32_t, void *)>(0x004E1100)(actor, matrix);
}

void swing_kick(uint32_t state_name, uint32_t node, uint32_t pad, float dt, transition_t *result)
{
    auto &k = g_kick;
    const bool down = pressed(pad), begins = down && !g_pressed_before;
    g_pressed_before = down;
    const bool flies = state_name == SWING || state_name == JUMP;
    const auto physics = mem<uint32_t>(node + 0x28);
    const auto velocity = mem<vec>(mem<uint32_t>(physics + 0x1C) + 0x20);
    const auto me = hero();
    const vec at = place_of(me);
    const auto go = [physics](vec v) { tcall<void>(0x0068B0B0, physics, &v, 0); };
    if (k.phase == 0) {
        g_since_press = begins ? 0 : g_since_press + dt;
        const bool web = (mem<uint16_t>(pad + 0x1B8 + 0x32) & 1) != 0;
        const bool jumps = state_name == JUMP || state_name == AIR_ATTACK;  // the blow may have begun when the second button comes
        if (g_since_press > 0.25f || !(state_name == SWING || (jumps && web && result != nullptr)) || !mem<bool>(pad + 0x3DC)) {
            return;
        }
        if (vec ground; jumps && velocity.y < 0 && ray(at, at - vec{0, 1.7f, 0}, ground)) {
            return;  // he lands in a moment, the ordinary blow comes
        }
        // Where the stick points to, or where he flies to, or where he looks
        const vec stick = mem<vec>(pad + 0x3E0);
        auto target = length(stick) > 0.35f ? enemy_ahead(at, stick, jumps) : 0;
        if (target == 0) {
            target = enemy_ahead(at, length(flat(velocity)) > 4 ? velocity : row(me, 2), jumps);
        }
        if (target == 0 || !motion::strike(0, false)) {
            return;
        }
        k = {1, handle_of(target), 0, std::max(length(velocity), KICK_SLOWEST), length(flat(place_of(target) - at)) > 1.8f ? unit(flat(place_of(target) - at)) : unit(flat(length(stick) > 0.35f ? stick : row(me, 2))), false, false, at, 0, 0, {}, 0};
        k.bend = arc_bend(at, place_of(target) + vec{0, KICK_CHEST, 0});
        k.chest = place_of(target) + vec{0, KICK_CHEST, 0};
        find_kick_camera(at);
        g_since_press = 9;
        if (state_name == AIR_ATTACK) {  // back into the jump, as dodge.cpp leaves an attack
            if (const auto combat = mem<uint32_t>(node + 0x2C); combat != 0) {
                vcall<void>(combat, 0xBC);
            }
            *result = {0, JUMP, 0x4B, 0};
            k.back = true;
        }
        finisher::play_sound(to_hash("SPI_Leap_Long_1"), 0.9f, 1.05f);
        if (g_cfg.log != 0) {
            log_line("swing kick from the %s: %.1f m away, %.1f m deeper, %.1f m/s, team %d, level %.1f m before", state_name == SWING ? "web" : "jump", num(length(place_of(target) - at)), num(at.y - place_of(target).y), num(k.speed), team_of(target), num(k.bend));
        }
    }
    forget_buttons(pad);  // or the game lets him go of the web for its own attack
    k.t += dt;
    if (k.back && state_name == AIR_ATTACK && k.t < 0.1f) {
        return;
    }
    if (!flies) {
        if (g_cfg.log != 0) {
            log_line("state %08X, %.1f m to go", state_name, num(find(k.target) != 0 ? length(place_of(find(k.target)) - at) : -1.0f));
        }
        return stop_kick("lands");
    }
    if (k.phase == 1) {
        const auto target = find(k.target);
        const auto damage = damage_of(target);
        if (damage == 0 || !(health_of(damage) > 0) || k.t > KICK_LONGEST) {
            return stop_kick("no enemy");
        }
        const vec chest = place_of(target) + vec{0, KICK_CHEST, 0}, to = chest - at;
        k.chest = chest;
        if (length(flat(to)) > 3) {  // nearer it would swing round with every step of the enemy
            k.along = unit(k.along + (unit(flat(to)) - k.along) * std::min(6 * dt, 1.0f));
        }
        // From in front, not from above: level with his chest
        const float reach = KICK_REACH + k.speed * dt * 0.5f;
        if (length(to) < 0.75f || (length(flat(to)) < reach && std::abs(to.y) < 0.4f + k.speed * dt * 0.25f) || (k.done >= 1 && length(to) < reach + 0.3f)) {
            const float hard = std::clamp((k.speed - 14) / 22, 0.0f, 1.0f);
            const vec way = unit(flat(to));
            const float before = health_of(damage);
            strike(target, 4 + 4 * hard, way, to_hash("Wounded_Big_Left"));
            finisher::play_sound(to_hash("IMP_Punch_Heavy_1"), 1.0f, 0.85f);
            finisher::dust(at.x + way.x, at.y + 0.2f, at.z + way.z, 7, 3.0f + 3 * hard, 0.16f);
            gamepad_pulse(0.7f + 0.3f * hard, 0.5f, 0.14);
            if (g_cfg.log != 0) {
                log_line("swing kick hits with %.1f m/s, health %.1f to %.1f, reaction %d", num(k.speed), num(before), num(health_of(damage)), mem<int>(combat_of(target) + C_REACTION));
            }
            k.phase = 2;
            k.t = 0;
        } else {
            // The next point of the way that is far enough ahead
            while (k.done < 1 && length(on_arc(k.start, chest, k.bend, k.done) - at) < KICK_LOOKS + k.speed * dt) {
                k.done += 0.02f;
            }
            const vec now = unit(velocity), wanted = unit(on_arc(k.start, chest, k.bend, std::min(k.done, 1.0f)) - at);
            const float turn = std::min(1 - std::exp(-24 * dt) + k.t * 0.3f, 1.0f);
            vec goes = unit(now + (wanted - now) * turn);
            if (vec ground; k.t < 0.15f && goes.y < 0.35f && ray(at, at - vec{0, 1.4f, 0}, ground)) {
                goes.y = 0.35f;  // he has only just jumped: off the ground first, or it catches him again
                goes = unit(goes);
            }
            go(goes * k.speed);
            turn_towards(me, k.along, std::min(14 * dt, 1.0f));
            // The legs come up for the last part, never folded down
            const float left = length(to) / k.speed, front = row(me, 2).y;
            motion::strike(0, left < 0.42f, std::asin(std::clamp(front, -1.0f, 1.0f)) - std::clamp(std::asin(std::clamp(unit(to).y, -1.0f, 1.0f)), -0.22f, 0.3f));
        }
    }
    if (k.phase == 2) {  // up again, as fast as before
        // Upright until he has passed him: the game would turn him head over heels here
        turn_towards(me, k.along, std::min(14 * dt, 1.0f));
        motion::strike(0, k.t < 0.26f, std::asin(std::clamp(row(me, 2).y, -1.0f, 1.0f)) - 0.2f);
        // A slow one rises little: above the point where the web hangs he would turn over
        const float fast = std::clamp((k.speed - 16) / 14, 0.0f, 1.0f), rises = 0.38f + 0.17f * fast;
        const float e = std::clamp(k.t / rises, 0.0f, 1.0f), angle = (0.3f + 0.32f * fast) * (1 - e * 0.4f);
        go((k.along * std::cos(angle) + vec{0, std::sin(angle), 0}) * k.speed);
        if (k.t > rises) {
            stop_kick("swings on");
        }
    }
    kick_camera(at);
    if (state_name == SWING) {
        hold_web(at, 0.15f + k.speed * dt * 1.5f);
    }
}

// ---------------------------------------------------------------------------------------------
// Attacks that carry him to an enemy further away. The game glides to one within 7 m already, but takes the nearest. Here the
// stick decides, and he leaps up to FLOW_FAR.

constexpr float FLOW_FAR = 11, FLOW_LEAP = 3.4f, STANDARD_FAR = 7;
constexpr uint32_t GROUND_MOVES[]{to_hash("Punch1"), to_hash("Punch2"), to_hash("Punch3"), to_hash("Punch4"), to_hash("Punch5"), to_hash("Kick1"), to_hash("Kick2"), to_hash("Kick3"), to_hash("Kick4"), to_hash("Kick5")};

struct table_t {
    uint32_t moves = 0, count = 0;
    uint32_t at(int i) const { return i >= 0 && static_cast<uint32_t>(i) < count ? mem<uint32_t>(moves + static_cast<uint32_t>(i) * 4) : 0; }
    uint32_t name(int i) const { const auto m = at(i); return m != 0 ? mem<uint32_t>(m + MOVE_NAME) : 0; }
};
table_t table_of(uint32_t combat)
{
    const auto core = mem<uint32_t>(combat + 8);
    const auto resource = core != 0 ? mem<uint32_t>(core + 0x6C) : 0;
    const auto combos = resource != 0 ? mem<uint32_t>(resource + 0x10) : 0;
    return combos != 0 && mem<uint32_t>(combos + 4) <= 128 ? table_t{mem<uint32_t>(combos + 8), mem<uint32_t>(combos + 4)} : table_t{};
}

struct {
    bool leaps = false;
    uint32_t target = 0, move = 0;  // move with a longer way
    float t = 0;
} g_flow;

uint32_t enemy_for(vec at, vec front, vec stick)
{
    const bool steers = length(stick) > 0.35f;
    const vec along = unit(flat(steers ? stick : front));
    uint32_t best = 0;
    float best_cost = 1e9f;
    for_all_enemies([&](uint32_t actor) {
        const vec to = place_of(actor) - at;
        const float away = length(flat(to)), side = away > 0.3f ? dot(unit(flat(to)), along) : 1;
        if (away > FLOW_FAR || std::abs(to.y) > 1.6f || side < (steers ? 0.6f : 0.2f)) {
            return;
        }
        const float cost = away + (1 - side) * (steers ? 14.0f : 6.0f);
        if (cost < best_cost && free_way(at + vec{0, 0.3f, 0}, place_of(actor) + vec{0, 0.3f, 0})) {
            best = actor;
            best_cost = cost;
        }
    });
    return best;
}

// The ground in between: no leap over the edge of a roof
bool ground_all_the_way(vec from, vec to)
{
    vec point;
    for (int i = 1; i < 6; ++i) {
        const vec p = from + (to - from) * (static_cast<float>(i) / 6);
        if (!ray(p + vec{0, 0.4f, 0}, p - vec{0, 2.4f, 0}, point)) {
            return false;
        }
    }
    return true;
}

void end_flow(const table_t &table)
{
    bool still = false;  // the table goes with the character
    for (int i = 0; i < static_cast<int>(table.count); ++i) {
        still = still || table.at(i) == g_flow.move;
    }
    if (still && g_flow.move != 0) {
        mem<float>(g_flow.move + MOVE_MAX_DISTANCE) = STANDARD_FAR;
    }
    g_flow.move = 0;
    if (g_flow.leaps) {
        motion::strike(1, false);
    }
    g_flow.leaps = false;
}

// After the game has chosen the next move, before it begins
void flow(uint32_t combat, uint32_t pad, float dt)
{
    auto &f = g_flow;
    const auto table = table_of(combat);
    const auto me = mem<uint32_t>(combat + 0xC);
    const vec at = place_of(me);
    if (f.move != 0) {
        f.t += dt;
        const auto target = find(f.target);
        const float away = target != 0 ? length(flat(place_of(target) - at)) : 0;
        if (f.leaps && (away < 1.9f || f.t > 0.7f)) {
            motion::strike(1, false);
            f.leaps = false;
        }
        const bool runs = table.at(mem<int>(combat + C_MOVE)) == f.move || table.at(mem<int>(combat + C_NEXT)) == f.move;
        if (!runs) {
            end_flow(table);
        }
    }
    const int next = mem<int>(combat + C_NEXT);
    static int s_next = -1;
    if (next == s_next) {
        return;
    }
    s_next = next;
    const auto name = table.name(next);
    if (name == 0 || std::find(std::begin(GROUND_MOVES), std::end(GROUND_MOVES), name) == std::end(GROUND_MOVES)) {
        return;
    }
    const auto target = enemy_for(at, row(me, 2), mem<vec>(pad + 0x3E0));
    if (target == 0) {
        return;
    }
    const float away = length(flat(place_of(target) - at));
    if (away > STANDARD_FAR - 0.5f && !ground_all_the_way(at, place_of(target))) {
        return;
    }
    int index = -1;
    for (int i = 0; i < static_cast<int>(table.count) && index < 0; ++i) {  // the first of two with this name is the one with an enemy
        index = table.name(i) == name ? i : -1;
    }
    end_flow(table);
    if (g_cfg.log != 0) {
        log_line("attack %d -> %d, enemy %08X -> %08X at %.1f m, stick %.2f", next, index, mem<uint32_t>(combat + C_NEXT_TARGET), handle_of(target), num(away), num(length(mem<vec>(pad + 0x3E0))));
    }
    mem<int>(combat + C_NEXT) = index;
    mem<uint32_t>(combat + C_NEXT_TARGET) = handle_of(target);
    s_next = index;
    f.move = table.at(index);
    f.target = handle_of(target);
    f.t = 0;
    mem<float>(f.move + MOVE_MAX_DISTANCE) = FLOW_FAR + 1;
    f.leaps = away > FLOW_LEAP && motion::strike(1, true);
    if (f.leaps) {
        finisher::play_sound(to_hash("SPI_Leap_Short_1"), 0.7f, 1.05f);
    }
}

using advance_t = void(__fastcall *)(uint32_t, uint32_t, float);
advance_t g_advance = nullptr;

void __fastcall advance(uint32_t combat, uint32_t, float dt)
{
    const auto owner = mem<uint32_t>(combat + 0xC);
    if (g_kick.phase != 0 && owner != 0 && owner == hero() && mem<uint32_t>(owner + 0x8C) != 0) {
        g_pressed_before = g_pressed_before && pressed(mem<uint32_t>(owner + 0x8C));
        forget_buttons(mem<uint32_t>(owner + 0x8C));
    }
    g_advance(combat, 0, dt);
    if (g_cfg.enabled && g_cfg.flow && owner != 0 && owner == hero() && mem<uint32_t>(owner + 0x8C) != 0 && mem<int>(mem<uint32_t>(owner + 0x8C) + 0x420) != 2) {
        flow(combat, mem<uint32_t>(owner + 0x8C), dt);
    }
}

// ---------------------------------------------------------------------------------------------
// Round on the web: with the button of the speed boost held he pulls himself up the web and goes all the way round, faster with
// every turn. Pressed for a moment it stays the boost of the game: until he is higher than any swing goes (LOOP_COUNTS) letting go of the
// button ends it and the camera stays the one of the game. Let go of the web on the way up and he flies on with that speed. In a race there is no extra speed.

constexpr float LOOP_HOLD = 0.55f, LOOP_FASTEST = 58, LOOP_GAINS = 6, LOOP_SMALL = 6.5f, LOOP_BIG = 14, LOOP_COUNTS = 1.45f, TURN = 6.2831853f;

vec on_loop(float angle, float radius, float side)
{
    const auto &l = g_loop;
    const vec across{l.along.z, 0, -l.along.x};
    return l.pivot + l.along * (radius * std::sin(angle)) + across * side - vec{0, radius * std::cos(angle), 0};
}
// Slower over the top, as a swing would be
float loop_pace(float angle) { return g_loop.speed * (1 - 0.12f * (1 - std::cos(angle))); }

void loop_goes(float &angle, float &radius, float &side, float t, float dt)
{
    const auto &l = g_loop;
    const float in = std::clamp(t / 0.35f, 0.0f, 1.0f);
    radius += std::clamp((l.wanted_radius - radius) * 3.2f, -26.0f, 26.0f) * in * dt;
    side += std::clamp((l.wanted_side - side) * 2.5f, -7.0f, 7.0f) * in * dt;
    angle += loop_pace(angle) / std::max(radius, 3.0f) * dt;
}

bool loop_is_free(float angle, float radius, float side, float t, float seconds)
{
    const auto &l = g_loop;
    vec before = on_loop(angle, radius, side);
    const float end = angle + TURN;
    for (float s = 0; s < seconds && angle < end; s += 0.08f) {
        loop_goes(angle, radius, side, t + s, 0.08f);
        const vec next = on_loop(angle, radius, side), out = unit(next - l.pivot) * 1.1f;
        if (!free_way(before, next + out) || !free_way(before, next)) {
            return false;
        }
        before = next;
    }
    return true;
}

// The camera of the game stays behind him and would turn over at the top and at the bottom of every turn. This one stands
// behind the circle and a little beside it, where there is room, and only leans after him.
constexpr float LEANS = 0.7f, LOOKS = 0.88f;
vec middle_of_loop() { return g_loop.pivot + vec{g_loop.along.z, 0, -g_loop.along.x} * g_loop.wanted_side; }

void find_stand()
{
    auto &l = g_loop;
    const vec middle = middle_of_loop(), across{l.along.z, 0, -l.along.x};
    const float out = l.wanted_side < 0 ? -1.0f : 1.0f;
    l.stand = {};
    for (const float away : {l.wanted_radius * 0.33f + 6.2f, l.wanted_radius * 0.33f + 5.0f}) {
        for (const float turn : {0.6f, 0.35f, 0.12f, -0.12f, -0.35f}) {
            const vec stand = l.along * (-away * std::cos(turn)) + across * (away * std::sin(turn) * out) - vec{0, 1.5f, 0};
            bool free = free_way(middle, middle + stand * 1.06f);
            for (float a = 0; free && a < TURN; a += TURN / 12) {
                const vec him = l.along * (l.wanted_radius * std::sin(a)) - vec{0, l.wanted_radius * std::cos(a), 0};
                free = free_way(middle + him, middle + stand + him * LEANS) && free_way(middle + him * LOOKS, middle + (stand + him * LEANS) * 1.05f);
            }
            if (free) {
                l.stand = stand;
                return;
            }
        }
    }
}

void loop_camera(vec at)
{
    if (g_cfg.loop_camera && length(g_loop.stand) > 1) {
        const vec middle = middle_of_loop(), him = at - middle, eye = middle + g_loop.stand + him * LEANS, to = middle + him * LOOKS;
        finisher::show_from(&eye.x, &to.x);
    }
}

void end_loop(const char *why)
{
    if (g_cfg.log != 0 && g_loop.phase != 0) {
        log_line("loop ends: %s after %.2f s, %.2f turns, %.1f m/s", why, num(g_loop.t), num((g_loop.angle - g_loop.from) / TURN), num(g_loop.speed));
    }
    g_loop.phase = 0;
    g_loop.held = -1;  // the button has to be let go first
}

void loop(uint32_t state_name, uint32_t node, uint32_t pad, float dt)
{
    auto &l = g_loop;
    const bool down = (mem<uint16_t>(pad + ATTACKS[0] + 0x32) & 1) != 0;
    const auto physics = mem<uint32_t>(node + 0x28);
    const auto velocity = mem<vec>(mem<uint32_t>(physics + 0x1C) + 0x20);
    const vec at = place_of(hero());
    const auto go = [physics](vec v) { tcall<void>(0x0068B0B0, physics, &v, 0); };
    if (dt < 1e-4f || dt > 0.1f) {
        return;
    }
    if (l.phase == 0) {
        l.held = !down ? 0 : (l.held < 0 ? -1 : l.held + dt);
        if (l.held < LOOP_HOLD || state_name != SWING || length(flat(velocity)) < 7 || !mem<bool>(pad + 0x3DC)) {
            return;
        }
        tcall<void>(0x004DF780, 0x00958188, &l.pivot);
        l.along = unit(flat(velocity));
        const vec from = at - l.pivot, across{l.along.z, 0, -l.along.x};
        const float ahead = dot(from, l.along), side = dot(from, across), radius = std::hypot(ahead, from.y);
        l.angle = l.from = std::atan2(ahead, -from.y);
        if (radius < 4 || radius > 70 || std::abs(l.angle) > 1.45f) {
            return;  // later in this swing
        }
        l.radius = radius;
        l.side = side;
        l.wanted_side = std::copysign(std::clamp(std::abs(side), 2.6f, 6.0f), side);
        l.speed = std::clamp(length(velocity), 24.0f, 50.0f);
        l.t = 0;
        l.most = LOOP_FASTEST;
        bool free = false;
        const float big = std::clamp(radius * 0.42f, LOOP_SMALL + 1, LOOP_BIG);
        for (const float r : {big, (big + LOOP_SMALL) / 2, LOOP_SMALL}) {
            l.wanted_radius = r;
            free = free || loop_is_free(l.angle, l.radius, l.side, 0, 3.5f);
            if (free) {
                break;
            }
        }
        if (!free) {
            if (g_cfg.log != 0) {
                log_line("no room for a loop: web %.1f m, %.1f m aside, angle %.2f", num(radius), num(side), num(l.angle));
            }
            l.held = 0;  // again in a moment
            return;
        }
        find_stand();
        l.phase = 1;
        l.still = true;
        finisher::play_sound(to_hash("SPI_Leap_Long_1"), 0.9f, 1.1f);
        gamepad_pulse(0.25f, 0.35f, 0.12);
        if (g_cfg.log != 0) {
            log_line("loop: web %.1f m to %.1f m, %.1f m aside, angle %.2f, %.1f m/s, camera %.1f %.1f", num(radius), num(l.wanted_radius), num(side), num(l.angle), num(l.speed), num(dot(l.stand, l.along)), num(dot(l.stand, across)));
        }
    }
    l.still = l.still && down;
    if (l.phase == 1 || l.still) {
        mem<uint16_t>(pad + ATTACKS[0] + 0x32) = 0;  // no blow, no boost
    }
    l.t += dt;
    if (l.phase == 1 && state_name == JUMP) {  // he has let go
        const float a = std::remainder(l.angle, TURN);
        const bool good = a > 0.2f && a < 1.35f;
        const float v = std::min(loop_pace(l.angle) * (good ? 1.1f : 1.0f), std::max(l.most, 40.0f) + 4);
        go((l.along * std::cos(a) + vec{0, std::sin(a), 0}) * v);
        if (g_cfg.log != 0) {
            log_line("lets go of the loop at %.2f, %s, %.1f m/s", num(a), good ? "well" : "not so well", num(v));
        }
        if (good) {
            finisher::play_sound(to_hash("SPI_Leap_Long_1"), 1.0f, 0.95f);
            gamepad_pulse(0.5f, 0.6f, 0.16);
        }
        l.speed = v * std::cos(a);
        if (l.speed < 0) {
            l.speed = -l.speed;
            l.along = l.along * -1;
        }
        l.phase = 2;
        l.t = 0;
        return;
    }
    if (l.phase == 1) {
        if (state_name != SWING) {
            return end_loop("another state");
        }
        const float before = l.angle;
        const vec now = on_loop(l.angle, l.radius, l.side);
        l.speed = std::min(l.speed + LOOP_GAINS * dt, std::max(l.most, l.speed));
        loop_goes(l.angle, l.radius, l.side, l.t, dt);
        if (!down && l.angle < LOOP_COUNTS) {
            return end_loop("only a boost");
        }
        // A turn is finished before he swings on as usual
        if (!down && std::floor((l.angle + 0.15f) / TURN) > std::floor((before + 0.15f) / TURN)) {
            go(l.along * l.speed);
            hold_web(at, 0.2f);
            return end_loop("done");
        }
        const vec next = on_loop(l.angle, l.radius, l.side);
        if (length(now - at) > 5 || !loop_is_free(l.angle, l.radius, l.side, l.t, 0.3f)) {
            return end_loop(length(now - at) > 5 ? "held back" : "something in the way");
        }
        go((next - now) * (1 / dt) + (now - at) * 5);
        hold_web(at, 0.2f + l.speed * dt * 1.5f);
        if (l.angle > LOOP_COUNTS) {
            loop_camera(at);
        }
        return;
    }
    // In the air: the game would brake him to a walk at once
    if (state_name != JUMP || l.t > 1.5f || l.speed < 9) {
        return end_loop(state_name == JUMP ? "flies" : "next state");
    }
    const vec stick = mem<vec>(pad + 0x3E0);
    if (length(stick) > 0.3f) {
        l.along = unit(l.along + (unit(flat(stick)) - l.along) * std::min(1.6f * dt, 1.0f));
    }
    l.speed *= std::exp(-0.28f * dt);
    if (!free_way(at, at + l.along * (1.2f + l.speed * 0.09f))) {
        return end_loop("a wall");
    }
    go(l.along * l.speed + vec{0, velocity.y, 0});
}

}  // namespace

void spider_combat::step(uint32_t state_name, uint32_t node, uint32_t pad, float dt, void *transition)
{
    if (g_cfg.enabled && (g_cfg.swing_kick || g_cfg.loop)) {
        if (g_cfg.swing_kick) {
            swing_kick(state_name, node, pad, dt, static_cast<transition_t *>(transition));
        }
        if (g_cfg.loop && g_kick.phase == 0) {
            loop(state_name, node, pad, dt);
        }
        stay_on_web(state_name, pad, static_cast<transition_t *>(transition));
    }
}

bool spider_combat::kicks()
{
    return g_kick.phase != 0;
}

float spider_combat::loop_bend() { return g_loop.phase == 1 && g_loop.angle > LOOP_COUNTS * 0.6f ? 0.12f + 0.24f * (1 - std::cos(g_loop.angle)) : -1.0f; }

// Whoever stands around the place loses his balance for a moment. It costs no health
int spider_combat::stagger(float x, float y, float z)
{
    constexpr float REACH = 7.0f;
    if (!g_cfg.enabled || !g_cfg.stagger) {
        return 0;
    }
    int count = 0;
    for_all_enemies([&](uint32_t actor) {
        const vec to = place_of(actor) - vec{x, y, z};
        const auto damage = damage_of(actor);
        if (length(flat(to)) > REACH || std::abs(to.y) > 1.5f || damage == 0) {
            return;
        }
        const float before = health_of(damage);
        health_of(damage) = before + 1;
        strike(actor, 0.01f, unit(flat(to)), length(flat(to)) < 4.2f ? to_hash("Wounded_Big_Left") : to_hash("Wounded_Rising"));
        health_of(damage) = before;
        ++count;
        if (g_cfg.log != 0) {
            log_line("staggers at %.1f m, health %.1f, team %d, reaction %d", num(length(to)), num(before), team_of(actor), mem<int>(combat_of(actor) + C_REACTION));
        }
    });
    return count;
}

void spider_combat_patch()
{
    g_cfg.enabled = modern_ini::get_int("SpiderMoves", "Enabled", 1) != 0;
    g_cfg.swing_kick = modern_ini::get_int("SpiderMoves", "SwingKick", 1) != 0;
    g_cfg.loop = modern_ini::get_int("SpiderMoves", "WebLoop", 1) != 0;
    g_cfg.kick_camera = modern_ini::get_int("SpiderMoves", "SwingKickCamera", 1) != 0;
    g_cfg.loop_camera = modern_ini::get_int("SpiderMoves", "WebLoopCamera", 1) != 0;
    g_cfg.flow = modern_ini::get_int("SpiderMoves", "FlowingAttacks", 1) != 0;
    g_cfg.stagger = modern_ini::get_int("SpiderMoves", "LandingStagger", 1) != 0;
    g_cfg.log = modern_ini::get_int("SpiderMoves", "Log", 0);
    if (!g_cfg.enabled) {
        return;
    }
    auto *slot = reinterpret_cast<advance_t *>(0x0087D71C);
    DWORD old = 0;
    if (VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
        g_advance = *slot;
        *slot = &advance;
        VirtualProtect(slot, sizeof(*slot), old, &old);
    }
}
