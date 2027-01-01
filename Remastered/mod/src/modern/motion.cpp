// Smooth movement of the hero, an option of the settings.
//
// conglomerate::render (0x004F9930) hands the matrices of the bones in the world (skeleton_interface +0xC) to the picture. For
// the length of this call the layer puts matrices of its own there. The game keeps its own: positions, collision, hits,
// camera and the start of the web line are calculated from an untouched pose. So nothing can get slower or harder to control.
//
// Order: 1. jumps between moves become short soft changes (inertial blending: the difference at the moment of the jump is
// kept, with its speed, and fades out), 2. body: leaning by speed and turning, giving way after landings and stops, 3. feet
// and hands keep the place they touch, legs and arms by inverse kinematics, 4. on request the pose is held ("on twos").
#include "motion.h"

#include "settings_reload.h"

#include "city_pose.h"
#include "controller_ini.h"
#include "finisher.h"
#include "focus.h"
#include "motion_data.h"
#include "suits.h"
#include "photo.h"
#include "test_copy.h"
#include "ui_canvas.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

extern bool motion_command(const std::string &name, float value);

namespace {

using city_pose::about;
using city_pose::cross;
using city_pose::dot;
using city_pose::inverse;
using city_pose::length;
using city_pose::rotation;
using city_pose::unit;
using city_pose::vec;

constexpr const char *SECTION = "Motion";
constexpr float PI = 3.14159265f;
constexpr int BONES = 66;  // Spider-Man and his other suits, Peter
constexpr int8_t PARENT[BONES]{-1, 0,  1,  2,  3,  4,  5,  3,  7,  8,  9,  10, 11, 12, 10, 14, 15, 10, 17, 18, 10, 20,
                               21, 10, 23, 24, 10, 8,  27, 28, 7,  3,  31, 32, 33, 34, 35, 36, 34, 38, 39, 34, 41, 42,
                               34, 44, 45, 34, 47, 48, 34, 32, 51, 52, 31, 3,  2,  1,  0,  58, 59, 60, 0,  62, 63, 64};
enum bone { PELVIS = 0, SPINE = 1, NECK = 4, HEAD = 5, L_UPPER = 8, L_FORE = 9, L_HAND = 10, R_UPPER = 32, R_FORE = 33, R_HAND = 34,
            L_THIGH = 58, L_CALF, L_FOOT, L_TOE, R_THIGH, R_CALF, R_FOOT, R_TOE };
constexpr int VOTERS[]{SPINE, 2, 3, NECK, HEAD, L_UPPER, L_FORE, L_HAND, R_UPPER, R_FORE, R_HAND, L_THIGH, L_CALF, L_FOOT, R_THIGH, R_CALF, R_FOOT};

// Venom and Carnage have 60 bones. They sit on the places of the hero's skeleton, so that every stage below works for them as it
// is; six places stay empty. Their second neck bone is on the place of the head, the head itself behind it, the jaw on 55.
constexpr int8_t EMPTY = -1;
constexpr int8_t SYMBIOTE_BONE[BONES]{0,  1,  2,  3,  4,  5,  6,  8,  9,  10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, EMPTY, 28, 29, EMPTY, 30, 31,
                                      32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, EMPTY, 50, 51, EMPTY, 7, EMPTY, EMPTY, 52, 53, 54, 55, 56, 57, 58, 59};
constexpr int8_t SYMBIOTE_PARENT[BONES]{-1, 0,  1,  2,  3,  4,  5,  4,  7,  8,  9,  10, 11, 12, 10, 14, 15, 10, 17, 18, 10, 20,
                                        21, 10, 23, 24, 10, 8,  9,  28, 7,  4,  31, 32, 33, 34, 35, 36, 34, 38, 39, 34, 41, 42,
                                        34, 44, 45, 34, 47, 48, 34, 32, 33, 52, 31, 6,  2,  1,  0,  58, 59, 60, 0,  62, 63, 64};
struct rig_t {
    bool symbiote = false;
    bool peter = false;               // one more bone, city_pose::NECK_ROOT: it has no place here and goes with the chest
    int count = BONES;                // bones of the figure
    const int8_t *parent = PARENT;
    float size = 1;                   // against the hero
    float toe = 0.045f, hand = 0.05f; // joint over the ground when it rests
} g_rig;
size_t parent_of(size_t i) { return static_cast<size_t>(g_rig.parent[i]); }
int bone_at(size_t i) { return g_rig.symbiote ? SYMBIOTE_BONE[i] : static_cast<int>(i) + (g_rig.peter && i >= NECK ? 1 : 0); }

struct config_t {
    float on = 1;
    float blend = 0.05f;   // half-life of a change in seconds, 0 = off
    float feet = 1;
    float hands = 1;
    float lean = 1;
    float follow = 1;
    float cloth = 1;
    float web = 1;
    float relaxed = 1;     // stands at ease when nothing happens
    float steps = 1;       // walks before he runs
    float pace = 1;        // tests: the time between gestures runs faster
    int twos = 0;          // 1 = pose held for two pictures of 24, 2 = the place of the figure as well
    int key = 0;
    int log = 0;
    std::string record;
} g_cfg;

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

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Motion] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}
double num(float v) { return static_cast<double>(v); }

uint32_t hero()
{
    const auto world = mem<uint32_t>(0x0095C770);
    return world != 0 ? mem<uint32_t>(world + 0x230) : 0;
}

bool in_scene()
{
    const auto scene = reinterpret_cast<uint32_t(__cdecl *)()>(0x007411C0)();
    return scene != 0 && (mem<bool>(scene + 0xE1) || mem<bool>(scene + 0xE2));
}

// First surface between two points
bool surface(vec from, vec to, vec &point, vec &normal)
{
    const auto a = mem<uint32_t>(0x00960070), b = mem<uint32_t>(0x00960064);
    uint32_t region = 0, entity = 0, box = 0;
    return a != 0 && b != 0 &&
           reinterpret_cast<bool(__cdecl *)(vec *, vec *, uint32_t, uint32_t, vec *, vec *, uint32_t *, uint32_t *, uint32_t *, bool)>(0x005C4DD0)(
               &from, &to, a, b, &point, &normal, &region, &entity, &box, false);
}

// ---------------------------------------------------------------------------------------------
// Rotations as axis times angle

vec to_turn(const rotation &m)
{
    vec axis;
    const float angle = city_pose::angle_of(m, axis);
    return axis * angle;
}
rotation from_turn(vec v)
{
    const float angle = length(v);
    return angle > 1e-6f ? about(v, angle) : rotation{};
}
vec limited(vec v, float most)
{
    const float l = length(v);
    return l > most ? v * (most / l) : v;
}
float fade(float half_life, float dt) { return half_life > 0 ? std::exp(-0.6931f * dt / half_life) : 0; }

// A value and its speed run to zero without overshooting
void calm(vec &x, vec &v, float half_life, float dt)
{
    const float d = 0.6931f * 2 / std::max(half_life, 0.001f);
    const vec j = v + x * d;
    const float e = std::exp(-d * dt);
    x = (x + j * dt) * e;
    v = (v - j * (d * dt)) * e;
}

// Spring that may overshoot, in small steps
void spring(vec &x, vec &v, vec target, float hertz, float damping, float dt)
{
    const float w = 2 * PI * hertz;
    const int steps = std::max(1, static_cast<int>(std::ceil(dt / 0.006f)));
    const float h = dt / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        v = v + ((target - x) * (w * w) - v * (2 * damping * w)) * h;
        x = x + v * h;
    }
}

struct joints {
    std::array<rotation, BONES> turn;
    std::array<vec, BONES> at;
};

// ---------------------------------------------------------------------------------------------

struct limb_t {
    int upper, middle, end, tip;  // tip: what touches
    bool foot;
    // state
    bool held = false;
    vec point;                    // in the world
    vec shift, speed;             // what is added to the tip now
    vec last_raw;
    bool known = false;
    bool free = false;            // takes a step, is not held
    float height = 9;             // of the tip over the surface
    float plane = 0;
    float held_time = 0;
    vec side;                     // where it bent last in the game, as seen from the actor
    bool side_known = false;
};

struct {
    float carry = 1;  // how much of the old swing goes on in the new move, 0 = a blow at full speed
    uint32_t actor = 0;
    bool started = false;
    float passed = 0;       // simulated since the last calculated picture
    int fresh = 0;          // steps since then
    bool ready = false;     // own matrices of this step are there
    bool usable = false;
    float weight = 1;       // of the whole layer

    // 1. changes
    std::array<rotation, BONES> last;      // the pose of the game, relative to the parent
    std::array<vec, BONES> speed;          // of the turning
    std::array<vec, BONES> old_speed;
    std::array<vec, BONES> off, off_speed;
    vec root, root_speed, root_old_speed, root_off, root_off_speed;
    bool jumped = false;                   // in the picture before
    int history = 0;
    uint32_t clip = 0;
    uint32_t parts = 0;
    int loco = -1;
    int since_clip = 99;
    int worst_bone = 0;
    int in_a_row = 0;

    // 2. body
    vec body, body_speed;   // smooth way of the actor
    vec tilt, tilt_speed;
    std::array<float, 11> allowed{};       // how far each watched joint may leave its straight way in this picture
    vec dip, dip_speed;     // x = metres down
    float fall = 0;
    float grounded = 0;

    // 3. contacts
    std::array<limb_t, 4> limbs{{{L_THIGH, L_CALF, L_FOOT, L_TOE, true, false, {}, {}, {}, {}, false, false, 9, 0, 0, {}, false},
                                 {R_THIGH, R_CALF, R_FOOT, R_TOE, true, false, {}, {}, {}, {}, false, false, 9, 0, 0, {}, false},
                                 {L_UPPER, L_FORE, L_HAND, L_HAND, false, false, {}, {}, {}, {}, false, false, 9, 0, 0, {}, false},
                                 {R_UPPER, R_FORE, R_HAND, R_HAND, false, false, {}, {}, {}, {}, false, false, 9, 0, 0, {}, false}}};

    // 4. held pose
    joints kept;            // relative to the place of the actor
    float kept_time = 1;
    float beat = 0;
    vec kept_place;
    rotation kept_axes;
    bool kept_known = false;

    alignas(16) float out[3][BONES * 16 + 4 * 16 * 16];
    int buffer = 0;
    int count = 0;
    int held_count = -1;  // bones of the matrices given out last
    float *matrices = nullptr;

    // web line
    vec sag, sag_speed, sag_last;
    bool sag_known = false;
    float web_dt = 0;

    float cost = 0;
    int cost_count = 0;
    int jumps = 0;
    uint32_t step = 0;
    float last_dt = 0;
} g;

void restart()
{
    g.history = 0;
    g.jumped = false;
    g.off.fill({});
    g.off_speed.fill({});
    g.root_off = g.root_off_speed = {};
    g.tilt = g.tilt_speed = g.dip = g.dip_speed = {};
    for (auto &l : g.limbs) {
        l.held = l.known = l.side_known = false;
        l.shift = l.speed = {};
    }
    g.kept_known = false;
}

void forward(joints &j, const std::array<rotation, BONES> &local, const std::array<vec, BONES> &offset, vec root)
{
    j.turn[0] = local[0];
    j.at[0] = root;
    for (size_t i = 1; i < BONES; ++i) {
        const auto p = parent_of(i);
        j.turn[i] = local[i] * j.turn[p];
        j.at[i] = offset[i] * j.turn[p] + j.at[p];
    }
}

// Turns a bone and everything behind it. Children always have higher numbers.
void turn_from(joints &j, int first, const rotation &by)
{
    std::array<bool, BONES> with{};
    with[static_cast<size_t>(first)] = true;
    const vec pivot = j.at[static_cast<size_t>(first)];
    for (auto i = static_cast<size_t>(first); i < BONES; ++i) {
        if (i > static_cast<size_t>(first)) {
            with[i] = with[parent_of(i)];
        }
        if (with[i]) {
            j.turn[i] = j.turn[i] * by;
            j.at[i] = (j.at[i] - pivot) * by + pivot;
        }
    }
}

rotation between(vec from, vec to)
{
    const vec n = cross(from, to);
    const float s = length(n);
    return s > 1e-6f ? about(n, std::atan2(s, dot(from, to))) : rotation{};
}

// Brings the end of a leg or an arm to a place; the end keeps its direction
// "near_to" with its share turns the knee or elbow around the line from hip to foot, towards a place in the world
void reach(joints &j, const limb_t &l, vec target, vec otherwise, vec near_to = {}, float share = 0)
{
    const auto u = static_cast<size_t>(l.upper), m = static_cast<size_t>(l.middle), e = static_cast<size_t>(l.end);
    const vec from = j.at[u], joint = j.at[m], end = j.at[e];
    const float a = length(joint - from), b = length(end - joint);
    if (a < 0.02f || b < 0.02f || length(target - from) < 0.02f) {
        return;
    }
    const vec line = unit(end - from);
    vec pole = (joint - from) - line * dot(joint - from, line);
    const float bent = length(pole);
    const float clear = city_pose::ramp(0.03f, 0.12f, bent);  // how surely the pose says where the knee belongs
    pole = unit(pole, otherwise) * clear + otherwise * (1 - clear);
    const rotation end_before = j.turn[e];
    // Stretched legs would snap straight: near the full length the way is shortened softly
    vec d = target - from;
    const float full = a + b, distance = length(d), soft = full * 0.96f;
    if (distance > soft) {
        const float room = full * 0.995f - soft;
        d = unit(d) * (soft + room * (1 - std::exp(-(distance - soft) / room)));
        d = length(end - from) > length(d) && distance >= length(end - from) - 0.001f ? unit(d) * std::min(distance, length(end - from)) : d;
    }
    vec to = from + d;
    const float reach_now = std::clamp(length(d), std::abs(a - b) + 0.02f, full * 0.9995f);
    const vec way = unit(d);
    to = from + way * reach_now;
    const float along = (a * a - b * b + reach_now * reach_now) / (2 * reach_now);
    const float aside = std::sqrt(std::max(a * a - along * along, 0.0f));
    vec side = unit(pole - way * dot(pole, way), unit(cross(way, {1, 0, 0}), {0, 0, 1}));
    if (share > 0) {
        const vec there = near_to - from;
        const vec aim = there - way * dot(there, way);
        side = length(aim) > 0.01f ? unit(city_pose::mix(side, unit(aim), share), side) : side;
    }
    const vec knee = from + way * along + side * aside;

    turn_from(j, l.upper, between(joint - from, knee - from));
    const vec now = j.at[m];
    const rotation second = between(j.at[e] - now, to - now);
    turn_from(j, l.middle, second);
    if (!l.foot && !g_rig.symbiote) {  // bones that share the twist of the forearm hang on the upper arm
        const size_t first = l.upper == L_UPPER ? 28 : 52;
        for (size_t i = first; i < first + 2; ++i) {
            j.turn[i] = j.turn[i] * second;
            j.at[i] = (j.at[i] - now) * second + now;
        }
    }
    turn_from(j, l.end, inverse(j.turn[e]) * end_before);
}

// The side to which a leg or an arm bends, across the line from its root to its end. A straight one has none: then "straight"
vec bends_to(const joints &j, const limb_t &l, vec straight)
{
    const vec from = j.at[static_cast<size_t>(l.upper)], knee = j.at[static_cast<size_t>(l.middle)] - from;
    const vec line = unit(j.at[static_cast<size_t>(l.end)] - from);
    const vec side = knee - line * dot(knee, line);
    return length(side) > 0.04f ? unit(side) : straight;
}

// ---------------------------------------------------------------------------------------------
// Record for the figures: tools\measure.js

FILE *g_record = nullptr;
float g_mark = 0;  // counts the buttons of a test

void record(const joints &before, const joints &after, vec place, float dt, float weight, float rate, int queue, bool jump, float jump_size)
{
    if (g_record == nullptr) {
        return;
    }
    std::vector<float> f;
    f.reserve(450);
    float clip = 0;
    std::memcpy(&clip, &g.clip, 4);
    for (const float v : {static_cast<float>(g.step), dt, static_cast<float>(g.loco), clip, weight, rate, static_cast<float>(queue), jump ? 1.0f : 0.0f, jump_size, place.x, place.y,
                          place.z, g.dip.x, g.tilt.x, g_mark, static_cast<float>(g.worst_bone)}) {
        f.push_back(v);
    }
    for (const auto &l : g.limbs) {
        for (const float v : {l.height, l.held ? 1.0f : 0.0f, length(l.shift), l.plane}) {
            f.push_back(v);
        }
    }
    for (const auto *j : {&before, &after}) {
        for (const auto &p : j->at) {
            f.push_back(p.x), f.push_back(p.y), f.push_back(p.z);
        }
    }
    std::fwrite(f.data(), 4, f.size(), g_record);
    if (g.step % 60 == 0) {
        std::fflush(g_record);
    }
}

// ---------------------------------------------------------------------------------------------

struct clip_t {
    uint32_t clip = 0, parts = 0;
    float weight = 1, rate = 0;
    int queue = 0;
};
clip_t clip_of(uint32_t actor)
{
    clip_t c;
    const auto control = mem<uint32_t>(actor + 0x74);
    if (control == 0) {
        return c;
    }
    const auto player = control + 0x14;
    c.queue = mem<int>(player + 0x10);
    if (c.queue > 0 && c.queue <= 3) {
        const auto state = mem<uint32_t>(player + 0x14);
        const auto instance = state != 0 ? mem<uint32_t>(state) : 0;
        c.clip = instance;
        c.weight = state != 0 ? mem<float>(state + 0x20) : 1;
        c.rate = state != 0 ? mem<float>(state + 0x24) : 0;
    }
    int limit = 0;
    for (auto p = mem<uint32_t>(player + 0x20); p != 0 && limit < 8; p = mem<uint32_t>(p + 0x40), ++limit) {
        c.parts = c.parts * 31 + mem<uint32_t>(p);
    }
    return c;
}

// 0. Standing at rest, first steps. This stage changes what the others take for the pose of the game, so leaving it is a change of
// moves like any other: soft, and visible in the same picture as before. The game itself still believes in its own stance.
//    After a fight or a swing: crouched as in the game, then loose (LOOSE), then relaxed (RELAXED) with small gestures, seldom HIP.

struct key_pose {
    int16_t root[3];
    int16_t turn[BONES][3];
};
struct step_pose {
    int16_t root[3];
    int16_t turn[33][3];
};
#include "motion_rest.inc"
enum key_id { CROUCH, LOOSE, RELAXED, HIP, SHOULDERS, SHOOTER, ROOFS, HERO_DEEP, HERO_LAND, HERO_RISE, AIR_TUCK, AIR_LAYOUT, AIR_STAR, AIR_COVER, AIR_CORK, FIGHT_KICK, FIGHT_LEAP, AIR_DIVE };
static_assert(std::size(KEYS) == AIR_DIVE + 1);
bool heroic(int key) { return key == HERO_DEEP || key == HERO_LAND; }

// A pose as seen from the actor: turns relative to the parent, place of the hip
struct body_t {
    std::array<rotation, BONES> local;
    vec root;
};
vec unpack(const int16_t (&v)[3]) { return vec{static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])} * 1e-4f; }

const body_t &key_body(int key)
{
    static const auto all = [] {
        std::array<body_t, std::size(KEYS)> a;
        for (size_t k = 0; k < a.size(); ++k) {
            a[k].root = unpack(KEYS[k].root);
            for (size_t i = 0; i < BONES; ++i) {
                a[k].local[i] = from_turn(unpack(KEYS[k].turn[i]));
            }
        }
        return a;
    }();
    return all[static_cast<size_t>(key)];
}
rotation part_way(const rotation &a, const rotation &b, float t) { return a * from_turn(to_turn(inverse(a) * b) * t); }

// Costumes with coats, jackets and capes: arms so many degrees further out, so that no hand cuts into the cloth (measured with
// work/ultra/motion/idle/tools/cutsuits.js). Second number: the left arm when its hand rests on the hip.
struct arms_out_t {
    const char *suit;
    float arms, hip;
};
constexpr arms_out_t ARMS_OUT[]{{"apunkalyptic", 4, 2}, {"arachknight", 20, 14}, {"civil_war", 4, 2}, {"esu", 4, 2}, {"fly", 4, 2}, {"kumo", 4, 8}, {"last_stand", 4, 2}, {"miles_brooklyn_2099", 4, 2}, {"noir", 8, 4}, {"noir_comic", 4, 2}};

arms_out_t arms_out()
{
    const auto *suit = suits::worn(suits::playing());
    if (suit != nullptr) {
        for (const auto &a : ARMS_OUT) {
            if (suit->id == a.suit) {
                return a;
            }
        }
    }
    return {"", 2, 0};
}

float ease(float t) { return city_pose::smooth(std::clamp(t, 0.0f, 1.0f)); }

template <size_t N>
void step_body(body_t &b, const step_pose (&clip)[N], float phase)
{
    const float at = (phase - std::floor(phase)) * static_cast<float>(N);
    const size_t i = static_cast<size_t>(at) % N, k = (i + 1) % N;
    const float t = at - std::floor(at);
    b.root = city_pose::mix(unpack(clip[i].root), unpack(clip[k].root), t);
    for (size_t n = 0; n < std::size(BODY); ++n) {
        b.local[BODY[n]] = part_way(from_turn(unpack(clip[i].turn[n])), from_turn(unpack(clip[k].turn[n])), t);
    }
}

struct {
    bool active = false;
    bool fight = false;
    float quiet = 0;        // since the last blow, jump or hit
    int goal = CROUCH;
    body_t start, drawn;    // drawn = what this stage gave out last
    bool drawn_known = false;
    float t = 0, length = 1;
    vec foot_at[2], side_from[2];  // at the start of the change, as seen from the actor
    rotation foot_turn[2];
    bool steps[2]{};
    float ground[2]{};  // height of the ground under each foot against the level of the actor: kerbs
    float hold = 0, next = 9, alone = 0;
    int last_gesture = 0;
    float sunk = 0;         // neck at the start of the change
    float clock = 0;
    vec look, look_goal;    // x = yaw to his right, y = down
    float look_time = 3;
    float calm = 1;         // share of the small movements, less in poses that need a steady hand
    float lean = 0, lean_goal = 0, lean_time = 2;  // weight on the left (1) or the right leg (-1)
    bool level = false;
    float level_time = 0;
    float heroic = -1;      // seconds since the landing on three points, < 0 = none
    float heroic_for = 0;

    float share = 1;        // 0 = walks, 1 = runs
    float phase = 0;
    bool stepping = false;
    vec lag, lag_speed;     // the drawn figure gets going over a few pictures
    vec place;
    bool place_known = false;
    bool stood = false;
    float on_foot = 0;  // seconds since he stands or walks
    float pushed = 0;       // so long something moves him
    bool leaves = false;    // this picture is the first one after standing at ease
    bool gave = false;      // the stance was drawn in the picture before
    float moved_by_others = 0;  // seconds; greeting, high five, selfie, pizza: these arms count, not his own
    uint32_t seed = 12345;
} r;

float chance()
{
    r.seed = r.seed * 1664525 + 1013904223;
    return static_cast<float>(r.seed >> 8 & 0xFFFF) / 65535.0f;
}

const char *clip_name(uint32_t instance)
{
    const auto anim = instance != 0 ? mem<uint32_t>(instance + 0x10) : 0;
    return anim != 0 ? reinterpret_cast<const char *>(anim + 0xC) : "";
}

void go_to(int goal, float length)
{
    r.sunk = r.goal == CROUCH ? 0.0f : 1.0f;
    r.start = r.drawn;
    r.goal = goal;
    r.t = 0;
    r.length = length;
    r.steps[0] = r.steps[1] = true;
}

bool level_ground(vec place, const rotation &actor)
{
    if (actor.r[1].y < 0.97f) {
        return false;
    }
    constexpr float SOLE = -0.82f;  // of the actor when he stands
    for (const vec foot : {vec{0.125f, 0, 0.1f}, vec{-0.115f, 0, 0.28f}, vec{-0.16f, 0, -0.05f}}) {
        const vec at = foot * actor + place;
        vec point, normal;
        if (!surface(at + vec{0, SOLE + 0.4f, 0}, at + vec{0, SOLE - 0.3f, 0}, point, normal) || normal.y < 0.9f || std::abs(point.y - place.y - SOLE) > 0.24f) {
            return false;
        }
    }
    return true;
}

// The landing of a hero: the long leg reaches far to his right, perhaps over a kerb (the foot finds its height later). Nothing there or a wall in the way: no pose
bool room_for_long_leg(vec place, const rotation &actor)
{
    constexpr float SOLE = -0.82f;
    const vec at = vec{0.92f, 0, 0.1f} * actor + place;
    vec point, normal;
    if (!surface(at + vec{0, SOLE + 0.4f, 0}, at + vec{0, SOLE - 0.4f, 0}, point, normal) || normal.y < 0.9f || std::abs(point.y - place.y - SOLE) > 0.28f) {
        return false;
    }
    const vec knee = vec{0.1f, -0.45f, 0} * actor + place, end = vec{1.1f, -0.45f, 0.1f} * actor + place;  // no wall and no car in the way
    return !surface(knee, end, point, normal);
}

// The wide stance needs the same height under both feet, not a kerb between them
bool room_for_wide_stance(vec place, const rotation &actor)
{
    float low = 1000, high = -1000;
    for (const vec foot : {vec{0.24f, 0, 0}, vec{0.24f, 0, 0.25f}, vec{-0.24f, 0, 0}, vec{-0.24f, 0, 0.25f}}) {
        const vec at = foot * actor + place;
        vec point, normal;
        if (!surface(at + vec{0, -0.4f, 0}, at + vec{0, -1.15f, 0}, point, normal)) {
            return false;
        }
        low = std::min(low, point.y);
        high = std::max(high, point.y);
    }
    return high - low < 0.05f;
}

// What he does while nobody wants anything from him
void choose(vec place, const rotation &actor, float dt)
{
    if (r.heroic >= 0) {  // down on three points, up a little, and he stays there until his time is over
        if (!heroic(r.goal)) {
            go_to(HERO_DEEP, 0.09f);
        } else if (r.goal == HERO_DEEP && r.t >= r.length + 0.05f) {
            go_to(HERO_LAND, 0.5f);
        }
        if (r.heroic < r.heroic_for) {
            return;
        }
        r.heroic = -1;
        r.quiet = 3;
        go_to(HERO_RISE, 0.55f);
    }
    if (r.goal == HERO_RISE && r.t < r.length) {  // the hand comes up in front of the knee first, or the arm would go through the leg
        return;
    }
    const float faster = std::max(g_cfg.pace, 0.1f);
    const float crouched = (r.fight ? 2.5f : 0.35f);
    if (r.quiet < crouched) {
        if (r.goal != CROUCH) {
            go_to(CROUCH, 0.35f);
        }
        return;
    }
    if (r.quiet < crouched + std::max(5 / faster, 2.5f)) {
        if (r.goal != LOOSE) {
            go_to(LOOSE, heroic(r.goal) ? 1.15f : 0.75f);
        }
        r.next = 6 / faster;
        r.alone = 0;
        return;
    }
    r.fight = false;
    r.alone += dt * faster;
    if (r.goal == CROUCH || r.goal == LOOSE) {
        go_to(RELAXED, r.goal == LOOSE ? 0.9f : 0.6f);
        r.next = 6 / faster;
        return;
    }
    if (r.t < r.length) {
        return;
    }
    if (r.goal != RELAXED) {
        r.hold -= dt;
        if (r.hold <= 0) {
            go_to(RELAXED, r.goal == HIP ? 0.9f : r.goal == SHOULDERS ? 0.5f : 0.7f);
            r.next = (8 + 5 * chance()) / faster;
        }
        return;
    }
    r.next -= dt;
    if (r.next <= 0) {
        if (r.alone > 40 && room_for_wide_stance(place, actor)) {
            r.alone = 0;
            r.hold = 7;
            go_to(HIP, 0.9f);
            return;
        }
        const int shift = chance() < 0.5f ? 1 : 2;
        r.last_gesture = (r.last_gesture + shift) % 3;
        constexpr float HOLD[]{0.12f, 1.3f, 1.6f}, WAY[]{0.45f, 0.65f, 0.7f};
        r.hold = HOLD[r.last_gesture];
        go_to(SHOULDERS + r.last_gesture, WAY[r.last_gesture]);
    }
}

void look_around(body_t &b, float dt)
{
    r.lean_time -= dt;
    if (r.lean_time <= 0) {
        r.lean_time = 4.5f + 4 * chance();
        r.lean_goal = (r.lean_goal > 0 ? -1.0f : 1.0f) * (0.45f + 0.55f * chance());
    }
    r.look_time -= dt;
    if (r.look_time <= 0) {
        r.look_time = 2.2f + 3.5f * chance();
        const bool ahead = chance() < 0.35f;
        r.look_goal = ahead ? vec{} : vec{(chance() - 0.5f) * 0.85f, (chance() - 0.5f) * 0.2f, 0};
    }
    const bool busy = r.goal == SHOOTER || r.goal == ROOFS || r.goal == CROUCH || heroic(r.goal);
    r.look = r.look + ((busy ? vec{} : r.look_goal) - r.look) * (1 - fade(0.11f, dt));
    r.clock += dt;
    const bool still = r.goal == SHOOTER || r.goal == ROOFS || r.goal == CROUCH || heroic(r.goal);
    r.lean += ((still ? 0.0f : r.lean_goal) - r.lean) * (1 - fade(0.55f, dt));
    r.calm += ((still ? 0.4f : 1.0f) - r.calm) * (1 - fade(0.3f, dt));
    // In faster than out, with a short rest: a plain sine looks like a machine
    const float beat = r.clock * 2 * PI / 3.7f, wave = std::sin(beat + 0.35f * std::sin(beat));
    const float breath = wave * r.calm, slow = std::sin(r.clock * 2 * PI / 7.3f) * r.calm, late = std::sin(beat - 0.9f) * r.calm, drift = std::sin(r.clock * 2 * PI / 11.9f + 1) * r.calm;
    // Axes of the upright bones: x down, y to his left, z ahead. The feet stay where they are, the legs follow the hip (stand)
    const auto add = [&](size_t bone, float down, float right, float roll = 0) { b.local[bone] = from_turn(vec{-right, -down, roll}) * b.local[bone]; };
    const float tilt = 0.055f * r.lean + 0.008f * slow;
    b.local[0] = b.local[0] * from_turn(vec{0, 0.03f * r.lean + 0.012f * drift, tilt});
    add(2, -0.022f * breath, 0.012f * drift, -0.55f * tilt);
    add(3, -0.034f * breath + 0.010f * slow, 0.018f * drift, -0.65f * tilt);
    add(NECK, 0.022f * breath + r.look.y * 0.4f, r.look.x * 0.4f, -0.1f * tilt);
    add(HEAD, 0.016f * breath + r.look.y * 0.6f, r.look.x * 0.6f, 0.2f * tilt);
    // shoulders rise with the breath, the arms hang and follow a little later
    b.local[7] = b.local[7] * from_turn(vec{0, 0, 0.034f * breath});
    b.local[31] = b.local[31] * from_turn(vec{0, 0, -0.034f * breath});
    const bool hangs = r.goal != HIP && !still;
    if (hangs) {
        b.local[L_UPPER] = b.local[L_UPPER] * from_turn(vec{0, 0.030f * late + 0.022f * slow, -0.020f * r.lean});
    }
    if (!still) {
        b.local[R_UPPER] = b.local[R_UPPER] * from_turn(vec{0, 0.030f * late - 0.022f * slow, -0.020f * r.lean});
    }
    b.root = b.root + vec{0.034f * r.lean + 0.006f * slow, -0.005f * breath - 0.007f * std::abs(r.lean), 0.006f * drift};
}

void stand(joints &j, std::array<rotation, BONES> &local, std::array<vec, BONES> &offset, vec &root, const rotation &axes, const rotation &full, vec place, float dt)
{
    choose(place, full, dt);
    r.t += dt;
    body_t goal = key_body(r.goal);
    if (r.goal == CROUCH) {
        const auto back = inverse(axes);
        goal.local = local;
        goal.local[0] = local[0] * back;
        goal.root = (root - place) * back;
    }
    body_t target = goal;
    look_around(target, dt);
    body_t now;
    const float t = r.t / r.length;
    const float whole = ease(t), early = ease(t * 1.25f), late = ease((t - 0.12f) / 0.88f);
    for (size_t i = 0; i < BONES; ++i) {
        const float e = i == NECK || i == HEAD ? early : (i >= L_UPPER && i <= 29) || (i >= R_UPPER && i <= 53) ? late : whole;
        now.local[i] = e < 1 ? part_way(r.start.local[i], target.local[i], e) : target.local[i];
    }
    now.root = city_pose::mix(r.start.root, target.root, whole);

    // The neck sits a little deeper between the shoulders, only here
    const float sink = 0.022f * (r.goal == CROUCH ? r.sunk * (1 - whole) : r.sunk + (1 - r.sunk) * whole);
    offset[NECK].x += sink;
    offset[HEAD].x += sink * 0.6f;

    const auto in_world = [&](const body_t &b, joints &out) {
        auto turned = b.local;
        turned[0] = b.local[0] * axes;
        forward(out, turned, offset, b.root * full + place);
    };
    // Feet go to their new place one after the other and are lifted for it
    if (r.t <= dt * 1.5f) {
        joints from;
        in_world(r.start, from);
        const auto back = inverse(axes);
        for (size_t n = 0; n < 2; ++n) {
            const auto end = static_cast<size_t>(g.limbs[n].end);
            r.foot_at[n] = (from.at[end] - place) * back;
            r.side_from[n] = bends_to(from, g.limbs[n], axes.r[2]) * back;
            r.foot_turn[n] = from.turn[end] * back;
        }
    }
    joints there;
    in_world(goal, there);
    if (r.t <= dt * 1.5f) {
        for (size_t n = 0; n < 2; ++n) {
            const vec toe = there.at[static_cast<size_t>(g.limbs[n].tip)];
            vec point, normal;
            const bool found = surface(toe + vec{0, 0.45f, 0}, toe - vec{0, 0.4f, 0}, point, normal) && normal.y > 0.9f;
            const float height = found ? point.y + g_rig.toe - toe.y : 0.0f;
            r.ground[n] = r.goal == CROUCH || std::abs(height) < 0.012f ? 0.0f : std::clamp(height, -0.22f, 0.22f);
        }
    }
    // Over a lower foot the hip comes down, or the leg would not reach it
    const auto sinks = [](const float (&h)[2]) { return std::min({h[0], h[1], 0.0f}) * 0.85f; };
    now.root.y += sinks(r.ground) * whole;
    for (size_t n = 0; n < 2; ++n) {
        there.at[static_cast<size_t>(g.limbs[n].end)] = there.at[static_cast<size_t>(g.limbs[n].end)] + axes.r[1] * r.ground[n];
    }
    in_world(now, j);
    if (r.goal != CROUCH && r.goal != LOOSE && !heroic(r.goal)) {
        const auto out = arms_out();
        for (const int arm : {L_UPPER, R_UPPER}) {
            const float side = dot(there.at[static_cast<size_t>(arm)] - there.at[0], axes.r[0]) < 0 ? -1.0f : 1.0f;
            const float angle = (r.goal == HIP && arm == L_UPPER ? out.hip : out.arms) * PI / 180;
            if (angle > 0) {
                turn_from(j, arm, about(axes.r[2], angle * side * late));
            }
        }
    }
    for (size_t n = 0; n < 2; ++n) {
        auto &l = g.limbs[n];
        const auto end = static_cast<size_t>(l.end);
        const vec old_at = r.foot_at[n] * axes + place;
        const float way = length(there.at[end] - old_at);
        const bool lands = heroic(r.goal);  // both feet at once
        const float u = lands ? std::clamp(t, 0.0f, 1.0f) : std::clamp((t - (n == 0 ? 0.0f : 0.42f)) / 0.58f, 0.0f, 1.0f), e = ease(u);
        const bool steps = way > 0.025f && t < 1 && !lands;
        l.free = steps && u > 0 && u < 1;
        const vec at = city_pose::mix(old_at, there.at[end], e) + axes.r[1] * (steps ? std::sin(PI * u) * std::clamp(way * 0.28f, 0.02f, 0.085f) : 0.0f);
        const vec side = unit(city_pose::mix(r.side_from[n] * axes, bends_to(there, l, axes.r[2]), ease(t)), axes.r[2]);
        reach(j, l, at, side, j.at[static_cast<size_t>(l.upper)] + side, 1);
        const auto foot = part_way(r.foot_turn[n], there.turn[end] * inverse(axes), e) * axes;
        turn_from(j, l.end, inverse(j.turn[end]) * foot);
    }
    local[0] = j.turn[0];
    root = j.at[0];
    for (size_t i = 1; i < BONES; ++i) {
        local[i] = j.turn[i] * inverse(j.turn[parent_of(i)]);
    }
}

// From standing to walking to running. The game knows 0, 2.6 and 8.3 m/s and changes between them within one picture. Here the
// drawn legs go through a walk with the same foot on the ground, and the figure gets going over a few pictures.
void first_steps(std::array<rotation, BONES> &local, vec &root, const rotation &axes, const rotation &full, vec place, bool runs, float game_phase, float dt)
{
    const float aim = runs ? 1.0f : 0.0f;
    if (!r.stepping) {
        r.phase = game_phase;
        r.stepping = true;
    }
    const float apart = std::abs(aim - r.share);
    if (apart <= 0) {
        r.phase = game_phase;
        return;
    }
    r.share = aim > r.share ? std::min(r.share + dt / 0.32f, 1.0f) : std::max(r.share - dt / 0.38f, 0.0f);
    r.phase += dt * ((1 - r.share) * 1.25f / WALK_SECONDS + r.share / RUN_SECONDS);
    float behind = game_phase - r.phase;
    behind -= std::round(behind);
    r.phase += std::clamp(behind * (1 - fade(0.09f, dt)), -1.2f * dt, 1.2f * dt);  // the run begins with another foot than the walk ends
    body_t walk, run;
    walk.local = run.local = local;
    step_body(walk, WALK, r.phase - 0.03f);
    step_body(run, RUN, r.phase);
    const float e = ease(r.share), whole = ease(std::clamp((0.35f - std::abs(aim - r.share)) / 0.35f, 0.0f, 1.0f));
    for (const auto i : BODY) {
        auto mixed = part_way(walk.local[i], run.local[i], e);
        if (i == 0) {
            mixed = mixed * axes;
        }
        local[i] = part_way(mixed, local[i], whole);
    }
    root = city_pose::mix(city_pose::mix(walk.root, run.root, e) * full + place, root, whole);
}

// Returns true when the pose is another one than that of the game
bool rest(joints &j, std::array<rotation, BONES> &local, std::array<vec, BONES> &offset, vec &root, const rotation &axes, const rotation &full, vec place, const clip_t &clip, float dt)
{
    const char *name = clip_name(clip.clip);
    const auto is = [&](const char *start) { return std::strncmp(name, start, std::strlen(start)) == 0; };
    const bool on = g_cfg.on > 0 && g.weight > 0.99f;
    const bool ground = g.loco == 1;
    const bool stands = ground && is("usmidl") && !is("usmidl2") && !is("usmidl_") && !is("usmidlzip");
    const bool walks = ground && is("usmwalk"), runs = ground && is("usmrun") && !is("usmrun2");
    const bool turns = ground && (is("usmlnd2run") || is("usmexttrn") || is("usminttrn"));
    const vec way = r.place_known ? (place - r.place) * (1 / dt) : vec{};
    const bool jumped = length(way) > 60;
    r.place = place;
    r.place_known = true;
    const float speed = jumped ? 0.0f : length(way);

    const bool fight = focus::in_fight();
    r.fight = r.fight || fight;
    if (r.heroic >= 0) {
        r.heroic += dt;
        if (!on || !ground || walks || runs || turns || fight || r.moved_by_others > 0 || speed > 4 || g_cfg.relaxed <= 0) {
            r.heroic = -1;
        }
    }
    const bool heroic_now = r.heroic >= 0;
    r.moved_by_others -= dt;
    r.quiet = fight || r.moved_by_others > 0 || !(stands || walks || runs || turns) ? 0.0f : r.quiet + dt;
    for (size_t n = 0; n < 2; ++n) {
        g.limbs[n].free = false;
    }

    bool changed = false, at_ease = false, starts = false;
    r.level_time -= dt;
    if ((stands || heroic_now) && r.level_time <= 0) {
        r.level_time = 0.4f;
        r.level = level_ground(place, axes);
        if (heroic_now && r.level) {
            r.level = room_for_long_leg(place, axes);
        }
    }
    r.pushed = speed < 0.2f && r.level ? 0.0f : r.pushed + dt;
    if (stands && r.active && r.pushed > 0.4f && r.heroic < 0) {
        r.quiet = 0;
    }
    if (g_cfg.log != 0 && g.step % 120 == 0) {
        log_line("stance: clip %s, mode %d, level %d, quiet %.1f, pushed %.1f, fight %d, active %d, goal %d", name, g.loco, r.level ? 1 : 0, num(r.quiet), num(r.pushed), r.fight ? 1 : 0, r.active ? 1 : 0, r.goal);
    }
    if (heroic_now && !r.level) {
        r.heroic = -1;
    }
    if (on && g_cfg.relaxed > 0 && (r.heroic >= 0 || (stands && (r.active ? speed < 3 : r.pushed <= 0)))) {
        if (!r.active) {
            r.active = true;
            r.goal = CROUCH;
            r.t = r.length = 1;
            r.look = r.look_goal = {};
            if (!r.drawn_known) {
                r.drawn = key_body(CROUCH);
            }
        }
        if (r.heroic < 0 && r.goal == CROUCH && r.t >= r.length && r.quiet < (r.fight ? 2.5f : 0.35f)) {
            changed = false;  // the pose of the game itself
        } else {
            stand(j, local, offset, root, axes, full, place, dt);
            changed = at_ease = true;
        }
    } else {
        r.active = false;
        r.level_time = 0;
    }

    r.on_foot = stands || walks ? r.on_foot + dt : runs ? r.on_foot : 0.0f;
    if (on && g_cfg.steps > 0 && (walks || runs)) {
        const bool firm = r.on_foot > 0.25f;
        if (r.stepping && runs && !firm && r.share <= 0) {
            r.share = 1;
        }
        if (!r.stepping) {
            // Out of a landing, a turn or from the wall there is nothing to start
            const bool stood = r.stood && firm;
            r.share = !stood && runs ? 1.0f : 0.0f;
            starts = stood;
            if (stood && !jumped) {
                r.lag_speed = r.lag_speed - vec{way.x, 0, way.z} * 0.92f;
            }
        }
        const auto state = mem<uint32_t>(mem<uint32_t>(g.actor + 0x74) + 0x14 + 0x14);
        const float phase = state != 0 ? mem<float>(state + 0x18) : 0.0f;
        const float before = r.share;
        first_steps(local, root, axes, full, place, runs, phase, dt);
        changed = changed || (before > 0) != (r.share > 0) || std::abs(before - (runs ? 1.0f : 0.0f)) > 0;
    } else {
        r.stepping = false;
    }
    r.stood = stands;
    r.leaves = (r.gave && !at_ease) || starts;
    r.gave = at_ease;
    if (length(r.lag) > 0.0005f || length(r.lag_speed) > 0.01f) {
        calm(r.lag, r.lag_speed, ground ? 0.12f : 0.05f, dt);
        r.lag = limited(r.lag, 0.4f);
        root = root + r.lag;
        changed = true;
    } else {
        r.lag = r.lag_speed = {};
    }
    if (changed) {
        forward(j, local, offset, root);
    }
    // What was given out last, as seen from the actor: the next change starts there
    r.drawn.local = local;
    const auto back = inverse(axes);
    r.drawn.local[0] = local[0] * back;
    r.drawn.root = (root - place) * back;
    r.drawn_known = true;
    return changed;
}

// 1. The pose of the game goes in, the soft one comes out
// The place of the actor jumps against the hip when the game turns him, so the hip is followed in the world
void soften(const std::array<rotation, BONES> &local, vec root, float dt, bool new_clip, float &jump_size, bool &jump)
{
    std::array<vec, BONES> now{};
    float worst = 0;
    const vec offset = root;
    if (g.history > 0) {
        for (size_t i = 0; i < BONES; ++i) {
            now[i] = to_turn(inverse(g.last[i]) * local[i]) * (1 / dt);
        }
    }
    const vec root_now = g.history > 0 ? (offset - g.root) * (1 / dt) : vec{};
    // In the picture after a jump the speed contains the jump, then the one before it counts
    const auto &known = g.jumped ? g.old_speed : g.speed;
    const vec root_known = g.jumped ? g.root_old_speed : g.root_speed;
    if (g.history > 1) {
        const float frames = std::clamp(dt * 60, 0.25f, 3.0f);
        for (const int i : VOTERS) {
            const float size = length(now[static_cast<size_t>(i)] - known[static_cast<size_t>(i)]) * dt;
            if (size > worst) {
                worst = size;
                g.worst_bone = i;
            }
        }
        const float root_turn = length(now[0] - known[0]) * dt;
        const float root_way = length(root_now - root_known) * dt;
        worst = std::max({worst, root_turn, root_way * 2.5f});
        g.since_clip = new_clip ? 0 : g.since_clip + 1;
        // Fast moves (kicks, the run) turn as quickly as a jump. So only what comes with another clip counts, or a cut of the
        // whole figure. In the picture after a jump the speed is not known yet.
        const bool cut = root_turn > 0.5f * frames || root_way > 0.25f * frames;
        jump = g_cfg.blend > 0 && g.in_a_row < 2 && (r.leaves || g.since_clip <= 2 ? worst > (g.jumped ? 0.7f : 0.09f) * frames : !g.jumped && cut);
        if (length(root_now) * dt > 2.0f || root_way > 1.2f) {
            restart();
            jump = false;
        }
    }
    jump_size = worst;
    g.in_a_row = jump ? g.in_a_row + 1 : 0;

    if (jump) {
        ++g.jumps;
        // A blow that starts at full speed: the swing of the old move on top of it would make the jump bigger than it was
        const bool ease_out = r.leaves && !g_rig.symbiote;
        const float calm_start = ease_out ? 1.0f : 1 - city_pose::ramp(0.35f, 0.75f, worst / std::clamp(dt * 60, 0.25f, 3.0f)) * (g.loco == 1 ? 1.0f : 0.0f);
        g.carry = calm_start;
        // Out of the relaxed stance the way to the first pose of a move is long: a sixth of it at once, so that it is seen but no cut
        const float at_once = ease_out ? 0.84f : fade(0.028f, dt) * (0.45f + 0.55f * calm_start);
        for (size_t i = 0; i < BONES; ++i) {
            const auto wanted = g.last[i] * from_turn(known[i] * (dt * calm_start)) * from_turn(g.off[i]);
            // The hip carries everything: after a cut in the middle of a somersault he would go on rolling
            // A third of the new move is drawn at once, or the answer to a button would be seen one picture later
            g.off[i] = limited(to_turn(inverse(local[i]) * wanted), i == 0 ? 0.8f : 2.2f) * at_once;
        }
        // While he stands at ease the game may have him crouch half a metre lower, and all of that way has to be soft
        g.root_off = limited(g.root_off + (g.root + root_known * dt) - offset, ease_out ? 0.7f : 0.35f) * at_once;
        if (!g.jumped) {
            g.old_speed = g.speed;
            g.root_old_speed = g.root_speed;
        }
    } else if (g.jumped) {  // now the speed of the new move is known
        for (size_t i = 0; i < BONES; ++i) {
            g.off_speed[i] = limited(g.off_speed[i] + g.old_speed[i] - now[i], i == 0 ? 3.0f : 9.0f) * g.carry;
        }
        g.root_off_speed = limited(g.root_off_speed + g.root_old_speed - root_now, 2.5f);
    }
    if (!jump) {
        const float half = g_cfg.blend * (0.35f + 0.65f * g.carry);
        for (size_t i = 0; i < BONES; ++i) {
            calm(g.off[i], g.off_speed[i], half, dt);
        }
        calm(g.root_off, g.root_off_speed, g_cfg.blend, dt);
    }
    g.jumped = jump;
    g.last = local;
    g.speed = now;
    g.root = offset;
    g.root_speed = root_now;
    g.history = std::min(g.history + 1, 10);

}

// Lays what is left of the old move over the new one. No joint may jump further from one picture to the next than it did in the
// game within the last pictures; if one would, the soft change is shortened, in the worst case to the pose of the game.
constexpr int WATCHED[]{HEAD, L_FORE, L_HAND, R_FORE, R_HAND, L_CALF, L_FOOT, L_TOE, R_CALF, R_FOOT, R_TOE};

void lay_over(joints &j, const joints &simulated, const std::array<rotation, BONES> &local, const std::array<vec, BONES> &offset, vec root)
{
    constexpr size_t COUNT = std::size(WATCHED);
    static std::array<vec, COUNT> s_game[2], s_drawn[2];
    static std::array<float, COUNT> s_most[4];
    static int s_known = 0;
    static uint32_t s_step = 0;
    if (g.step != s_step + 1) {
        s_known = 0;
    }
    s_step = g.step;
    auto &most = s_most[g.step % 4];
    for (size_t k = 0; k < COUNT; ++k) {
        most[k] = s_known >= 2 ? length(simulated.at[static_cast<size_t>(WATCHED[k])] - s_game[0][k] * 2 + s_game[1][k]) : 9.0f;
    }
    const float least = r.gave ? 0.025f : 0.01f;
    for (size_t k = 0; k < COUNT; ++k) {
        g.allowed[k] = s_known >= 2 ? std::max({s_most[0][k], s_most[1][k], s_most[2][k], s_most[3][k]}) + least : 9.0f;
    }
    const auto build = [&](float share) {
        std::array<rotation, BONES> soft;
        for (size_t i = 0; i < BONES; ++i) {
            soft[i] = local[i] * from_turn(g.off[i] * (g.weight * share));
        }
        forward(j, soft, offset, root + g.root_off * (g.weight * share));
        float over = -1;
        for (size_t k = 0; k < COUNT && s_known >= 2; ++k) {
            over = std::max(over, length(j.at[static_cast<size_t>(WATCHED[k])] - s_drawn[0][k] * 2 + s_drawn[1][k]) - g.allowed[k]);
        }
        return over;
    };
    float over = build(1);
    if (over > 0) {
        float best = 1;
        for (const float share : {0.8f, 0.6f, 0.4f, 0.2f, 0.0f}) {  // less only when that helps: after the relaxed stance it does not
            const float now = build(share);
            if (now < over) {
                over = now;
                best = share;
            }
            if (now <= 0) {
                break;
            }
        }
        build(best);
        for (size_t i = 0; i < BONES; ++i) {
            g.off[i] = g.off[i] * best;
            g.off_speed[i] = g.off_speed[i] * best;
        }
        g.root_off = g.root_off * best;
        g.root_off_speed = g.root_off_speed * best;
    }
    for (size_t k = 0; k < COUNT; ++k) {
        const auto i = static_cast<size_t>(WATCHED[k]);
        s_game[1][k] = s_game[0][k];
        s_game[0][k] = simulated.at[i];
        s_drawn[1][k] = s_drawn[0][k];
        s_drawn[0][k] = j.at[i];
    }
    s_known = std::min(s_known + 1, 9);
}

// 2. Leaning and giving way. Angles in the world: x = forwards, z = to the right side of the way he looks
void move_body(joints &j, const rotation &actor, vec place, float dt)
{
    static vec s_place, s_way, s_push;
    static int s_known = 0;
    const vec way = (place - s_place) * (1 / dt);
    const bool lost = length(place - s_place) > 3;
    if (lost) {
        s_known = 0;
    }
    vec push{};
    if (s_known > 1) {
        push = limited((way - s_way) * (1 / dt), 60);
    }
    s_push = s_push + (push - s_push) * (1 - fade(0.045f, dt));
    const float fall_before = s_way.y;
    s_way = way;
    s_place = place;
    ++s_known;
    if (s_known < 3) {
        return;
    }

    // Landing: the fall ends within one or two pictures
    g.fall = std::min(g.fall * fade(0.08f, dt), std::min(fall_before, 0.0f));
    const bool on_ground = g.loco == 1 && (g.limbs[0].height < 0.25f || g.limbs[1].height < 0.25f);
    const bool lands = on_ground && way.y > -1.5f && g.fall < -3.5f;
    if (lands) {
        g.dip_speed.x += std::clamp(-g.fall * 0.075f, 0.0f, 1.1f) * g_cfg.follow;
        g.fall = 0;
    }
    spring(g.dip, g.dip_speed, {}, 2.3f, 0.6f, dt);

    vec forwards = actor.r[2], up = actor.r[1];
    vec target{};
    if (g.loco == 1 && on_ground) {
        forwards = unit({forwards.x, 0, forwards.z}, {0, 0, 1});
        const vec right{forwards.z, 0, -forwards.x};
        const float quick = std::clamp((length(vec{way.x, 0, way.z}) - 2) / 6, 0.0f, 1.0f);
        const float ahead = dot(s_push, forwards), aside = dot(s_push, right);
        target.x = (quick * 0.05f + std::clamp(ahead * 0.006f, -0.13f, 0.10f)) * g_cfg.lean;
        target.z = std::clamp(aside * 0.011f, -0.20f, 0.20f) * quick * g_cfg.lean;
    }
    spring(g.tilt, g.tilt_speed, target, 2.2f, 0.62f, dt);
    const float w = g.weight;
    if (length(g.tilt) < 1e-4f && std::abs(g.dip.x) < 1e-4f) {
        return;
    }
    const vec right = unit(cross(up, forwards), {1, 0, 0});
    const auto tilt = [&](float share) { return about(right, g.tilt.x * share * w) * about(forwards, -g.tilt.z * share * w); };
    turn_from(j, PELVIS, tilt(0.4f));
    turn_from(j, SPINE, tilt(0.2f));
    turn_from(j, 2, tilt(0.2f) * about(right, g.dip.x * 0.9f * w));
    turn_from(j, 3, tilt(0.2f) * about(right, g.dip.x * 0.7f * w));
    turn_from(j, NECK, inverse(tilt(0.55f)) * about(right, -g.dip.x * 0.8f * w));
    const vec down = up * (-std::clamp(g.dip.x, -0.03f, 0.12f) * w);
    for (auto &p : j.at) {
        p = p + down;
    }
}

// The places of the watched joints as they were drawn, for the last check of legs and arms
struct {
    std::array<vec, 11> last, before;
    int known = 0;
    uint32_t step = 0;
} g_drawn;

size_t watched(int bone)
{
    size_t k = 0;
    while (k + 1 < std::size(WATCHED) && WATCHED[k] != bone) {
        ++k;
    }
    return k;
}

// How much further than allowed one of the joints of a leg or an arm leaves its way
float too_far(const joints &j, const limb_t &l)
{
    float most = -1;
    for (const int bone : {l.middle, l.end, l.tip}) {
        const size_t k = watched(bone);
        most = std::max(most, length(j.at[static_cast<size_t>(bone)] - g_drawn.last[k] * 2 + g_drawn.before[k]) - g.allowed[k]);
    }
    return most;
}

// A leg or an arm goes to its place. If knee, foot or toes would jump further than the game lets them, the way of the foot
// in this picture gets shorter; the rest follows in the next pictures.
void settle(joints &j, limb_t &l, vec target, vec shift_before, vec otherwise)
{
    const joints from = j;
    reach(j, l, target, otherwise);
    float over = g_drawn.known >= 2 ? too_far(j, l) : -1;
    if (over <= 0) {
        return;
    }
    const vec change = l.shift - shift_before;
    joints best = j;
    float best_back = 0;
    for (const float back : {0.35f, 0.7f, 1.0f}) {
        joints now = from;
        reach(now, l, target - change * back, otherwise);
        const float this_over = too_far(now, l);
        if (this_over < over - 0.002f) {
            over = this_over;
            best = now;
            best_back = back;
        }
        if (over <= 0) {
            break;
        }
    }
    j = best;
    l.shift = l.shift - change * best_back;
}

void remember_drawn(const joints &j)
{
    if (g.step != g_drawn.step + 1) {
        g_drawn.known = 0;
    }
    g_drawn.step = g.step;
    g_drawn.before = g_drawn.last;
    for (size_t k = 0; k < std::size(WATCHED); ++k) {
        g_drawn.last[k] = j.at[static_cast<size_t>(WATCHED[k])];
    }
    g_drawn.known = std::min(g_drawn.known + 1, 9);
}

// 3. "wanted" is the pose without 2., the feet belong to it as long as they are near the ground
void keep_contacts(joints &j, joints &wanted, const joints &game, const rotation &actor, float dt)
{
    const bool crawls = g.loco == 2;
    const bool walks = g.loco == 1;
    vec up = actor.r[1];
    if (walks) {
        up = {0, 1, 0};
    }
    // A landing: the game lifts the hip by up to 35 cm in one picture, the soft change holds it back and the legs would be pushed into
    // the ground. Then the hip follows the game faster instead of the legs being bent in one picture.
    if (walks && g.root_off.y < -0.02f) {
        float sinks = 0;
        for (size_t n = 0; n < 2; ++n) {
            const auto tip = static_cast<size_t>(g.limbs[n].tip);
            vec point, normal;
            const vec raw = wanted.at[tip];
            if (surface(raw + up * 0.55f, raw - up * 0.1f, point, normal) && normal.y > 0.6f) {
                const float least = std::min(game.at[tip].y - point.y, g_rig.toe);
                sinks = std::max(sinks, least - (raw.y - point.y) - dot(g.limbs[n].shift, up) - 0.03f);
            }
        }
        const float higher = std::clamp(sinks, 0.0f, -g.root_off.y);
        if (higher > 0) {
            g.root_off.y += higher;
            for (auto *pose : {&j, &wanted}) {
                for (auto &p : pose->at) {
                    p.y += higher * g.weight;
                }
            }
        }
    }
    float lower = 0;
    std::array<vec, 4> shift_before{};
    std::array<vec, 4> to{};
    std::array<bool, 4> use{};
    for (size_t n = 0; n < 4; ++n) {
        auto &l = g.limbs[n];
        const auto tip = static_cast<size_t>(l.tip), end = static_cast<size_t>(l.end);
        const vec usual = l.foot ? unit(actor.r[2]) : unit(actor.r[2] * -1 + actor.r[1]);
        // Almost straight the side is noise: then it follows slowly or not at all
        const vec from = game.at[static_cast<size_t>(l.upper)], knee = game.at[static_cast<size_t>(l.middle)] - from, line = unit(game.at[end] - from);
        const float bend = length(knee - line * dot(knee, line));
        const vec side_now = bends_to(game, l, usual) * inverse(actor);
        l.side = l.side_known ? unit(city_pose::mix(l.side, side_now, city_pose::ramp(0.03f, 0.12f, bend) * (1 - fade(0.012f, dt))), side_now) : side_now;
        l.side_known = true;
        shift_before[n] = l.shift;
        const float on = (l.foot ? g_cfg.feet : g_cfg.hands) * g.weight;
        const vec raw = wanted.at[tip];
        const bool possible = on > 0 && (walks ? l.foot : crawls);
        vec point, normal;
        float height = 9;
        if (possible && surface(raw + up * 0.55f, raw - up * 0.45f, point, normal) && dot(normal, up) > 0.6f) {
            height = dot(raw - point, up);
            l.plane = dot(point, up);
        }
        l.height = height;
        const float rest = l.foot ? g_rig.toe : g_rig.hand;
        const vec speed = l.known ? (raw - l.last_raw) * (1 / dt) : vec{9, 9, 9};
        l.last_raw = raw;
        l.known = true;
        const vec level = speed - up * dot(speed, up);
        const float slide = length(level);

        // On a wall the game moves him faster than his steps are long, and his wrists stay 10 cm away from it
        const float touch = rest + (l.foot ? 0.045f : 0.13f) * g_rig.size, leave = rest + (l.foot ? 0.085f : 0.17f) * g_rig.size;
        const float quick = (crawls ? 2.6f : 1.6f) * g_rig.size, longest = (crawls ? 0.24f : 0.17f) * g_rig.size;
        if (l.held) {
            l.held_time += dt;
            const vec apart = l.point - raw;
            const vec apart_level = apart - up * dot(apart, up);
            if (!possible || l.free || height > leave || slide > (crawls ? 4.5f : 3.2f) || length(apart_level) > longest || dot(speed, up) > 0.9f) {
                l.held = false;
            }
        } else if (possible && !l.free && height < touch && slide < quick && std::abs(dot(speed, up)) < 0.9f && length(l.shift) < 0.12f) {
            l.held = true;
            l.held_time = 0;
            l.point = raw + l.shift;
        }
        if (l.held) {
            vec shift = l.point - raw;
            shift = shift - up * dot(shift, up);
            const vec before = l.shift - up * dot(l.shift, up);
            l.speed = (shift - before) * (1 / dt) * 0.0f;
            const float lift = std::max(rest - height, l.foot ? 0.0f : -0.13f);
            const float lift_before = dot(l.shift, up);
            l.shift = shift + up * (lift_before + (lift - lift_before) * (1 - fade(lift > lift_before ? 0.005f : 0.02f, dt)));
        } else {
            const float lift = height < 5 ? std::max(rest - height, 0.0f) : 0;
            calm(l.shift, l.speed, 0.045f, dt);
            const float have = dot(l.shift, up);
            if (have < lift) {
                l.shift = l.shift + up * ((lift - have) * (1 - fade(0.003f, dt)));
            }
        }
        // Near the surface the end belongs to the pose without leaning, high in the air to the leaned body
        const float close_by = possible ? 1 - city_pose::ramp(rest + 0.08f, rest + 0.38f, height) : 0;
        if (close_by > 0 || length(l.shift) > 0.0005f) {
            to[n] = city_pose::mix(j.at[end], wanted.at[end], close_by) + l.shift * std::min(on, 1.0f);
            use[n] = length(to[n] - j.at[end]) > 0.0005f;
            const float leg = length(j.at[static_cast<size_t>(l.middle)] - j.at[static_cast<size_t>(l.upper)]) + length(j.at[end] - j.at[static_cast<size_t>(l.middle)]);
            // Getting going: the foot that leaves the ground does not reach the speed of the hip within one picture
            if (l.foot && walks && !l.held && r.stepping && r.share < 1 && g_drawn.known >= 2) {
                const size_t k = watched(l.end);
                const vec jump = to[n] - g_drawn.last[k] * 2 + g_drawn.before[k];
                const float over = std::min(length(jump) - g.allowed[k], 0.10f);
                if (over > 0) {
                    const vec back = unit(jump) * over;
                    to[n] = to[n] - back;
                    l.shift = l.shift - back;
                    use[n] = true;
                }
            }
            lower = std::max(lower, l.foot && close_by > 0.5f ? length(to[n] - j.at[static_cast<size_t>(l.upper)]) - leg * 0.99f : 0.0f);
        }
    }
    lower = std::min(lower, 0.06f);
    static float s_lower = 0;
    s_lower += (lower - s_lower) * (1 - fade(0.04f, dt));
    if (s_lower > 0.0005f) {
        for (auto &p : j.at) {
            p = p - up * s_lower;
        }
    }
    for (size_t n = 0; n < 4; ++n) {
        if (use[n] || (s_lower > 0.0005f && to[n].x * to[n].x > 0)) {
            auto &l = g.limbs[n];
            const vec ahead = l.side * actor;
            settle(j, l, to[n], shift_before[n], ahead);
        }
    }
}

// Rolling after a fall: head and hands never get deeper than in the pose of the game
void keep_out(joints &j, const joints &game)
{
    constexpr std::pair<int, float> ENDS[]{{HEAD, 0.14f}, {L_HAND, 0.06f}, {R_HAND, 0.06f}, {L_FORE, 0.06f}, {R_FORE, 0.06f}};
    if (g.loco == 2) {
        return;
    }
    float lowest = 1e9f, deepest = 0;
    size_t where = 0;
    for (const auto &[bone, radius] : ENDS) {
        const auto i = static_cast<size_t>(bone);
        if (j.at[i].y - radius < lowest) {
            lowest = j.at[i].y - radius;
            where = i;
        }
    }
    vec point, normal;
    const vec above{game.at[where].x, std::max(game.at[where].y, j.at[where].y) + 0.6f, game.at[where].z};
    if (!surface(above, above - vec{0, 1.2f, 0}, point, normal) || normal.y < 0.6f) {
        return;
    }
    for (const auto &[bone, radius] : ENDS) {
        const auto i = static_cast<size_t>(bone);
        const float least = std::min(game.at[i].y - point.y, radius);
        deepest = std::max(deepest, least - (j.at[i].y - point.y));
    }
    const float up = std::min(deepest, 0.4f) * g.weight;
    if (up > 0) {
        for (auto &p : j.at) {
            p.y += up;
        }
    }
}

// 4. Drawn on twos: only in the air and in blows on the spot. On the ground a held pose would glide by 1 to 2 m with every step.
bool held_move(vec place, float dt)
{
    static vec s_place;
    const float speed = length(place - s_place) / dt;
    s_place = place;
    if (g.loco == 3 || g.loco == 5 || g.loco == 6) {
        return g.limbs[0].height > 0.5f && g.limbs[1].height > 0.5f;
    }
    if (g.loco != 1 || speed > 2 || g_rig.symbiote) {
        return false;
    }
    const char *name = clip_name(g.clip);
    for (const char *start : {"usmidl", "usmwalk", "usmrun", "usmlnd", "usminttrn", "usmexttrn", "usmcrch"}) {
        if (std::strncmp(name, start, std::strlen(start)) == 0) {
            return false;
        }
    }
    return true;
}

void hold(joints &j, const rotation &actor, vec place, float dt, bool jump)
{
    const bool wanted = g_cfg.twos > 0 && held_move(place, dt);
    if (!wanted || g.weight < 0.5f) {
        g.kept_known = false;
        return;
    }
    constexpr float BEAT = 2 / 24.0f;
    g.beat += dt;
    g.kept_time += dt;
    const auto back = inverse(actor);
    if (!g.kept_known || g.beat >= BEAT || (jump && g.kept_time > 0.04f)) {
        g.beat = g.kept_known && g.beat >= BEAT ? std::fmod(g.beat, BEAT) : 0;
        g.kept_time = 0;
        for (size_t i = 0; i < BONES; ++i) {
            g.kept.turn[i] = j.turn[i] * back;
            g.kept.at[i] = (j.at[i] - place) * back;
        }
        g.kept_place = place;
        g.kept_axes = actor;
        g.kept_known = true;
    }
    const bool whole = g_cfg.twos >= 2;
    const auto &axes = whole ? g.kept_axes : actor;
    const vec at = whole ? g.kept_place : place;
    for (size_t i = 0; i < BONES; ++i) {
        j.turn[i] = g.kept.turn[i] * axes;
        j.at[i] = g.kept.at[i] * axes + at;
    }
}

int64_t ticks()
{
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return v.QuadPart;
}

bool to_check(uint32_t step) { return g_cfg.log != 0 && (step == 1 || (step >= 400 && step % 100 == 0 && step <= 900)); }

// ---------------------------------------------------------------------------------------------
// Tricks in the air and the posture on the web: only the drawn figure, on top of everything else. Called for by spider_moves.cpp

struct trick_t {
    int pose, held;      // while he turns; while the button stays down
    float turns, twists;  // somersaults forwards, screws to his right
    float seconds;
};
constexpr trick_t TRICKS[]{{AIR_TUCK, AIR_COVER, 2, 0, 1.0f}, {AIR_LAYOUT, AIR_LAYOUT, -1, 0, 0.95f}, {AIR_CORK, AIR_STAR, 0, -2, 0.95f}, {AIR_CORK, AIR_STAR, 0, 2, 0.95f}};

constexpr int ROUND = 1000;  // legs in a loop on the web: between two poses

struct {
    int which = -1;
    bool held = false, stops = false;
    float t = 0;       // share of the turn, 1 = done
    float into = 0;    // weight of the pose
    float hold = 0;    // weight of the held pose against the one of the turn
    int legs = -1, legs_next = -1;  // posture on the web
    float legs_weight = 0, legs_wish = 0, legs_bend = 0;
    int strike = -1;  // kick out of the swing or leap to an enemy
    float strike_weight = 0, strike_wish = 0, strike_tilt = 0, strike_tilt_wish = 0;
    float dive_weight = 0, dive_wish = 0, dive_tilt = 0, dive_tilt_wish = 0, dive_clock = 0;
    float sprint_weight = 0, sprint_wish = 0, sprint_phase = 0;
} t_state;

// Fast in the middle, begins and ends still
float turned(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t - std::sin(2 * PI * t) / (2 * PI) * 0.72f;
}

void tricks(joints &j, const std::array<vec, BONES> &offset, const rotation &axes, float dt)
{
    auto &s = t_state;
    if (s.legs_next != s.legs) {
        s.legs_weight = std::max(s.legs_weight - dt / 0.22f, 0.0f);
        if (s.legs_weight <= 0) {
            s.legs = s.legs_next;
        }
    } else {
        s.legs_weight += (s.legs_wish - s.legs_weight) * (1 - fade(0.09f, dt));
    }
    const bool legs = s.legs >= 0 && s.legs_weight > 0.003f;
    s.strike_weight += std::clamp(s.strike_wish - s.strike_weight, -dt / 0.2f, dt / 0.11f);
    const bool strikes = s.strike >= 0 && s.strike_weight > 0.003f;
    s.dive_weight += std::clamp(s.dive_wish - s.dive_weight, -dt / 0.22f, dt / 0.30f);
    const bool dives = s.dive_weight > 0.003f;
    s.sprint_weight += std::clamp(s.sprint_wish - s.sprint_weight, -dt / 0.20f, dt / 0.26f);
    const bool sprints = s.sprint_weight > 0.003f;
    if (s.which < 0 && !legs && !strikes && !dives && !sprints) {
        return;
    }
    std::array<rotation, BONES> local;
    const auto back = inverse(axes);
    for (size_t i = 0; i < BONES; ++i) {
        local[i] = i == 0 ? j.turn[0] : j.turn[i] * inverse(j.turn[parent_of(i)]);
    }
    vec root = j.at[0];
    if (legs) {
        const bool round = s.legs == ROUND;
        const auto pose = key_body(round ? static_cast<int>(AIR_LAYOUT) : s.legs), tuck = key_body(AIR_TUCK);
        for (const int i : {L_THIGH, L_CALF, L_FOOT, L_TOE, R_THIGH, R_CALF, R_FOOT, R_TOE}) {
            const auto k = static_cast<size_t>(i);
            local[k] = part_way(local[k], round ? part_way(pose.local[k], tuck.local[k], s.legs_bend) : pose.local[k], s.legs_weight);
        }
    }
    if (strikes) {
        const auto pose = key_body(s.strike);
        s.strike_tilt += (s.strike_tilt_wish - s.strike_tilt) * (1 - fade(0.05f, dt));
        const auto placed = from_turn(vec{s.strike_tilt, 0, 0}) * axes;
        const float e = ease(s.strike_weight);
        for (size_t i = 0; i < BONES; ++i) {
            local[i] = part_way(local[i], i == 0 ? pose.local[i] * placed : pose.local[i], e);
        }
    }
    if (sprints) {
        // In step with the run of the game below it, so its footsteps fit
        const auto state = mem<uint32_t>(mem<uint32_t>(g.actor + 0x74) + 0x14 + 0x14);
        const float game = state != 0 ? mem<float>(state + 0x18) : 0.0f;
        s.sprint_phase += dt * 1.4f / RUN_SECONDS;
        float behind = game - s.sprint_phase;
        behind -= std::round(behind);
        s.sprint_phase += s.sprint_wish > 0 ? behind * (s.sprint_weight < 0.1f ? 1.0f : 1 - fade(0.05f, dt)) : 0.0f;
        body_t cycle;
        cycle.local = local;
        step_body(cycle, SPRINT, s.sprint_phase);
        const float e = ease(s.sprint_weight);
        for (const auto i : BODY) {
            local[i] = part_way(local[i], i == 0 ? cycle.local[i] * axes : cycle.local[i], e);
        }
        const auto *m = mem<const float *>(g.actor + 0x14);
        root = city_pose::mix(root, cycle.root * axes + vec{m[12], m[13], m[14]}, e);
    }
    if (dives) {
        auto pose = key_body(AIR_DIVE);
        s.dive_clock += dt;
        s.dive_tilt += (s.dive_tilt_wish - s.dive_tilt) * (1 - fade(0.12f, dt));
        // The wind pulls at arms and lower legs, he rocks a little from side to side
        const float c = s.dive_clock, gust = 0.6f + 0.4f * std::sin(c * 2.3f);
        const auto shake = [&](int i, vec v) { pose.local[static_cast<size_t>(i)] = pose.local[static_cast<size_t>(i)] * from_turn(v * gust); };
        shake(L_CALF, {0, 0.10f * std::sin(c * 13.0f), 0});
        shake(R_CALF, {0, 0.12f * std::sin(c * 11.3f + 2), 0});
        shake(L_UPPER, {0, 0.05f * std::sin(c * 9.1f), 0.05f * std::sin(c * 7.3f)});
        shake(R_UPPER, {0, 0.05f * std::sin(c * 8.3f + 1), 0.05f * std::sin(c * 6.7f + 3)});
        shake(L_FORE, {0, 0.06f * std::sin(c * 14.9f), 0});
        shake(R_FORE, {0, 0.06f * std::sin(c * 13.7f + 2), 0});
        const auto placed = from_turn(vec{s.dive_tilt, 0, 0}) * from_turn(vec{0, 0, 0.10f * std::sin(c * 1.9f)}) * axes;
        const float e = ease(s.dive_weight);
        for (size_t i = 0; i < BONES; ++i) {
            local[i] = part_way(local[i], i == 0 ? pose.local[i] * placed : pose.local[i], e);
        }
    }
    if (s.which >= 0) {
        const auto &trick = TRICKS[s.which];
        const bool turning = s.t < 1;
        s.t += dt / trick.seconds * (s.stops ? 2.6f : 1.0f);
        const bool stays = s.held && !s.stops;
        const float wish = turning && s.t < 0.86f ? 1.0f : stays ? 1.0f : 0.0f;
        s.into += std::clamp(wish - s.into, -dt / (s.stops ? 0.13f : 0.24f), dt / 0.13f);
        s.hold += std::clamp((s.t > 0.8f && stays ? 1.0f : 0.0f) - s.hold, -dt / 0.25f, dt / 0.22f);
        if (s.t >= 1 && s.into <= 0) {
            s.which = -1;
            s.hold = 0;
        }
        const auto pose = key_body(trick.pose), kept = key_body(trick.held);
        const float e = ease(s.into), h = ease(s.hold);
        for (size_t i = 0; i < BONES; ++i) {
            auto wanted = h > 0 ? part_way(pose.local[i], kept.local[i], h) : pose.local[i];
            if (i == 0) {
                wanted = wanted * axes;
            }
            local[i] = part_way(local[i], wanted, e);
        }
        const float way = turned(s.t) * 2 * PI;
        auto spin = about(vec{1, 0, 0}, way * trick.turns) * about(vec{0, 1, 0}, way * trick.twists);
        // A screw leans over a little, or it looks like a top
        if (std::abs(trick.twists) > 0) {
            spin = spin * about(vec{0, 0, 1}, -0.5f * std::sin(PI * std::clamp(s.t, 0.0f, 1.0f)) * (trick.twists > 0 ? 1.0f : -1.0f));
        }
        // About the middle of the body, not about the hip
        const vec middle = (j.at[0] + j.at[3]) * 0.5f;
        const auto world = back * spin * axes;
        local[0] = local[0] * world;
        root = (root - middle) * world + middle;
    }
    forward(j, local, offset, root);
}

void compute(uint32_t actor)
{
    if (g.actor != actor) {
        g.actor = actor;
        restart();
        g.ready = false;
        g.usable = false;
        g.fresh = 1;
    }
    if (g.ready && g.fresh == 0) {
        return;
    }
    const auto begin = ticks();
    const float dt = std::clamp(g.passed, 0.0f, 0.1f);
    g.passed = 0;
    g.fresh = 0;
    g.ready = true;

    const auto ifc = vcall<uint32_t>(actor, 0x130);
    const auto *model = mem<const city_pose::matrix *>(actor + 0xE0);
    const int count = mem<uint16_t>(actor + 0xE4);
    const auto *po = mem<const float *>(actor + 0x14);
    g.count = ifc != 0 ? mem<int>(ifc + 0x10) : 0;
    const auto *world = ifc != 0 ? mem<const city_pose::matrix *>(ifc + 0xC) : nullptr;
    const bool scene = in_scene();
    const bool photo = photo_is_active();
    const bool symbiote = g.count >= 60 && g.count < BONES;  // the model has 94, the tentacles are drawn on their own
    static uint32_t s_told = 0;
    if (g_cfg.log != 0 && s_told != actor) {
        s_told = actor;
        log_line("figure %08X: %d bones in the model, %d drawn", static_cast<unsigned>(actor), count, g.count);
    }
    const bool peter = !symbiote && g.count >= city_pose::PETER.bones && city_pose::is_peter(model, count);
    if (symbiote != g_rig.symbiote || peter != g_rig.peter) {
        g_rig = symbiote ? rig_t{true, false, 60, SYMBIOTE_PARENT, 1.4f, 0.045f, 0.07f} : peter ? rig_t{false, true, city_pose::PETER.bones} : rig_t{};
        restart();
    }
    g.usable = count >= g_rig.count && g.count >= g_rig.count && g.count <= BONES + 60 && model != nullptr && world != nullptr && po != nullptr;
    if (g.usable && dt > 0 && to_check(g.step)) {
        float worst = 0;
        std::string late;
        const rotation a{{{po[0], po[1], po[2]}, {po[4], po[5], po[6]}, {po[8], po[9], po[10]}}};
        for (int i = 0; i < g_rig.count; ++i) {
            const float d = length(city_pose::position(model[i]) * a + vec{po[12], po[13], po[14]} - city_pose::position(world[i]));
            worst = std::max(worst, d);
            if (d > 0.02f) {
                late += " " + std::to_string(i);
            }
        }
        if (!late.empty()) {
            log_line("step %u, late bones:%s", static_cast<unsigned>(g.step), late.c_str());
        }
        log_line("hero %08X: %d bones in the model, %d drawn, model and world differ by %.4f m, scale %.3f", static_cast<unsigned>(actor), count, g.count, num(worst),
                 num(length({po[0], po[1], po[2]})));
    }
    if (!g.usable) {
        return;
    }
    city_pose::g_watched = model;
    if (std::exchange(city_pose::g_watched_moved, false)) {
        r.moved_by_others = 0.1f;
    }
    // the game stands still. In the photo mode the pose stays as it was, also when a costume with another number of bones is put on there
    if (dt <= 0 || (photo && g.matrices != nullptr && g.held_count == g.count)) {
        if (g.matrices == nullptr) {
            g.usable = false;
        }
        return;
    }
    ++g.step;
    g.last_dt = dt;

    const float wish = g_cfg.on > 0 && !scene ? (finisher::is_running() ? 0.0f : 1.0f) : 0.0f;
    g.weight += std::clamp(wish - g.weight, -dt * 6, dt * 6);

    const vec place{po[12], po[13], po[14]};
    const rotation actor_axes = city_pose::axes(*reinterpret_cast<const city_pose::matrix *>(po));
    const rotation actor_full{{{po[0], po[1], po[2]}, {po[4], po[5], po[6]}, {po[8], po[9], po[10]}}};
    joints before, now;
    std::array<rotation, BONES> local;
    std::array<vec, BONES> offset;
    for (size_t i = 0; i < BONES; ++i) {
        // Not from "world": head, hands and feet are one picture old there when the figure is drawn
        const int bone = bone_at(i);
        if (bone == EMPTY) {
            const auto p = parent_of(i);
            before.turn[i] = before.turn[p];
            before.at[i] = before.at[p];
            local[i] = rotation{};
            offset[i] = {};
            continue;
        }
        before.turn[i] = city_pose::axes(model[bone]) * actor_axes;
        before.at[i] = city_pose::position(model[bone]) * actor_full + place;
        if (i == 0) {
            local[0] = before.turn[0];
        } else {
            const auto p = parent_of(i);
            const auto back = inverse(before.turn[p]);
            local[i] = before.turn[i] * back;
            offset[i] = (before.at[i] - before.at[p]) * back;
        }
    }

    const auto clip = clip_of(actor);
    const auto controller = mem<uint32_t>(actor + 0x8C);
    const int loco = controller != 0 ? mem<int>(controller + 0xC) : -1;
    const bool new_clip = clip.clip != g.clip || clip.parts != g.parts || loco != g.loco;
    g.clip = clip.clip;
    g.parts = clip.parts;
    g.loco = loco;

    bool jump = false;
    float jump_size = 0;
    vec root = before.at[0];
    const joints game = before;
    if (!g_rig.symbiote) {  // Venom and Carnage keep their threatening stance
        rest(before, local, offset, root, actor_axes, actor_full, place, clip, dt);
    }
    soften(local, root, dt, new_clip, jump_size, jump);
    lay_over(now, game, local, offset, root);
    joints wanted = now;
    move_body(now, actor_axes, place, dt);
    keep_contacts(now, wanted, before, actor_axes, dt);
    keep_out(now, before);
    remember_drawn(now);
    hold(now, actor_axes, place, dt, jump);
    if (!g_rig.symbiote) {
        tricks(now, offset, actor_axes, dt);
    }

    g.buffer = (g.buffer + 1) % 3;
    auto *out = g.out[g.buffer];
    std::memcpy(out, world, static_cast<size_t>(g.count) * 64);
    for (size_t i = 0; i < BONES; ++i) {
        if (bone_at(i) == EMPTY) {
            continue;
        }
        auto *m = out + bone_at(i) * 16;
        const float scale[3]{length({m[0], m[1], m[2]}), length({m[4], m[5], m[6]}), length({m[8], m[9], m[10]})};
        for (int k = 0; k < 3; ++k) {
            const vec r = now.turn[i].r[k] * scale[k];
            m[k * 4] = r.x, m[k * 4 + 1] = r.y, m[k * 4 + 2] = r.z;
        }
        m[12] = now.at[i].x, m[13] = now.at[i].y, m[14] = now.at[i].z;
    }
    if (g_rig.peter) {  // the root of the neck stays on the chest and moves with the place of the neck
        constexpr auto CHEST = static_cast<size_t>(city_pose::PETER.spine[2]);
        auto &m = *reinterpret_cast<city_pose::matrix *>(out + city_pose::NECK_ROOT * 16);
        const auto turn = city_pose::axes(model[city_pose::NECK_ROOT]) * actor_axes * inverse(game.turn[CHEST]) * now.turn[CHEST];
        const vec was = city_pose::position(model[city_pose::NECK_ROOT]) * actor_full + place - game.at[NECK];
        const vec at = was * inverse(game.turn[CHEST]) * now.turn[CHEST] + now.at[NECK];
        for (int k = 0; k < 3; ++k) {
            const vec row = turn.r[k] * length({m[k * 4], m[k * 4 + 1], m[k * 4 + 2]});
            m[k * 4] = row.x, m[k * 4 + 1] = row.y, m[k * 4 + 2] = row.z;
        }
        m[12] = at.x, m[13] = at.y, m[14] = at.z;
    }
    for (auto i = static_cast<size_t>(g_rig.count); i < static_cast<size_t>(g.count); ++i) {  // things on top of the figure go with the chest
        auto &m = *reinterpret_cast<city_pose::matrix *>(out + i * 16);
        const vec at = city_pose::position(m);
        const auto by = inverse(game.turn[3]) * now.turn[3];
        city_pose::turn(m, by, game.at[3]);
        const vec moved = now.at[3] - game.at[3];
        m[12] += moved.x, m[13] += moved.y, m[14] += moved.z;
        static_cast<void>(at);
    }
    bool sound = true;
    for (int i = 0; i < g_rig.count * 16; ++i) {
        uint32_t bits = 0;
        std::memcpy(&bits, out + i, 4);
        sound = sound && (bits & 0x7F800000) != 0x7F800000;
    }
    if (!sound) {
        log_line("not a number, layer started anew");
        restart();
        g.usable = false;
        g.matrices = nullptr;
        return;
    }
    g.matrices = out;
    g.held_count = g.count;

    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    g.cost += static_cast<float>(static_cast<double>(ticks() - begin) * 1000 / static_cast<double>(frequency.QuadPart));
    if (++g.cost_count == 600) {
        if (g_cfg.log != 0) {
            log_line("%.4f ms per picture, %d soft changes in 600 pictures", num(g.cost / 600), g.jumps);
        }
        g.cost = 0;
        g.cost_count = g.jumps = 0;
    }
    record(game, now, place, dt, clip.weight, clip.rate, clip.queue, jump, jump_size);
}

bool at_work() { return g.matrices != nullptr && g.usable && (g.weight > 0.001f); }

// ---------------------------------------------------------------------------------------------
// Cloth: the part of a coat below the belt hangs on a coarse net of particles. The vertices keep their place on the net.

// A cape is one connected piece behind the body, open in front. Its net hangs from the shoulders, see make_cape.

constexpr int COLUMNS = 21, ROWS = 8, CAPE_ROWS = 10;
constexpr float BELT = 0.065f;      // height in the bind pose where the net of a coat hangs
constexpr float CAPE_TOP = 0.30f;   // the same of a cape
constexpr float CAPE_CENTER = 0.06f;  // the columns of a cape stand around this line in front of the spine

struct cloth_t {
    struct hanging { uint32_t vertex; float u, w; vec off, normal; float fade; };
    struct source { std::array<uint8_t, 4> bone; std::array<float, 4> weight; vec at, normal; };
    std::vector<hanging> hanging_ones;
    std::vector<source> sources;            // per hanging vertex
    std::array<vec, COLUMNS * CAPE_ROWS> rest, at, old, wanted;
    std::array<uint32_t, COLUMNS * CAPE_ROWS> nearest;
    int rows = ROWS;
    bool cape = false;
    std::array<source, COLUMNS * CAPE_ROWS> holds;  // cape: bones of each place on the net
    std::array<vec, COLUMNS * CAPE_ROWS> outward;   // cape: away from the body, in the bind pose
    std::array<float, COLUMNS * CAPE_ROWS> hang;    // cape: length of the cloth above, down from the first row
    float last_h = 0;
    float flutter = 0;
    std::vector<uint16_t> bones;
    IDirect3DVertexBuffer9 *buffers[2]{};
    int buffer = 0;
    uint32_t step = 0;
    bool usable = false, started = false;
    float left = 0;
    std::vector<float> corners;  // what the buffer holds, 16 floats each
};
std::map<const void *, cloth_t> g_cloth;
float g_cloth_cost = 0;
int g_cloth_count = 0;

size_t cell(int c, int r) { return static_cast<size_t>(r * COLUMNS + c); }

struct frame_t { vec at; rotation axes; };
using net_t = std::array<vec, COLUMNS * CAPE_ROWS>;
net_t normals_of(const net_t &p, int rows)
{
    net_t n;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < COLUMNS; ++c) {
            const vec across = p[cell(std::min(c + 1, COLUMNS - 1), r)] - p[cell(std::max(c - 1, 0), r)];
            const vec down = p[cell(c, std::min(r + 1, rows - 1))] - p[cell(c, std::max(r - 1, 0))];
            n[cell(c, r)] = unit(cross(across, down));
        }
    }
    return n;
}
frame_t on_net(const net_t &p, const net_t &normals, float u, float w, int rows)
{
    const int c = std::clamp(static_cast<int>(u), 0, COLUMNS - 2), r = std::clamp(static_cast<int>(w), 0, rows - 2);
    const float a = u - static_cast<float>(c), b = w - static_cast<float>(r);
    const vec p00 = p[cell(c, r)], p10 = p[cell(c + 1, r)], p01 = p[cell(c, r + 1)], p11 = p[cell(c + 1, r + 1)];
    const vec across = city_pose::mix(p10 - p00, p11 - p01, b);
    const vec n = unit(city_pose::mix(city_pose::mix(normals[cell(c, r)], normals[cell(c + 1, r)], a), city_pose::mix(normals[cell(c, r + 1)], normals[cell(c + 1, r + 1)], a), b));
    const vec x = unit(across - n * dot(across, n));
    return {city_pose::mix(city_pose::mix(p00, p10, a), city_pose::mix(p01, p11, a), b), {{x, cross(n, x), n}}};
}

// Buffers that can be changed, with everything that does not hang already in them
bool make_buffers(cloth_t &c, const motion::cloth_request &q)
{
    for (auto &b : c.buffers) {
        void *to = nullptr;
        const UINT size = q.count * 64;
        if (FAILED(IDirect3DDevice9_CreateVertexBuffer(ui::device(), size, 0, 0, D3DPOOL_MANAGED, &b, nullptr)) || FAILED(IDirect3DVertexBuffer9_Lock(b, 0, size, &to, 0)) || to == nullptr) {
            return false;
        }
        std::memcpy(to, q.vertices, size);
        IDirect3DVertexBuffer9_Unlock(b);
    }
    log_line("%s: %u vertices hang on %d particles", c.cape ? "cape" : "cloth", static_cast<unsigned>(c.hanging_ones.size()), COLUMNS * c.rows);
    return true;
}

cloth_t::source source_of(const motion::cloth_request &q, uint32_t i)
{
    float f[16];
    std::memcpy(f, q.vertices + i * size_t{64}, 64);
    cloth_t::source s;
    s.at = {f[0], f[1], f[2]};
    s.normal = {f[3], f[4], f[5]};
    for (size_t k = 0; k < 4; ++k) {
        s.bone[k] = static_cast<uint8_t>(f[8 + k]);
        s.weight[k] = f[12 + k];
    }
    return s;
}

// The corners of a cape: one connected piece from the shoulders to the legs, nothing of it in front. Empty = there is none.
std::vector<uint32_t> cape_of(const motion::cloth_request &q)
{
    std::vector<uint32_t> next(q.count);
    std::map<std::array<float, 3>, uint32_t> places;
    const auto root = [&](uint32_t v) {
        while (next[v] != v) {
            v = next[v] = next[next[v]];
        }
        return v;
    };
    for (uint32_t i = 0; i < q.count; ++i) {
        next[i] = i;
        std::array<float, 3> p{};
        std::memcpy(p.data(), q.vertices + i * size_t{64}, 12);
        if (const auto [it, added] = places.emplace(p, i); !added) {
            next[i] = it->second;
        }
    }
    for (uint32_t i = 0; i + 2 < q.index_count; i += 3) {
        next[root(q.indices[i])] = root(q.indices[i + 1]);
        next[root(q.indices[i + 1])] = root(q.indices[i + 2]);
    }
    struct size_of_piece { uint32_t count = 0; float low = 9, high = -9, front = -9, wide = 0; };
    std::map<uint32_t, size_of_piece> pieces;
    for (uint32_t i = 0; i < q.count; ++i) {
        float p[3];
        std::memcpy(p, q.vertices + i * size_t{64}, 12);
        auto &s = pieces[root(i)];
        ++s.count;
        s.low = std::min(s.low, p[1]);
        s.high = std::max(s.high, p[1]);
        s.front = std::max(s.front, p[2]);
        s.wide = std::max(s.wide, std::abs(p[0]));
    }
    std::vector<uint32_t> list;
    for (const auto &[first, s] : pieces) {
        if (s.count >= 400 && s.low < -0.25f && s.high > CAPE_TOP && s.front < CAPE_CENTER && s.wide > 0.2f && list.empty()) {
            for (uint32_t i = 0; i < q.count; ++i) {
                if (root(i) == first) {
                    list.push_back(i);
                }
            }
        }
    }
    return list;
}

// The net lies in the middle of the cape, between its outer and its inner side, and ends where the cape ends in front. Both
// sides and every seam ask the same net, so they cannot come apart.
bool make_cape(cloth_t &c, const motion::cloth_request &q, const std::vector<uint32_t> &all)
{
    c.cape = true;
    c.rows = CAPE_ROWS;
    c.bones.assign(q.bones, q.bones + q.bone_count);
    std::vector<cloth_t::source> points;
    float low = 1;
    for (const auto i : all) {
        points.push_back(source_of(q, i));
        low = std::min(low, points.back().at.y);
    }
    const auto angle = [](vec v) { return std::atan2(v.x, CAPE_CENTER - v.z); };  // 0 = behind, grows to the right
    const float height = (CAPE_TOP - low) / (CAPE_ROWS - 1);
    // Front edges at each height
    std::array<float, CAPE_ROWS> from, to;
    for (int r = 0; r < CAPE_ROWS; ++r) {
        const float y = CAPE_TOP - height * static_cast<float>(r);
        from[static_cast<size_t>(r)] = 9;
        to[static_cast<size_t>(r)] = -9;
        for (const auto &p : points) {
            if (std::abs(p.at.y - y) < height) {
                from[static_cast<size_t>(r)] = std::min(from[static_cast<size_t>(r)], angle(p.at));
                to[static_cast<size_t>(r)] = std::max(to[static_cast<size_t>(r)], angle(p.at));
            }
        }
        if (from[static_cast<size_t>(r)] > -0.5f || to[static_cast<size_t>(r)] < 0.5f) {
            return false;
        }
    }
    const auto edge = [&](const std::array<float, CAPE_ROWS> &e, float w) {
        const int r = std::clamp(static_cast<int>(w), 0, CAPE_ROWS - 2);
        return e[static_cast<size_t>(r)] + (e[static_cast<size_t>(r + 1)] - e[static_cast<size_t>(r)]) * (w - static_cast<float>(r));
    };
    for (int r = 0; r < CAPE_ROWS; ++r) {
        for (int k = 0; k < COLUMNS; ++k) {
            const auto i = cell(k, r);
            const float w = static_cast<float>(r), y = CAPE_TOP - height * w;
            const float a = edge(from, w) + (edge(to, w) - edge(from, w)) * static_cast<float>(k) / (COLUMNS - 1);
            float sum = 0, radius = 0;
            std::array<float, 20> share{};
            for (const auto &p : points) {
                const float da = (angle(p.at) - a) / 0.09f, dy = (p.at.y - y) / 0.045f;
                const float weight = std::exp(-0.5f * (da * da + dy * dy)) + 1e-12f;
                sum += weight;
                radius += weight * std::hypot(p.at.x, p.at.z - CAPE_CENTER);
                for (size_t b = 0; b < 4; ++b) {
                    share[p.bone[b]] += weight * p.weight[b];
                }
            }
            radius /= sum;
            c.rest[i] = {std::sin(a) * radius, y, CAPE_CENTER - std::cos(a) * radius};
            c.outward[i] = {std::sin(a), 0, -std::cos(a)};
            c.hang[i] = r == 0 ? 0 : c.hang[cell(k, r - 1)] + length(c.rest[i] - c.rest[cell(k, r - 1)]);
            // A cape does not follow the legs
            auto &h = c.holds[i];
            float whole = 0;
            for (size_t b = 0; b < q.bone_count; ++b) {
                if (q.bones[b] >= L_THIGH) {
                    share[0] += share[b], share[b] = 0;
                }
            }
            for (size_t b = 0; b < 4; ++b) {
                const auto most = std::max_element(share.begin(), share.end());
                h.bone[b] = static_cast<uint8_t>(most - share.begin());
                h.weight[b] = *most;
                whole += *most;
                *most = 0;
            }
            for (auto &v : h.weight) {
                v /= whole;
            }
        }
    }
    const auto rest_normals = normals_of(c.rest, CAPE_ROWS);
    for (size_t i = 0; i < all.size(); ++i) {
        const auto &s = points[i];
        if (s.at.y >= CAPE_TOP) {
            continue;
        }
        cloth_t::hanging h;
        h.vertex = all[i];
        h.w = std::clamp((CAPE_TOP - s.at.y) / height, 0.0f, CAPE_ROWS - 1.0f);
        h.u = std::clamp((angle(s.at) - edge(from, h.w)) / (edge(to, h.w) - edge(from, h.w)) * (COLUMNS - 1), 0.0f, COLUMNS - 1.0f);
        const auto f = on_net(c.rest, rest_normals, h.u, h.w, CAPE_ROWS);
        const auto back = inverse(f.axes);
        h.off = (s.at - f.at) * back;
        h.normal = s.normal * back;
        h.fade = city_pose::ramp(0, 1.5f, h.w);
        c.hanging_ones.push_back(h);
        c.sources.push_back(s);
    }
    return make_buffers(c, q);
}

bool make_cloth(cloth_t &c, const motion::cloth_request &q)
{
    if (const auto cape = cape_of(q); !cape.empty() && ui::device() != nullptr) {
        return make_cape(c, q, cape);
    }
    float low = 1;
    std::vector<uint32_t> list;
    for (uint32_t i = 0; i < q.count; ++i) {
        float f[16];
        std::memcpy(f, q.vertices + i * size_t{64}, 64);
        if (f[1] < BELT && std::abs(f[0]) < 0.45f) {
            list.push_back(i);
            low = std::min(low, f[1]);
        }
    }
    const auto dev = ui::device();
    if (list.size() < 400 || low > -0.25f || dev == nullptr) {
        return false;
    }
    c.bones.assign(q.bones, q.bones + q.bone_count);
    for (const auto i : list) {
        c.sources.push_back(source_of(q, i));
    }
    const auto angle = [](vec v) { const float a = std::atan2(v.x, v.z); return a < 0 ? a + 2 * PI : a; };
    for (int r = 0; r < ROWS; ++r) {
        const float y = BELT + (low - BELT) * static_cast<float>(r) / (ROWS - 1);
        for (int k = 0; k < COLUMNS; ++k) {
            const float a = 2 * PI * static_cast<float>(k) / (COLUMNS - 1);
            float best = 1e9f, radius = 0.2f;
            for (size_t i = 0; i < c.sources.size(); ++i) {
                const vec p = c.sources[i].at;
                const float d = std::remainder(angle(p) - a, 2 * PI);
                // front edges: the last column belongs to the left side, the first one to the right side
                const bool other = (k == 0 && d < -0.001f) || (k == COLUMNS - 1 && d > 0.001f);
                const float distance = d * d * 0.09f + (p.y - y) * (p.y - y) + (other ? 1.0f : 0.0f);
                if (distance < best) {
                    best = distance;
                    radius = std::sqrt(p.x * p.x + p.z * p.z);
                    c.nearest[cell(k, r)] = static_cast<uint32_t>(i);
                }
            }
            c.rest[cell(k, r)] = {std::sin(a) * radius, y, std::cos(a) * radius};
        }
    }
    const auto rest_normals = normals_of(c.rest, ROWS);
    for (size_t i = 0; i < list.size(); ++i) {
        const auto &s = c.sources[i];
        cloth_t::hanging h;
        h.vertex = list[i];
        h.u = std::clamp(angle(s.at) / (2 * PI) * (COLUMNS - 1), 0.0f, COLUMNS - 1.0f);
        h.w = std::clamp((BELT - s.at.y) / (BELT - low) * (ROWS - 1), 0.0f, ROWS - 1.0f);
        const auto f = on_net(c.rest, rest_normals, h.u, h.w, ROWS);
        const auto back = inverse(f.axes);
        h.off = (s.at - f.at) * back;
        h.normal = s.normal * back;
        h.fade = city_pose::ramp(0, 1.3f, h.w);
        c.hanging_ones.push_back(h);
    }
    return make_buffers(c, q);
}

struct skin_t { rotation axes; vec at; };

skin_t skin_of(const float *inverse_bind, int bone, const float *world)
{
    const auto *a = inverse_bind + bone * 16, *b = world + bone * 16;
    float m[16]{};
    for (int r = 0; r < 4; ++r) {
        for (int k = 0; k < 4; ++k) {
            for (int i = 0; i < 3; ++i) {  // the fourth column is not filled
                m[r * 4 + k] += a[r * 4 + i] * b[i * 4 + k];
            }
            m[r * 4 + k] += r == 3 ? b[12 + k] : 0;
        }
    }
    return {{{{m[0], m[1], m[2]}, {m[4], m[5], m[6]}, {m[8], m[9], m[10]}}}, {m[12], m[13], m[14]}};
}

void out_of(vec &p, vec a, vec b, float radius)
{
    const vec ab = b - a;
    const float t = std::clamp(dot(p - a, ab) / std::max(dot(ab, ab), 1e-5f), 0.0f, 1.0f);
    const vec close_by = a + ab * t, d = p - close_by;
    const float l = length(d);
    if (l < radius && l > 1e-4f) {
        p = close_by + d * (radius / l);
    }
}

using skins_t = std::array<skin_t, 20>;
vec placed(const skins_t &skin, const cloth_t::source &s, vec p, bool direction)
{
    vec o;
    for (size_t k = 0; k < 4; ++k) {
        if (s.weight[k] > 0) {
            const auto &m = skin[s.bone[k]];
            o = o + (direction ? p * m.axes : p * m.axes + m.at) * s.weight[k];
        }
    }
    return o;
}

void move_coat(cloth_t &c, const skins_t &skin, float dt)
{
    const auto *world = g.matrices;
    net_t before = c.wanted;
    for (size_t i = 0; i < COLUMNS * ROWS; ++i) {
        c.wanted[i] = placed(skin, c.sources[c.nearest[i]], c.rest[i], false);
    }
    if (!c.started || length(c.wanted[0] - before[0]) > 2.5f) {
        c.at = c.old = before = c.wanted;
        c.started = true;
    }
    const auto bone = [&](int i) { return vec{world[i * 16 + 12], world[i * 16 + 13], world[i * 16 + 14]}; };
    const vec hip = bone(PELVIS), legs[2][3]{{bone(L_THIGH), bone(L_CALF), bone(L_FOOT)}, {bone(R_THIGH), bone(R_CALF), bone(R_FOOT)}};
    float ground = -1e9f;
    if (g.loco == 1) {
        for (int i = 0; i < 2; ++i) {
            const auto &l = g.limbs[static_cast<size_t>(i)];
            ground = l.height < 1 ? std::max(ground, l.plane) : ground;
        }
    }
    constexpr float H = 1 / 120.0f;
    c.left = std::min(c.left + dt, 6 * H);
    const int steps = static_cast<int>(c.left / H + 0.01f);
    c.left -= static_cast<float>(steps) * H;
    for (int n = 1; n <= steps; ++n) {
        const float part = static_cast<float>(n) / static_cast<float>(steps);
        for (int r = 0; r < ROWS; ++r) {
            const float down = static_cast<float>(r) / (ROWS - 1);
            const float stay = r == 0 ? 1.0f : 0.10f * (1 - down) * (1 - down) + 0.012f;  // how much the shape of the coat resists
            for (int k = 0; k < COLUMNS; ++k) {
                const auto i = cell(k, r);
                const vec goal = city_pose::mix(before[i], c.wanted[i], part);
                if (r == 0) {
                    c.old[i] = c.at[i];
                    c.at[i] = goal;
                    continue;
                }
                vec v = (c.at[i] - c.old[i]) * 0.975f;
                v = limited(v, 0.30f);
                c.old[i] = c.at[i];
                c.at[i] = c.at[i] + v + vec{0, -9.8f * H * H, 0};
                c.at[i] = c.at[i] + (goal - c.at[i]) * stay;
            }
        }
        const auto tie = [&](size_t a, size_t b, float strength, bool only_long) {
            const float want = length(c.rest[a] - c.rest[b]);
            const vec d = c.at[b] - c.at[a];
            const float l = length(d);
            if (l < 1e-5f || (only_long && l < want)) {
                return;
            }
            const vec fix = d * ((l - want) / l * strength);
            const bool fixed_a = a < COLUMNS, fixed_b = b < COLUMNS;
            c.at[a] = c.at[a] + fix * (fixed_a ? 0.0f : fixed_b ? 1.0f : 0.5f);
            c.at[b] = c.at[b] - fix * (fixed_b ? 0.0f : fixed_a ? 1.0f : 0.5f);
        };
        for (int round = 0; round < 3; ++round) {
            for (int r = 1; r < ROWS; ++r) {
                for (int k = 0; k < COLUMNS; ++k) {
                    tie(cell(k, r - 1), cell(k, r), 1, false);
                    if (k + 1 < COLUMNS) {
                        tie(cell(k, r), cell(k + 1, r), 0.8f, false);
                        tie(cell(k, r - 1), cell(k + 1, r), 0.3f, false);
                        tie(cell(k + 1, r - 1), cell(k, r), 0.3f, false);
                    }
                    if (r > 1) {
                        tie(cell(k, r - 2), cell(k, r), 0.15f, false);
                    }
                }
            }
            for (auto i = static_cast<size_t>(COLUMNS); i < COLUMNS * ROWS; ++i) {
                auto &p = c.at[i];
                out_of(p, hip + vec{0, 0.02f, 0}, hip, 0.15f);
                for (const auto &leg : legs) {
                    out_of(p, leg[0], leg[1], 0.115f);
                    out_of(p, leg[1], leg[2], 0.085f);
                }
                p.y = std::max(p.y, ground + 0.02f);
            }
        }
    }
}

// A leg or the back pushes the cape away, always to the outer side: what has got to the wrong side comes back the same way,
// so a leg never stands in front of the cloth it belongs behind. "outward" = away from the body at this place of the cape.
struct pusher_t {
    vec a, axis;
    float full = 0, radius_a = 0, radius_b = 0;
    pusher_t(vec from, vec to, float ra, float rb) : a(from), axis(unit(to - from)), full(length(to - from)), radius_a(ra), radius_b(rb) {}
};
void behind(vec &p, const pusher_t &m, vec outward)
{
    const vec axis = m.axis, off = p - m.a;
    const float along = dot(off, axis), over = std::max({-along, along - m.full, 0.0f});  // beyond the ends it is round
    if (over >= m.radius_a) {
        return;
    }
    const float radius = m.radius_a + (m.radius_b - m.radius_a) * std::clamp(along / std::max(m.full, 1e-3f), 0.0f, 1.0f);
    const vec d = off - axis * along;
    vec side = outward - axis * dot(outward, axis);
    const float clear = length(side);
    if (over >= radius) {
        return;
    }
    const float wide = radius * radius - over * over;
    if (clear > 0.35f) {
        side = side * (1 / clear);
        const float height = dot(d, side);
        const vec beside = d - side * height;
        const float rest = wide - dot(beside, beside);
        if (rest > 0) {
            const float missing = std::sqrt(rest) - height;
            if (missing > 0 && missing < radius + 0.28f) {
                p = p + side * missing;
            }
        }
        return;
    }
    const float l = length(d);
    if (l * l < wide && l > 1e-4f) {  // the leg points outward itself: the cloth lies around it
        p = p + d * (std::sqrt(wide) / l - 1);
    }
}

void move_cape(cloth_t &c, const skins_t &skin, float dt)
{
    const auto count = static_cast<size_t>(COLUMNS * c.rows);
    const auto *world = g.matrices;
    const net_t before = c.wanted;
    for (size_t i = 0; i < count; ++i) {
        c.wanted[i] = placed(skin, c.holds[i], c.rest[i], false);
    }
    const auto bone = [&](int i) { return vec{world[i * 16 + 12], world[i * 16 + 13], world[i * 16 + 14]}; };
    vec all;
    for (size_t i = 0; i < count; ++i) {
        all = all + c.at[i];
    }
    const bool fresh = !c.started || !std::isfinite(dot(all, all)) || length(c.wanted[COLUMNS / 2] - before[COLUMNS / 2]) > 2.5f;
    if (fresh) {
        c.at = c.old = c.wanted;
        c.last_h = 1 / 120.0f;
        c.flutter = 0;
        c.started = true;
    }
    const net_t from = fresh ? c.wanted : before;
    const vec hip = bone(PELVIS), chest = bone(3), neck = bone(NECK);
    const vec legs[2][4]{{bone(L_THIGH), bone(L_CALF), bone(L_FOOT), bone(L_TOE)}, {bone(R_THIGH), bone(R_CALF), bone(R_FOOT), bone(R_TOE)}};
    const std::array<pusher_t, 8> body{{{hip, chest, 0.145f, 0.15f}, {chest, neck, 0.15f, 0.12f},
                                        {legs[0][0], legs[0][1], 0.135f, 0.115f}, {legs[0][1], legs[0][2], 0.115f, 0.085f}, {legs[0][2], legs[0][3], 0.085f, 0.07f},
                                        {legs[1][0], legs[1][1], 0.135f, 0.115f}, {legs[1][1], legs[1][2], 0.115f, 0.085f}, {legs[1][2], legs[1][3], 0.085f, 0.07f}}};
    float ground = -1e9f;
    if (g.loco == 1) {
        for (size_t i = 0; i < 2; ++i) {
            ground = g.limbs[i].height < 1 ? std::max(ground, g.limbs[i].plane) : ground;
        }
    }
    // Outward at each place, as the hip stands now
    size_t own = 0, upper = 0;
    for (size_t i = 0; i < c.bones.size(); ++i) {
        own = c.bones[i] == PELVIS ? i : own;
        upper = c.bones[i] == 3 ? i : upper;
    }
    net_t outward;
    for (size_t i = 0; i < count; ++i) {
        const float down = static_cast<float>(i / COLUMNS) / static_cast<float>(c.rows - 1);
        outward[i] = unit(c.outward[i] * skin[down < 0.25f ? upper : own].axes);
    }

    // Whole steps in every picture: a rest that waits for the next one would shake at 144 pictures a second
    const int steps = std::clamp(static_cast<int>(dt * 120 + 0.5f), 1, 8);
    const float h = std::max(dt / static_cast<float>(steps), 1e-4f), ratio = std::min(h / c.last_h, 2.0f);
    c.last_h = h;
    const vec carried = (c.wanted[COLUMNS / 2] - from[COLUMNS / 2]) * (1 / dt);  // speed of the back
    const float wind = std::min(length(carried), 12.0f) / 12;
    std::array<float, CAPE_ROWS> stay{};  // how much the shape of the cape resists
    for (int r = 1; r < c.rows; ++r) {
        const float up = 1 - static_cast<float>(r) / static_cast<float>(c.rows - 1);
        stay[static_cast<size_t>(r)] = 1 - std::pow(1 - (0.16f * up * up * up + 0.006f), h * 120);
    }
    c.flutter = std::fmod(c.flutter + dt * (5 + 9 * wind), 2 * PI * 50);
    for (int n = 1; n <= steps; ++n) {
        const float part = static_cast<float>(n) / static_cast<float>(steps);
        const float scale = n == 1 ? ratio : 1;
        const auto normals = wind > 0.05f ? normals_of(c.at, c.rows) : net_t{};
        for (size_t i = 0; i < count; ++i) {
            const vec goal = city_pose::mix(from[i], c.wanted[i], part);
            const int r = static_cast<int>(i) / COLUMNS, k = static_cast<int>(i) % COLUMNS;
            if (r == 0) {
                c.old[i] = c.at[i];
                c.at[i] = goal;
                continue;
            }
            const float down = static_cast<float>(r) / static_cast<float>(c.rows - 1);
            const vec v0 = (c.at[i] - c.old[i]) * (scale / h);
            vec v = carried + limited(v0 - carried, 20);
            const vec air = v * (-2.2f * std::min(1.0f, 6.5f / std::max(length(v), 0.01f)));  // the air holds back, but never more than this
            const vec pull = (carried - v) * 1.6f;                                            // calms the swinging against the body
            const float wave = std::sin(c.flutter - static_cast<float>(r) * 1.1f + static_cast<float>(k) * 0.45f) * 14 * wind * down;
            v = v + (air + pull + vec{0, -9.8f, 0} + normals[i] * wave) * h;
            c.old[i] = c.at[i];
            c.at[i] = c.at[i] + v * h;
            c.at[i] = c.at[i] + (goal - c.at[i]) * stay[static_cast<size_t>(r)];
        }
        const auto tie = [&](size_t a, size_t b, float strength, float less) {  // less: how short it may get before it resists
            const float want = length(c.rest[a] - c.rest[b]);
            const vec d = c.at[b] - c.at[a];
            const float l = length(d);
            if (l < 1e-5f || (l < want && l > want * less)) {
                return;
            }
            const float aim = l < want ? want * less : want;
            const vec fix = d * ((l - aim) / l * strength);
            const bool fixed_a = a < COLUMNS, fixed_b = b < COLUMNS;
            c.at[a] = c.at[a] + fix * (fixed_a ? 0.0f : fixed_b ? 1.0f : 0.5f);
            c.at[b] = c.at[b] - fix * (fixed_b ? 0.0f : fixed_a ? 1.0f : 0.5f);
        };
        for (int round = 0; round < 3; ++round) {
            for (int r = 1; r < c.rows; ++r) {
                for (int k = 0; k < COLUMNS; ++k) {
                    tie(cell(k, r - 1), cell(k, r), 1, 1);
                    if (k + 1 < COLUMNS) {
                        tie(cell(k, r), cell(k + 1, r), 0.8f, 1);
                        tie(cell(k, r - 1), cell(k + 1, r), 0.3f, 0.9f);
                        tie(cell(k + 1, r - 1), cell(k, r), 0.3f, 0.9f);
                    }
                    if (r > 1) {
                        tie(cell(k, r - 2), cell(k, r), 0.2f, 0.95f);
                    }
                    if (k + 2 < COLUMNS) {
                        tie(cell(k, r), cell(k + 2, r), 0.2f, 0.9f);
                    }
                }
            }
            for (auto i = static_cast<size_t>(COLUMNS); i < count && round > 0; ++i) {
                auto &p = c.at[i];
                // Never further from its hold than the cloth above it is long
                const vec top = c.at[i % COLUMNS], d = p - top;
                if (const float l = length(d), most = c.hang[i] * 1.03f; l > most) {
                    p = top + d * (most / l);
                }
                for (const auto &m : body) {
                    behind(p, m, outward[i]);
                }
                p.y = std::max(p.y, ground + 0.02f);
            }
        }
        // A corner that a leg has just pushed takes its neighbours along, otherwise the cloth would tear open there
        const auto follow = [&](size_t a, size_t b) {
            const float most = length(c.rest[a] - c.rest[b]) * 1.2f;
            const vec d = c.at[b] - c.at[a];
            const float l = length(d);
            if (l > most) {
                const vec fix = d * ((l - most) / l);
                const float share = a < COLUMNS ? 0.0f : 0.5f;
                c.at[a] = c.at[a] + fix * share;
                c.at[b] = c.at[b] - fix * (1 - share);
            }
        };
        for (int round = 0; round < 2; ++round) {
            for (int r = 1; r < c.rows; ++r) {
                for (int k = 0; k < COLUMNS; ++k) {
                    follow(cell(k, r - 1), cell(k, r));
                    if (k > 0) {
                        follow(cell(k - 1, r), cell(k, r));
                    }
                }
            }
        }
    }
}

void write_cloth(cloth_t &c, const skins_t &skin)
{
    c.buffer ^= 1;
    void *to = nullptr;
    if (FAILED(IDirect3DVertexBuffer9_Lock(c.buffers[c.buffer], 0, 0, &to, 0)) || to == nullptr) {
        return;
    }
    // The shader moves them with the hip bone, so its movement is taken out beforehand
    size_t own = 0;
    for (size_t i = 0; i < c.bones.size(); ++i) {
        own = c.bones[i] == PELVIS ? i : own;
    }
    const auto back = inverse(skin[own].axes);
    const vec from = skin[own].at;
    const auto normals = normals_of(c.at, c.rows);
    for (size_t i = 0; i < c.hanging_ones.size(); ++i) {
        const auto &h = c.hanging_ones[i];
        const auto f = on_net(c.at, normals, h.u, h.w, c.rows);
        vec p = f.at + h.off * f.axes, n = h.normal * f.axes;
        if (h.fade < 1) {
            const auto &s = c.sources[i];
            p = city_pose::mix(placed(skin, s, s.at, false), p, h.fade);
            n = city_pose::mix(placed(skin, s, s.normal, true), n, h.fade);
        }
        p = (p - from) * back;
        n = unit(n * back);
        const float v[6]{p.x, p.y, p.z, n.x, n.y, n.z};
        const float w[8]{static_cast<float>(own), 0, 0, 0, 1, 0, 0, 0};
        auto *out = static_cast<uint8_t *>(to) + h.vertex * size_t{64};
        std::memcpy(out, v, sizeof(v));
        std::memcpy(out + 32, w, sizeof(w));
        auto *kept = &c.corners[h.vertex * size_t{16}];  // not read back from the buffer, that is slow
        std::copy(std::begin(v), std::end(v), kept);
        std::copy(std::begin(w), std::end(w), kept + 8);
    }
    IDirect3DVertexBuffer9_Unlock(c.buffers[c.buffer]);
}

void move_cloth(cloth_t &c, const motion::cloth_request &q, float dt)
{
    skins_t skin;
    for (size_t i = 0; i < c.bones.size() && i < skin.size(); ++i) {
        skin[i] = skin_of(q.inverse_bind, c.bones[i], g.matrices);
    }
    c.cape ? move_cape(c, skin, dt) : move_coat(c, skin, dt);
    write_cloth(c, skin);
}

// ---------------------------------------------------------------------------------------------
// Web line of swinging: starts at the drawn hand, its middle follows late

using rebuild_t = void(__fastcall *)(uint32_t);
rebuild_t g_rebuild = nullptr;

void __fastcall rebuild_web(uint32_t tube)
{
    g_rebuild(tube);
    const auto actor = hero();
    const auto count = (mem<uint32_t>(tube + 0x88) - mem<uint32_t>(tube + 0x84)) / 12;
    if (actor == 0 || count != 4 || g_cfg.on <= 0) {
        return;
    }
    compute(actor);
    if (!at_work()) {
        return;
    }
    vec p[4];
    for (int i = 0; i < 4; ++i) {
        tcall<void *>(0x0048E4E0, tube, &p[i], i);
    }
    // The end at a hand goes to where the hand is drawn
    const auto ifc = vcall<uint32_t>(actor, 0x130);
    const auto *world = mem<const float *>(ifc + 0xC);
    float best = 0.5f;
    vec moved;
    for (const int hand : {bone_at(L_HAND), bone_at(R_HAND)}) {
        const vec was{world[hand * 16 + 12], world[hand * 16 + 13], world[hand * 16 + 14]};
        const float d = length(p[0] - was);
        if (d < best) {
            best = d;
            const auto *m = g.matrices + hand * 16;
            moved = vec{m[12], m[13], m[14]} - was;
        }
    }
    p[0] = p[0] + moved;
    if (g_cfg.web > 0 && g.web_dt > 0) {
        const vec middle = (p[0] + p[3]) * 0.5f;
        if (!g.sag_known || length(middle - g.sag_last) > 4) {
            g.sag = middle;
            g.sag_speed = {};
            g.sag_known = true;
        }
        g.sag_last = middle;
        spring(g.sag, g.sag_speed, middle, 3.2f, 0.32f, std::min(g.web_dt, 0.1f));
        g.web_dt = 0;
    }
    if (g_cfg.web > 0 && g.sag_known) {
        const vec late = limited(g.sag - g.sag_last, 0.05f * length(p[3] - p[0]) + 0.05f) * g_cfg.web;
        p[1] = p[1] + late * 1.1f;
        p[2] = p[2] + late * 0.8f;
    }
    if (t_state.legs == ROUND && t_state.legs_weight > 0) {  // his weight pulls it straight in a loop
        for (int i = 1; i < 3; ++i) {
            p[i] = p[i] + (p[0] + (p[3] - p[0]) * (static_cast<float>(i) / 3) - p[i]) * std::min(t_state.legs_weight, 0.94f);
        }
    }
    for (int i = 0; i < 3; ++i) {
        tcall<void>(0x0048F090, tube, i, &p[i]);
    }
    tcall<void>(0x005DC830, tube + 0x80);
}


// ---------------------------------------------------------------------------------------------
// Hooks

using render_t = void(__fastcall *)(uint32_t, uint32_t, float);
render_t g_render = nullptr;

void __fastcall render(uint32_t actor, uint32_t, float alpha)
{
    if (actor != hero() || actor == 0) {
        g_render(actor, 0, alpha);
        return;
    }
    if (vcall<bool>(actor, 0x12C)) {
        if ((mem<uint32_t>(actor + 8) >> 28 & 1) != 0) {
            tcall<void>(0x004DB590, actor, 1);
        }
        compute(actor);
    } else {
        g.usable = false;
    }
    const auto ifc = at_work() ? vcall<uint32_t>(actor, 0x130) : 0;
    if (ifc == 0) {
        g_render(actor, 0, alpha);
        return;
    }
    const auto own = mem<uint32_t>(ifc + 0xC);
    mem<uint32_t>(ifc + 0xC) = reinterpret_cast<uint32_t>(g.matrices);
    g_render(actor, 0, alpha);
    mem<uint32_t>(ifc + 0xC) = own;
    if (to_check(g.step - 1)) {
        const auto *world = reinterpret_cast<const city_pose::matrix *>(own);
        const auto *model = mem<const city_pose::matrix *>(actor + 0xE0);
        const auto &po = *mem<const city_pose::matrix *>(actor + 0x14);
        const rotation a = city_pose::axes(po);
        float worst = 0;
        for (int i = 0; i < g_rig.count; ++i) {
            worst = std::max(worst, length(city_pose::position(model[i]) * a + city_pose::position(po) - city_pose::position(world[i])));
        }
        log_line("after drawing: model and world differ by %.4f m", num(worst));
    }
}

uint32_t g_step = 0;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    tcall<void>(g_step, self, dt);
    g.passed += dt;
    g.web_dt += dt;
    ++g.fresh;
    if (g_cfg.key != 0) {
        static bool s_down = false;
        const bool down = (GetAsyncKeyState(g_cfg.key) & 0x8000) != 0;
        if (down && !s_down) {
            if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) {
                g_cfg.twos = g_cfg.twos != 0 ? 0 : 1;
            } else {
                g_cfg.on = g_cfg.on > 0 ? 0.0f : 1.0f;
            }
            log_line("new movement %s, on twos %s", g_cfg.on > 0 ? "on" : "off", g_cfg.twos != 0 ? "on" : "off");
        }
        s_down = down;
    }
}

uint32_t call_target(uint32_t at)
{
    return mem<uint8_t>(at) == 0xE8 ? at + 5 + static_cast<uint32_t>(mem<int32_t>(at + 1)) : 0;
}

}  // namespace

const float *motion::drawn_bone(int bone)
{
    return at_work() && bone >= 0 && bone < g_rig.count ? g.matrices + bone * 16 : nullptr;
}

bool motion::land_like_a_hero(float seconds)
{
    if (g_cfg.on <= 0 || g_cfg.relaxed <= 0 || g_rig.symbiote || !r.drawn_known) {
        return false;
    }
    r.heroic = 0;
    r.heroic_for = seconds;
    r.level_time = 0;
    return true;
}

bool motion::trick(int which)
{
    auto &s = t_state;
    if (g_cfg.on <= 0 || g_rig.symbiote || which < 0 || which >= static_cast<int>(std::size(TRICKS)) || (s.which >= 0 && s.t < 0.93f)) {
        return false;
    }
    s.which = which;
    s.t = 0;
    s.held = true;
    s.stops = false;
    return true;
}
bool motion::strike(int which, bool on, float tilt)
{
    if (g_cfg.on <= 0 || g_rig.symbiote) {
        return false;
    }
    if (on) {
        t_state.strike = which == 0 ? FIGHT_KICK : FIGHT_LEAP;
    }
    if (on) {
        t_state.strike_tilt_wish = std::clamp(tilt, -1.3f, 1.3f);
    }
    t_state.strike_wish = on ? 1.0f : 0.0f;
    return true;
}
bool motion::dive(bool on, float tilt)
{
    if (g_cfg.on <= 0 || g_rig.symbiote) {
        return false;
    }
    if (on) {
        t_state.dive_tilt_wish = std::clamp(tilt, -1.2f, 0.6f);
        if (t_state.dive_weight <= 0) {
            t_state.dive_tilt = t_state.dive_tilt_wish;
        }
    }
    t_state.dive_wish = on ? 1.0f : 0.0f;
    return true;
}
bool motion::sprint(bool on)
{
    if (g_cfg.on <= 0 || g_rig.symbiote) {
        return false;
    }
    t_state.sprint_wish = on ? 1.0f : 0.0f;
    return true;
}
void motion::trick_hold(bool held) { t_state.held = t_state.held && held; }
void motion::trick_stop() { t_state.stops = true; }
bool motion::trick_running() { return t_state.which >= 0; }
void motion::swing_legs(int posture, float weight)
{
    constexpr int POSTURES[]{AIR_COVER, AIR_TUCK, AIR_LAYOUT, AIR_STAR};
    if (posture >= 0) {
        t_state.legs_next = POSTURES[posture % 4];
    }
    t_state.legs_wish = weight;
}

void motion::loop_legs(float bend)
{
    t_state.legs_next = ROUND;
    t_state.legs_bend = std::clamp(bend, 0.0f, 1.0f);
    t_state.legs_wish = 1;
}

void motion::end_heroic() { r.heroic = -1; }
bool motion::heroic() { return r.heroic >= 0 && r.active; }

void *motion::cloth_buffer(const cloth_request &request)
{
    if (g_cfg.cloth <= 0 || !at_work() || request.bone_count > 20) {
        return nullptr;
    }
    const auto [it, added] = g_cloth.try_emplace(request.key);
    auto &c = it->second;
    if (added) {
        c.usable = make_cloth(c, request);
        const auto *from = reinterpret_cast<const float *>(request.vertices);
        c.corners.assign(from, from + request.count * size_t{16});
    }
    if (!c.usable) {
        return nullptr;
    }
    if (c.step != g.step) {
        const auto begin = ticks();
        if (g.step - c.step > 5) {
            c.started = false;
        }
        c.step = g.step;
        move_cloth(c, request, g.last_dt);
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        g_cloth_cost += static_cast<float>(static_cast<double>(ticks() - begin) * 1000 / static_cast<double>(frequency.QuadPart));
        if (++g_cloth_count == 600) {
            if (g_cfg.log != 0) {
                log_line("cloth %.4f ms per picture", num(g_cloth_cost / 600));
            }
            g_cloth_cost = 0;
            g_cloth_count = 0;
        }
    }
    return c.buffers[c.buffer];
}

const float *motion::cloth_corners(const void *key, uint32_t &count)
{
    const auto it = g_cloth.find(key);
    const bool moved = it != g_cloth.end() && it->second.usable && it->second.step == g.step;
    count = moved ? static_cast<uint32_t>(it->second.corners.size() / 16) : 0;
    return moved ? it->second.corners.data() : nullptr;
}

void motion::forget_cloth(const void *key)
{
    if (const auto it = g_cloth.find(key); it != g_cloth.end()) {
        for (auto *b : it->second.buffers) {
            if (b != nullptr) {
                IDirect3DVertexBuffer9_Release(b);
            }
        }
        g_cloth.erase(it);
    }
}

bool motion_command(const std::string &name, float value)
{
    auto &c = g_cfg;
    const std::pair<const char *, float *> numbers[]{{"Enabled", &c.on}, {"Blend", &c.blend}, {"Feet", &c.feet}, {"Hands", &c.hands}, {"Lean", &c.lean}, {"FollowThrough", &c.follow}, {"Cloth", &c.cloth}, {"Web", &c.web}, {"RelaxedIdle", &c.relaxed}, {"WalkToRun", &c.steps}, {"Pace", &c.pace}};
    for (const auto &[key, number] : numbers) {
        if (name == key) {
            *number = value;
            return true;
        }
    }
    if (name == "Mark") {
        g_mark += value;
        return true;
    }
    if (name == "OnTwos") {
        c.twos = static_cast<int>(value);
        return true;
    }
    return false;
}

void reload::motion()
{
    using namespace modern_ini;
    auto &c = g_cfg;
    c.on = get_float(SECTION, "Enabled", 1);
    c.blend = std::clamp(get_float(SECTION, "Blend", 0.05f), 0.0f, 0.2f);
    c.feet = std::clamp(get_float(SECTION, "Feet", 1), 0.0f, 1.0f);
    c.hands = std::clamp(get_float(SECTION, "Hands", 1), 0.0f, 1.0f);
    c.lean = std::clamp(get_float(SECTION, "Lean", 1), 0.0f, 2.0f);
    c.follow = std::clamp(get_float(SECTION, "FollowThrough", 1), 0.0f, 2.0f);
    c.cloth = std::clamp(get_float(SECTION, "Cloth", 1), 0.0f, 1.0f);
    c.web = std::clamp(get_float(SECTION, "Web", 1), 0.0f, 1.0f);
    c.relaxed = get_float(SECTION, "RelaxedIdle", 1);
    c.steps = get_float(SECTION, "WalkToRun", 1);
    c.twos = get_int(SECTION, "OnTwos", 0);
    c.key = static_cast<int>(std::strtol(get_string(SECTION, "TestKey", "0").c_str(), nullptr, 0));
    c.log = get_int(SECTION, "Log", 0);
    static int s_before = -1;
    if (s_before >= 0 && s_before != (c.on > 0 ? 1 : 0)) {
        log_line("switched %s", c.on > 0 ? "on" : "off");
    }
    s_before = c.on > 0 ? 1 : 0;
}

void motion_patch()
{
    using namespace modern_ini;
    auto &c = g_cfg;
    reload::motion();
    if (!motion_data::load("rest", PARTS)) {
        return;
    }

    // Tests: USM_MOTION="Enabled=0;Record=C:/file.bin"
    char line[1024]{};
    if (test_copy_active() && GetEnvironmentVariableA("USM_MOTION", line, sizeof(line)) > 0) {
        for (char *p = std::strtok(line, ";"); p != nullptr; p = std::strtok(nullptr, ";")) {
            const std::string s = p;
            const auto at = s.find('=');
            if (at == std::string::npos) {
                continue;
            }
            if (s.substr(0, at) == "Record") {
                g_record = std::fopen(s.substr(at + 1).c_str(), "wb");
            } else {
                motion_command(s.substr(0, at), static_cast<float>(std::atof(s.c_str() + at + 1)));
            }
        }
    }

    constexpr uint32_t RENDER_SLOT = 0x0088487C, STEP = 0x005D70B8;
    g_step = call_target(STEP);
    if (g_step == 0 || std::memcmp(reinterpret_cast<const void *>(0x004F9A97), "\x8B\x40\x10", 3) != 0) {
        log_line("unexpected bytes, not installed");
        return;
    }
    g_render = reinterpret_cast<render_t>(mem<uint32_t>(RENDER_SLOT));
    set_vfunc(RENDER_SLOT, reinterpret_cast<uint32_t>(&render));
    REDIRECT(STEP, game_step);
    constexpr uint32_t WEB_SLOT = 0x0087E970;
    if (mem<uint32_t>(WEB_SLOT) == 0x004775A0) {
        g_rebuild = reinterpret_cast<rebuild_t>(mem<uint32_t>(WEB_SLOT));
        set_vfunc(WEB_SLOT, reinterpret_cast<uint32_t>(&rebuild_web));
    } else {
        log_line("web line: unexpected entry, left as it is");
    }
    g.weight = c.on > 0 ? 1.0f : 0.0f;
    log_line("installed, on %.0f, on twos %d", num(c.on), c.twos);
}
