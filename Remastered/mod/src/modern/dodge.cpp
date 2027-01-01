// Dodging as in present-day games.
//
// The original has no dodge for the player: moves still name Bk_Dodge, Rt_Dodge and Lt_Dodge as predecessors, but
// neither the moves nor their animations exist. What it has is used here:
//   - The state machine of the hero asks hero_base_state::_check_transition in every frame, also during an attack.
//     The border of the map sends him into the state "jump" from there. The dodge takes the same way.
//   - Jump type 2 (the second jump in the air) with its flips forwards and backwards. Speed and height are set here.
//   - combat_inode + 0x81 refuses a hit before damage and reaction. It is set only while the question is asked.
//   - Attackers announce their blows: four entries at combat_inode + 0xD8 with the time left until the hit.
// Projectiles and explosions have no such entry, they are refused in damage_interface::apply_damage (0x004FDBD0).
//
// Not touched: grabs and moves that play together with the hero, scripts, deadly falls, savegames.

#include "dodge.h"

#include "carnage_moves.h"
#include "controller.h"
#include "controller_ini.h"
#include "difficulty.h"
#include "finisher.h"
#include "hit_feel.h"
#include "photo.h"
#include "ui_canvas.h"

// The controller with free bindings, once it is part of the sources: it knows the action "Dodge" and keeps it out of menus
#if __has_include("pad_bindings.h") && __has_include("wall_stick.h")
#include "wall_stick.h"
#define DODGE_BINDING_AVAILABLE
#endif

#include "string_hash.h"
#include "utility.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr const char *SECTION = "Dodge";
constexpr float PI = 3.14159265f;

struct config_t {
    std::string button;
    int key;
    float distance;
    float seconds;
    float height;
    float invulnerable;
    float pause;
    bool air;
    float perfect_window;
    float slow_factor;
    float slow_seconds;
    float slow_pause;
    float bonus;
    float bonus_seconds;
    float boss_health;
    bool sense;
    float sense_seconds;
    float head_height;
    bool peter_roll;
    int test_every;
    int log;
};

config_t g_cfg{};

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Dodge] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

bool same(float a, float b)
{
    return std::abs(a - b) < 0.0001f;
}

double num(float value)
{
    return static_cast<double>(value);
}

double now_seconds()
{
    LARGE_INTEGER count{};
    LARGE_INTEGER rate{};
    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&rate);
    return static_cast<double>(count.QuadPart) / static_cast<double>(rate.QuadPart);
}

int key_from_text(const std::string &text)
{
    if (text.size() == 1) {
        const int c = std::toupper(static_cast<unsigned char>(text[0]));
        return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : 0;
    }
    const long value = std::strtol(text.c_str(), nullptr, 0);
    return value > 0 && value < 0xFF ? static_cast<int>(value) : 0;
}

void load_config()
{
    const auto read = [](const char *key, float fallback, float low, float high) {
        const float value = modern_ini::get_float(SECTION, key, fallback);
        return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
    };
    const auto flag = [](const char *key, int fallback) { return modern_ini::get_int(SECTION, key, fallback) != 0; };

    auto &c = g_cfg;
    c.button = modern_ini::get_string(SECTION, "Button", "auto");
    std::transform(c.button.begin(), c.button.end(), c.button.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    c.key = key_from_text(modern_ini::get_string(SECTION, "Key", "X"));
    c.distance = read("Distance", 5.0f, 1.0f, 12.0f);
    c.seconds = read("Seconds", 0.45f, 0.2f, 1.0f);
    c.height = read("Height", 0.7f, 0.2f, 2.0f);
    c.invulnerable = read("InvulnerableSeconds", 0.35f, 0.0f, 1.0f);
    c.pause = read("Pause", 0.25f, 0.0f, 3.0f);
    c.air = flag("AirDodge", 1);
    c.perfect_window = read("PerfectWindow", 0.28f, 0.0f, 1.0f);
    c.slow_factor = read("SlowMotion", 0.35f, 0.1f, 1.0f);
    c.slow_seconds = read("SlowMotionSeconds", 0.5f, 0.0f, 2.0f);
    c.slow_pause = read("SlowMotionPause", 1.5f, 0.0f, 30.0f);
    c.bonus = read("CounterDamage", 1.5f, 1.0f, 5.0f);
    c.bonus_seconds = read("CounterSeconds", 2.0f, 0.0f, 10.0f);
    c.boss_health = read("BossHealth", 300.0f, 1.0f, 100000.0f);
    c.sense = flag("SpiderSense", 1);
    c.sense_seconds = read("SpiderSenseSeconds", 0.45f, 0.05f, 2.0f);
    c.head_height = read("HeadHeight", 0.72f, 0.0f, 3.0f);
    c.peter_roll = flag("PeterRoll", 1);
    c.test_every = std::max(modern_ini::get_int(SECTION, "TestEvery", 0), 0);
    c.log = modern_ini::get_int(SECTION, "Log", 0);
}

// ---------------------------------------------------------------------------------------------
// Access to the original objects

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

struct vec3 {
    float x = 0, y = 0, z = 0;
};

void *world()
{
    return *reinterpret_cast<void **>(0x0095C770);
}

void *hero()
{
    void *w = world();
    return w != nullptr ? at<void *>(w, 0x230) : nullptr;
}

// Rows x, y, z (to the front), position
const float *matrix_of(void *entity)
{
    if ((at<uint32_t>(entity, 0x8) & 0x10000000) != 0) {
        call_this<void>(0x004DB590, entity, 1);
    }
    return at<const float *>(entity, 0x14);
}

vec3 position_of(void *entity)
{
    const float *m = matrix_of(entity);
    return {m[12], m[13], m[14]};
}

void *info_node(void *core, uint32_t name)
{
    return core != nullptr ? call_this<void *>(0x006A3390, core, name, 0) : nullptr;
}

void *node_of(void *actor, uint32_t name)
{
    return actor != nullptr ? info_node(call_virtual<void *>(actor, 0x48), name) : nullptr;
}

void *entity_of(uint32_t handle)
{
    return call_this<void *>(0x00601660, &handle);
}

void *damage_interface_of(void *actor)
{
    return actor != nullptr && call_virtual<bool>(actor, 0x114) ? call_virtual<void *>(actor, 0x118) : nullptr;
}

constexpr uint32_t SPIDEY_COMBAT = 0x0087D700;
constexpr uint32_t VENOM_COMBAT = 0x0087BD00;
constexpr uint32_t JUMP_STATE = 0x00877158;
constexpr int GOTO = 0;

// combat_inode
enum combat_offset {
    COMBAT_ACTOR = 0x0C,
    COMBAT_TARGET = 0x20,
    COMBAT_MOVE = 0x40,
    COMBAT_REFUSE = 0x81,
    COMBAT_REACTION = 0x88,
    COMBAT_BLOWS = 0xD8,
};

// hero_inode
enum hero_offset {
    HERO_ALS = 0x20,
    HERO_CONTROLLER = 0x24,
    HERO_PHYSICS = 0x28,
    HERO_COMBAT = 0x2C,
    HERO_JUMP_TYPE = 0x50,
    HERO_AIR_TIME = 0x70,
    HERO_AFTER_WALL = 0x7C,
};

// A grab, or a move that plays together with an animation of the other one
bool in_paired_move(void *combat)
{
    if (combat == nullptr) {
        return false;
    }
    const auto index = at<int32_t>(combat, COMBAT_MOVE);
    void *core = at<void *>(combat, 0x08);
    void *resource = core != nullptr ? at<void *>(core, 0x6C) : nullptr;
    void *combos = resource != nullptr ? at<void *>(resource, 0x10) : nullptr;
    if (index < 0 || combos == nullptr || static_cast<uint32_t>(index) >= at<uint32_t>(combos, 0x04)) {
        return false;
    }
    void **moves = at<void **>(combos, 0x08);
    void *move = moves != nullptr ? moves[index] : nullptr;
    return move != nullptr && (at<int32_t>(move, 0x28) == 12 || at<uint8_t>(move, 0x6C) != 0);
}

// The blow that arrives first. False = none under way
bool next_blow(void *combat, float &seconds, void *&attacker)
{
    constexpr uint32_t SIZE = 0x94;
    constexpr uint32_t FRESH = 3;  // frames, attackers announce the blow anew in every frame
    const auto frame = at<uint32_t>(world(), 0x164);
    bool found = false;
    for (uint32_t i = 0; i < 4; ++i) {
        const uint32_t entry = COMBAT_BLOWS + i * SIZE;
        const float eta = at<float>(combat, entry + 0x0C);
        if (at<int32_t>(combat, entry + 0x10) != 1 || !std::isfinite(eta) || eta < -0.05f || eta > 3.0f ||
            frame - at<uint32_t>(combat, entry + 0x08) > FRESH) {
            continue;
        }
        void *from = entity_of(at<uint32_t>(combat, entry + 0x04));
        if (from != nullptr && from != at<void *>(combat, COMBAT_ACTOR) && (!found || eta < seconds)) {
            found = true;
            seconds = eta;
            attacker = from;
        }
    }
    return found;
}

// ---------------------------------------------------------------------------------------------
// Figures

struct style_t {
    const char *name;
    float distance;  // factors of the values in the ini
    float seconds;
    float height;
    float invulnerable;
    float pause;
    float clip;        // seconds of the flip
    bool backwards;    // has the flip backwards
    bool roll;         // rolls on the ground
};

constexpr float FLIP = 1.167f;
constexpr float ROLL = 0.6f;
constexpr style_t SPIDER_MAN{"Spider-Man", 1, 1, 1, 1, 1, FLIP, true, false};
constexpr style_t PETER{"Peter", 0.75f, 1.05f, 0.4f, 0.9f, 1.4f, ROLL, false, true};
constexpr style_t PETER_FLIP{"Peter", 0.75f, 1.05f, 0.8f, 0.9f, 1.4f, FLIP, true, false};
constexpr style_t VENOM{"Venom", 0.85f, 1.3f, 0.75f, 0.9f, 2.2f, FLIP, false, false};
constexpr style_t CARNAGE{"Carnage", 1.1f, 1.1f, 0.6f, 0.9f, 1.6f, FLIP, false, false};

const style_t *style_of(void *combat)
{
    const auto table = at<uint32_t>(combat, 0);
    if (table == VENOM_COMBAT) {
        return carnage_is_active() ? &CARNAGE : &VENOM;
    }
    if (table != SPIDEY_COMBAT) {
        return nullptr;
    }
    const char *name = at<const char *>(world(), 0x3E8);
    if (name != nullptr && _strnicmp(name, "peter", 5) == 0) {
        return g_cfg.peter_roll ? &PETER : &PETER_FLIP;
    }
    return &SPIDER_MAN;
}

// ---------------------------------------------------------------------------------------------
// State

struct state_t {
    void *actor = nullptr;

    // Input
    bool was_down = false;
    double last_call = 0;
    float wanted = 0;  // seconds the press is still remembered
    float test_time = 0;

    // Movement
    bool starting = false;  // the change to the state "jump" is ordered
    bool moving = false;
    bool air = false;
    bool air_used = false;
    const style_t *style = &SPIDER_MAN;
    vec3 direction;
    vec3 facing;
    bool backwards = false;
    float time = 0;
    float duration = 1;
    float distance = 0;
    float gravity = 0;
    float rise = 0;
    float air_time = 0;  // of the jump state, starts again with every jump
    vec3 last_position;
    float blocked = 0;
    float clip_left = 0;
    float clip_speed = 1;

    float invulnerable = 0;
    float since_start = 0;
    float pause = 0;
    int refused = 0;

    // Dodged in time
    bool perfect = false;
    float counter = 0;
    uint32_t counter_frame = 0;
    bool counter_hit = false;

    float sense = 0;  // seconds the lines are still shown
};

state_t g{};

struct slow_t {
    bool on = false;
    void *world = nullptr;
    float written = 1;
    double end = 0;
    double next = 0;
};
slow_t g_slow{};

double g_flash = -10;  // time of the last dodge at the right moment
unsigned g_in_time = 0;

void end_slow()
{
    if (!g_slow.on) {
        return;
    }
    g_slow.on = false;
    // Nobody else has changed it in the meantime
    if (void *w = world(); w != nullptr && w == g_slow.world && same(at<float>(w, 0x158), g_slow.written)) {
        at<float>(w, 0x158) = 1.0f;
    }
}

void update_slow()
{
    if (g_slow.on && (now_seconds() >= g_slow.end || photo_is_active())) {
        end_slow();
    }
}

void dodged_in_time(const char *reason, float seconds)
{
    if (g.perfect || g_cfg.perfect_window <= 0) {
        return;
    }
    g.perfect = true;
    g.counter = g_cfg.bonus > 1 ? g_cfg.bonus_seconds : 0;
    g.counter_hit = false;
    g_flash = now_seconds();
    ++g_in_time;

    hit_feel_end_stop();  // it would hide the normal speed
    void *w = world();
    const double now = now_seconds();
    const bool slow = g_cfg.slow_factor < 1 && g_cfg.slow_seconds > 0 && now >= g_slow.next && !g_slow.on && same(at<float>(w, 0x158), 1.0f);
    if (slow) {
        g_slow = {true, w, g_cfg.slow_factor, now + static_cast<double>(g_cfg.slow_seconds),
                  now + static_cast<double>(g_cfg.slow_seconds + g_cfg.slow_pause)};
        at<float>(w, 0x158) = g_cfg.slow_factor;
    }
    if (g_cfg.log != 0) {
        log_line("in time (%s, %.3f s): slow motion %d, counter %.1f s", reason, num(seconds), slow ? 1 : 0, num(g.counter));
    }
}

// ---------------------------------------------------------------------------------------------
// Input

bool button_is_down()
{
    bool down = false;
    if (g_cfg.key != 0 && (GetAsyncKeyState(g_cfg.key) & 0x8000) != 0) {
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        down = process == GetCurrentProcessId();
    }
    if (g_cfg.button == "auto") {
#ifdef DODGE_BINDING_AVAILABLE
        return down || gamepad_dodge_down();
#else
        const char *bound = gamepad_binding("Dodge");
        return down || (bound != nullptr && gamepad_button_down(bound));
#endif
    }
    return down || (!g_cfg.button.empty() && g_cfg.button != "none" && gamepad_button_down(g_cfg.button.c_str()));
}

void read_input(float dt)
{
    constexpr float REMEMBER = 0.15f;
    constexpr double INTERRUPTED = 0.25;  // menu, cutscene: what is held afterwards was not meant
    const double now = now_seconds();
    const bool down = button_is_down();
    g.wanted = std::max(g.wanted - dt, 0.0f);
    if (now - g.last_call > INTERRUPTED) {
        g.was_down = down;
        g.wanted = 0;
    }
    if (down && !g.was_down) {
        g.wanted = REMEMBER;
    }
    g.was_down = down;
    g.last_call = now;

    if (g_cfg.test_every > 0) {
        g.test_time += dt;
        if (g.test_time >= static_cast<float>(g_cfg.test_every)) {
            g.test_time = 0;
            g.wanted = REMEMBER;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Start

bool normalize(vec3 &v)
{
    v.y = 0;
    const float length = std::sqrt(v.x * v.x + v.z * v.z);
    if (!(length > 0.01f)) {
        return false;
    }
    v.x /= length;
    v.z /= length;
    return true;
}

void choose_direction(void *actor, void *hero_node, void *combat, bool has_blow, void *attacker)
{
    const float *m = matrix_of(actor);
    vec3 front{m[8], 0, m[10]};
    if (!normalize(front)) {
        front = {0, 0, 1};
    }

    vec3 stick{};
    void *controller = at<void *>(hero_node, HERO_CONTROLLER);
    if (!call_virtual<bool>(controller, 0x4C, 0)) {
        call_virtual<void *>(controller, 0x50, &stick, 0);
    }
    if (normalize(stick)) {
        g.direction = stick;
        g.backwards = g.style->backwards && stick.x * front.x + stick.z * front.z < -0.35f;
    } else {
        // Away from the attacker, else from the enemy he fights with, else backwards
        void *from = has_blow ? attacker : entity_of(at<uint32_t>(combat, COMBAT_TARGET));
        vec3 away{-front.x, 0, -front.z};
        if (from != nullptr && from != actor) {
            const auto a = position_of(actor);
            const auto b = position_of(from);
            vec3 d{a.x - b.x, 0, a.z - b.z};
            if (std::abs(d.x) + std::abs(d.z) < 15 && normalize(d)) {
                away = d;
            }
        }
        g.direction = away;
        g.backwards = g.style->backwards;
    }
    g.facing = g.backwards ? vec3{-g.direction.x, 0, -g.direction.z} : g.direction;
}

float invulnerable_factor()
{
    switch (difficulty::level()) {
    case difficulty::FRIENDLY:
        return 1.25f;
    case difficulty::SPECTACULAR:
        return 0.85f;
    case difficulty::ULTIMATE:
        return 0.7f;
    default:
        return 1.0f;
    }
}

void prepare_dodge(void *actor, void *hero_node, void *combat, bool air)
{
    float seconds = 0;
    void *attacker = nullptr;
    const bool has_blow = next_blow(combat, seconds, attacker);
    choose_direction(actor, hero_node, combat, has_blow, attacker);

    const auto &style = *g.style;
    g.wanted = 0;
    g.air = air;
    g.time = 0;
    g.blocked = 0;
    g.duration = g_cfg.seconds * style.seconds;
    g.distance = g_cfg.distance * style.distance * (air ? 0.7f : 1.0f);
    const float height = g_cfg.height * style.height * (air ? 0.35f : 1.0f);
    g.gravity = 8 * height / (g.duration * g.duration);
    g.rise = g.gravity * g.duration * 0.5f;
    g.invulnerable = g_cfg.invulnerable * style.invulnerable * invulnerable_factor();
    g.since_start = 0;
    g.pause = g.duration + g_cfg.pause * style.pause;
    g.refused = 0;
    g.perfect = false;

    if (g_cfg.log != 0) {
        log_line("%s %s, direction %.2f %.2f, %s, %.1f m in %.2f s, invulnerable %.2f s, next blow %s%.3f", style.name,
                 air ? "in the air" : "on the ground", num(g.direction.x), num(g.direction.z), g.backwards ? "backwards" : "forwards",
                 num(g.distance), num(g.duration), num(g.invulnerable), has_blow ? "in " : "none ", num(seconds));
    }
    if (has_blow && seconds <= g_cfg.perfect_window) {
        dodged_in_time("blow", seconds);
    }
}

void set_velocity(void *hero_node, vec3 speed)
{
    void *physics = at<void *>(hero_node, HERO_PHYSICS);
    call_this<void>(0x0068B0B0, physics, &speed, 0);
}

uint32_t g_initiate = 0;

void begin_motion(void *actor, void *hero_node)
{
    constexpr float AIR_CLIP = 1.0f;
    g.starting = false;
    g.moving = true;
    g.last_position = position_of(actor);
    g.air_time = at<float>(hero_node, HERO_AIR_TIME);

    // Type 2 has asked for the category Jump_Double. Spider-Man and Peter have several states for it.
    if (at<uint32_t>(at<void *>(hero_node, HERO_COMBAT), 0) == SPIDEY_COMBAT) {
        const uint32_t name = g.backwards              ? to_hash("LaunchDoubleJumpRev")
                              : g.style->roll && !g.air         ? to_hash("DiveToRoll")
                                                       : to_hash("LaunchDoubleJump");
        void *als = at<void *>(hero_node, HERO_ALS);
        void *layer = call_this<void *>(0x00689BA0, als, 0);
        if (layer != nullptr && call_this<void *>(0x004994C0, layer, static_cast<uint32_t>(name)) != nullptr) {
            call_this<void>(0x00689D20, als, static_cast<uint32_t>(name), 0xDEADBEEFu, 0);
        } else {
            log_line("animation state %08X is missing", static_cast<unsigned>(name));
        }
    }
    const float clip = g.style->roll && g.air ? FLIP : g.style->clip;
    g.clip_left = clip;
    g.clip_speed = std::clamp(clip / (g.duration * (g.air ? 1.3f : AIR_CLIP) + 0.05f), 0.8f, 3.0f);

    // Replaces the push upwards of the original
    const float speed = g.distance / g.duration * 1.6f;
    set_velocity(hero_node, {g.direction.x * speed, g.rise, g.direction.z * speed});
}

// Instead of jump_state::initiate in jump_state::_activate
void __fastcall initiate(void *self, void *)
{
    void *actor = at<void *>(self, 0x18);
    void *hero_node = at<void *>(self, 0x30);
    const bool ours = g.starting && actor != nullptr && actor == g.actor && hero_node != nullptr;
    if (ours) {
        call_this<void>(0x0068A7F0, hero_node, 2, 0);  // _activate may have chosen another type for an attack
    }
    call_this<void>(g_initiate, self);
    if (ours) {
        begin_motion(actor, hero_node);
    }
}

// As in jump_state::process_flying (0x00469FE9) for the second jump
void start_air_dodge(void *state, void *actor, void *hero_node)
{
    call_this<void>(0x0068A7F0, hero_node, 2, 0);
    at<uint8_t>(hero_node, HERO_AFTER_WALL) = 0;
    at<float>(hero_node, HERO_AIR_TIME) = 0;
    at<uint8_t>(state, 0x81) = 0;
    at<uint8_t>(state, 0x82) = 0;
    at<float>(state, 0x88) = 25.0f;
    at<float>(state, 0x8C) = 3.0f;
    call_this<void>(g_initiate, state);
    begin_motion(actor, hero_node);
}

void stop_motion(const char *reason)
{
    if (g.moving && g_cfg.log != 0) {
        log_line("end after %.2f s: %s, %d hits refused", num(g.time), reason, g.refused);
    }
    g.moving = false;
}

// ---------------------------------------------------------------------------------------------
// Movement

void turn(void *actor, float dt)
{
    constexpr float SPEED = 1200.0f / 180 * PI;
    const float *m = matrix_of(actor);
    const float now = std::atan2(m[8], m[10]);
    float rest = std::atan2(g.facing.x, g.facing.z) - now;
    rest = std::remainder(rest, 2 * PI);
    if (std::abs(rest) < 0.01f) {
        return;
    }
    const float angle = now + std::clamp(rest, -SPEED * dt, SPEED * dt);
    const vec3 z{std::sin(angle), 0, std::cos(angle)};
    const vec3 y{0, 1, 0};
    const vec3 position{m[12], m[13], m[14]};
    alignas(16) float matrix[16]{};
    call_this<void>(0x005BD050, matrix, &z, &y, &position);
    reinterpret_cast<void(__cdecl *)(void *, void *)>(0x004E1100)(actor, matrix);
}

void move(void *hero_node, void *actor, float dt)
{
    const float air_time = at<float>(hero_node, HERO_AIR_TIME);
    if (at<int32_t>(hero_node, HERO_JUMP_TYPE) != 2 || (g.time > 0.05f && air_time + 0.0001f < g.air_time)) {
        stop_motion("another jump");
        return;
    }
    g.air_time = air_time;
    if (!(dt > 0)) {
        return;
    }

    // Against a wall he falls instead of being pressed on
    const auto position = position_of(actor);
    const float way = (position.x - g.last_position.x) * g.direction.x + (position.z - g.last_position.z) * g.direction.z;
    const float share = std::clamp(g.time / g.duration, 0.0f, 1.0f);
    const float expected = g.distance / g.duration * (1.6f - 1.2f * share) * dt;
    g.blocked = g.time > 0.05f && way < expected * 0.2f ? g.blocked + dt : 0.0f;
    g.last_position = position;

    g.time += dt;
    turn(actor, dt);
    if (g.time >= g.duration) {
        stop_motion("done");
        return;
    }
    if (g.blocked > 0.06f) {
        stop_motion("blocked");
        return;
    }
    const float at_now = g.time / g.duration;
    const float speed = g.distance / g.duration * (1.6f - 1.2f * at_now);
    set_velocity(hero_node, {g.direction.x * speed, g.rise - g.gravity * g.time, g.direction.z * speed});
}

using jump_advance_t = int(__fastcall *)(void *, void *, float);
jump_advance_t g_jump_advance = nullptr;

int __fastcall jump_advance(void *self, void *, float dt)
{
    const int result = g_jump_advance(self, nullptr, dt);
    void *actor = at<void *>(self, 0x18);
    if (g.moving && actor == g.actor && actor == hero() && at<void *>(self, 0x30) != nullptr) {
        move(at<void *>(self, 0x30), actor, dt);
    }
    return result;
}

// ---------------------------------------------------------------------------------------------
// Every frame: the question of the state machine whether something else interrupts the current state

struct transition_t {
    int action;
    uint32_t state;
    int message;
    uint32_t param;
};

using transition_fn = transition_t *(__fastcall *)(void *, void *, transition_t *, float);
transition_fn g_transition = nullptr;
transition_fn g_symbiote_transition = nullptr;  // Venom and Carnage have a class of their own

void update_timers(float dt)
{
    g.pause = std::max(g.pause - dt, 0.0f);
    g.invulnerable = std::max(g.invulnerable - dt, 0.0f);
    g.counter = std::max(g.counter - dt, 0.0f);
    g.sense = std::max(g.sense - dt, 0.0f);
    g.since_start += dt;
    if (g.counter_hit && at<uint32_t>(world(), 0x164) - g.counter_frame > 2) {
        g.counter_hit = false;
        g.counter = 0;
    }
}

void update_sense(void *combat)
{
    static bool s_known = false;
    float seconds = 0;
    void *attacker = nullptr;
    const bool blow = next_blow(combat, seconds, attacker);
    if (blow && g_cfg.sense && !finisher::is_running() && at<uint32_t>(combat, 0) == SPIDEY_COMBAT && seconds <= g_cfg.sense_seconds) {
        g.sense = 0.2f;
    }
    if (blow != s_known && g_cfg.log > 1) {
        blow ? log_line("blow announced, %.3f s left", num(seconds)) : log_line("no blow announced any more");
    }
    s_known = blow;
}

// ai_player_controller. Not the virtual function 0x3C: that one asks for Venom
constexpr int CONTROLS_UNLOCKED = 0x3DC;

bool may_start(void *actor, void *combat)
{
    void *controller = at<void *>(actor, 0x8C);
    void *damage = damage_interface_of(actor);
    return g.pause <= 0 && !g.starting && !photo_is_active() && controller != nullptr && at<bool>(controller, CONTROLS_UNLOCKED) &&
           damage != nullptr && at<float>(damage, 0x1FC) > 0 && (at<uint32_t>(actor, 8) & 0x4000) == 0 &&
           at<int32_t>(combat, COMBAT_REACTION) == -1 && !in_paired_move(combat);
}

transition_t *start_dodge(void *self, transition_t *result, float dt)
{
    void *actor = at<void *>(self, 0x18);
    if (actor == nullptr || actor != hero() || !std::isfinite(dt)) {
        return result;
    }
    void *hero_node = node_of(actor, to_hash("hero"));
    void *combat = hero_node != nullptr ? at<void *>(hero_node, HERO_COMBAT) : nullptr;
    void *machine = at<void *>(self, 0x0C);
    void *current = machine != nullptr ? at<void *>(machine, 0x10) : nullptr;
    if (combat == nullptr || current == nullptr) {
        return result;
    }
    const auto *style = style_of(combat);
    if (style == nullptr) {
        return result;
    }
    if (g.actor != actor) {
        g = {};
        g.actor = actor;
    }

    update_timers(dt);
    read_input(dt);
    update_sense(combat);

    uint32_t name = 0;
    call_this<void *>(0x006BD4D0, current, &name);
    const bool in_jump = name == to_hash("jump");
    const bool on_ground = name == to_hash("RUN") || name == to_hash("COMBAT");
    if (!in_jump) {
        g.air_used = false;
        if (g.starting && g.since_start > 0.1f) {
            g.starting = false;
            log_line("the change to the jump was not accepted");
        }
        if (g.moving) {
            stop_motion("other state");
        }
        g.clip_left = 0;
    }
#ifdef DODGE_BINDING_AVAILABLE
    const bool on_wall = wall_stick_on_wall();
#else
    const bool on_wall = false;
#endif
    if (g.wanted > 0 && g_cfg.log > 1) {
        log_line("wanted: state %08X, ground %d, jump %d, wall %d, action %d, pause %.2f, starting %d, allowed %d", static_cast<unsigned>(name),
                 on_ground ? 1 : 0, in_jump ? 1 : 0, on_wall ? 1 : 0, result->action, num(g.pause), g.starting ? 1 : 0,
                 may_start(actor, combat) ? 1 : 0);
    }
    if (on_wall || (!on_ground && !in_jump)) {
        g.wanted = 0;  // on a wall the button lets go, that must not become a dodge a moment later
    }
    if (result->action == GOTO || g.wanted <= 0 || !(on_ground || in_jump) || !may_start(actor, combat)) {
        return result;
    }

    g.style = style;
    if (on_ground) {
        prepare_dodge(actor, hero_node, combat, false);
        g.starting = true;
        call_virtual<void>(combat, 0xBC);  // the chosen next attack
        call_this<void>(0x0068A7F0, hero_node, 2, 0);
        at<uint8_t>(hero_node, HERO_AFTER_WALL) = 0;
        result->action = GOTO;
        result->state = to_hash("jump");
        result->message = 0x4B;
        result->param = 0;
        return result;
    }

    // Once in every jump, not while he zips, is thrown to a web or is turned back at the border of the map
    const int type = at<int32_t>(hero_node, HERO_JUMP_TYPE);
    if (g_cfg.air && !g.air_used && !g.moving && at<uint32_t>(current, 0) == JUMP_STATE && at<void *>(current, 0x30) == hero_node &&
        at<uint8_t>(current, 0x84) == 0 && (type <= 8 || (type >= 15 && type <= 18))) {
        g.air_used = true;
        prepare_dodge(actor, hero_node, combat, true);
        start_air_dodge(current, actor, hero_node);
    }
    return result;
}

transition_t *__fastcall check_transition(void *self, void *, transition_t *out, float dt)
{
    return start_dodge(self, g_transition(self, nullptr, out, dt), dt);
}

transition_t *__fastcall check_symbiote_transition(void *self, void *, transition_t *out, float dt)
{
    return start_dodge(self, g_symbiote_transition(self, nullptr, out, dt), dt);
}

// ---------------------------------------------------------------------------------------------
// Hits

void hit_refused(const char *kind)
{
    ++g.refused;
    if (g_cfg.log != 0) {
        log_line("%s refused %.3f s after the start", kind, num(g.since_start));
    }
    if (g.since_start <= g_cfg.perfect_window) {
        dodged_in_time(kind, g.since_start);
    }
}

// Reason, ?, ?, ?, attacker, direction, ?, ?. True: the hit does not count
using hit_t = bool(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, void *, uint32_t, uint32_t);
hit_t g_spidey_hit = nullptr;
hit_t g_venom_hit = nullptr;

bool answer_hit(hit_t original, void *self, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t attacker, void *e, uint32_t f, uint32_t h)
{
    void *actor = at<void *>(self, COMBAT_ACTOR);
    if (g.invulnerable <= 0 || actor != g.actor || actor != hero() || at<uint8_t>(self, COMBAT_REFUSE) != 0) {
        return original(self, nullptr, a, b, c, d, attacker, e, f, h);
    }
    void *from = entity_of(attacker);
    if (in_paired_move(node_of(from, to_hash("combat_inode")))) {
        if (g_cfg.log != 0) {
            log_line("a grab gets through");
        }
        return original(self, nullptr, a, b, c, d, attacker, e, f, h);
    }
    at<uint8_t>(self, COMBAT_REFUSE) = 1;
    const bool result = original(self, nullptr, a, b, c, d, attacker, e, f, h);
    at<uint8_t>(self, COMBAT_REFUSE) = 0;
    hit_refused("blow");
    return result;
}

bool __fastcall spidey_hit(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t attacker, void *e, uint32_t f, uint32_t h)
{
    return answer_hit(g_spidey_hit, self, a, b, c, d, attacker, e, f, h);
}

bool __fastcall venom_hit(void *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t attacker, void *e, uint32_t f, uint32_t h)
{
    return answer_hit(g_venom_hit, self, a, b, c, d, attacker, e, f, h);
}

struct damage_args {
    void *attacker;
    float damage;
    uint32_t type;
};

// 1 = no damage. May change the damage.
extern "C" [[gnu::used]] int __cdecl dodge_filter_damage(void *damage_ifc, damage_args *args)
{
    constexpr float INSTANT_KILL = 1000;  // the game kills with 100000
    void *player = hero();
    void *target = at<void *>(damage_ifc, 4);
    if (player == nullptr || g.actor != player || args->attacker == nullptr || !(args->damage > 0) || args->damage >= INSTANT_KILL) {
        return 0;
    }
    if (target == player) {
        if (g.invulnerable <= 0 || args->attacker == player || in_paired_move(node_of(args->attacker, to_hash("combat_inode")))) {
            return 0;
        }
        hit_refused("shot or explosion");
        return 1;
    }
    if (g.counter > 0 && args->attacker == player && call_virtual<void *>(target, 0x48) != nullptr) {
        // Everybody hit in the same moment
        const float bonus = at<float>(damage_ifc, 0x204) >= g_cfg.boss_health ? 1 + (g_cfg.bonus - 1) * 0.5f : g_cfg.bonus;
        if (g_cfg.log != 0) {
            log_line("counter: damage %.2f -> %.2f", num(args->damage), num(args->damage * bonus));
        }
        args->damage *= bonus;
        if (!g.counter_hit) {
            g.counter_hit = true;
            g.counter_frame = at<uint32_t>(world(), 0x164);
        }
    }
    return 0;
}

// Instead of nine bytes at 0x004FDC2A: mov ecx, [esi + 4]; mov edx, [ecx + 8]; shr edx, 0xE. Bit 0 of edx = no damage
[[gnu::naked]] void damage_check()
{
    asm("pushad\n\t"
        "lea eax, [esp + 0x48]\n\t"  // 0x20 pushad, 4 return address, 0x24 first argument
        "push eax\n\t"
        "push esi\n\t"
        "call _dodge_filter_damage\n\t"
        "add esp, 8\n\t"
        "mov dword ptr [esp + 0x1C], eax\n\t"
        "popad\n\t"
        "mov ecx, dword ptr [esi + 4]\n\t"
        "mov edx, dword ptr [ecx + 8]\n\t"
        "shr edx, 0xE\n\t"
        "or edx, eax\n\t"
        "ret");
}

// ---------------------------------------------------------------------------------------------
// Speed of the flip

using anim_advance_t = void(__fastcall *)(void *, void *, float, bool, bool);
anim_advance_t g_anim_advance = nullptr;

void __fastcall anim_advance(void *self, void *, float dt, bool a3, bool a4)
{
    if (g.clip_left > 0 && g.actor != nullptr && at<void *>(self, 0x04) == g.actor) {
        dt *= g.clip_speed;
        g.clip_left -= dt;
    }
    g_anim_advance(self, nullptr, dt, a3, a4);
}

// ---------------------------------------------------------------------------------------------
// Picture: spider sense and the flash of a dodge at the right moment

struct camera_t {
    bool valid = false;
    float clip[16]{};
};
camera_t g_camera;
uint32_t g_world_end = 0;
uint32_t g_original_picture = 0;

// End of the world scene, its camera is still the current one
void __cdecl world_end()
{
    if (const auto scene = *reinterpret_cast<const uint32_t *>(0x00971F00); scene != 0) {
        std::memcpy(g_camera.clip, reinterpret_cast<const void *>(scene + 0x18C), sizeof(g_camera.clip));
        g_camera.valid = true;
    }
    reinterpret_cast<void(__cdecl *)()>(g_world_end)();
}

// White wavy line with an ink edge, painted here once
IDirect3DTexture9 *wave_texture(IDirect3DDevice9 *dev)
{
    constexpr int W = 64;
    constexpr int H = 256;
    static IDirect3DTexture9 *s_texture = nullptr;
    static bool s_tried = false;
    if (s_tried) {
        return s_texture;
    }
    s_tried = true;
    if (FAILED(IDirect3DDevice9_CreateTexture(dev, W, H, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &s_texture, nullptr))) {
        s_texture = nullptr;
        return nullptr;
    }
    D3DLOCKED_RECT locked{};
    if (FAILED(IDirect3DTexture9_LockRect(s_texture, 0, &locked, nullptr, 0))) {
        IDirect3DTexture9_Release(s_texture);
        s_texture = nullptr;
        return nullptr;
    }

    struct point {
        float x, y;
    };
    constexpr int POINTS = 97;
    point line[POINTS];
    for (int i = 0; i < POINTS; ++i) {
        const float t = static_cast<float>(i) / (POINTS - 1);
        line[i] = {W * 0.5f + std::sin(t * PI * 5) * 13 * (0.55f + 0.45f * t), 14 + t * (H - 28)};
    }
    for (int y = 0; y < H; ++y) {
        auto *row = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(locked.pBits) + y * locked.Pitch);
        for (int x = 0; x < W; ++x) {
            float nearest = 1e9f;
            float along = 0;
            for (int i = 0; i + 1 < POINTS; ++i) {
                const float dx = line[i + 1].x - line[i].x;
                const float dy = line[i + 1].y - line[i].y;
                const float px = static_cast<float>(x) + 0.5f - line[i].x;
                const float py = static_cast<float>(y) + 0.5f - line[i].y;
                const float s = std::clamp((px * dx + py * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
                const float d = std::hypot(px - s * dx, py - s * dy);
                if (d < nearest) {
                    nearest = d;
                    along = (static_cast<float>(i) + s) / (POINTS - 1);
                }
            }
            // Thin at both ends, as drawn with a brush
            const float half = 1.5f + 4.5f * std::sin(PI * std::clamp(along * 0.9f + 0.05f, 0.0f, 1.0f));
            const float white = std::clamp(half - nearest + 0.5f, 0.0f, 1.0f);
            const float cover = std::clamp(half + 3.5f - nearest + 0.5f, 0.0f, 1.0f);
            const auto gray = static_cast<uint32_t>(12 + 243 * white);
            row[x] = static_cast<uint32_t>(cover * 255) << 24 | gray << 16 | gray << 8 | gray;
        }
    }
    IDirect3DTexture9_UnlockRect(s_texture, 0);
    return s_texture;
}

// Lines around the upper half of the head
void draw_waves(ui::canvas &c, IDirect3DTexture9 *texture, ui::vec2 middle, float inner, float outer, int count, float spread, uint32_t color,
                float wobble)
{
    const ui::vec2 uv[4] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    for (int i = 0; i < count; ++i) {
        const float angle = (static_cast<float>(i) / static_cast<float>(count - 1) - 0.5f) * spread;
        const float size = outer * (i % 2 == 0 ? 1.0f : 0.8f) * (1 + 0.06f * std::sin(wobble + static_cast<float>(i) * 2.1f));
        const ui::vec2 out{std::sin(angle), -std::cos(angle)};
        const ui::vec2 side{-out.y, out.x};
        const float half = (size - inner) * 0.16f * (i % 2 == 0 ? 1.0f : -1.0f);
        const auto place = [&](float along, float across) {
            return ui::vec2{middle.x + out.x * along + side.x * across, middle.y + out.y * along + side.y * across};
        };
        const ui::vec2 corners[4] = {place(size, -half), place(size, half), place(inner, -half), place(inner, half)};
        c.image(texture, corners, uv, color);
    }
}

void draw(IDirect3DDevice9 *dev)
{
    constexpr double FLASH = 0.45;
    void *player = hero();
    const float flash = static_cast<float>((now_seconds() - g_flash) / FLASH);
    const bool stale = now_seconds() - g.last_call > 0.25;  // menu or cutscene
    if (player == nullptr || player != g.actor || !g_camera.valid || stale || (g.sense <= 0 && flash >= 1) || !ui::ready(dev)) {
        return;
    }
    auto *texture = wave_texture(dev);
    if (texture == nullptr) {
        return;
    }

    const auto body = position_of(player);
    const float p[3]{body.x, body.y + (g.moving ? 0.0f : g_cfg.head_height), body.z};
    const auto &m = g_camera.clip;
    float q[4];
    for (int i = 0; i < 4; ++i) {
        q[i] = p[0] * m[i] + p[1] * m[4 + i] + p[2] * m[8 + i] + m[12 + i];
    }
    if (!(q[3] > 0.5f)) {
        return;
    }

    static ui::canvas canvas;
    canvas.begin();
    const ui::vec2 middle{(q[0] / q[3] * 0.5f + 0.5f) * canvas.width, (0.5f - q[1] / q[3] * 0.5f) * canvas.height};
    const float metre = std::sqrt(m[1] * m[1] + m[5] * m[5] + m[9] * m[9]) / q[3] * canvas.height * 0.5f;
    const float unit = std::clamp(metre, 40 * canvas.u, 400 * canvas.u);
    if (flash < 1) {
        // Ring and rays that run outwards
        const float grow = 1 - (1 - flash) * (1 - flash);
        const float radius = unit * (0.5f + 1.1f * grow);
        canvas.alpha = 1 - flash;
        canvas.disc(middle, radius, ui::CYAN, radius * (0.86f + 0.12f * grow));
        draw_waves(canvas, texture, middle, unit * (0.55f + 0.5f * grow), unit * (1.0f + 0.9f * grow), 13, 2 * PI * 12 / 13, ui::YELLOW, 0);
    } else {
        const float time = static_cast<float>(GetTickCount() % 100000) * 0.001f;
        canvas.alpha = std::min(g.sense / 0.08f, 1.0f);
        draw_waves(canvas, texture, middle, unit * 0.24f, unit * 0.56f, 7, 200.0f / 180 * PI, ui::PAPER, time * 30);
    }

    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }
    IDirect3DSurface9 *old_target = nullptr;
    IDirect3DSurface9 *old_depth = nullptr;
    IDirect3DDevice9_GetRenderTarget(dev, 0, &old_target);
    IDirect3DDevice9_GetDepthStencilSurface(dev, &old_depth);
    D3DVIEWPORT9 view{};
    IDirect3DDevice9_GetViewport(dev, &view);
    IDirect3DDevice9_SetDepthStencilSurface(dev, nullptr);
    IDirect3DDevice9_SetRenderTarget(dev, 0, back);
    canvas.render(dev);
    IDirect3DDevice9_SetRenderTarget(dev, 0, old_target);
    IDirect3DDevice9_SetDepthStencilSurface(dev, old_depth);
    IDirect3DDevice9_SetViewport(dev, &view);
    for (auto *surface : {old_target, old_depth, back}) {
        if (surface != nullptr) {
            IDirect3DSurface9_Release(surface);
        }
    }
}

// Between BeginScene and EndScene, the picture is complete. Also runs in menus, so slow motion always ends.
void __cdecl finish_picture()
{
    reinterpret_cast<void(__cdecl *)()>(g_original_picture)();
    update_slow();
    if (auto *dev = ui::device(); dev != nullptr && !photo_is_active()) {
        draw(dev);
    }
}

// ---------------------------------------------------------------------------------------------

// Keeps what is there, it may already be the version of another group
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
    int32_t distance = 0;
    std::memcpy(&distance, reinterpret_cast<const void *>(address + 1), 4);
    return address + 5 + static_cast<uint32_t>(distance);
}

struct code_t {
    uint32_t address;
    uint8_t bytes[6];
};

// Beginnings of the functions that are called. 0xE9: replaced by the version of this project
bool known_code()
{
    static constexpr code_t CODE[]{
        {0x0068A7F0, {0x8A, 0x44, 0x24, 0x08, 0x84, 0xC0}}, {0x0068B0B0, {0x8B, 0x49, 0x1C, 0xE9, 0x08, 0xF1}},
        {0x006BD4D0, {0x8B, 0x49, 0x08, 0x56, 0x8B, 0x74}}, {0x00689D20, {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00}},
        {0x005BD050, {0x83, 0xEC, 0x18, 0x8B, 0x44, 0x24}}, {0x004E1100, {0x83, 0xEC, 0x08, 0x57, 0x8B, 0x7C}},
        {0x006A3390, {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00}}, {0x00601660, {0x8B, 0x09, 0x85, 0xC9, 0x74, 0x20}},
        {0x004677F0, {0x83, 0xEC, 0x10, 0x53, 0x56, 0x8B}}, {0x00478D80, {0x6A, 0xFF, 0x68, 0xE6, 0xC1, 0x82}},
        {0x00473E70, {0x6A, 0xFF, 0x64, 0xA1, 0x00, 0x00}},
    };
    for (const auto &code : CODE) {
        if (*reinterpret_cast<const uint8_t *>(code.address) != 0xE9 && !modern_ini::bytes_match(code.address, code.bytes, sizeof(code.bytes))) {
            log_line("unknown code at %08X, nothing changed", static_cast<unsigned>(code.address));
            return false;
        }
    }
    return true;
}

}  // namespace

bool dodge_is_active()
{
    return g.moving || g.starting;
}

unsigned dodge_in_time_count()
{
    return g_in_time;
}

bool dodge_counter_hit()
{
    void *w = world();
    return w != nullptr && g.counter_hit && g.actor == hero() && g.counter_frame == at<uint32_t>(w, 0x164);
}

float dodge_world_speed()
{
    return g_slow.on && g_slow.world == world() ? g_slow.written : 1.0f;
}

void dodge_patch()
{
    if (modern_ini::get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }
    load_config();

    static constexpr uint8_t INITIATE[]{0x8B, 0xCE, 0xE8};                   // mov ecx, esi; call
    static constexpr uint8_t CHECK[]{0x8B, 0x4E, 0x04, 0x8B, 0x51, 0x08, 0xC1, 0xEA, 0x0E, 0xF6, 0xC2, 0x01};
    if (!known_code() || !modern_ini::bytes_match(0x00469A0D, INITIATE, sizeof(INITIATE)) ||
        !modern_ini::bytes_match(0x004FDC2A, CHECK, sizeof(CHECK))) {
        log_line("unknown USM.exe, nothing changed");
        return;
    }

    g_initiate = call_target(0x00469A0F);
    wrap_slot(0x00877560, &check_transition, g_transition);
    wrap_slot(0x0087759C, &check_symbiote_transition, g_symbiote_transition);
    wrap_slot(0x00877178, &jump_advance, g_jump_advance);
    wrap_slot(0x0087D828, &spidey_hit, g_spidey_hit);
    wrap_slot(0x0087BE28, &venom_hit, g_venom_hit);
    wrap_slot(0x00881000, &anim_advance, g_anim_advance);
    REDIRECT(0x00469A0F, initiate);
    std::memset(reinterpret_cast<void *>(0x004FDC2A), 0x90, 9);
    REDIRECT(0x004FDC2A, damage_check);

    // Only the picture needs these two
    if (*reinterpret_cast<const uint8_t *>(0x0054E56D) == 0xE8 && *reinterpret_cast<const uint8_t *>(0x0076E999) == 0xE8) {
        g_world_end = call_target(0x0054E56D);
        g_original_picture = call_target(0x0076E999);
        ui::prepare();
        REDIRECT(0x0054E56D, world_end);
        REDIRECT(0x0076E999, finish_picture);
    } else {
        g_cfg.slow_seconds = 0;  // nothing would end it
        log_line("no picture for the spider sense and no slow motion, unknown USM.exe");
    }
    log_line("ready: button %s, key 0x%02X", g_cfg.button.c_str(), static_cast<unsigned>(g_cfg.key));
}
