// Attack set and rampage of the playable Carnage.
//
// The fight of the player is data: core_ai_resource (+0x10) holds a combo_system with a list of
// combo_system_move. The name of a move is the animation category it plays, next to it are damage, reach
// and the reaction of the victim. Carnage is driven by Venom's player code and data, so his attack set is
// written over Venom's moves while he is active and taken back when he is not. No move is added and
// nothing is reallocated.
//
// Three virtual functions of the original classes are wrapped, nothing else is patched:
//   combat_inode::frame_advance (slot 0x1C)     tick, runs once per frame for the hero
//   combat_inode slot 0x74                      damage_interface::apply_damage (0x004FDBD0) reports every
//                                               hit here: positive = dealt, negative = taken
//   character_anim_controller::frame_advance    speed of the attack animations
// They work with the original functions as well as with the groups 0-30.

#include "carnage_moves.h"

#include "key_names.h"

#include "stats.h"

// The hero switch, once it is part of the sources
#if __has_include("carnage.h")
#include "carnage.h"
#include "carnage_pack.h"
#define CARNAGE_SWITCH_AVAILABLE
#endif

// The new HUD draws the bar
#if __has_include("hud.h")
#include "hud.h"
#define CARNAGE_HUD_AVAILABLE
#endif

#include "controller.h"
#include "controller_ini.h"
#include "pad_names.h"
#include "language.h"
#include "string_hash.h"
#include "settings_reload.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr const char *SECTION = "Carnage";

struct config_t {
    bool moves;
    bool new_animations;
    float damage;
    float reach;
    float speed;
    float damage_taken;
    bool rampage;
    float rampage_seconds;
    float rampage_fill;
    float rampage_damage;
    float rampage_reach;
    float rampage_speed;
    float rampage_damage_taken;
    float rampage_heal;
    float rampage_hit_seconds;
    bool rampage_tint;
    bool rampage_auto;
    bool burst;
    float burst_damage;
    float burst_reach;
    float drain_heal;
    float drain_rampage;
    float drain_seconds;
    std::string rampage_pad;
    int rampage_key;
    bool test_with_venom;
    bool log;
};

config_t g_config{};

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Carnage] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

int key_from_text(const std::string &text)
{
    if (text.size() == 1) {
        const int c = std::toupper(static_cast<unsigned char>(text[0]));
        return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : 0;
    }

    // Virtual key code, "0x54" or "84"; "none" yields 0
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

    auto &c = g_config;
    c.moves = flag("Moves", 1);
    c.new_animations = flag("NewAnimations", 1);
    c.damage = read("Damage", 1.0f, 0.1f, 10.0f);
    c.reach = read("Reach", 1.0f, 0.5f, 3.0f);
    c.speed = read("AttackSpeed", 1.2f, 0.5f, 2.0f);
    c.damage_taken = read("DamageTaken", 1.3f, 0.1f, 5.0f);
    c.rampage = flag("Rampage", 1);
    c.rampage_seconds = read("RampageSeconds", 12.0f, 1.0f, 120.0f);
    c.rampage_fill = read("RampageFill", 140.0f, 1.0f, 10000.0f);
    c.rampage_damage = read("RampageDamage", 1.75f, 1.0f, 10.0f);
    c.rampage_reach = read("RampageReach", 1.3f, 1.0f, 3.0f);
    c.rampage_speed = read("RampageSpeed", 1.45f, 0.5f, 2.0f);
    c.rampage_damage_taken = read("RampageDamageTaken", 0.6f, 0.0f, 5.0f);
    c.rampage_heal = read("RampageHeal", 0.15f, 0.0f, 1.0f);
    c.rampage_hit_seconds = read("RampageHitSeconds", 0.25f, 0.0f, 2.0f);
    c.rampage_tint = flag("RampageTint", 1);
    c.rampage_auto = flag("RampageAuto", 0);
    c.burst = flag("RampageBurst", 1);
    c.burst_damage = read("RampageBurstDamage", 25.0f, 0.0f, 500.0f);
    c.burst_reach = read("RampageBurstReach", 8.0f, 1.0f, 30.0f);
    c.drain_heal = read("DrainHeal", 0.5f, 0.0f, 1.0f);
    c.drain_rampage = read("DrainRampage", 0.35f, 0.0f, 1.0f);
    c.drain_seconds = read("DrainRampageSeconds", 3.0f, 0.0f, 60.0f);
    c.rampage_key = key_from_text(modern_ini::get_string(SECTION, "RampageKey", "R"));
    c.test_with_venom = flag("TestWithVenom", 0);
    c.log = flag("Log", 0);

    c.rampage_pad = modern_ini::get_string(SECTION, "RampageButtons", "auto");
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

void *hero()
{
    void *world = *reinterpret_cast<void **>(0x0095C770);
    return world != nullptr ? at<void *>(world, 0x230) : nullptr;
}

void *damage_interface_of(void *actor)
{
    return call_virtual<bool>(actor, 0x114) ? call_virtual<void *>(actor, 0x118) : nullptr;
}

// Offsets inside a combo_system_move
enum move_offset {
    MOVE_NAME = 0x08,
    MOVE_HIT = 0x0C,
    MOVE_DAMAGE = 0x24,
    MOVE_TYPE = 0x28,
    MOVE_PAIRED = 0x6C,  // plays together with an animation of the victim
    MOVE_REACH = 0x7C,
    MOVE_MAX_DISTANCE = 0xA4,
    MOVE_LINK_COUNT = 0xB4,
    MOVE_LINKS = 0xB8,
};

constexpr int TYPE_GRAB = 12;
constexpr int TYPE_JUMP = 14;
constexpr uint32_t LINK_NAME = 0x04;

struct move_table {
    void **moves = nullptr;
    uint32_t count = 0;
};

move_table table_of(void *inode)
{
    void *core = at<void *>(inode, 0x08);
    void *resource = core != nullptr ? at<void *>(core, 0x6C) : nullptr;
    void *combos = resource != nullptr ? at<void *>(resource, 0x10) : nullptr;
    if (combos == nullptr) {
        return {};
    }

    move_table result{at<void **>(combos, 0x08), at<uint32_t>(combos, 0x04)};
    return result.moves != nullptr && result.count <= 128 ? result : move_table{};
}

// ---------------------------------------------------------------------------------------------
// The attack set

struct attack {
    uint32_t name;
    uint32_t new_name;  // other animation category, 0 = keep
    uint32_t hit;       // other reaction of the victim, 0 = keep
    float damage;       // 0 = keep
    float reach;        // metres, 0 = keep
    float max_distance; // of the target, metres, 0 = keep
};

// The categories exist in Venom's animation tables, the new ones belong to the boss fights (VenAITenta_2,
// VenAIWhirlwind) and have the same layout as those they replace. The reactions Blast_Up and
// Knock_Down_Blow exist in all characters that know the reactions they replace.
constexpr attack ATTACKS[]{
    // Blade arms: quick, weak single hits, the third one tosses the enemy up
    {to_hash("Claw_Step_1"), 0, 0, 7.0f, 3.0f, 0.0f},
    {to_hash("Claw_1"), 0, 0, 7.0f, 3.0f, 0.0f},
    {to_hash("Claw_2"), 0, 0, 7.0f, 3.0f, 0.0f},
    {to_hash("Claw_3"), 0, to_hash("Blast_Up"), 13.0f, 3.5f, 0.0f},
    // Tentacles: long reach, second hit is the spike, the last one the whirl
    {to_hash("Tentacle_Step_1"), 0, 0, 5.0f, 5.0f, 0.0f},
    {to_hash("Tentacle_1"), 0, 0, 5.0f, 5.0f, 0.0f},
    {to_hash("Tentacle_2"), to_hash("Tentacle_2_AI"), 0, 9.0f, 6.0f, 0.0f},
    {to_hash("Tentacle_3"), 0, 0, 5.0f, 5.0f, 0.0f},
    {to_hash("Tentacle_4"), 0, 0, 5.0f, 5.0f, 0.0f},
    {to_hash("Tentacle_5"), to_hash("Tentacle_5_AI"), to_hash("Knock_Down_Blow"), 16.0f, 6.0f, 0.0f},
    // From the air and from walls
    {to_hash("Jump_Punch"), 0, 0, 14.0f, 4.0f, 0.0f},
    {to_hash("Jump_Tentacle"), 0, 0, 10.0f, 6.0f, 0.0f},
    {to_hash("Crawl_2_Flying_Claw"), 0, 0, 14.0f, 4.0f, 0.0f},
    {to_hash("Crawl_2_Flying_Tent"), 0, 0, 10.0f, 6.0f, 0.0f},
    // Pull
    {to_hash("Grab2"), 0, 0, 0.0f, 8.0f, 28.0f},
};

const attack *find_attack(uint32_t name)
{
    const auto it = std::find_if(std::begin(ATTACKS), std::end(ATTACKS), [name](const attack &a) { return a.name == name; });
    return it != std::end(ATTACKS) ? it : nullptr;
}

uint32_t renamed(uint32_t name)
{
    const auto *entry = g_config.new_animations ? find_attack(name) : nullptr;
    return entry != nullptr && entry->new_name != 0 ? entry->new_name : name;
}

// Played by the big wave at the start of the rampage. The attack set has another category in its place, so that this one
// is free; the pack contains the wave there (carnage_pack.cpp).
constexpr uint32_t BURST_NAME = to_hash("Tentacle_5");

struct saved_move {
    void *move;
    uint32_t name;
    uint32_t hit;
    float damage;
    float reach;
    float max_distance;
    std::vector<uint32_t> links;
};

void **g_table = nullptr;
std::vector<saved_move> g_saved;

// The pack may have been unloaded and another one loaded to the same place
bool is_saved_table(const move_table &table)
{
    if (table.moves != g_table || table.count != g_saved.size()) {
        return false;
    }

    for (uint32_t i = 0; i < table.count; ++i) {
        const auto &saved = g_saved[i];
        if (table.moves[i] != saved.move) {
            return false;
        }

        const auto name = at<uint32_t>(saved.move, MOVE_NAME);
        if ((name != saved.name && name != renamed(saved.name)) ||
            at<uint32_t>(saved.move, MOVE_LINK_COUNT) != saved.links.size()) {
            return false;
        }
    }

    return true;
}

bool save_table(const move_table &table)
{
    g_table = nullptr;
    g_saved.clear();
    for (uint32_t i = 0; i < table.count; ++i) {
        void *move = table.moves[i];
        const uint32_t links = move != nullptr ? at<uint32_t>(move, MOVE_LINK_COUNT) : 0;
        if (move == nullptr || links > 64) {
            g_saved.clear();
            return false;
        }

        saved_move saved{move,
                         at<uint32_t>(move, MOVE_NAME),
                         at<uint32_t>(move, MOVE_HIT),
                         at<float>(move, MOVE_DAMAGE),
                         at<float>(move, MOVE_REACH),
                         at<float>(move, MOVE_MAX_DISTANCE),
                         {}};
        for (uint32_t k = 0; k < links; ++k) {
            saved.links.push_back(at<uint32_t>(at<void **>(move, MOVE_LINKS)[k], LINK_NAME));
        }
        g_saved.push_back(std::move(saved));
    }

    g_table = table.moves;
    return !g_saved.empty();
}

// Always computed from the saved values, so calling it every frame is fine
void write_attacks(bool rampage, bool burst)
{
    const float damage = g_config.damage * (rampage ? g_config.rampage_damage : 1.0f);
    const float reach = g_config.reach * (rampage ? g_config.rampage_reach : 1.0f);

    for (const auto &saved : g_saved) {
        for (size_t k = 0; k < saved.links.size(); ++k) {
            at<uint32_t>(at<void **>(saved.move, MOVE_LINKS)[k], LINK_NAME) = renamed(saved.links[k]);
        }

        const attack *entry = find_attack(saved.name);
        if (entry == nullptr) {
            at<float>(saved.move, MOVE_DAMAGE) = saved.damage * damage;
            continue;
        }

        at<uint32_t>(saved.move, MOVE_NAME) = renamed(saved.name);
        at<uint32_t>(saved.move, MOVE_HIT) = entry->hit != 0 ? entry->hit : saved.hit;
        at<float>(saved.move, MOVE_DAMAGE) = (entry->damage > 0.0f ? entry->damage : saved.damage) * damage;
        at<float>(saved.move, MOVE_REACH) = (entry->reach > 0.0f ? entry->reach : saved.reach) * reach;
        if (entry->max_distance > 0.0f) {
            at<float>(saved.move, MOVE_MAX_DISTANCE) = entry->max_distance;
        }

        if (burst && saved.name == BURST_NAME) {
            at<uint32_t>(saved.move, MOVE_NAME) = BURST_NAME;
        }
    }
}

void restore_attacks()
{
    for (const auto &saved : g_saved) {
        at<uint32_t>(saved.move, MOVE_NAME) = saved.name;
        at<uint32_t>(saved.move, MOVE_HIT) = saved.hit;
        at<float>(saved.move, MOVE_DAMAGE) = saved.damage;
        at<float>(saved.move, MOVE_REACH) = saved.reach;
        at<float>(saved.move, MOVE_MAX_DISTANCE) = saved.max_distance;
        for (size_t k = 0; k < saved.links.size(); ++k) {
            at<uint32_t>(at<void **>(saved.move, MOVE_LINKS)[k], LINK_NAME) = saved.links[k];
        }
    }

    g_table = nullptr;
    g_saved.clear();
}

void update_attacks(const move_table &table, bool active, bool rampage, bool burst)
{
    if (table.moves == nullptr) {
        return;
    }

    if (!active) {
        // Another table: the saved one may be gone, never touch it
        if (table.moves == g_table && is_saved_table(table)) {
            restore_attacks();
            log_line("attacks reset");
        }
        return;
    }

    if (!is_saved_table(table)) {
        if (!save_table(table)) {
            return;
        }

        int known = 0;
        for (const auto &saved : g_saved) {
            known += find_attack(saved.name) != nullptr ? 1 : 0;
        }
        log_line("attacks set: %d of %u entries", known, static_cast<unsigned>(g_saved.size()));
    }

    write_attacks(rampage, burst);
}

// ---------------------------------------------------------------------------------------------
// State of the hero

enum class burst_t { none, waiting, requested, running };

bool g_hero_is_venom = false;  // class of the player code, for TestWithVenom

struct state_t {
    void *actor = nullptr;     // hero the values below belong to
    float level = 0.0f;        // 0..1
    bool rampage = false;
    bool button = false;       // pressed in the last frame
    bool ready_logged = false;
    float time = 0.0f;         // for the pulse
    float anim_speed = 1.0f;   // of this frame
    void *damage_ifc = nullptr;
    float taken_original = 1.0f;
    float taken_written = -1.0f;
    bool tinted = false;
    uint32_t color_original = 0xFFFFFFFF;

    burst_t burst = burst_t::none;
    float burst_time = 0.0f;   // in the current step
    bool burst_hit = false;    // the wave has hit

    bool feeding = false;      // holds a victim
    float feed_rest = 0.0f;    // seconds in which rising health still belongs to it
    float feed_done = 0.0f;    // 0..1, share of the reward already given for this victim
    float feed_healed = 0.0f;  // for the log
    float health = 0.0f;       // of the last frame
};

state_t g_state;

// "l1+r1": all of them at once. auto and l1+r1 (the former default): these two while both have nothing else to do in the game (own layouts without a
// dodge), otherwise down on the d-pad, which the game does not use (classic: R1 dodges, modern).
std::vector<std::string> rampage_pad()
{
    std::string text = g_config.rampage_pad;
    if (text == "auto" || text == "l1+r1") {
        bool used = false;
        for (const char *action : {"Jump", "StickToWalls", "Punch", "Kick", "WebShoot", "WebSwing", "Dodge"}) {
            const auto &sources = gamepad_table().of[pad_bindings::find_action(action)];
            used = used || (pad_bindings::mask_of(sources) & (PAD_L1 | PAD_R1)) != 0;
        }
        text = used ? "dpad_down" : "l1+r1";
    }

    std::vector<std::string> result;
    std::string part;
    for (const char ch : text + "+") {
        if (ch == '+') {
            if (!part.empty() && part != "none") {
                result.push_back(part);
            }
            part.clear();
        } else if (ch != ' ') {
            part += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
    }
    return result;
}

bool rampage_button()
{
    if (g_config.rampage_key != 0 && (GetAsyncKeyState(g_config.rampage_key) & 0x8000) != 0) {
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        if (process == GetCurrentProcessId()) {
            return true;
        }
    }

    const auto pad = rampage_pad();
    return !pad.empty() && std::all_of(pad.begin(), pad.end(), [](const std::string &name) {
               return gamepad_button_down(name.c_str());
           });
}

// Factor on incoming damage, 1 in the original. Scripts may set it, their value is kept as base.
void set_damage_taken(void *damage_ifc, float factor)
{
    if (damage_ifc == nullptr) {
        return;
    }

    auto &value = at<float>(damage_ifc, 0x1D4);
    if (damage_ifc != g_state.damage_ifc || std::fabs(value - g_state.taken_written) > 0.0001f) {
        g_state.damage_ifc = damage_ifc;
        g_state.taken_original = value;
    }

    value = g_state.taken_original * factor;
    g_state.taken_written = value;
}

void set_tint(void *actor, bool on)
{
    if (on) {
        if (!g_state.tinted) {
            call_virtual<uint32_t *>(actor, 0x1C4, &g_state.color_original);
            g_state.tinted = true;
        }

        // Pulsing between bright red and the normal look
        const float pulse = 0.5f + 0.5f * std::sin(g_state.time * 7.0f);
        const auto other = static_cast<uint32_t>(90.0f + 90.0f * pulse);
        const uint32_t alpha = g_state.color_original & 0xFF000000;

        // Bytes of color32: blue, green, red, alpha
        call_virtual<void>(actor, 0x1C0, alpha | 0x00FF0000u | (other << 8) | other);
    } else if (g_state.tinted) {
        call_virtual<void>(actor, 0x1C0, g_state.color_original);
        g_state.tinted = false;
    }
}

void end_rampage(void *actor)
{
    g_state.rampage = false;
    g_state.level = 0.0f;
    set_tint(actor, false);
}

void update_rampage(void *actor, float dt)
{
    const bool button = rampage_button();
    const bool pressed = button && !g_state.button;
    g_state.button = button;
    g_state.time += dt;

    if (!g_config.rampage) {
        return;
    }

    if (g_state.rampage) {
        g_state.level -= dt / g_config.rampage_seconds;
        if (g_state.level <= 0.0f) {
            end_rampage(actor);
            if (g_config.log) {
                log_line("rampage over");
            }
        }
    } else if (g_state.level >= 1.0f) {
        if (g_config.log && !g_state.ready_logged) {
            log_line("rampage ready");
        }
        g_state.ready_logged = true;

        if (pressed || g_config.rampage_auto) {
            g_state.rampage = true;
            g_state.ready_logged = false;
            g_state.time = 0.0f;
            if (g_config.burst && g_config.moves) {
                g_state.burst = burst_t::waiting;
                g_state.burst_time = 0.0f;
            }
            if (g_config.log) {
                log_line("rampage begins");
            }
        }
    }

    if (g_state.rampage && g_config.rampage_tint) {
        set_tint(actor, true);
    }
}

// ---------------------------------------------------------------------------------------------
// The wave at the start of the rampage: an attack move requested like by the attack button, plus a hit on everything
// around that uses the same way as the blow at the end of Venom's feeding.

// The matrix of an entity: rows x, y, z, position
const float *position_of(void *entity)
{
    if ((at<uint32_t>(entity, 0x8) & 0x10000000) != 0) {
        using update_t = void(__fastcall *)(void *, void *, int);
        reinterpret_cast<update_t>(0x004DB590)(entity, nullptr, 1);
    }
    return at<const float *>(entity, 0x14) + 12;
}

void *info_node(void *core, uint32_t name)
{
    using find_t = void *(__fastcall *)(void *, void *, uint32_t, int);
    return reinterpret_cast<find_t>(0x006A3390)(core, nullptr, name, 0);
}

// struck: fighters that have less health than here have been hit by the same blow already
struct blow {
    float reach;
    float damage;
    float below;  // metres
    float above;
    const std::vector<std::pair<void *, float>> *struck;
};

bool g_quiet = false;  // blows that give no rage

std::vector<void *> actors_around(void *actor, float reach)
{
    // Actors with damage within a circle, as for explosions. The result is a list of the game that the next search
    // overwrites, hence the copy.
    using search_t = int(__cdecl *)(uint32_t, void *, float, int);
    const int found = reinterpret_cast<search_t>(0x00509A10)(0x804, actor, reach, 1);
    std::vector<void *> targets;
    if (void *list = *reinterpret_cast<void **>(0x0095A6E0); found > 0 && list != nullptr) {
        void *end = at<void *>(list, 4);
        for (void *node = at<void *>(end, 0); node != end && targets.size() < 64; node = at<void *>(node, 0)) {
            targets.push_back(at<void *>(node, 8));
        }
    }
    return targets;
}

// As 0x00444DA0 (blow of damage_inode), but with an attacker: only then the game reports the hit to him, and weight, vibration, rage and statistics
// know of it. type 2 = the direction is given, reaction = category the victim plays.
void strike(void *attacker, void *target, void *damage_ifc, void *damage_node, float damage, float x, float z, const uint32_t &reaction)
{
    if ((at<uint32_t>(target, 0x8) & 0x4000) != 0) {
        return;
    }
    using damage_t = int(__fastcall *)(void *, void *, void *, float, uint32_t, const void *, const float *, uint32_t, const uint32_t *, const float *,
                                       const float *, uint32_t, const void *, uint32_t, uint32_t);
    const float direction[3]{x, 0.0f, z};
    const float none[3]{};
    const auto *no_name = reinterpret_cast<const void *>(0x00958080);
    reinterpret_cast<damage_t>(0x004FDBD0)(damage_ifc, nullptr, attacker, damage, 2, no_name, direction, 0, &reaction, none, none, 0, no_name, 0x11, 0);
    if (void *world = *reinterpret_cast<void **>(0x0095C770); world != nullptr) {
        at<uint32_t>(damage_node, 0x1C) = at<uint32_t>(world, 0x164);
        at<uint32_t>(damage_node, 0x20) = at<uint32_t>(world, 0x160);
    }
}

int hit_around(void *actor, const blow &b)
{
    const auto targets = actors_around(actor, b.reach);
    const float *position = position_of(actor);
    const float from[3]{position[0], position[1], position[2]};
    int hits = 0;
    for (void *target : targets) {
        // Fighters only: passers-by have no combat_inode
        void *damage_ifc = target != nullptr && target != actor ? damage_interface_of(target) : nullptr;
        if (g_config.log) {
            log_line("spike wave target 0x%08X: %s, health %.1f, player or fighter %d", reinterpret_cast<unsigned>(target),
                     target == actor ? "himself" : "other",
                     damage_ifc != nullptr ? static_cast<double>(at<float>(damage_ifc, 0x1FC)) : -1.0,
                     target != nullptr ? call_virtual<bool>(target, 0x4C) : 0);
        }
        if (damage_ifc == nullptr || !(at<float>(damage_ifc, 0x1FC) > 0.0f) || call_virtual<bool>(target, 0x4C)) {
            continue;
        }
        void *core = call_virtual<void *>(target, 0x48);
        if (core == nullptr || info_node(core, to_hash("combat_inode")) == nullptr) {
            continue;
        }
        void *damage_node = info_node(core, to_hash("damage_inode"));
        if (damage_node == nullptr) {
            continue;
        }

        const float *to = position_of(target);
        if (to[1] < from[1] - b.below || to[1] > from[1] + b.above) {
            continue;
        }
        if (b.struck != nullptr && std::any_of(b.struck->begin(), b.struck->end(), [&](const auto &s) {
                return s.first == target && at<float>(damage_ifc, 0x1FC) < s.second - 0.01f;
            })) {
            continue;
        }
        const float x = to[0] - from[0];
        const float z = to[2] - from[2];
        const float length = std::sqrt(x * x + z * z);
        const float factor = length > 0.01f ? 1.0f / length : 0.0f;

        static constexpr uint32_t REACTION = to_hash("Knock_Down_Blow");
        strike(actor, target, damage_ifc, damage_node, std::floor(b.damage), x * factor, z * factor, REACTION);
        ++hits;
    }
    if (g_config.log) {
        log_line("spike wave: %d of %u hit", hits, static_cast<unsigned>(targets.size()));
    }
    return hits;
}

// The impact is heard and felt also when only the wave has hit
void wave_impact(int hits)
{
    if (hits > 0) {
        uint32_t id = 0;
        reinterpret_cast<void(__cdecl *)(uint32_t *, uint32_t, float, float)>(0x0060B960)(&id, to_hash("IMP_Punch_Heavy_1"), 1.0f, 0.9f);
        gamepad_pulse(0.8f, 0.6f, 0.13);
    }
}

void burst_wave(void *actor)
{
    g_quiet = true;  // the start of the rampage does not feed itself
    const int hits = hit_around(actor, {g_config.burst_reach, g_config.burst_damage * g_config.damage, 1000.0f, 1000.0f, nullptr});
    g_quiet = false;
    wave_impact(hits);
}

// In the air four tentacles shoot out to all sides, the game only looks at the one point below him. When they are out,
// whoever stands within their reach and was not hit by the game is thrown down as well, once per attack.
struct air_wave {
    int32_t index = -1;
    float time = 0.0f;
    bool done = true;
    std::vector<std::pair<void *, float>> health;
} g_air;

void update_air_wave(void *inode, void *actor, const move_table &table, float dt)
{
    constexpr float SPREAD = 0.23f;  // seconds of the animation
    const auto index = at<int32_t>(inode, 0x40);
    if (index != g_air.index) {
        const bool known = index >= 0 && static_cast<uint32_t>(index) < table.count && table.moves[index] != nullptr;
        const auto name = known ? at<uint32_t>(table.moves[index], MOVE_NAME) : 0u;
        const bool late = !g_air.done;  // landed before the tentacles were out: they strike at the landing
        const auto health = std::move(g_air.health);
        g_air = {index, 0.0f, name != to_hash("Jump_Tentacle") && name != to_hash("Crawl_2_Flying_Tent"), {}};
        if (late) {
            const float more = g_state.rampage ? g_config.rampage_reach : 1.0f;
            wave_impact(hit_around(actor, {6.5f * g_config.reach * more, 10.0f * g_config.damage * (g_state.rampage ? g_config.rampage_damage : 1.0f), 9.0f, 3.0f, &health}));
        }
        if (!g_air.done) {
            for (void *other : actors_around(actor, 12.0f)) {
                if (void *damage_ifc = other != nullptr && other != actor ? damage_interface_of(other) : nullptr; damage_ifc != nullptr) {
                    g_air.health.emplace_back(other, at<float>(damage_ifc, 0x1FC));
                }
            }
        }
        return;
    }
    if (g_air.done) {
        return;
    }
    g_air.time += dt * g_state.anim_speed;
    if (g_air.time >= SPREAD) {
        g_air.done = true;
        const float reach = g_config.reach * (g_state.rampage ? g_config.rampage_reach : 1.0f);
        const float damage = g_config.damage * (g_state.rampage ? g_config.rampage_damage : 1.0f);
        wave_impact(hit_around(actor, {6.5f * reach, 10.0f * damage, 9.0f, 3.0f, &g_air.health}));
        g_air.health.clear();
    }
}

int burst_index()
{
    const auto it = std::find_if(g_saved.begin(), g_saved.end(), [](const saved_move &m) { return m.name == BURST_NAME; });
    return it != g_saved.end() ? static_cast<int>(it - g_saved.begin()) : -1;
}

// Standing or running, no attack under way or chosen, attacking not blocked
bool may_burst(void *inode, void *actor)
{
    void *controller = at<void *>(actor, 0x8C);
    return at<int32_t>(inode, 0x40) == -1 && at<int32_t>(inode, 0x44) == -1 && at<uint8_t>(inode, 0xB4) == 0 &&
           controller != nullptr && at<uint8_t>(controller, 0x3DC) != 0;  // controls not locked
}

void update_burst(void *inode, void *actor, float dt)
{
    auto &s = g_state;
    if (s.burst == burst_t::none) {
        return;
    }

    constexpr float WAIT = 4.0f;        // seconds for landing or the end of an attack
    constexpr float START = 0.5f;       // until the requested move has to run
    constexpr float HIT = 26.0f / 30;   // the tentacles shoot out at this time of the animation
    const int index = burst_index();
    s.burst_time += dt;

    switch (s.burst) {
    case burst_t::waiting:
        if (index < 0 || s.burst_time > WAIT || !s.rampage) {
            s.burst = burst_t::none;
        } else if (may_burst(inode, actor)) {
            // What combat_inode slot 0x3C does after choosing a move
            at<int32_t>(inode, 0x44) = index;
            at<uint32_t>(inode, 0x20) = 0;
            at<int32_t>(inode, 0x7C) = 2;
            s.burst = burst_t::requested;
            s.burst_time = 0.0f;
            s.burst_hit = false;
        }
        break;
    case burst_t::requested:
        if (index >= 0 && at<int32_t>(inode, 0x40) == index) {
            s.burst = burst_t::running;
            s.burst_time = 0.0f;
        } else if (s.burst_time > START || at<int32_t>(inode, 0x44) != index) {
            // Not accepted: take it back, the wave comes without the animation
            if (index >= 0 && at<int32_t>(inode, 0x44) == index) {
                call_virtual<void>(inode, 0xBC);
            }
            s.burst = burst_t::none;
            log_line("spike wave without animation");
            burst_wave(actor);
        }
        break;
    case burst_t::running:
        s.burst_time += dt * (s.anim_speed - 1.0f);
        if (!s.burst_hit && s.burst_time >= HIT) {
            s.burst_hit = true;
            burst_wave(actor);
        }
        if (at<int32_t>(inode, 0x40) != index) {
            s.burst = burst_t::none;
        }
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// Carnage does not feed, he drains: less health than Venom gets, but rage. The moves are Venom's, because figure and
// victim play together in them.

bool is_feeding(void *inode, const move_table &table)
{
    const auto index = at<int32_t>(inode, 0x40);
    if (index < 0 || static_cast<uint32_t>(index) >= table.count) {
        return false;
    }
    const auto name = at<uint32_t>(table.moves[index], MOVE_NAME);
    return name == to_hash("Feed_Loop") || name == to_hash("Feed_Loop_Hack");
}

void update_drain(void *inode, void *actor, const move_table &table, float dt)
{
    constexpr float FULL = 1.5f;  // seconds with the victim for the whole reward
    constexpr float REST = 1.0f;

    auto &s = g_state;
    void *damage_ifc = damage_interface_of(actor);
    if (damage_ifc == nullptr) {
        return;
    }

    auto &health = at<float>(damage_ifc, 0x1FC);
    s.feeding = is_feeding(inode, table);
    if (s.feeding) {
        s.feed_rest = REST;
        const float share = std::min(dt / FULL, 1.0f - s.feed_done);
        if (share > 0.0f && g_config.rampage) {
            s.feed_done += share;
            const float gain = s.rampage ? g_config.drain_seconds / g_config.rampage_seconds : g_config.drain_rampage;
            s.level = std::min(s.level + gain * share, 1.0f);
        }
    }

    if (s.feed_rest > 0.0f) {
        if (const float gained = health - s.health; gained > 0.0f && s.health > 0.0f) {
            // The changed script of the pack already gives less. This is for a pack without it and for the test.
            if (!carnage::is_active() || !carnage_pack::has_drain_heal()) {
                health = s.health + gained * g_config.drain_heal;
            }
            s.feed_healed += health - s.health;
        }

        s.feed_rest -= dt;
        if (s.feed_rest <= 0.0f) {
            if (g_config.log) {
                log_line("energy drained: %.1f health, bar %.0f %%", static_cast<double>(s.feed_healed),
                         static_cast<double>(s.level * 100.0f));
            }
            s.feed_done = 0.0f;
            s.feed_healed = 0.0f;
        }
    }
    s.health = health;
}

// Only on changes
void update_hud(bool visible)
{
#ifdef CARNAGE_HUD_AVAILABLE
    static bool shown = false;
    static float level = -1.0f;
    static bool active = false;

    if (!visible) {
        if (shown) {
            hud_hide_rampage();
        }
        shown = false;
        return;
    }

    if (!shown || std::fabs(level - g_state.level) > 0.0005f || active != g_state.rampage) {
        shown = true;
        level = g_state.level;
        active = g_state.rampage;
        hud_set_rampage(std::clamp(level, 0.0f, 1.0f), active);
    }
#else
    static_cast<void>(visible);
#endif
}

// Attacks only. Grabs and feeding run together with an animation of the victim and keep their speed.
float attack_speed(void *inode, const move_table &table)
{
    const auto index = at<int32_t>(inode, 0x40);
    if (index < 0 || static_cast<uint32_t>(index) >= table.count) {
        return 1.0f;
    }

    void *move = table.moves[index];
    const int type = at<int32_t>(move, MOVE_TYPE);
    if (type == TYPE_GRAB || type == TYPE_JUMP || at<uint8_t>(move, MOVE_PAIRED) != 0) {
        return 1.0f;
    }

    return g_state.rampage ? g_config.rampage_speed : g_config.speed;
}

// Log = 1: every attack of the hero with the enemies around at its start and what it hit
struct attack_log {
    int32_t index = -1;
    uint32_t name = 0;
    float time = 0.0f;
    int hits = 0;
    float damage = 0.0f;
    float from[3]{};
} g_attack;

const char *attack_name(uint32_t name)
{
    static constexpr const char *NAMES[]{"Claw_Step_1", "Claw_1", "Claw_2", "Claw_3", "Tentacle_Step_1", "Tentacle_1", "Tentacle_2",
        "Tentacle_2_AI", "Tentacle_3", "Tentacle_4", "Tentacle_5", "Tentacle_5_AI", "Jump_Punch", "Jump_Tentacle", "Crawl_2_Flying_Claw",
        "Crawl_2_Flying_Tent", "Grab_Out_of_Range", "Grab1", "Grab2", "Grab3",
        "Grab3_Punch", "Grab3_Grab", "Fd_Feed", "Feed_Loop", "Feed_Loop_Hack", "Combat_Jump", "Loco_Combat_Jump"};
    for (const char *text : NAMES) {
        if (to_hash(text) == name) {
            return text;
        }
    }
    static char other[12];
    std::snprintf(other, sizeof(other), "%08X", static_cast<unsigned>(name));
    return other;
}

void log_attack(void *inode, void *actor, const move_table &table, float dt)
{
    static void **s_dumped = nullptr;
    if (table.moves != nullptr && s_dumped != table.moves) {
        s_dumped = table.moves;
        for (uint32_t i = 0; i < table.count; ++i) {
            if (void *move = table.moves[i]; move != nullptr) {
                log_line("move %2u %-20s type %d damage %.1f reach %.1f far %.1f paired %d", static_cast<unsigned>(i),
                         attack_name(at<uint32_t>(move, MOVE_NAME)), at<int32_t>(move, MOVE_TYPE),
                         static_cast<double>(at<float>(move, MOVE_DAMAGE)), static_cast<double>(at<float>(move, MOVE_REACH)),
                         static_cast<double>(at<float>(move, MOVE_MAX_DISTANCE)), at<uint8_t>(move, MOVE_PAIRED));
            }
        }
    }
    const auto index = at<int32_t>(inode, 0x40);
    const float *now = position_of(actor);
    g_attack.time += dt;
    if (index == g_attack.index) {
        return;
    }
    if (g_attack.index >= 0) {
        log_line("attack end   %-20s %.2f s, %d hits, damage %.1f, moved %.1f %.1f %.1f", attack_name(g_attack.name),
                 static_cast<double>(g_attack.time), g_attack.hits, static_cast<double>(g_attack.damage),
                 static_cast<double>(now[0] - g_attack.from[0]), static_cast<double>(now[1] - g_attack.from[1]),
                 static_cast<double>(now[2] - g_attack.from[2]));
    }
    g_attack = {};
    g_attack.index = index;
    if (index < 0 || static_cast<uint32_t>(index) >= table.count || table.moves[index] == nullptr) {
        return;
    }
    g_attack.name = at<uint32_t>(table.moves[index], MOVE_NAME);
    std::memcpy(g_attack.from, now, sizeof(g_attack.from));
    std::string text;
    using search_t = int(__cdecl *)(uint32_t, void *, float, int);
    if (reinterpret_cast<search_t>(0x00509A10)(0x804, actor, 25.0f, 1) > 0) {
        if (void *list = *reinterpret_cast<void **>(0x0095A6E0); list != nullptr) {
            void *end = at<void *>(list, 4);
            std::vector<void *> all;
            for (void *node = at<void *>(end, 0); node != end && all.size() < 32; node = at<void *>(node, 0)) {
                all.push_back(at<void *>(node, 8));
            }
            for (void *other : all) {
                void *damage_ifc = other != nullptr && other != actor ? damage_interface_of(other) : nullptr;
                void *core = damage_ifc != nullptr ? call_virtual<void *>(other, 0x48) : nullptr;
                if (core == nullptr || info_node(core, to_hash("combat_inode")) == nullptr) {
                    continue;
                }
                const float *to = position_of(other);
                char part[96];
                std::snprintf(part, sizeof(part), " [%.1f m, %.1f high, health %.0f]",
                              static_cast<double>(std::sqrt((to[0] - now[0]) * (to[0] - now[0]) + (to[2] - now[2]) * (to[2] - now[2]))),
                              static_cast<double>(to[1] - now[1]), static_cast<double>(at<float>(damage_ifc, 0x1FC)));
                text += part;
            }
        }
    }
    log_line("attack start %-20s %s, target 0x%08X, enemies:%s", attack_name(g_attack.name), carnage_is_active() ? "Carnage" : "Venom",
             static_cast<unsigned>(at<uint32_t>(inode, 0x20)), text.empty() ? " none" : text.c_str());
}

void deactivate(void *actor, const move_table &table)
{
    if (g_state.actor == actor) {
        set_tint(actor, false);
        void *damage_ifc = damage_interface_of(actor);
        if (damage_ifc != nullptr && damage_ifc == g_state.damage_ifc &&
            std::fabs(at<float>(damage_ifc, 0x1D4) - g_state.taken_written) < 0.0001f) {
            at<float>(damage_ifc, 0x1D4) = g_state.taken_original;
        }
    }

    g_state = {};
    update_hud(false);
    update_attacks(table, false, false, false);
}

void tick(void *inode, float dt)
{
    void *actor = at<void *>(inode, 0x0C);
    if (actor == nullptr || actor != hero() || !std::isfinite(dt)) {
        return;
    }

    const auto table = table_of(inode);
    if (g_config.log && g_hero_is_venom) {
        log_attack(inode, actor, table, dt);
    }
    if (stats::is_symbiote() && is_feeding(inode, table)) {
        stats::feeding();
    }
    if (!carnage_is_active()) {
        if (g_state.actor != nullptr || g_table != nullptr) {
            deactivate(actor, table);
        }
        return;
    }

    if (g_state.actor != actor) {
        // New hero object, the old one may be gone
        g_state = {};
        g_state.actor = actor;
    }

    update_drain(inode, actor, table, dt);
    if (void *damage_ifc = damage_interface_of(actor); damage_ifc != nullptr && at<float>(damage_ifc, 0x1FC) <= 0.0f) {
        g_state.level = 0.0f;  // dead: the same figure is revived afterwards, without rage
    }
    update_rampage(actor, dt);
    update_hud(g_config.rampage);
    if (g_config.moves) {
        update_burst(inode, actor, dt);
        update_air_wave(inode, actor, table, dt);
        update_attacks(table, true, g_state.rampage,
                       g_state.burst == burst_t::requested || g_state.burst == burst_t::running);
        g_state.anim_speed = attack_speed(inode, table);
        set_damage_taken(damage_interface_of(actor),
                         g_state.rampage ? g_config.rampage_damage_taken : g_config.damage_taken);
    }
}

// ---------------------------------------------------------------------------------------------
// Hooks

using advance_t = void(__fastcall *)(void *, void *, float);
using damage_t = void(__fastcall *)(void *, void *, float);
using anim_advance_t = void(__fastcall *)(void *, void *, float, bool, bool);

advance_t g_venom_advance = nullptr;
advance_t g_spidey_advance = nullptr;
damage_t g_venom_damage = nullptr;
damage_t g_spidey_damage = nullptr;
anim_advance_t g_anim_advance = nullptr;

void __fastcall venom_advance(void *self, void *, float dt)
{
    g_venom_advance(self, nullptr, dt);
    if (at<void *>(self, 0x0C) == hero()) {
        g_hero_is_venom = true;
    }
    tick(self, dt);
}

void __fastcall spidey_advance(void *self, void *, float dt)
{
    g_spidey_advance(self, nullptr, dt);
    if (at<void *>(self, 0x0C) == hero()) {
        g_hero_is_venom = false;
    }
    tick(self, dt);
}

void damage_event(void *inode, float amount)
{
    void *actor = at<void *>(inode, 0x0C);
    if (g_config.log && actor != nullptr && actor == hero()) {
        log_line("%s %.1f, %.2f s after the start of %s", amount > 0.0f ? "HIT" : "taken", static_cast<double>(amount),
                 static_cast<double>(g_attack.time), g_attack.index >= 0 ? attack_name(g_attack.name) : "nothing");
        if (amount > 0.0f) {
            ++g_attack.hits;
            g_attack.damage += amount;
        }
    }
    if (!g_config.rampage || !(amount > 0.0f) || actor == nullptr || actor != g_state.actor || actor != hero() ||
        g_state.feeding || g_quiet) {
        return;
    }

    // Kills and props can report huge values
    amount = std::min(amount, 40.0f);
    if (!g_state.rampage) {
        g_state.level = std::min(g_state.level + amount / g_config.rampage_fill, 1.0f);
        return;
    }

    g_state.level = std::min(g_state.level + g_config.rampage_hit_seconds / g_config.rampage_seconds, 1.0f);
    if (void *damage_ifc = damage_interface_of(actor); damage_ifc != nullptr) {
        auto &health = at<float>(damage_ifc, 0x1FC);
        const float maximum = at<float>(damage_ifc, 0x204);
        if (health > 0.0f && health < maximum) {
            const float before = health;
            health = std::min(health + amount * g_config.rampage_heal, maximum);
            g_state.health += health - before;  // not a gain of the drain
        }
    }
}

void __fastcall venom_damage(void *self, void *, float amount)
{
    g_venom_damage(self, nullptr, amount);
    damage_event(self, amount);
}

void __fastcall spidey_damage(void *self, void *, float amount)
{
    g_spidey_damage(self, nullptr, amount);
    damage_event(self, amount);
}

void __fastcall anim_advance(void *self, void *, float dt, bool a3, bool a4)
{
    if (g_state.actor != nullptr && at<void *>(self, 0x04) == g_state.actor) {
        dt *= g_state.anim_speed;
    }

    g_anim_advance(self, nullptr, dt, a3, a4);
}

// Keeps what is there, it may already be the version of another group
template <typename Function>
void wrap_slot(uint32_t address, Function replacement, Function &original)
{
    auto *slot = reinterpret_cast<Function *>(address);
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
        return;
    }

    original = *slot;
    *slot = replacement;
    VirtualProtect(slot, sizeof(*slot), old, &old);
}

// The function a constructor stores as vtable: mov DWORD PTR [esi],vtbl
bool constructor_stores(uint32_t address, uint32_t vtable)
{
    uint8_t expected[6]{0xC7, 0x06};
    std::memcpy(expected + 2, &vtable, sizeof(vtable));
    return modern_ini::bytes_match(address, expected, sizeof(expected));
}

}  // namespace

float carnage_rampage_level()
{
    return g_state.actor != nullptr ? std::clamp(g_state.level, 0.0f, 1.0f) : 0.0f;
}

bool carnage_rampage_spend(float part)
{
    if (g_state.actor == nullptr || !g_config.rampage || !(part >= 0.0f) || g_state.level + 0.0001f < part) {
        return false;
    }
    g_state.level = std::max(g_state.level - part, 0.0f);
    return true;
}

int carnage_blow(float reach, float damage, float below, float above)
{
    void *actor = hero();
    if (actor == nullptr || actor != g_state.actor) {
        return -1;
    }
    const float more_reach = g_config.reach * (g_state.rampage ? g_config.rampage_reach : 1.0f);
    const float more = g_config.damage * (g_state.rampage ? g_config.rampage_damage : 1.0f);
    const int hits = hit_around(actor, {reach * more_reach, damage * more, below, above, nullptr});
    wave_impact(hits);
    return hits;
}

bool carnage_is_draining()
{
    return g_state.actor != nullptr && g_state.feeding;
}

bool carnage_rampage_active()
{
    return g_state.actor != nullptr && g_state.rampage;
}

std::vector<std::string> carnage_rampage_keys(pad_style style)
{
    std::vector<std::string> result;
    if (g_config.rampage_auto) {
        return result;
    }

    if (style == pad_style::keyboard) {
        if (const int key = g_config.rampage_key; key != 0) {
            const auto scan = MapVirtualKeyA(static_cast<UINT>(key), MAPVK_VK_TO_VSC);
            if (auto name = key_name_1252(scan); !name.empty()) {
                CharUpperA(name.data());
                result.emplace_back(name);
            }
        }
        return result;
    }

    for (const auto &button : rampage_pad()) {
        result.emplace_back(pad_button_name(button.c_str(), style));
    }
    return result;
}

bool carnage_is_active()
{
    void *actor = hero();
    if (actor == nullptr) {
        return false;
    }

    if (g_config.test_with_venom && g_hero_is_venom) {
        return true;
    }

#ifdef CARNAGE_SWITCH_AVAILABLE
    // Carnage is Venom with other pack contents, the switch knows which of the two it is
    return g_hero_is_venom && carnage::is_active();
#else
    // Provisional: a hero object with that name
    return at<uint32_t>(actor, 0x10) == to_hash("carnage");
#endif
}

void carnage_moves_patch()
{
    load_config();
    if (!g_config.moves && !g_config.rampage) {
        return;
    }

    // apply_damage: call [edx+0x74], and the constructors of both player classes
    static constexpr uint8_t REPORT_DAMAGE[]{0xFF, 0x52, 0x74};
    if (!modern_ini::bytes_match(0x004FE313, REPORT_DAMAGE, sizeof(REPORT_DAMAGE)) ||
        !constructor_stores(0x0043FE28, 0x0087BD00) || !constructor_stores(0x00441EDD, 0x0087D700) ||
        *reinterpret_cast<const uint32_t *>(0x0087BD1C) != 0x00484360 ||
        *reinterpret_cast<const uint32_t *>(0x0087BD74) != 0x0043FD60 ||
        *reinterpret_cast<const uint32_t *>(0x0087D774) != 0x0043FD60) {
        log_line("unknown USM.exe, nothing changed");
        return;
    }

    // Search around, blow of damage_inode, node of an AI core
    static constexpr uint8_t SEARCH[]{0x56, 0x8B, 0x74, 0x24, 0x0C};
    static constexpr uint8_t BLOW[]{0x83, 0xEC, 0x08, 0x56, 0x8B, 0xF1};
    if (g_config.burst && (!modern_ini::bytes_match(0x00509A10, SEARCH, sizeof(SEARCH)) ||
                           !modern_ini::bytes_match(0x00444DA0, BLOW, sizeof(BLOW)))) {
        g_config.burst = false;
        log_line("spike wave off, unknown USM.exe");
    }

    wrap_slot(0x0087BD1C, &venom_advance, g_venom_advance);
    wrap_slot(0x0087BD74, &venom_damage, g_venom_damage);
    wrap_slot(0x0087D71C, &spidey_advance, g_spidey_advance);
    wrap_slot(0x0087D774, &spidey_damage, g_spidey_damage);
    wrap_slot(0x00881000, &anim_advance, g_anim_advance);
    log_line("ready: attacks %d, rampage %d (%.0f s)", g_config.moves, g_config.rampage,
             static_cast<double>(g_config.rampage_seconds));
}

void reload::carnage()
{
    // The sets of animations are built at the start.
    const auto before = g_config;
    g_config.rampage_pad.clear();
    load_config();
    g_config.moves = before.moves;
    g_config.new_animations = before.new_animations;
    g_config.rampage = before.rampage;
}
