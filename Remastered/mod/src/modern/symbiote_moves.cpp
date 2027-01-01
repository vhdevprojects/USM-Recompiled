// Venom and Carnage move differently.
//
// For the game both are Venom: one state machine, one set of animations, one list of values. What differs is decided here,
// once per frame in the question of the state machine whether something interrupts the current state
// (hero_base_state::_check_transition, slot 0x0087759C of Venom's table):
//   Venom    heavy: slam out of the air, a jump at the end of a tendril pull carries him over the edge, giant jumps follow
//            each other from the landing, hunger (d-pad down) once its bar is full.
//   Carnage  fast: low quick leaps that become faster while the rhythm is kept, a dash in the air, faster climbing.
// The leaps are jump type 16 of the game (starts at once, with the animation of the giant jump) with an own speed.
// Buttons that are used here are marked as used (bit 0x20 of game_button), so the game does nothing else with them.
//
// Not touched: values of the packs, savegames, scripts. The hunger rests during missions, they have their own.

#include "symbiote_moves.h"

#include "key_names.h"

#include "arena.h"
#include "carnage.h"
#include "carnage_moves.h"
#include "carnage_travel.h"
#include "controller.h"
#include "controller_ini.h"
#include "dodge.h"
#include "finisher.h"
#include "hud.h"
#include "language.h"
#include "pad_names.h"
#include "photo.h"
#include "settings_reload.h"
#include "story_tour.h"

#include "string_hash.h"
#include "utility.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr const char *SECTION = "Symbiote";

struct config_t {
    bool enabled;
    int key;
    std::string button;
    bool log;
    bool record;
    bool test_full;
    int test_hero;  // 1 = Venom, 2 = Carnage
} g_cfg{};

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Symbiote] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

// Values for test runs come from the environment ("Key=value;Key=value"), so that the ini needs no keys for them
std::string test_value(const char *key)
{
    char buffer[512]{};
    if (GetEnvironmentVariableA("USM_SYMBIOTE", buffer, sizeof(buffer) - 1) == 0) {
        return {};
    }
    const std::string all = ";" + std::string{buffer} + ";";
    const std::string wanted = ";" + std::string{key} + "=";
    const auto start = all.find(wanted);
    if (start == std::string::npos) {
        return {};
    }
    const auto from = start + wanted.size();
    return all.substr(from, all.find(';', from) - from);
}

float test_number(const char *key, float fallback)
{
    const auto text = test_value(key);
    return text.empty() ? fallback : static_cast<float>(std::atof(text.c_str()));
}

template <typename T>
T &at(void *object, uint32_t offset)
{
    return *reinterpret_cast<T *>(static_cast<char *>(object) + offset);
}

template <typename Result, typename... Args>
Result call_virtual(void *object, uint32_t slot, Args... args)
{
    using function_t = Result(__fastcall *)(void *, void *, Args...);
    return at<function_t>(at<void *>(object, 0), slot)(object, nullptr, args...);
}

template <typename Result, typename... Args>
Result call_this(uint32_t address, void *object, Args... args)
{
    using function_t = Result(__fastcall *)(void *, void *, Args...);
    return reinterpret_cast<function_t>(address)(object, nullptr, args...);
}

void *hero()
{
    void *w = *reinterpret_cast<void **>(0x0095C770);
    return w != nullptr ? at<void *>(w, 0x230) : nullptr;
}

const float *matrix_of(void *entity)
{
    if ((at<uint32_t>(entity, 0x8) & 0x10000000) != 0) {
        call_this<void>(0x004DB590, entity, 1);
    }
    return at<const float *>(entity, 0x14);
}

struct vec3 {
    float x = 0, y = 0, z = 0;
};

float flat_length(const vec3 &v)
{
    return std::sqrt(v.x * v.x + v.z * v.z);
}

bool normalize_flat(vec3 &v)
{
    v.y = 0;
    const float length = flat_length(v);
    if (!(length > 0.05f)) {
        return false;
    }
    v.x /= length;
    v.z /= length;
    return true;
}

double num(float value)
{
    return static_cast<double>(value);
}

vec3 position_of(void *entity)
{
    const float *m = matrix_of(entity);
    return {m[12], m[13], m[14]};
}

void *damage_interface_of(void *actor)
{
    return actor != nullptr && call_virtual<bool>(actor, 0x114) ? call_virtual<void *>(actor, 0x118) : nullptr;
}

void *info_node(void *core, uint32_t name)
{
    return core != nullptr ? call_this<void *>(0x006A3390, core, name, 0) : nullptr;
}

bool ray(vec3 from, vec3 to, vec3 &point, vec3 &normal)
{
    const auto a = *reinterpret_cast<uint32_t *>(0x00960070);
    const auto b = *reinterpret_cast<uint32_t *>(0x00960064);
    if (a == 0 || b == 0) {
        return false;
    }
    uint32_t region = 0, entity = 0, box = 0;
    using ray_t = bool(__cdecl *)(vec3 *, vec3 *, uint32_t, uint32_t, vec3 *, vec3 *, uint32_t *, uint32_t *, uint32_t *, int);
    return reinterpret_cast<ray_t>(0x005C4DD0)(&from, &to, a, b, &point, &normal, &region, &entity, &box, 0);
}

bool blocked(vec3 from, vec3 direction, float way)
{
    vec3 point, normal;
    return ray(from, {from.x + direction.x * way, from.y + direction.y * way, from.z + direction.z * way}, point, normal);
}

// ---------------------------------------------------------------------------------------------
// Values. Speeds in metres per second

constexpr float REMEMBER = 0.3f;  // seconds a press before the landing counts

// Venom
constexpr float GIANT_UP = 67, GIANT_FAR = 48;         // as the giant jump of the original
constexpr float LANDING = 0.12f;                       // seconds he stays on the ground, with cracks and dust
constexpr float SLAM_HEIGHT = 7, SLAM_SPEED = 58, SLAM_REACH = 7, SLAM_PAUSE = 4;
constexpr float SLAM_DAMAGE = 10, SLAM_DAMAGE_HIGH = 22, SLAM_HIGH = 40;
constexpr float EDGE_SEARCH = 24, EDGE_FORWARD = 24;
constexpr float HUNGER_SECONDS = 8, HUNGER_FILL = 250, HUNGER_EAT = 0.4f, HUNGER_REACH = 1.4f;
constexpr float HUNGER_SINK = 1.2f, HUNGER_SAFE = 0.35f;  // health per second, share of the health it stops at

// Carnage
// Long and flat: he hangs in the air (less gravity) and keeps his speed until he attacks, dashes or meets a wall
constexpr float LEAP_UP = 28, LEAP_FAR = 50, LEAP_STEP = 0.07f, LEAP_LIFT = 40;
constexpr int LEAP_STEPS = 4;
constexpr float RHYTHM = 0.3f;  // seconds on the ground until the rhythm is lost
constexpr float DASH_SPEED = 52, DASH_UP = 5, DASH_SECONDS = 0.28f, DASH_HEIGHT = 3;
constexpr float WALL_NEAR = 3.5f, WALL_UP = 58, WALL_KICK = 46, WALL_FORWARD = 20;
constexpr float WALL_FACING = 0.75f;  // cosine, up to about 40 degrees from straight on
constexpr int WALL_KICKS = 3;  // until he lands or holds on
constexpr float CLIMB = 1.7f;
// His own ways, each with a switch in [Carnage]. Their poses: carnage_travel.cpp
constexpr float DIVE_HEIGHT = 5, DIVE_SPEED = 58, DIVE_FAR = 45, DIVE_BEHIND = 22, DIVE_REACH = 4.2f, DIVE_BLADE = 1.1f, DIVE_STOP = 0.12f;
constexpr float DIVE_DAMAGE = 18, DIVE_DAMAGE_HIGH = 28;
constexpr float CATCH_NEAR = 12, CATCH_FAR = 45, CATCH_BEST = 26, CATCH_THROW = 0.12f, CATCH_SPEED = 62, CATCH_LEAVE = 58, CATCH_UP = 26;
constexpr int CATCHES = 2;  // in one flight
constexpr float CLAW_SPEED = 25, CLAW_DISTANCE = 1.15f, CLAW_FORWARD = 44, CLAW_UP = 20;
constexpr float FOURS_AFTER = 1.5f, FOURS_ROOM = 3.5f, FOURS_FASTER = 1.35f;

// ai_player_controller, buttons are game_button (0x34 bytes)
enum controller_offset {
    PAD_JUMP = 0x18,
    PAD_SWING = 0x1B8,
    PAD_ATTACK = 0x80,
    PAD_UNLOCKED = 0x3DC,
    PAD_STICK = 0x3E0,
};

enum hero_offset {
    HERO_ALS = 0x20,
    HERO_PHYSICS = 0x28,
    HERO_COMBAT = 0x2C,
    HERO_ZIP = 0x3C,
    HERO_JUMP_TYPE = 0x50,
    HERO_LAUNCHED = 0x7C,
};

constexpr uint32_t RUN = to_hash("RUN"), COMBAT = to_hash("COMBAT"), JUMP = to_hash("jump"), CRAWL = to_hash("crawl"), ZIP = to_hash("WEB_ZIP");

struct {
    bool leap_pose, dive, tentacles, claws, all_fours;
} g_ways{};

struct button_t {
    bool down = false;
    float pressed = 99;  // seconds since the press
    bool used = false;   // marked as used, until it is let go
};

struct state_t {
    void *actor = nullptr;
    bool carnage = false;
    DWORD last_call = 0;
    uint32_t name = 0;
    float in_state = 0;
    float ground = 99;  // seconds since the landing, 0 in the air
    button_t jump, swing, attack, special;

    // Ordered jump: speed for the next initiate
    bool ordered = false;
    float ordered_time = 0;
    vec3 speed;
    int launch = 0;  // frames in which the push of the original is replaced

    bool slam = false;
    float slam_from = 0;
    float slam_time = 0;
    float slam_pause = 0;

    bool edge_wanted = false;
    bool edge = false;      // on the way up along the wall
    vec3 edge_to;           // direction to the wall
    float edge_time = 0;

    int rhythm = 0;
    bool linked = false;    // the press for the next leap has been counted
    bool own_leap = false;
    bool combat_busy = false;
    float glide = 0;         // speed that the running leap keeps, 0 = not in one
    bool dashed = false;
    float dash = 0;
    vec3 dash_to;
    int kicks = 0;

    bool flight = false;     // one of his own ways through the air, until the landing is over
    bool dive = false;
    bool dive_struck = false;
    vec3 dive_at;            // where to
    float dive_from = 0, dive_time = 0, dive_stop = 0;
    bool dive_foe = false;
    float hold = 0;          // his tentacles are out: seconds since the throw, 0 = no
    vec3 hold_at, hold_by, hold_to;  // on the wall, where he flies past, direction afterwards
    int holds = 0;
    bool claws = false;      // runs up a wall, direction to it in edge_to
    float slow = 0;  // he runs and does not get on
    float claws_time = 0, claws_from = 0, claws_mark = 0;
    int claws_hand = 0;
    bool fours = false;
    float running = 0;       // seconds with the stick, for all fours

    float level = 0;        // hunger, 0..1
    bool active = false;
    bool starving = false;
    float sink = 0;
    float eaten = 0;
    bool tinted = false;
    uint32_t color = 0xFFFFFFFF;
    float time = 0;
    bool bar = false;
} g;

struct hero_t {
    void *actor, *node, *combat, *controller, *current;
};

vec3 stick_of(const hero_t &h)
{
    vec3 v = at<vec3>(h.controller, PAD_STICK);
    if (!normalize_flat(v)) {
        return {};
    }
    return v;
}

vec3 front_of(void *actor)
{
    const float *m = matrix_of(actor);
    vec3 v{m[8], 0, m[10]};
    if (!normalize_flat(v)) {
        v = {0, 0, 1};
    }
    return v;
}

vec3 &velocity_of(void *node)
{
    return at<vec3>(at<void *>(at<void *>(node, HERO_PHYSICS), 0x1C), 0x20);
}

void set_velocity(void *node, vec3 speed)
{
    call_this<void>(0x0068B0B0, at<void *>(node, HERO_PHYSICS), &speed, 0);
}

float height_over_ground(vec3 from, float depth)
{
    vec3 point, normal;
    return ray(from, {from.x, from.y - depth, from.z}, point, normal) ? from.y - point.y : depth;
}

void play(void *node, uint32_t category)
{
    call_this<void>(0x00689D80, at<void *>(node, HERO_ALS), category, 0, 1, 0, 0);
}

void update_button(button_t &b, bool down, float dt)
{
    b.pressed = down && !b.down ? 0 : std::min(b.pressed + dt, 99.0f);
    b.down = down;
}

bool pad_down(const hero_t &h, uint32_t offset)
{
    return (at<uint16_t>(h.controller, offset + 0x32) & 1) != 0;
}

// The game no longer sees this press
void use_up(const hero_t &h, button_t &b, uint32_t offset)
{
    b.used = true;
    b.pressed = 99;
    at<uint16_t>(h.controller, offset + 0x32) |= 0x20;
}

// In the arena it counts: it has its own list of best results, and its fights do not depend on the health of the story
bool in_mission()
{
    if (arena::is_session() && !story_tour::is_running()) {
        return false;
    }
    void *missions = *reinterpret_cast<void **>(0x00968518);
    return missions == nullptr || (at<void *>(missions, 0x40) != nullptr && call_this<int>(0x005BAFF0, missions) > 1);
}

// ---------------------------------------------------------------------------------------------
// Everything around is hit in the way of Carnage's spike wave (carnage_moves.cpp). Passers-by have no combat_inode.

struct target_t {
    void *actor;
    void *damage_node;
    vec3 at;
};

std::vector<target_t> fighters_around(void *actor, float reach)
{
    // The result is a list of the game that the next search overwrites
    using search_t = int(__cdecl *)(uint32_t, void *, float, int);
    const int found = reinterpret_cast<search_t>(0x00509A10)(0x804, actor, reach, 1);
    std::vector<void *> all;
    if (void *list = *reinterpret_cast<void **>(0x0095A6E0); found > 0 && list != nullptr) {
        void *end = at<void *>(list, 4);
        for (void *node = at<void *>(end, 0); node != end && all.size() < 64; node = at<void *>(node, 0)) {
            all.push_back(at<void *>(node, 8));
        }
    }
    std::vector<target_t> result;
    for (void *target : all) {
        void *health = target != nullptr && target != actor ? damage_interface_of(target) : nullptr;
        if (health == nullptr || !(at<float>(health, 0x1FC) > 0) || call_virtual<bool>(target, 0x4C)) {
            continue;
        }
        void *core = call_virtual<void *>(target, 0x48);
        void *damage_node = info_node(core, to_hash("combat_inode")) != nullptr ? info_node(core, to_hash("damage_inode")) : nullptr;
        if (damage_node != nullptr) {
            result.push_back({target, damage_node, position_of(target)});
        }
    }
    return result;
}

int hit_around(void *actor, float reach, float damage)
{
    const auto from = position_of(actor);
    const auto targets = fighters_around(actor, reach);
    for (const auto &target : targets) {
        vec3 away{target.at.x - from.x, 0, target.at.z - from.z};
        normalize_flat(away);
        static constexpr uint32_t REACTION = to_hash("Knock_Down_Blow");
        call_this<void>(0x00444DA0, target.damage_node, static_cast<int>(damage), away.x, 0.0f, away.z, &REACTION, 0);
    }
    return static_cast<int>(targets.size());
}

// ---------------------------------------------------------------------------------------------
// Jumps

struct transition_t {
    int action;  // 0 = change
    uint32_t state;
    int message;
    uint32_t param;
};

// To the state "jump" with an own speed, from any state
void order_jump(const hero_t &h, transition_t *result, vec3 speed)
{
    g.ordered = true;
    g.ordered_time = 0;
    g.speed = speed;
    call_virtual<void>(h.combat, 0xBC);  // the chosen next attack
    call_this<void>(0x0068A7F0, h.node, 16, 0);
    at<uint8_t>(h.node, HERO_LAUNCHED) = 0;
    result->action = 0;
    result->state = JUMP;
    result->message = 0x4B;
    result->param = 0;
}

uint32_t g_initiate = 0;

// Instead of jump_state::initiate in jump_state::_activate
void __fastcall initiate(void *self, void *)
{
    void *node = at<void *>(self, 0x30);
    const bool ours = g.ordered && node != nullptr && at<void *>(self, 0x18) == g.actor && g.actor == hero();
    if (ours) {
        call_this<void>(0x0068A7F0, node, 16, 0);
    }
    call_this<void>(g_initiate, self);
    if (ours) {
        g.ordered = false;
        g.launch = 2;
        set_velocity(node, g.speed);
    }
}

vec3 leap_direction(const hero_t &h)
{
    vec3 to = stick_of(h);
    return normalize_flat(to) ? to : front_of(h.actor);
}

// Turned to a direction at once, the animation of the leap has no other one
void face(void *actor, vec3 to)
{
    const float *m = matrix_of(actor);
    const vec3 y{0, 1, 0};
    const vec3 position{m[12], m[13], m[14]};
    alignas(16) float matrix[16]{};
    call_this<void>(0x005BD050, matrix, &to, &y, &position);
    reinterpret_cast<void(__cdecl *)(void *, void *)>(0x004E1100)(actor, matrix);
}

// ---------------------------------------------------------------------------------------------
// Venom

void venom_slam(const hero_t &h, float dt)
{
    g.slam_pause = std::max(g.slam_pause - dt, 0.0f);
    if (g.slam) {
        g.slam_time += dt;
        if (g.name != JUMP) {
            g.slam = false;
            const float fall = g.slam_from - position_of(h.actor).y;
            if ((g.name == RUN || g.name == COMBAT) && fall > 3) {
                const float share = std::clamp(fall / SLAM_HIGH, 0.0f, 1.0f);
                const int hits = hit_around(h.actor, SLAM_REACH, SLAM_DAMAGE + (SLAM_DAMAGE_HIGH - SLAM_DAMAGE) * share);
                g.slam_pause = SLAM_PAUSE;
                if (g_cfg.log) {
                    log_line("slam from %.1f m, %d hit", num(fall), hits);
                }
            }
        } else if (g.slam_time > 5) {
            g.slam = false;
        }
        if (g.slam) {
            use_up(h, g.attack, PAD_ATTACK);
            call_virtual<void>(h.combat, 0xBC);
        }
        return;
    }
    if (g.name != JUMP || g.attack.pressed > 0 || g.slam_pause > 0 || g.in_state < 0.15f) {
        return;
    }
    const auto from = position_of(h.actor);
    if (height_over_ground(from, 200) < SLAM_HEIGHT) {
        return;  // the attack in the air of the original
    }
    g.slam = true;
    g.edge = g.edge_wanted = false;
    g.slam_from = from.y;
    g.slam_time = 0;
    use_up(h, g.attack, PAD_ATTACK);
    call_virtual<void>(h.combat, 0xBC);  // the attack has been chosen already
    call_this<void>(0x0068A7F0, h.node, 16, 0);
    if (g_cfg.log) {
        log_line("slam begins at %.1f m", num(from.y));
    }
}

// Speed upwards that reaches the edge of the wall in front, or a high jump if it is too far up
float speed_to_edge(vec3 from, vec3 to)
{
    float edge = 0;
    while (edge < EDGE_SEARCH && blocked({from.x, from.y + edge, from.z}, to, 5)) {
        edge += 1;
    }
    if (g_cfg.log) {
        log_line("over the edge, %.0f m up", num(edge));
    }
    return std::sqrt(2 * 82 * (edge + 5));
}

void venom_edge(const hero_t &h, transition_t *result)
{
    // The pull ends in a wall (state WEB_ZIP, type 1) or, from the ground and out of the air, in a flight of its own
    const int type = at<int>(h.node, HERO_JUMP_TYPE);
    const bool flight = g.name == JUMP && (type == 12 || type == 13);
    if (g.name == ZIP || flight) {
        if (g.name == ZIP && g.in_state <= 0) {
            g.edge_wanted = false;
        }
        if (g.jump.pressed <= 0 && !g.edge) {
            g.edge_wanted = true;
        }
        if (g.edge_wanted && g.jump.down) {
            use_up(h, g.jump, PAD_JUMP);
        }
        const auto from = position_of(h.actor);
        const auto to = front_of(h.actor);
        if (flight && g.edge_wanted && blocked(from, to, 4)) {
            g.edge_wanted = false;
            g.speed = {to.x * 2, speed_to_edge(from, to), to.z * 2};
            g.launch = 2;
            g.edge = true;
            g.edge_to = to;
            g.edge_time = 0;
            play(h.node, to_hash("Super_Jump_Launch"));
        }
        return;
    }
    const bool arrived = g.edge_wanted;
    g.edge_wanted = false;
    if (!arrived || (g.name != RUN && g.name != CRAWL)) {
        return;
    }
    const bool wall = g.name == CRAWL;
    const float *m = matrix_of(h.actor);
    vec3 to = wall ? vec3{-m[4], 0, -m[6]} : leap_direction(h);
    if (!normalize_flat(to)) {
        to = leap_direction(h);
    }
    const auto from = position_of(h.actor);
    const float up = speed_to_edge({from.x - to.x, from.y, from.z - to.z}, to);
    order_jump(h, result, wall ? vec3{-to.x * 2, up, -to.z * 2} : vec3{to.x * EDGE_FORWARD, up, to.z * EDGE_FORWARD});
    g.edge = wall;
    g.edge_to = to;
    g.edge_time = 0;
}

// The next giant jump right from the landing
void venom_link(const hero_t &h, transition_t *result)
{
    if (g.name != RUN || g.ground > 0.35f || g.ground < LANDING || !(g.swing.pressed < REMEMBER || g.swing.down)) {
        return;
    }
    const auto to = leap_direction(h);
    use_up(h, g.swing, PAD_SWING);
    face(h.actor, to);
    order_jump(h, result, {to.x * GIANT_FAR, GIANT_UP, to.z * GIANT_FAR});
}

// --- Hunger

struct saved_t {
    void *move;
    float original;
    float written;
};
std::vector<saved_t> g_reach;
void **g_moves = nullptr;

struct moves_t {
    void **moves = nullptr;
    uint32_t count = 0;
};

moves_t moves_of(void *combat)
{
    void *core = at<void *>(combat, 0x08);
    void *resource = core != nullptr ? at<void *>(core, 0x6C) : nullptr;
    void *combos = resource != nullptr ? at<void *>(resource, 0x10) : nullptr;
    if (combos == nullptr) {
        return {};
    }
    moves_t result{at<void **>(combos, 0x08), at<uint32_t>(combos, 0x04)};
    return result.moves != nullptr && result.count <= 128 ? result : moves_t{};
}

void set_reach(void *combat, bool longer)
{
    const auto table = moves_of(combat);
    if (!longer) {
        if (table.moves == g_moves) {
            for (const auto &s : g_reach) {
                if (std::abs(at<float>(s.move, 0x7C) - s.written) < 0.001f) {
                    at<float>(s.move, 0x7C) = s.original;
                }
            }
        }
        g_reach.clear();
        g_moves = nullptr;
        return;
    }
    if (table.moves == nullptr || table.moves == g_moves) {
        return;
    }
    g_reach.clear();
    g_moves = table.moves;
    static constexpr uint32_t TENDRILS[]{to_hash("Tentacle_Step_1"), to_hash("Tentacle_1"), to_hash("Tentacle_2"), to_hash("Tentacle_3"),
                                         to_hash("Tentacle_4"), to_hash("Tentacle_5"), to_hash("Jump_Tentacle"), to_hash("Crawl_2_Flying_Tent")};
    for (uint32_t i = 0; i < table.count; ++i) {
        void *move = table.moves[i];
        if (move != nullptr && std::find(std::begin(TENDRILS), std::end(TENDRILS), at<uint32_t>(move, 0x08)) != std::end(TENDRILS)) {
            const float now = at<float>(move, 0x7C);
            at<float>(move, 0x7C) = now * HUNGER_REACH;
            g_reach.push_back({move, now, now * HUNGER_REACH});
        }
    }
}

// Which move runs: 0 other, 1 eating, 2 any that plays together with an enemy
int paired_move(void *combat)
{
    const auto table = moves_of(combat);
    const auto index = at<int32_t>(combat, 0x40);
    if (index < 0 || static_cast<uint32_t>(index) >= table.count || table.moves[index] == nullptr) {
        return 0;
    }
    void *move = table.moves[index];
    const auto name = at<uint32_t>(move, 0x08);
    if (name == to_hash("Feed_Loop") || name == to_hash("Feed_Loop_Hack")) {
        return 1;
    }
    return at<int32_t>(move, 0x28) == 12 || at<uint8_t>(move, 0x6C) != 0 ? 2 : 0;
}

void set_tint(void *actor, bool on)
{
    if (on) {
        if (!g.tinted) {
            call_virtual<uint32_t *>(actor, 0x1C4, &g.color);
            g.tinted = true;
        }
        const float pulse = 0.5f + 0.5f * std::sin(g.time * 6);
        const auto less = static_cast<uint32_t>(120 + 90 * pulse);
        call_virtual<void>(actor, 0x1C0, (g.color & 0xFF000000) | (less << 16) | (less - 60) << 8 | 0xFFu);
    } else if (g.tinted) {
        call_virtual<void>(actor, 0x1C0, g.color);
        g.tinted = false;
    }
}

void end_hunger(const hero_t &h)
{
    if (g.active) {
        g.starving = true;
        g.sink = 0;
        if (g_cfg.log) {
            log_line("hunger over");
        }
    }
    g.active = false;
    g.level = 0;
    set_reach(h.combat, false);
    set_tint(h.actor, false);
}

void venom_hunger(const hero_t &h, float dt)
{
    void *health = damage_interface_of(h.actor);
    const bool mission = in_mission();
    if (health == nullptr || !(at<float>(health, 0x1FC) > 0) || mission) {
        if (g.active || g.tinted) {
            end_hunger(h);
        }
        g.starving = false;
        if (!mission) {
            g.level = 0;  // dead: the same figure is revived afterwards
        }
        return;
    }
    g.time += dt;
    const int move = paired_move(h.combat);
    if (move == 1) {
        g.starving = false;
        const float share = std::min(dt / 1.5f, 1 - g.eaten);
        g.eaten += share;
        g.level = std::min(g.level + HUNGER_EAT * share, 1.0f);
    } else if (move == 0) {
        g.eaten = 0;
    }
    if (g.active) {
        g.level -= dt / HUNGER_SECONDS;
        // Struck, but not stopped. What plays together with an enemy goes on.
        if (move == 0 && at<int32_t>(h.combat, 0x88) != -1) {
            if (g_cfg.log) {
                log_line("shrugs off reaction %d", at<int32_t>(h.combat, 0x88));
            }
            at<int32_t>(h.combat, 0x88) = -1;
        }
        if (g.level <= 0) {
            end_hunger(h);
        } else {
            set_tint(h.actor, true);
        }
    } else if (g.level >= 1 && g.special.pressed <= 0) {
        g.active = true;
        g.starving = false;
        g.time = 0;
        set_reach(h.combat, true);
        if (g_cfg.log) {
            log_line("hunger begins, %u tendril moves longer", static_cast<unsigned>(g_reach.size()));
        }
    }
    if (g.starving) {
        auto &now = at<float>(health, 0x1FC);
        const float safe = at<float>(health, 0x204) * HUNGER_SAFE;
        g.sink += HUNGER_SINK * dt;
        if (g.sink >= 1) {
            g.sink -= 1;
            if (now > safe) {
                now = std::max(now - 1, safe);
                if (g_cfg.log) {
                    log_line("starving, health %.0f, stops at %.0f", num(now), num(safe));
                }
            }
        }
        g.starving = now > safe;
    }
}

// ---------------------------------------------------------------------------------------------
// Carnage

// Straight at a wall: true. At an angle he goes on along it, so that touching a house does not end the rhythm.
bool faces_wall(vec3 from, vec3 &to)
{
    vec3 point, normal;
    if (!ray(from, {from.x + to.x * WALL_NEAR, from.y, from.z + to.z * WALL_NEAR}, point, normal) || !normalize_flat(normal)) {
        return false;
    }
    const float into = to.x * normal.x + to.z * normal.z;
    if (std::abs(into) > WALL_FACING) {
        return true;
    }
    to = {to.x - normal.x * into, 0, to.z - normal.z * into};
    normalize_flat(to);
    return false;
}

void begin_claws(vec3 from, vec3 to);
bool carnage_hold(const hero_t &h, vec3 from, vec3 to);

void carnage_leap(const hero_t &h, transition_t *result)
{
    if (g.name != RUN && g.name != COMBAT) {
        return;
    }
    if (g.ground > RHYTHM) {
        g.rhythm = 0;
    }
    const bool fresh = g.swing.pressed < REMEMBER;
    if (g.dive_stop > 0) {
        if (fresh) {
            g.swing.pressed = 0;  // a moment later, he still stands on his hands
        }
        return;
    }
    if (!(fresh || (g.swing.down && g.ground < 0.1f)) || at<int32_t>(h.combat, 0x88) != -1) {
        return;
    }
    auto to = leap_direction(h);
    const bool wall = faces_wall(position_of(h.actor), to);
    // A press near the landing keeps the rhythm, holding the button only goes on
    if (fresh) {
        g.rhythm = g.own_leap && g.ground < RHYTHM ? std::min(g.rhythm + 1, LEAP_STEPS) : 0;
    }
    use_up(h, g.swing, PAD_SWING);
    face(h.actor, to);
    const float speed = LEAP_FAR * (1 + LEAP_STEP * static_cast<float>(g.rhythm));
    if (wall) {
        order_jump(h, result, {to.x * 4, WALL_UP, to.z * 4});  // up the wall instead of against it
        g.edge = true;
        g.edge_to = to;
        g.edge_time = 0;
    } else {
        order_jump(h, result, {to.x * speed, LEAP_UP, to.z * speed});
        g.glide = speed;
    }
    g.own_leap = true;
    g.flight = true;
    g.holds = 0;
    if (wall && g_ways.claws) {
        g.speed = {to.x * 6, CLAW_SPEED, to.z * 6};
        begin_claws(position_of(h.actor), to);
    }
    if (g_ways.leap_pose && !g.claws) {
        carnage_travel::show(carnage_travel::LAUNCH, 0.18f, 1, 1.5f, 0.05f);
        carnage_travel::lean(0.25f);
    }
    if (g_cfg.log) {
        log_line("leap, rhythm %d, %.2f s on the ground", g.rhythm, num(g.ground));
    }
}

void carnage_dash(const hero_t &h)
{
    if (g.name != JUMP || g.dash > 0 || g.dive || g.claws || g.hold > 0 || g.swing.pressed > 0 || g.in_state < 0.15f) {
        return;
    }
    const auto from = position_of(h.actor);
    auto to = leap_direction(h);
    const bool wall = faces_wall(from, to);
    if (wall && g_ways.claws) {
        use_up(h, g.swing, PAD_SWING);
        begin_claws(from, to);
        return;
    }
    if (wall && g.kicks < WALL_KICKS) {
        ++g.kicks;
        use_up(h, g.swing, PAD_SWING);
        g.speed = {to.x * 2, WALL_KICK, to.z * 2};
        g.launch = 2;
        g.edge = true;
        g.edge_to = to;
        g.edge_time = 0;
        play(h.node, to_hash("Super_Jump_Launch"));
        if (g_cfg.log) {
            log_line("up the wall, kick %d", g.kicks);
        }
        return;
    }
    if (g.dashed && (!g_ways.tentacles || g.holds >= CATCHES)) {
        return;
    }
    const float fall = -velocity_of(h.node).y;
    const float height = height_over_ground(from, 60);
    if (height < DASH_HEIGHT || (fall > 0 && height < fall * REMEMBER + 1)) {
        return;  // the press belongs to the landing
    }
    if (carnage_hold(h, from, to) || g.dashed) {
        return;
    }
    g.dashed = true;
    g.flight = true;
    g.glide = 0;
    g.dash = DASH_SECONDS;
    g.dash_to = to;
    use_up(h, g.swing, PAD_SWING);
    face(h.actor, g.dash_to);
    play(h.node, to_hash("Super_Jump_Launch"));
    if (g_cfg.log) {
        log_line("dash %.1f m above the ground", num(height));
    }
}

// Sounds of the game by name, CAR_... are his own (carnage_sounds.cpp)
void sound(uint32_t name, float volume, float pitch)
{
    uint32_t id = 0;
    reinterpret_cast<void(__cdecl *)(uint32_t *, uint32_t, float, float)>(0x0060B960)(&id, name, volume, pitch);
}

vec3 toward(vec3 from, vec3 to, float &way)
{
    vec3 d{to.x - from.x, to.y - from.y, to.z - from.z};
    way = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    const float part = way > 0.01f ? 1 / way : 0;
    return {d.x * part, d.y * part, d.z * part};
}

// --- Dive with blades: the punch button high in the air

// The enemy he means: below, the nearest one, rather in front. A leap is over them before one can press, so he also turns
// back to somebody close behind. Later the one next to the place he had aimed at
bool dive_target(const hero_t &h, vec3 from, vec3 to, bool first)
{
    float best = first ? DIVE_FAR : 6;
    bool found = false;
    vec3 place;
    for (const auto &other : fighters_around(h.actor, DIVE_FAR)) {
        vec3 d{other.at.x - from.x, 0, other.at.z - from.z};
        const float flat = flat_length(d), down = from.y - other.at.y;
        float way = 0;
        if (first) {
            normalize_flat(d);
            const bool behind = flat > 5 && d.x * to.x + d.z * to.z < 0.45f;
            if (down < 3 || flat > down * 3.5f || (behind && flat > DIVE_BEHIND) || blocked(from, toward(from, other.at, way), std::max(way - 2, 0.0f))) {
                continue;
            }
            toward(from, other.at, way);
            way += behind ? 12.0f : 0.0f;
        } else {
            toward(g.dive_at, other.at, way);
        }
        if (way < best) {
            best = way;
            place = other.at;
            found = true;
        }
    }
    if (found) {
        g.dive_at = place;
    }
    return found;
}

void dive_strike(const hero_t &h, float fall)
{
    g.dive_struck = true;
    const float share = std::clamp(fall / SLAM_HIGH, 0.0f, 1.0f);
    const float damage = DIVE_DAMAGE + (DIVE_DAMAGE_HIGH - DIVE_DAMAGE) * share;
    int hits = carnage_blow(DIVE_REACH, damage, 3.5f, 3);
    if (hits < 0) {
        hits = hit_around(h.actor, DIVE_REACH, damage);
    }
    if (g_cfg.log) {
        log_line("dive from %.1f m, %.2f s, %d hit for %.0f", num(fall), num(g.dive_time), hits, num(damage));
    }
}

void carnage_dive(const hero_t &h, float dt)
{
    g.dive_stop = std::max(g.dive_stop - dt, 0.0f);
    const auto from = position_of(h.actor);
    if (g.dive) {
        g.dive_time += dt;
        const float fall = g.dive_from - from.y;
        if (g.name != JUMP) {
            g.dive = false;
            if (g.name == RUN || g.name == COMBAT) {
                if (!g.dive_struck) {
                    dive_strike(h, fall);
                }
                g.dive_stop = DIVE_STOP;
                g.own_leap = true;  // the next leap keeps the rhythm
                finisher::dust(from.x, from.y - height_over_ground(from, 3), from.z, 12, 5.5f, 0.5f);
                sound(to_hash("IMP_Punch_Heavy_1"), 0.9f, 0.8f);
            }
        } else if (g.dive_time > 3) {
            g.dive = false;
        } else {
            if (g.dive_foe && !g.dive_struck) {
                dive_target(h, from, {}, false);
                float way = 0;
                toward(from, g.dive_at, way);
                if (way < 2.4f) {
                    dive_strike(h, fall);
                }
            }
            use_up(h, g.attack, PAD_ATTACK);
            call_virtual<void>(h.combat, 0xBC);
        }
        return;
    }
    if (!g_ways.dive || g.name != JUMP || g.attack.pressed > 0 || g.in_state < 0.12f || at<int32_t>(h.combat, 0x40) != -1) {
        return;
    }
    const float height = height_over_ground(from, 200);
    if (height < DIVE_HEIGHT) {
        return;  // the attack in the air of the original
    }
    const auto to = leap_direction(h);
    g.dive_foe = dive_target(h, from, to, true);
    if (!g.dive_foe) {
        // Nobody there: steeply down in front of him
        const float way = std::min(height * 0.8f, 30.0f);
        g.dive_at = {from.x + to.x * way, from.y - height, from.z + to.z * way};
    }
    g.dive = true;
    g.dive_struck = false;
    g.dive_from = from.y;
    g.dive_time = 0;
    g.edge = g.claws = false;
    g.dash = g.hold = g.glide = 0;
    g.flight = true;
    use_up(h, g.attack, PAD_ATTACK);
    call_virtual<void>(h.combat, 0xBC);  // the attack has been chosen already
    call_this<void>(0x0068A7F0, h.node, 16, 0);
    vec3 look{g.dive_at.x - from.x, 0, g.dive_at.z - from.z};
    if (flat_length(look) > 2 && normalize_flat(look)) {
        face(h.actor, look);
    }
    sound(to_hash("CAR_Exert_Long_3"), 1, 1.1f);
    if (g_cfg.log) {
        log_line("dive begins %.1f m above the ground, %s", num(height), g.dive_foe ? "at an enemy" : "nobody there");
    }
}

// --- Tentacles to a wall beside his way, pulled past it and flung on

bool find_hold(vec3 from, vec3 to)
{
    const vec3 side{to.z, 0, -to.x};
    float best = 1e9f;
    for (const float hand : {-1.0f, 1.0f}) {
        for (const float angle : {0.45f, 0.65f, 0.9f, 1.15f}) {
            for (const float up : {0.12f, 0.3f}) {
                const float a = std::cos(angle), b = std::sin(angle) * hand;
                const vec3 d{to.x * a + side.x * b, up, to.z * a + side.z * b};
                vec3 point, normal;
                if (!ray(from, {from.x + d.x * CATCH_FAR, from.y + d.y * CATCH_FAR, from.z + d.z * CATCH_FAR}, point, normal) || std::abs(normal.y) > 0.4f ||
                    !normalize_flat(normal)) {
                    continue;
                }
                float way = 0;
                toward(from, point, way);
                // Past it, with room for his shoulders and along the direction he wants
                const vec3 by{point.x + normal.x * 4.5f, point.y - 1, point.z + normal.z * 4.5f};
                float past = 0;
                const auto course = toward(from, by, past);
                if (way < CATCH_NEAR || past < 8 || course.x * to.x + course.z * to.z < 0.5f || blocked(from, course, past) || blocked(by, to, 12)) {
                    continue;
                }
                const float price = std::abs(way - CATCH_BEST) + 14 * (1 - (course.x * to.x + course.z * to.z));
                if (price < best) {
                    best = price;
                    g.hold_at = point;
                    g.hold_by = by;
                }
            }
        }
    }
    g.hold_to = to;
    return best < 1e9f;
}

bool carnage_hold(const hero_t &h, vec3 from, vec3 to)
{
    if (!g_ways.tentacles || g.holds >= CATCHES || g.hold > 0 || !find_hold(from, to)) {
        return false;
    }
    ++g.holds;
    g.hold = 0.0001f;
    g.glide = 0;
    g.flight = true;
    use_up(h, g.swing, PAD_SWING);
    sound(to_hash("CAR_TentLong_2"), 1, 1);
    if (g_cfg.log) {
        float way = 0;
        toward(from, g.hold_at, way);
        log_line("tentacles to a wall %.0f m away, %d in this flight", num(way), g.holds);
    }
    return true;
}

// --- Up the wall with the claws

void begin_claws(vec3 from, vec3 to)
{
    g.claws = true;
    g.claws_time = 0;
    g.claws_mark = 0;
    g.claws_from = from.y;
    g.edge = false;
    g.edge_to = to;
    g.dash = g.hold = g.glide = 0;
    g.flight = true;
    vec3 point, normal;
    if (ray(from, {from.x + to.x * 6, from.y, from.z + to.z * 6}, point, normal) && normalize_flat(normal)) {
        g.edge_to = {-normal.x, 0, -normal.z};
        if (g.edge_to.x * to.x + g.edge_to.z * to.z < 0) {
            g.edge_to = {normal.x, 0, normal.z};
        }
    }
    if (g_cfg.log) {
        log_line("claws, up the wall");
    }
}

// Four furrows below a hand, left and right in turn
void claw_marks(vec3 from, float dt)
{
    g.claws_mark += dt;
    if (g.claws_mark < 0.14f) {
        return;
    }
    g.claws_mark = 0;
    g.claws_hand = 1 - g.claws_hand;
    const vec3 side{g.edge_to.z, 0, -g.edge_to.x};
    const float out = g.claws_hand != 0 ? 0.55f : -0.55f;
    vec3 point, normal;
    const vec3 hand{from.x + side.x * out, from.y + 1.1f, from.z + side.z * out};
    if (!ray(hand, {hand.x + g.edge_to.x * 4, hand.y, hand.z + g.edge_to.z * 4}, point, normal)) {
        return;
    }
    point.x -= g.edge_to.x * 0.05f;
    point.z -= g.edge_to.z * 0.05f;
    for (int i = 0; i < 4; ++i) {
        const float s = (static_cast<float>(i) - 1.5f) * 0.11f;
        const float high[3]{point.x + side.x * s, point.y + 0.15f * static_cast<float>(i & 1), point.z + side.z * s};
        const float low[3]{high[0] - side.x * out * 0.15f, high[1] - 1.5f, high[2] - side.z * out * 0.15f};
        finisher::scratch(high, low, 0.032f, 2.2f);
    }
    finisher::dust(point.x - g.edge_to.x * 0.2f, point.y - 0.3f, point.z - g.edge_to.z * 0.2f, 3, 1.6f, 0.22f);
    if (g.claws_hand != 0) {
        sound(to_hash("IMP_Punch_Light_1"), 0.45f, 0.8f);
    }
}

void carnage_claws(const hero_t &h, float dt)
{
    if (g.claws) {
        g.claws_time += dt;
        claw_marks(position_of(h.actor), dt);
        face(h.actor, g.edge_to);
        if (g.swing.down && !g.swing.used) {
            use_up(h, g.swing, PAD_SWING);
        }
        return;
    }
    // Straight against a wall in the middle of a leap, the button held
    if (g_ways.claws && g.name == JUMP && g.swing.down && g.glide > 0 && g.launch == 0) {
        auto to = velocity_of(h.node);
        if (const auto from = position_of(h.actor); normalize_flat(to) && faces_wall(from, to)) {
            use_up(h, g.swing, PAD_SWING);
            begin_claws(from, to);
        }
    }
}

// --- Which pose belongs to what he does

void carnage_pose(const hero_t &h, float dt)
{
    using namespace carnage_travel;
    advance(dt);
    if (!ready()) {
        return;
    }
    const auto from = position_of(h.actor);
    const auto v = velocity_of(h.node);
    const float flat = flat_length(v);
    g.running = g.name == RUN && !g.combat_busy && flat_length(stick_of(h)) > 0.5f ? g.running + dt : 0;
    if (g_ways.all_fours && dt > 0) {
        // on all fours his arms reach far ahead: up again before a wall, and when something holds him
        static vec3 last{};
        const float moved = flat_length({from.x - last.x, 0, from.z - last.z}) / dt;
        last = from;
        g.slow = moved < 6 ? g.slow + dt : 0;
        vec3 way = v, point, normal;
        bool wall = false;
        if (g.running > 0 && normalize_flat(way)) {
            // ahead, slanted and beside him: angle and reach in metres
            struct feeler_t {
                float angle, reach;
            };
            for (const auto &[angle, reach] : {feeler_t{0, FOURS_ROOM}, {0.6f, 2.8f}, {-0.6f, 2.8f}, {1.4f, 1.5f}, {-1.4f, 1.5f}}) {
                const float c = std::cos(angle) * reach, s = std::sin(angle) * reach;
                if (ray(from, {from.x + way.x * c - way.z * s, from.y, from.z + way.z * c + way.x * s}, point, normal) && std::abs(normal.y) < 0.5f) {
                    wall = true;
                    break;
                }
            }
        }
        if (wall || g.slow > 0.1f) {
            g.running = 0;
        }
    }
    if (g.name != JUMP && !g.ordered) {
        no_tubes();
        g.fours = false;
        if (g.flight) {
            const bool run = g.name == RUN || g.name == COMBAT;
            if (!run || g.combat_busy || at<int32_t>(h.combat, 0x88) != -1) {
                leave(0.1f);
                g.flight = false;
            } else if (g.ground <= dt * 1.5f) {
                lean(0, 25);
                if (shows(STRIKE)) {
                    show(STRIKE, 0.42f, 0.8f, 1.2f, 0.06f);
                } else if (!shows(LAND)) {
                    show(LAND, 0.25f, 0.8f, 1.3f, 0.08f);
                }
            } else if (g.ground > (shows(STRIKE) ? 0.3f : 0.2f)) {
                leave(0.2f);
                g.flight = false;
            }
        } else if (g_ways.all_fours && g.running > FOURS_AFTER) {
            g.fours = true;
            if (!shows(GATHER)) {
                show(GATHER, 0.22f, 1, 1.15f, 0.2f, true);
            }
        } else if (shown()) {
            leave(0.15f);
        }
        return;
    }
    if (!g.flight) {
        if (shown()) {
            leave(0.1f);
        }
        return;
    }
    if (g.combat_busy && !g.dive) {
        no_tubes();
        leave(0.08f);
        return;
    }
    const float slope = std::atan2(-v.y, std::max(flat, 1.0f));  // positive = down
    if (g.dive) {
        lean(slope - 0.45f, 25);
        if (!shows(STRIKE)) {
            show(STRIKE, 0.17f, 0.31f, 0.5f, 0.1f);
        }
        if (g.dive_time > 0.03f) {  // he has turned by then
            blades(DIVE_BLADE * std::min((g.dive_time - 0.02f) / 0.08f, 1.0f));
        }
        return;
    }
    if (g.claws) {
        no_tubes();
        lean(-1.35f, 18);
        if (!shows(GATHER)) {
            show(GATHER, 0.25f, 0.95f, 1.35f, 0.1f, true);
        }
        return;
    }
    if (g.hold > 0) {
        const vec3 side{g.hold_to.x * 1.1f, 0, g.hold_to.z * 1.1f};
        ropes({g.hold_at.x - side.x, g.hold_at.y + 0.3f, g.hold_at.z - side.z}, {g.hold_at.x + side.x, g.hold_at.y - 0.3f, g.hold_at.z + side.z}, g.hold / CATCH_THROW);
        lean(0.35f);
        if (!shows(THROW)) {
            show(THROW, 0.05f, 0.62f, 0.45f, 0.06f);
        }
        return;
    }
    no_tubes();
    if (shows(THROW)) {
        show(TUMBLE, 0.0f, 1, 1.5f, 0.1f);
        lean(0);
        return;
    }
    if (!g_ways.leap_pose) {
        if (!shows(TUMBLE) || progress() >= 1) {
            leave(0.15f);
        }
        return;
    }
    // Just before the ground he brings the hands and feet down
    const float height = v.y < 0 ? height_over_ground(from, 14) : 99;
    if (v.y < -4 && height - 1 < -v.y * 0.13f) {
        lean(0.1f, 16);
        if (!shows(LAND)) {
            show(LAND, 0, 0.4f, 1.4f, 0.12f);
        }
        return;
    }
    if (g.dash > 0) {
        lean(slope * 0.8f);
        if (!shows(POUNCE)) {
            show(POUNCE, 0.17f, 0.4f, 0.7f, 0.08f);
        }
        return;
    }
    if (shows(LAUNCH) || shows(TUMBLE)) {
        lean(shows(LAUNCH) ? 0.25f : 0);
        if (progress() < 1) {
            return;
        }
    }
    if (g.rhythm > 0 && v.y > -9) {
        lean(slope * 0.7f, 8);  // in the rhythm he stretches like a cat
        if (!shows(POUNCE)) {
            show(POUNCE, 0.17f, 0.42f, 0.45f, 0.16f);
        }
        return;
    }
    lean(std::clamp(0.5f + slope * 0.45f, 0.2f, 0.95f), 6);
    if (!shows(FLY)) {
        show(FLY, 0, 1, 1, 0.18f, true);
    }
}

// ---------------------------------------------------------------------------------------------
// Movement in the air, after the one of the game

using jump_advance_t = int(__fastcall *)(void *, void *, float);
jump_advance_t g_jump_advance = nullptr;

int __fastcall jump_advance(void *self, void *, float dt)
{
    const int result = g_jump_advance(self, nullptr, dt);
    void *actor = at<void *>(self, 0x18);
    void *node = at<void *>(self, 0x30);
    if (actor == nullptr || actor != g.actor || node == nullptr || actor != hero() || !(dt > 0)) {
        return result;
    }
    if (g.launch > 0) {
        --g.launch;
        set_velocity(node, g.speed);
    }
    if (g.slam) {
        const auto v = velocity_of(node);
        const float keep = std::exp(-3 * dt);
        set_velocity(node, {v.x * keep, -SLAM_SPEED, v.z * keep});
    } else if (g.dive) {
        float way = 0;
        auto to = toward(position_of(actor), g.dive_at, way);
        if (way < 2 || g.dive_struck || to.y > -0.2f) {
            to = {to.x * 0.35f, -0.94f, to.z * 0.35f};
        }
        set_velocity(node, {to.x * DIVE_SPEED, to.y * DIVE_SPEED, to.z * DIVE_SPEED});
    } else if (g.hold > 0) {
        g.hold += dt;
        if (g.hold > CATCH_THROW) {
            const auto from = position_of(actor);
            float way = 0;
            const auto to = toward(from, g.hold_by, way);
            const bool past = way < 5 || to.x * g.hold_to.x + to.z * g.hold_to.z < 0.2f;
            if (past || g.hold > CATCH_THROW + 0.9f || blocked(from, to, 2)) {
                g.hold = 0;
                g.glide = blocked(from, g.hold_to, 3) ? 0 : CATCH_LEAVE;
                set_velocity(node, {g.hold_to.x * CATCH_LEAVE, CATCH_UP, g.hold_to.z * CATCH_LEAVE});
                if (g_cfg.log) {
                    log_line("tentacles let go%s", past ? "" : ", in the way");
                }
            } else {
                // Not at once: from the old course into the pull
                const auto v = velocity_of(node);
                const float part = 1 - std::exp(-14 * dt);
                set_velocity(node, {v.x + (to.x * CATCH_SPEED - v.x) * part, v.y + (to.y * CATCH_SPEED + 6 - v.y) * part, v.z + (to.z * CATCH_SPEED - v.z) * part});
            }
        }
    } else if (g.claws) {
        const auto from = position_of(actor);
        const auto to = g.edge_to;
        vec3 point, normal;
        const bool body = ray(from, {from.x + to.x * 5, from.y, from.z + to.z * 5}, point, normal);
        const bool feet = body || blocked({from.x, from.y - 1.2f, from.z}, to, 5);
        const bool roof = blocked(from, {0, 1, 0}, 2.2f);
        if (!feet) {
            g.claws = false;
            g.glide = CLAW_FORWARD;
            set_velocity(node, {to.x * CLAW_FORWARD, CLAW_UP, to.z * CLAW_FORWARD});
            if (g_cfg.log) {
                log_line("claws over the edge, %.0f m in %.2f s", num(from.y - g.claws_from), num(g.claws_time));
            }
        } else if (roof || (g.claws_time > 0.5f && !g.swing.down) || g.jump.pressed <= 0 || g.claws_time > 9) {
            g.claws = false;
            set_velocity(node, {0, 12, 0});
            if (g_cfg.log) {
                log_line("claws let go, %.0f m in %.2f s", num(from.y - g.claws_from), num(g.claws_time));
            }
        } else {
            const float gap = body ? (point.x - from.x) * to.x + (point.z - from.z) * to.z - CLAW_DISTANCE : 0;
            const float in = std::clamp(gap * 8, -8.0f, 12.0f);
            set_velocity(node, {to.x * in, CLAW_SPEED, to.z * in});
        }
    } else if (g.edge) {
        g.edge_time += dt;
        const auto from = position_of(actor);
        const auto v = velocity_of(node);
        if (g.edge_time > 1.5f || (g.edge_time > 0.1f && v.y <= 0)) {
            g.edge = false;
        } else if (!blocked({from.x, from.y - 1.2f, from.z}, g.edge_to, 4) && !blocked(from, g.edge_to, 4)) {
            g.edge = false;
            const float forward = g.carnage ? WALL_FORWARD : EDGE_FORWARD;
            set_velocity(node, {g.edge_to.x * forward, std::max(v.y, 12.0f), g.edge_to.z * forward});
        } else {
            set_velocity(node, {0, v.y, 0});
        }
    } else if (g.dash > 0) {
        g.dash -= dt;
        const auto from = position_of(actor);
        const bool wall = blocked(from, g.dash_to, 1.5f);
        if (wall) {
            g.dash = 0;
        }
        const float speed = wall ? 12 : g.dash > 0 ? DASH_SPEED : LEAP_FAR * 0.8f;
        set_velocity(node, {g.dash_to.x * speed, DASH_UP, g.dash_to.z * speed});
    } else if (g.glide > 0 && g.launch == 0) {
        auto to = velocity_of(node);
        const float up = to.y;
        if (g.combat_busy || flat_length(to) < 8 || !normalize_flat(to) || blocked(position_of(actor), to, 2.5f)) {
            g.glide = 0;  // the game goes on alone: an attack falls as fast as ever
        } else {
            set_velocity(node, {to.x * g.glide, up + LEAP_LIFT * dt, to.z * g.glide});
        }
    }
    return result;
}

using anim_advance_t = void(__fastcall *)(void *, void *, float, bool, bool);
anim_advance_t g_anim_advance = nullptr;

// Climbing is moved by its animation
void __fastcall anim_advance(void *self, void *, float dt, bool a3, bool a4)
{
    if (g.carnage && g.name == CRAWL && g.actor != nullptr && at<void *>(self, 0x04) == g.actor && g.actor == hero()) {
        dt *= CLIMB;
    } else if (g.fours && g.carnage && g.name == RUN && g.actor != nullptr && at<void *>(self, 0x04) == g.actor && g.actor == hero()) {
        dt *= FOURS_FASTER;
    }
    g_anim_advance(self, nullptr, dt, a3, a4);
}

using damage_t = void(__fastcall *)(void *, void *, float);
damage_t g_damage = nullptr;

void __fastcall damage_event(void *self, void *, float amount)
{
    g_damage(self, nullptr, amount);
    if (amount > 0 && g.actor != nullptr && !g.carnage && !g.active && at<void *>(self, 0x0C) == g.actor && !in_mission() &&
        !finisher::is_running()) {  // a finisher costs a part of the bar, its own blow does not give it back
        g.level = std::min(g.level + std::min(amount, 40.0f) / HUNGER_FILL, 1.0f);
        if (g_cfg.log) {
            log_line("hit for %.1f, bar %.2f", num(amount), num(g.level));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Every frame

bool special_down()
{
    if (g_cfg.key != 0 && (GetAsyncKeyState(g_cfg.key) & 0x8000) != 0) {
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        if (process == GetCurrentProcessId()) {
            return true;
        }
    }
    return gamepad_button_down(g_cfg.button.c_str());
}

void show_bar()
{
    static float s_level = -1;
    static bool s_active = false;
    const bool visible = g.actor != nullptr && !g.carnage && !in_mission() && g_cfg.enabled;
    if (!visible) {
        if (g.bar && !carnage_is_active()) {
            hud_hide_rampage();
        }
        g.bar = false;
        return;
    }
    if (!g.bar || std::abs(s_level - g.level) > 0.0005f || s_active != g.active) {
        g.bar = true;
        s_level = g.level;
        s_active = g.active;
        hud_set_rampage(g.level, g.active);
    }
}

void forget(const hero_t *h)
{
    if (h != nullptr && g.actor == h->actor) {
        set_tint(h->actor, false);
        set_reach(h->combat, false);
    } else {
        g_reach.clear();
        g_moves = nullptr;
    }
    carnage_travel::off();
    const bool bar = g.bar;
    g = {};
    g.bar = bar;
}

using transition_fn = transition_t *(__fastcall *)(void *, void *, transition_t *, float);
transition_fn g_transition = nullptr;

bool find_hero(void *self, hero_t &h)
{
    h.actor = at<void *>(self, 0x18);
    if (h.actor == nullptr || h.actor != hero()) {
        return false;
    }
    void *machine = at<void *>(self, 0x0C);
    h.current = machine != nullptr ? at<void *>(machine, 0x10) : nullptr;
    h.node = info_node(call_virtual<void *>(h.actor, 0x48), to_hash("hero"));
    h.combat = h.node != nullptr ? at<void *>(h.node, HERO_COMBAT) : nullptr;
    h.controller = at<void *>(h.actor, 0x8C);
    return h.current != nullptr && h.combat != nullptr && h.controller != nullptr;
}

// The game waits about 0.1 s until the swing button counts, because together with L2 it is the pull. A quick tap gets
// lost that way, and quick taps are what a rhythm consists of: it counts as soon as it is let go without the other one.
bool swing_down(const hero_t &h)
{
    static bool s_down = false;
    static bool s_open = false;  // pressed, not yet known what for
    const bool counts = pad_down(h, PAD_SWING);
    const bool down = gamepad_action_down("WebSwing");
    const bool pull = gamepad_action_down("WebShoot");
    const bool tapped = !down && s_down && s_open && !counts;
    s_open = !counts && !pull && (down && !s_down ? true : s_open && down);
    s_down = down;
    return counts || (tapped && !pull);
}

// Before the question of the game: buttons that are used here must not reach it
void before(const hero_t &h, float dt)
{
    const bool carnage = carnage_is_active();
    if (g.actor != h.actor || g.carnage != carnage) {
        forget(&h);
        g.actor = h.actor;
        g.carnage = carnage;
    }
    uint32_t name = 0;
    call_this<void *>(0x006BD4D0, h.current, &name);
    g.in_state = name == g.name ? g.in_state + dt : 0;

    const DWORD now = GetTickCount();
    const bool interrupted = now - g.last_call > 250;  // menu, cutscene: what is held afterwards was not meant
    g.last_call = now;
    button_t *const buttons[]{&g.jump, &g.swing, &g.attack, &g.special};
    const bool down[]{pad_down(h, PAD_JUMP), swing_down(h), pad_down(h, PAD_ATTACK), special_down()};
    for (int i = 0; i < 4; ++i) {
        if (interrupted) {
            *buttons[i] = {down[i], 99, buttons[i]->used};
        }
        update_button(*buttons[i], down[i], dt);
        if (buttons[i]->used && !down[i]) {
            buttons[i]->used = false;
            constexpr uint32_t OFFSETS[]{PAD_JUMP, PAD_SWING, PAD_ATTACK};
            at<uint16_t>(h.controller, OFFSETS[i] + 0x32) &= static_cast<uint16_t>(~0x20);
        }
        if (i == 1 && g_cfg.log && buttons[i]->pressed <= 0) {
            log_line("R2 pressed, state %08X, %.2f s on the ground", static_cast<unsigned>(name), num(g.ground));
        }
    }
    if (name == JUMP || name == ZIP) {
        g.ground = 0;
    } else {
        g.ground += dt;
        if (!g.ordered) {
            g.glide = 0;
        }
        g.dashed = false;
        g.dash = 0;
        g.edge = false;
        g.kicks = 0;
        g.hold = 0;
        g.holds = 0;
        if (!g.ordered) {
            g.claws = false;
        }
    }
    g.combat_busy = at<int32_t>(h.combat, 0x40) != -1 || at<int32_t>(h.combat, 0x44) != -1;
    if (g.ordered && (g.ordered_time += dt) > 0.15f) {
        g.ordered = false;
    }
}

void test_step(const hero_t &h, float dt);

transition_t *__fastcall check_transition(void *self, void *, transition_t *out, float dt)
{
    hero_t h{};
    if (!g_cfg.enabled || !std::isfinite(dt) || !find_hero(self, h)) {
        if (g.actor != nullptr && at<void *>(self, 0x18) == hero()) {
            forget(find_hero(self, h) ? &h : nullptr);
            show_bar();
        }
        auto *original = g_transition(self, nullptr, out, dt);
        if (std::isfinite(dt) && find_hero(self, h)) {
            test_step(h, dt);
        }
        return original;
    }
    before(h, dt);
    uint32_t name = 0;
    call_this<void *>(0x006BD4D0, h.current, &name);
    g.name = name;
    void *health = damage_interface_of(h.actor);
    const bool free = at<bool>(h.controller, PAD_UNLOCKED) && !photo_is_active() && !dodge_is_active() && health != nullptr &&
                      at<float>(health, 0x1FC) > 0 && (at<uint32_t>(h.actor, 8) & 0x4000) == 0;
    transition_t mine{1, 0, 0, 0};
    if (!g.carnage) {
        venom_hunger(h, dt);
    }
    if (free) {
        if (g.carnage) {
            carnage_dive(h, dt);
            carnage_leap(h, &mine);
            carnage_dash(h);
            carnage_claws(h, dt);
        } else {
            venom_slam(h, dt);
            venom_edge(h, &mine);
            if (mine.action != 0) {
                venom_link(h, &mine);
            }
        }
    } else {
        g.slam = g.edge = g.edge_wanted = g.dive = g.claws = false;
        g.dash = g.hold = 0;
    }
    if (g.carnage) {
        carnage_pose(h, dt);
    }
    show_bar();
    auto *result = g_transition(self, nullptr, out, dt);
    if (mine.action == 0) {
        if (result->action == 0) {
            g.ordered = false;  // a dodge or the border of the map
        } else {
            *result = mine;
        }
    }
    test_step(h, dt);
    return result;
}

// ---------------------------------------------------------------------------------------------
// Test runs, see test_value

void record(void *actor, uint32_t state, int jump, const vec3 &velocity, float dt)
{
    static FILE *s_file = nullptr;
    static float s_time = 0;
    if (s_file == nullptr) {
        s_file = std::fopen((modern_ini::exe_dir() + "symbiote.csv").c_str(), "w");
        if (s_file == nullptr) {
            return;
        }
        std::fprintf(s_file, "t,dt,carnage,state,jump,x,y,z,vx,vy,vz,fz\n");
    }
    s_time += dt;
    const float *m = matrix_of(actor);
    std::fprintf(s_file, "%.3f,%.4f,%d,%08X,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n", num(s_time), num(dt), carnage_is_active() ? 1 : 0,
                 static_cast<unsigned>(state), jump, num(m[12]), num(m[13]), num(m[14]), num(velocity.x), num(velocity.y), num(velocity.z), num(m[9]));
    std::fflush(s_file);
}

// Not in the middle of the state machine, it would lose its current state: between two frames, in the message loop
vec3 g_test_place, g_test_front;

void CALLBACK test_arrive(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    if (void *actor = hero(); actor != nullptr) {
        reinterpret_cast<void(__cdecl *)(vec3 *, int)>(0x0064D280)(&g_test_place, 1);
        face(actor, g_test_front);
    }
}

void test_teleport(vec3 to, vec3 front)
{
    g_test_place = to;
    g_test_front = front;
    SetTimer(nullptr, 0, 1, test_arrive);
}

void test_step(const hero_t &h, float dt)
{
    static float s_wait = 0;
    s_wait += dt;
    if (g_cfg.test_hero > 0 && s_wait > 3 && carnage::can_switch()) {
        const auto now = carnage::current_hero();
        void *missions = *reinterpret_cast<void **>(0x00968518);
        if (g_cfg.test_hero == 2 && now != carnage::CARNAGE) {
            s_wait = 0;
            log_line("test: change to Carnage %d", carnage::request_switch(true));
        } else if (g_cfg.test_hero == 1 && now != carnage::VENOM) {
            s_wait = 0;
            char name[32] = "venom";
            std::memcpy(&at<char>(missions, 0xD0), name, sizeof(name));
            at<int>(missions, 0xF0) = 0;
            log_line("test: change to Venom");
        }
    }
    // A common starting point: "Place=x y z direction" in degrees, some seconds after the change
    static bool s_placed = false;
    if (!s_placed && s_wait > 8 && !test_value("Place").empty() && carnage::current_hero() == g_cfg.test_hero) {
        s_placed = true;
        vec3 to;
        float angle = 0;
        if (std::sscanf(test_value("Place").c_str(), "%f %f %f %f", &to.x, &to.y, &to.z, &angle) == 4) {
            angle *= 3.14159265f / 180;
            test_teleport(to, {std::sin(angle), 0, std::cos(angle)});
            log_line("test: placed");
        }
    }
    // "Near=7": every seven seconds next to an enemy
    static float s_near = 0;
    s_near += dt;
    if (const float every = test_number("Near", 0); every > 0 && s_near > every && carnage::current_hero() == g_cfg.test_hero) {
        s_near = 0;
        const auto all = fighters_around(h.actor, 150);
        void *health = damage_interface_of(h.actor);
        log_line("test: %u enemies, health %.0f of %.0f, bar %.2f", static_cast<unsigned>(all.size()), num(at<float>(health, 0x1FC)),
                 num(at<float>(health, 0x204)), num(g.level));
        if (!all.empty()) {
            vec3 to = all[0].at;
            to.x += test_number("Dist", 1.5f);
            test_teleport(to, {-1, 0, 0});
        }
    }
    // "Keep=1": the hero is not beaten. "Strong=200": the enemies neither, every hit of a series can be counted
    if (void *health = damage_interface_of(h.actor); health != nullptr && test_number("Keep", 0) > 0 && at<float>(health, 0x1FC) > 0) {
        at<float>(health, 0x1FC) = at<float>(health, 0x204);
    }
    if (static const float strong = test_number("Strong", 0); strong > 0 && carnage::current_hero() == g_cfg.test_hero) {
        for (const auto &other : fighters_around(h.actor, 60)) {
            if (void *health = damage_interface_of(other.actor); health != nullptr && at<float>(health, 0x1FC) < strong * 0.5f) {
                at<float>(health, 0x204) = strong;
                at<float>(health, 0x1FC) = strong;
            }
        }
    }
    if (g_cfg.test_full && !g.active) {
        g.level = 1;
    }
    if (g_cfg.record) {
        uint32_t name = 0;
        call_this<void *>(0x006BD4D0, h.current, &name);
        record(h.actor, name, at<int>(h.node, HERO_JUMP_TYPE), velocity_of(h.node), dt);
    }
}

// Test runs begin as Spider-Man
transition_fn g_spidey_transition = nullptr;
transition_t *__fastcall check_spidey(void *self, void *, transition_t *out, float dt)
{
    auto *result = g_spidey_transition(self, nullptr, out, dt);
    if (hero_t h{}; find_hero(self, h) && std::isfinite(dt)) {
        test_step(h, dt);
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

uint32_t call_target(uint32_t address)
{
    return address + 5 + *reinterpret_cast<const uint32_t *>(address + 1);
}

// Everything called here, first bytes of the original or an own version (jmp)
bool known_code()
{
    static constexpr struct {
        uint32_t address;
        uint8_t bytes[5];
    } CODE[]{
        {0x006A3390, {0x64, 0xA1, 0x00, 0x00, 0x00}}, {0x0068B0B0, {0x8B, 0x49, 0x1C, 0xE9, 0x08}},
        {0x0068A7F0, {0x8A, 0x44, 0x24, 0x08, 0x84}}, {0x00689D80, {0x6A, 0xFF, 0x68, 0x27, 0xDE}},
        {0x005C4DD0, {0x81, 0xEC, 0xB0, 0x00, 0x00}}, {0x00509A10, {0x56, 0x8B, 0x74, 0x24, 0x0C}},
        {0x00444DA0, {0x83, 0xEC, 0x08, 0x56, 0x8B}}, {0x005BD050, {0x83, 0xEC, 0x18, 0x8B, 0x44}},
        {0x004E1100, {0x83, 0xEC, 0x08, 0x57, 0x8B}}, {0x005BAFF0, {0x64, 0xA1, 0x00, 0x00, 0x00}},
        {0x006BD4D0, {0x8B, 0x49, 0x08, 0x56, 0x8B}}, {0x00478D80, {0x6A, 0xFF, 0x68, 0xE6, 0xC1}},
        {0x00473E70, {0x6A, 0xFF, 0x64, 0xA1, 0x00}}, {0x004DB590, {0x8B, 0x15, 0x30, 0xC7, 0x95}},
    };
    for (const auto &code : CODE) {
        if (*reinterpret_cast<const uint8_t *>(code.address) != 0xE9 && !modern_ini::bytes_match(code.address, code.bytes, sizeof(code.bytes))) {
            log_line("unknown code at %08X, nothing changed", static_cast<unsigned>(code.address));
            return false;
        }
    }
    static constexpr uint8_t INITIATE[]{0x8B, 0xCE, 0xE8};  // mov ecx, esi; call
    return modern_ini::bytes_match(0x00469A0D, INITIATE, sizeof(INITIATE));
}

bool ready_for(float part)
{
    return std::isfinite(part) && part >= 0;
}

}  // namespace

float venom_hunger_level()
{
    return g.actor != nullptr && !g.carnage ? std::clamp(g.level, 0.0f, 1.0f) : 0.0f;
}

bool venom_hunger_active()
{
    return g.actor != nullptr && !g.carnage && g.active;
}

bool venom_hunger_spend(float part)
{
    if (g.actor == nullptr || g.carnage || !ready_for(part) || g.level + 0.0001f < part) {
        return false;
    }
    g.level = std::max(g.level - part, 0.0f);
    return true;
}

bool venom_hunger_shown()
{
    return g.bar && !g.carnage;
}

std::vector<std::string> venom_hunger_keys(pad_style style)
{
    if (style != pad_style::keyboard) {
        return {pad_button_name(g_cfg.button.c_str(), style)};
    }
    const auto scan = g_cfg.key != 0 ? MapVirtualKeyA(static_cast<UINT>(g_cfg.key), MAPVK_VK_TO_VSC) : 0;
    auto name = scan != 0 ? key_name_1252(scan) : std::string();
    if (name.empty()) {
        return {};
    }
    CharUpperA(name.data());
    return {name};
}

bool carnage_way(int which)
{
    const bool ways[]{g_ways.dive, g_ways.tentacles, g_ways.claws};
    return g_cfg.enabled && which >= 0 && which < 3 && ways[which];
}

void reload::symbiote()
{
    g_cfg.enabled = modern_ini::get_int(SECTION, "Enabled", 1) != 0;
    g_cfg.button = modern_ini::get_string(SECTION, "HungerButton", "dpad_down");
    const auto way = [](const char *key, int normal) { return modern_ini::get_int("Carnage", key, normal) != 0; };
    g_ways = {way("LeapPose", 1), way("DiveBlades", 1), way("TentacleCatch", 1), way("ClawClimb", 1), way("AllFours", 1)};
}

void symbiote_moves_patch()
{
    if (!known_code()) {
        return;
    }
    reload::symbiote();
    const auto key = modern_ini::get_string("Carnage", "RampageKey", "R");
    g_cfg.key = key.size() == 1 ? std::toupper(static_cast<unsigned char>(key[0])) : static_cast<int>(std::strtol(key.c_str(), nullptr, 0)) & 0xFF;
    g_cfg.record = test_number("Record", 0) > 0;
    g_cfg.log = test_number("Log", 0) > 0;
    g_cfg.test_full = test_number("Full", 0) > 0;
    g_cfg.test_hero = static_cast<int>(test_number("Hero", 0));
    if (!test_value("Enabled").empty()) {
        g_cfg.enabled = test_number("Enabled", 1) > 0;
    }
    // hero_base_state::_check_transition: Spider-Man's state machine has it at 0x00877560, Venom's at 0x0087759C
    wrap_slot(0x0087759C, &check_transition, g_transition);
    if (reinterpret_cast<uint32_t>(g_transition) == 0x00478D80) {
        // Dodging hangs only in Spider-Man's table. The function is the same one, so Venom gets it from there.
        g_transition = *reinterpret_cast<transition_fn *>(0x00877560);
    }
    wrap_slot(0x00877178, &jump_advance, g_jump_advance);
    wrap_slot(0x00881000, &anim_advance, g_anim_advance);
    wrap_slot(0x0087BD74, &damage_event, g_damage);
    g_initiate = call_target(0x00469A0F);
    REDIRECT(0x00469A0F, initiate);
    carnage_travel_patch();
    log_line("ready");
    if (g_cfg.record || g_cfg.test_hero > 0) {
        wrap_slot(0x00877560, &check_spidey, g_spidey_transition);
    }
}
