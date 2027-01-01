// Focus bar of Spider-Man and of Peter without costume.
//
// The bar has two halves, each one pays for one use: healing (d-pad down) or a finishing attack (d-pad up near an enemy).
//   - It is filled by hits on fighters, in proportion to the damage, so an enemy is worth the same on every level of
//     difficulty. A long combo adds a little, the same attack again and again counts half. Dodges at the right moment
//     (dodge.cpp) add a fixed amount, without a hit in between only once. Time never fills it.
//   - Healing goes through the same function as the pickups of the game, so the levels of difficulty scale it as well.
//   - The finishing attack beats a normal enemy, strong ones lose a share of their health. It is paid when it lands. How it
//     looks is the business of namespace attack.
//
// Hooks: combat_inode::frame_advance of the player (slot 0x1C, runs once per step, not in menus), the report of dealt
// damage at the end of damage_interface::apply_damage (0x004FE308) and the end of the world scene for the camera.

#include "focus.h"

#include "key_names.h"

#include "arena.h"
#include "controller.h"
#include "controller_ini.h"
#include "dodge.h"
#include "hud.h"
#include "ini_store.h"
#include "language.h"
#include "menu_shared.h"
#include "pad_names.h"
#include "photo.h"
#include "rich_text.h"
#include "settings_menu.h"
#include "ui_canvas.h"

// The big finishing attacks, once they are part of the sources
#if __has_include("finisher.h")
#include "finisher.h"
#define FOCUS_FINISHER
#endif

#include "string_hash.h"
#include "utility.h"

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

namespace {

constexpr const char *SECTION = "Focus";
constexpr float USE = 0.5f;  // share of the bar for one use

struct config_t {
    bool enabled;
    std::string heal_button;
    std::string finish_button;
    int heal_key;
    int finish_key;
    float fill;           // damage for a full bar
    float dodge;          // share of the bar for a dodge at the right moment
    float heal;           // share of the full health
    float strong;         // health from which an enemy is not beaten by one finishing attack
    float finish_share;   // of the full health of those
    int test_key;
    int test_auto;
    int log;
};

config_t g_cfg{};

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Focus] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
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
    if (text.size() >= 2 && (text[0] == 'F' || text[0] == 'f') && text[1] >= '1' && text[1] <= '9') {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 24 ? VK_F1 + number - 1 : 0;
    }
    const long value = std::strtol(text.c_str(), nullptr, 0);
    return value > 0 && value < 0xFF ? static_cast<int>(value) : 0;
}

std::string button_from_text(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text == "none" || text == "0" ? std::string{} : text;
}

void load_config()
{
    const auto read = [](const char *key, float fallback, float low, float high) {
        const float value = modern_ini::get_float(SECTION, key, fallback);
        return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
    };
    auto &c = g_cfg;
    c.enabled = modern_ini::get_int(SECTION, "Enabled", 1) != 0;
    c.heal_button = button_from_text(modern_ini::get_string(SECTION, "HealButton", "dpad_down"));
    c.finish_button = button_from_text(modern_ini::get_string(SECTION, "FinishButton", "dpad_up"));
    c.heal_key = key_from_text(modern_ini::get_string(SECTION, "HealKey", "1"));
    c.finish_key = key_from_text(modern_ini::get_string(SECTION, "FinishKey", "2"));
    c.fill = read("FillDamage", 200, 10, 10000);
    c.dodge = read("DodgeFill", 0.08f, 0, 1);
    c.heal = read("Heal", 0.2f, 0, 1);
    c.strong = read("StrongHealth", 150, 1, 100000);
    c.finish_share = read("FinishShare", 0.1f, 0, 1);
    c.test_key = key_from_text(modern_ini::get_string(SECTION, "TestKey", ""));
    c.test_auto = modern_ini::get_int(SECTION, "TestAuto", 0);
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
Result call_this(uint32_t address, void *object, Args... args)
{
    using function_t = Result(__fastcall *)(void *, void *, Args...);
    return reinterpret_cast<function_t>(address)(object, nullptr, args...);
}

template <typename Result, typename... Args>
Result call_virtual(void *object, uint32_t slot, Args... args)
{
    return call_this<Result>(at<uint32_t>(at<void *>(object, 0), slot), object, args...);
}

struct vec3 {
    float x = 0, y = 0, z = 0;
};

void *hero()
{
    void *world = *reinterpret_cast<void **>(0x0095C770);
    return world != nullptr ? at<void *>(world, 0x230) : nullptr;
}

vec3 position_of(void *entity)
{
    if ((at<uint32_t>(entity, 0x8) & 0x10000000) != 0) {
        call_this<void>(0x004DB590, entity, 1);
    }
    const auto *m = at<const float *>(entity, 0x14);
    return {m[12], m[13], m[14]};
}

uint32_t handle_of(void *entity)
{
    return at<uint32_t>(entity, 0x1C);
}

void *entity_of(uint32_t handle)
{
    return handle != 0 ? call_this<void *>(0x00601660, &handle) : nullptr;
}

void *damage_interface_of(void *actor)
{
    return actor != nullptr && call_virtual<bool>(actor, 0x114) ? call_virtual<void *>(actor, 0x118) : nullptr;
}

// Only fighters have one, passers-by do not
void *combat_of(void *actor)
{
    static constexpr uint32_t NAME = to_hash("combat_inode");
    void *core = actor != nullptr ? call_virtual<void *>(actor, 0x48) : nullptr;
    return core != nullptr ? call_this<void *>(0x006A3390, core, NAME, 0) : nullptr;
}

float health_of(void *damage)
{
    return at<float>(damage, 0x1FC);
}

float full_health_of(void *damage)
{
    return at<float>(damage, 0x204);
}

// combat_inode
enum combat_offset {
    COMBAT_ACTOR = 0x0C,
    COMBAT_TARGET = 0x1C,
    COMBAT_NEXT_TARGET = 0x20,
    COMBAT_TARGETS = 0x2C,  // combat_target_inode
    COMBAT_MOVE = 0x40,
    COMBAT_NEXT = 0x44,
    COMBAT_REQUEST = 0x7C,
    COMBAT_REACTION = 0x88,
    COMBAT_LOCKED = 0xB4,
};

constexpr uint32_t SPIDEY_COMBAT = 0x0087D700;
constexpr uint32_t MOVE_NAME = 0x08;
constexpr uint32_t MOVE_HIT = 0x0C;
constexpr uint32_t MOVE_DAMAGE = 0x24;

struct move_table {
    void **moves = nullptr;
    uint32_t count = 0;
};

move_table table_of(void *combat)
{
    void *core = at<void *>(combat, 0x08);
    void *resource = core != nullptr ? at<void *>(core, 0x6C) : nullptr;
    void *combos = resource != nullptr ? at<void *>(resource, 0x10) : nullptr;
    if (combos == nullptr) {
        return {};
    }
    move_table result{at<void **>(combos, 0x08), at<uint32_t>(combos, 0x04)};
    return result.moves != nullptr && result.count <= 128 ? result : move_table{};
}

uint32_t move_name(const move_table &table, int index)
{
    return index >= 0 && static_cast<uint32_t>(index) < table.count && table.moves[index] != nullptr ? at<uint32_t>(table.moves[index], MOVE_NAME) : 0;
}

int find_move(const move_table &table, uint32_t name)
{
    for (uint32_t i = 0; i < table.count; ++i) {
        if (move_name(table, static_cast<int>(i)) == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// A grab, or a move that plays together with an animation of the other one
bool in_paired_move(void *combat)
{
    const auto table = table_of(combat);
    const auto index = at<int32_t>(combat, COMBAT_MOVE);
    void *move = move_name(table, index) != 0 ? table.moves[index] : nullptr;
    return move != nullptr && (at<int32_t>(move, 0x28) == 12 || at<uint8_t>(move, 0x6C) != 0);
}

// ---------------------------------------------------------------------------------------------
// State

struct button_t {
    bool down = false;
    float wanted = 0;  // seconds the press is still remembered
};

struct state_t {
    void *actor = nullptr;
    uint32_t handle = 0;
    float level = 0;  // 0 to 1

    float fight = 0;     // seconds since something of a fight happened count down to 0
    float scan = 0;
    uint32_t nearest = 0;  // enemy for the finishing attack

    uint32_t last_move = 0;
    int repeats = 0;
    int combo = 0;
    float combo_left = 0;
    uint32_t dodges = 0;
    bool dodge_counts = true;

    button_t heal;
    button_t finish;
    double last_call = 0;

    bool finishing = false;
    bool finish_landed = false;
    float finishing_time = 0;
    uint32_t target = 0;
    bool full_told = false;
};

state_t g{};

// Picture, in real seconds
struct show_t {
    float v = 0;          // fader of the bar
    float shown = 0;      // level as drawn
    double last = 0;
    double ready = -10;   // one more use is there
    double heal = -10;
    double finish = -10;
    double refused = -10;
    double changed = -10;
    int healed = 0;
    vec3 place;           // of the finishing attack
};

show_t g_show{};

// Beaten enemies get up again after a while with full health, unless they are tied up. So that nobody fills the bar with the
// same one for ever, each enemy is worth his health once and half of it a second time.
struct worth_t {
    uint32_t handle = 0;
    float taken = 0;
};

worth_t g_worth[48];
size_t g_worth_next = 0;
float g_test_web = 0;  // seconds, the test ties up whom it has just beaten

float worth_of(void *victim, float amount, float full)
{
    const auto handle = handle_of(victim);
    auto *it = std::find_if(std::begin(g_worth), std::end(g_worth), [handle](const worth_t &w) { return w.handle == handle; });
    if (it == std::end(g_worth)) {
        it = &g_worth[g_worth_next++ % std::size(g_worth)];
        *it = {handle, 0};
    }
    full = std::max(full, 10.0f);
    const auto value = [full](float taken) { return std::min(taken, full) + 0.5f * std::clamp(taken - full, 0.0f, full); };
    const float before = value(it->taken);
    it->taken += amount;
    return value(it->taken) - before;
}

int uses(float level)
{
    return static_cast<int>(level / USE + 0.001f);
}

uint32_t sound_slot(uint32_t id)
{
    return id != 0 && *reinterpret_cast<uint32_t *>(0x0096BB38) != 0 ? call_this<uint32_t>(0x0064D6C0, &id) : 0;
}

// As in storm_race.cpp: a sound of the script library without an owner
void play_sound(const char *name)
{
    if (*reinterpret_cast<uint32_t *>(0x0096BB38) == 0) {
        return;
    }
    uint32_t id = 0;
    const string_hash hash{name};
    reinterpret_cast<void(__cdecl *)(uint32_t *, uint32_t, string_hash, int)>(0x0065F320)(&id, 0u, hash, 0);
    const auto slot = sound_slot(id);
    if (g_cfg.log != 0) {
        log_line("sound %s: %s", name, slot != 0 ? "played" : "not there");
    }
    if (slot != 0) {
        call_this<void>(0x0064DA00, reinterpret_cast<void *>(slot), 0, 0);
    }
}

std::string name_of(bool heal)
{
    const auto style = menu_shared::current_style();
    if (style != pad_style::keyboard) {
        const auto &button = heal ? g_cfg.heal_button : g_cfg.finish_button;
        return button.empty() ? std::string{} : std::string{pad_button_name(button.c_str(), style)};
    }
    const int key = heal ? g_cfg.heal_key : g_cfg.finish_key;
    if (auto name = key != 0 ? key_name_1252(MapVirtualKeyA(static_cast<UINT>(key), MAPVK_VK_TO_VSC)) : std::string(); !name.empty()) {
        CharUpperA(name.data());
        return name;
    }
    return {};
}

// Once per savegame folder, the first time a use is ready
void explain()
{
    if (g.full_told || modern_ini::get_int(SECTION, "Explained", 0) != 0) {
        g.full_told = true;
        return;
    }
    g.full_told = true;
    auto heal = name_of(true);
    auto finish = name_of(false);
    if (menu_shared::current_style() != pad_style::keyboard) {  // "up" alone could also be the stick
        const std::string dpad = tr<"D-PAD ", "CROIX ", "STEUERKREUZ ", "CRUCETA ", "CROCE ">();
        heal = (g_cfg.heal_button.rfind("dpad_", 0) == 0 ? dpad : "") + heal;
        finish = (g_cfg.finish_button.rfind("dpad_", 0) == 0 ? dpad : "") + finish;
    }
    if (heal.empty() || finish.empty()) {
        return;
    }
    char text[512];
    std::snprintf(text, sizeof(text),
                  tr<"FOCUS: hits and dodges at the last moment fill the bar below your health.\n%s: heal. %s near an enemy: finishing attack. Each takes one half.",
                     "CONCENTRATION : les coups et les esquives au dernier moment remplissent la barre sous ta santé.\n%s : te soigner. %s près d'un ennemi : attaque finale. Chacune coûte une moitié.",
                     "FOKUS: Treffer und Ausweichen im letzten Moment füllen die Leiste unter deiner Gesundheit.\n%s: heilen. %s nahe bei einem Gegner: Abschlussangriff. Beides kostet je eine Hälfte.",
                     "CONCENTRACIÓN: los golpes y las esquivas en el último momento llenan la barra bajo tu salud.\n%s: curarte. %s cerca de un enemigo: ataque final. Cada uno gasta una mitad.",
                     "CONCENTRAZIONE: i colpi e le schivate all'ultimo momento riempiono la barra sotto la salute.\n%s: curarti. %s vicino a un nemico: attacco finale. Ognuno costa una metà.">(),
                  heal.c_str(), finish.c_str());
    hud_show_message(text, 11);
    ini_store::set(SECTION, "Explained", "1");
}

void add(float amount, const char *reason)
{
    const float before = g.level;
    g.level = std::clamp(g.level + amount, 0.0f, 1.0f);
    g_show.changed = now_seconds();
    if (g_cfg.log > 1 || (g_cfg.log != 0 && amount < 0)) {
        log_line("%s: %+.1f %%, bar %.1f %%", reason, num(amount * 100), num(g.level * 100));
    }
    if (uses(g.level) > uses(before)) {
        g_show.ready = now_seconds();
        play_sound("fx_powerup");
        if (g_cfg.log != 0) {
            log_line("use %d is ready", uses(g.level));
        }
        explain();
    }
}

// ---------------------------------------------------------------------------------------------
// Enemies

bool is_after(void *combat, uint32_t handle)
{
    void *targets = at<void *>(combat, COMBAT_TARGETS);
    return targets != nullptr && at<uint32_t>(targets, 0x34) == handle;
}

// 14 = passers-by
int team_of(void *actor)
{
    void *core = call_virtual<void *>(actor, 0x48);
    const uint32_t name = *reinterpret_cast<uint32_t *>(0x0096C470);
    if (core == nullptr || !call_this<bool>(0x006CE130, static_cast<char *>(core) + 0x50, name)) {
        return -1;
    }
    uint32_t team = 0;
    call_this<void *>(0x006CDCE0, static_cast<char *>(core) + 0x50, &team, name);
    return reinterpret_cast<int(__cdecl *)(const uint32_t *)>(0x006BDB80)(&team);
}

// Living fighters near the player who are after him, five times per second
void look_around(void *actor)
{
    constexpr float CLOSE = 14;   // metres: he is in a fight
    constexpr float REACH = 9;   // of the finishing attack
    const auto list = *reinterpret_cast<uint32_t **>(0x0095A660);  // damage_interface::all_damage_interfaces
    g.nearest = 0;
    if (list == nullptr) {
        return;
    }
    auto **begin = reinterpret_cast<void **>(list[1]);
    auto **end = reinterpret_cast<void **>(list[2]);
    if (begin == nullptr || end < begin || end - begin > 4096) {
        return;
    }
    const auto here = position_of(actor);
    const auto *m = at<const float *>(actor, 0x14);
    float best = 1000;
    for (auto **p = begin; p != end; ++p) {
        void *owner = *p != nullptr ? at<void *>(*p, 4) : nullptr;
        if (owner == nullptr || owner == actor || !(health_of(*p) > 0) || at<void *>(owner, 0x14) == nullptr) {
            continue;
        }
        const auto there = position_of(owner);
        const float x = there.x - here.x;
        const float z = there.z - here.z;
        const float flat = std::sqrt(x * x + z * z);
        if (flat > CLOSE || std::abs(there.y - here.y) > 5) {
            continue;
        }
        void *combat = combat_of(owner);
        if (combat == nullptr || !is_after(combat, g.handle)) {
            continue;
        }
        g.fight = std::max(g.fight, 1.5f);
#ifdef FOCUS_FINISHER
        // Bosses built in their own way, such as Rhino: no finishing attack, not the kick either, and no hint at the bar
        if (full_health_of(*p) >= g_cfg.strong && !finisher::has_moves_for(owner)) {
            continue;
        }
#endif
        // Who stands in front of him comes first
        const float front = flat > 0.1f ? (x * m[8] + z * m[10]) / flat : 1;
        const float score = flat - 2.5f * front;
        if (flat <= REACH && std::abs(there.y - here.y) < 3 && score < best) {
            best = score;
            g.nearest = handle_of(owner);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Use

bool pressed(button_t &b, const std::string &button, int key, bool fresh, float dt)
{
    bool down = !button.empty() && gamepad_button_down(button.c_str());
    if (key != 0 && (GetAsyncKeyState(key) & 0x8000) != 0) {
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        down = down || process == GetCurrentProcessId();
    }
    b.wanted = fresh ? std::max(b.wanted - dt, 0.0f) : 0;
    const bool edge = down && !b.down && fresh;
    b.down = down;
    return edge;
}

void refuse(const char *reason)
{
    g_show.refused = now_seconds();
    if (g_cfg.log != 0) {
        log_line("not possible: %s", reason);
    }
}

void heal(void *actor)
{
    void *damage = damage_interface_of(actor);
    const float before = health_of(damage);
    const float full = full_health_of(damage);
    if (full - before < 1) {
        refuse("full health");
        return;
    }
    // Exactly the maximum would count as a new start (difficulty.cpp)
    const float wanted = std::min(before + full * g_cfg.heal, full - 0.05f);
    const uint32_t key[2] = {to_hash("HIT_POINTS"), 0x43};
    call_virtual<uint32_t>(damage, 8, &key[0], wanted, 1u);
    const float gained = health_of(damage) - before;
    if (!(gained > 0)) {
        refuse("the game did not take it");
        return;
    }
    add(-USE, "healed");
    g_show.heal = now_seconds();
    g_show.healed = static_cast<int>(std::lround(gained));
    play_sound("fx_powerup");
    if (g_cfg.log != 0) {
        log_line("health %.1f -> %.1f of %.1f", num(before), num(health_of(damage)), num(full));
    }
}

// ---------------------------------------------------------------------------------------------
// The attack itself. It is given an enemy and the damage that the last blow has to do, and tells how it went. The big ones are
// made by finisher.cpp as soon as that file lies next to this one. Without it, and where it has none that fits, a simple one:
// the last kick of the combo with the reaction of the bounce attack, it throws the enemy up.
float damage_for(void *target);

namespace attack {

enum class outcome { going_on, landed, over, failed };

struct {
    bool on = false;
    bool runs = false;  // the kick, before that it is only requested
    float time = 0;
    uint32_t target = 0;
    float damage = 0;
    bool landed = false;
    void *move = nullptr;  // changed
    float old_damage = 0;
    uint32_t old_hit = 0;
} s;

constexpr uint32_t KICK = to_hash("Kick5");
constexpr uint32_t REACTION = to_hash("Blast_Up");

bool can_start(void *combat, [[maybe_unused]] void *target)
{
#ifdef FOCUS_FINISHER
    if (finisher::is_running()) {
        return false;
    }
    if (finisher::can_start(target, damage_for(target))) {
        return true;
    }
#endif
    return !s.on && find_move(table_of(combat), KICK) >= 0;
}

void restore(const move_table &table)
{
    // The pack may be gone: only if the move is still in the table of the player
    for (uint32_t i = 0; s.move != nullptr && i < table.count; ++i) {
        if (table.moves[i] == s.move) {
            at<float>(s.move, MOVE_DAMAGE) = s.old_damage;
            at<uint32_t>(s.move, MOVE_HIT) = s.old_hit;
        }
    }
    s.move = nullptr;
}

void start(void *combat, void *target, float damage)
{
    s = {};
#ifdef FOCUS_FINISHER
    if (finisher::can_start(target, damage) && finisher::start(target, damage)) {
        return;
    }
#endif
    s.on = true;
    s.target = handle_of(target);
    s.damage = damage;
    call_virtual<void>(combat, 0xBC);  // the chosen next attack
}

void stop(void *combat)
{
#ifdef FOCUS_FINISHER
    if (finisher::is_running()) {
        finisher::cancel("focus");
    }
#endif
    const auto table = table_of(combat);
    if (s.on && !s.runs && s.move != nullptr && move_name(table, at<int32_t>(combat, COMBAT_NEXT)) == KICK) {
        call_virtual<void>(combat, 0xBC);
    }
    restore(table);
    s.on = false;
}

// The player has hit somebody while it runs
void on_hit(void *combat, void *victim)
{
    if (s.on && s.runs && !s.landed && s.move != nullptr && handle_of(victim) == s.target) {
        restore(table_of(combat));
        s.landed = true;
    }
}

outcome advance(void *combat, float dt)
{
#ifdef FOCUS_FINISHER
    if (!s.on) {
        switch (finisher::poll()) {
        case finisher::outcome::landed:
            return outcome::landed;
        case finisher::outcome::going_on:
            return outcome::going_on;
        case finisher::outcome::over:
            return outcome::over;
        default:
            return outcome::failed;
        }
    }
#endif
    constexpr float ACCEPTED = 0.7f;
    constexpr float LONGEST = 3;
    const auto table = table_of(combat);
    const auto running = move_name(table, at<int32_t>(combat, COMBAT_MOVE));
    s.time += dt;
    if (std::exchange(s.landed, false)) {
        return outcome::landed;
    }
    if (s.runs) {
        if (running == KICK && s.time < LONGEST) {
            return outcome::going_on;
        }
        const bool missed = s.move != nullptr;
        stop(combat);
        return missed ? outcome::failed : outcome::over;
    }
    void *damage = damage_interface_of(entity_of(s.target));
    if (damage == nullptr || !(health_of(damage) > 0) || s.time > ACCEPTED || at<int32_t>(combat, COMBAT_REACTION) != -1) {
        stop(combat);
        return outcome::failed;
    }
    if (s.move != nullptr && running == KICK) {
        s.runs = true;
        s.time = 0;
    } else if (running != KICK && at<int32_t>(combat, COMBAT_NEXT) == -1 && at<uint8_t>(combat, COMBAT_LOCKED) == 0) {
        const int index = find_move(table, KICK);
        if (s.move == nullptr) {
            s.move = table.moves[index];
            s.old_damage = at<float>(s.move, MOVE_DAMAGE);
            s.old_hit = at<uint32_t>(s.move, MOVE_HIT);
            at<float>(s.move, MOVE_DAMAGE) = s.damage;
            at<uint32_t>(s.move, MOVE_HIT) = REACTION;
        }
        // What combat_inode slot 0x3C does after choosing a move
        at<int32_t>(combat, COMBAT_NEXT) = index;
        at<uint32_t>(combat, COMBAT_NEXT_TARGET) = s.target;
        at<int32_t>(combat, COMBAT_REQUEST) = 2;
    }
    return outcome::going_on;
}

}  // namespace attack

// Normal enemies are beaten by it. Bosses, their helpers and heavy enemies only lose a share of their health.
float damage_for(void *target)
{
    void *damage = damage_interface_of(target);
    const float full = full_health_of(damage);
    return full >= g_cfg.strong ? std::min(full * g_cfg.finish_share, 25.0f) : std::min(full * 3, 900.0f);  // more than any level of difficulty takes away
}

void begin_finish(void *combat)
{
    look_around(g.actor);  // the last look may be 0.2 s old
    void *target = entity_of(g.nearest);
    if (target == nullptr) {
        if (g.fight > 0) {
            refuse("nobody near enough");
        }
        return;
    }
    if (!attack::can_start(combat, target)) {
        refuse("no such attack now");
        return;
    }
    const float damage = damage_for(target);
    g.finishing = true;
    g.finishing_time = 0;
    g.target = g.nearest;
    attack::start(combat, target, damage);
    if (g_cfg.log != 0) {
        void *ifc = damage_interface_of(target);
        log_line("finishing attack begins, bar %.1f %%, damage %.1f, enemy %.1f of %.1f", num(g.level * 100), num(damage), num(health_of(ifc)),
                 num(full_health_of(ifc)));
    }
}

// Without health they get up again after some seconds, as after every blow. A finisher ties up whom it has beaten, so the
// kick that stands in for it does the same once he lies. Not for the strong ones: their missions decide what follows.
struct beaten_t {
    uint32_t handle = 0;
    float wait = 0;
};
beaten_t g_beaten{};

void remember_beaten(uint32_t handle)
{
    void *damage = damage_interface_of(entity_of(handle));
    if (damage != nullptr && !(health_of(damage) > 0) && full_health_of(damage) < g_cfg.strong) {
        g_beaten = {handle, 2.0f};
    }
}

void tie_up_beaten(void *actor, float dt)
{
    if (g_beaten.handle == 0 || (g_beaten.wait -= dt) > 0) {
        return;
    }
    void *damage = damage_interface_of(entity_of(std::exchange(g_beaten.handle, 0)));
    if (damage != nullptr && !(health_of(damage) > 0)) {
        call_this<void>(0x004C8AF0, damage, actor, 100000.0f);  // as in finisher.cpp
        if (g_cfg.log != 0) {
            log_line("beaten one tied up");
        }
    }
}

// It is paid when the blow lands. One that comes to nothing is free.
void advance_finish(void *combat, float dt)
{
    if (!g.finishing) {
        return;
    }
    g.finishing_time += dt;
    const auto result = attack::advance(combat, dt);
    if (result == attack::outcome::landed) {
        void *target = entity_of(g.target);
        add(-USE, "finishing attack");
        g_show.finish = now_seconds();
        g_show.place = position_of(target != nullptr ? target : g.actor);
        play_sound("fx_didcombo");
        g.finish_landed = true;
        return;
    }
    if (result == attack::outcome::going_on) {
        return;
    }
    if (g_cfg.log != 0) {
        log_line("finishing attack %s after %.2f s", result == attack::outcome::failed ? "came to nothing" : "over", num(g.finishing_time));
    }
    g.finishing = false;
    if (std::exchange(g.finish_landed, false)) {
        remember_beaten(g.target);
    }
    if (result == attack::outcome::failed) {
        refuse("it did not land");
    }
}

// ---------------------------------------------------------------------------------------------
// For tests: walks to the nearest enemy and strikes, by the buttons of the controller

float g_camera[16];  // of the world, for places on the screen

void test_fight(void *actor, float dt)
{
    static float s_time = 0;
    static uint32_t s_target = 0;
    static float s_search = 0;
    static int s_step = 0;
    s_time += dt;
    s_search -= dt;
    // Uses the bar with the buttons themselves
    static float s_press = 0;
    static bool s_heal = false;
    s_press -= dt;
    if (g_cfg.test_auto == 2 && s_press < -1.5f && g.level >= USE && !g.finishing && g.nearest != 0) {
        void *own = damage_interface_of(actor);
        s_heal = !s_heal && own != nullptr && health_of(own) < 0.8f * full_health_of(own);
        s_press = 0.15f;
    }
    if (s_press > 0 || g.finishing) {
        gamepad_test_input(true, 0, 0, s_press > 0 ? (s_heal ? "dpad_down" : "dpad_up") : nullptr);
        return;
    }
    if (g_test_web > 0) {
        g_test_web -= dt;  // in the modern layout R1 shoots webs
        gamepad_test_input(true, 0, 0, g_test_web < 1.3f && std::fmod(g_test_web, 0.4f) < 0.2f ? "r1" : nullptr);
        return;
    }
    const auto here = position_of(actor);
    if (s_search <= 0) {
        s_search = 0.5f;
        s_target = 0;
        float best = 120;
        const auto list = *reinterpret_cast<uint32_t **>(0x0095A660);
        for (auto **p = reinterpret_cast<void **>(list[1]); p != reinterpret_cast<void **>(list[2]); ++p) {
            void *owner = *p != nullptr ? at<void *>(*p, 4) : nullptr;
            if (owner == nullptr || owner == actor || !(health_of(*p) > 0) || at<void *>(owner, 0x14) == nullptr) {
                continue;
            }
            const auto there = position_of(owner);
            const float away = std::hypot(there.x - here.x, there.z - here.z) + 3 * std::abs(there.y - here.y);
            void *combat = away < best ? combat_of(owner) : nullptr;
            if (combat != nullptr && g_cfg.log > 2) {
                void *t = at<void *>(combat, COMBAT_TARGETS);
                log_line("fighter %08X vtable %08X at %.1f m, height %.1f, health %.0f of %.0f, team %d, targets %08X %08X %d, me %08X team %d", static_cast<unsigned>(handle_of(owner)), static_cast<unsigned>(at<uint32_t>(combat, 0)), num(away), num(there.y - here.y), num(health_of(*p)), num(full_health_of(*p)), team_of(owner), reinterpret_cast<unsigned>(t), t ? static_cast<unsigned>(at<uint32_t>(t, 0x34)) : 0u, t ? at<int>(t, 0x38) : 0, static_cast<unsigned>(g.handle), team_of(actor));
            }
            if (combat != nullptr && team_of(owner) != 14) {
                best = away;
                s_target = handle_of(owner);
            }
        }
    }
    void *target = entity_of(s_target);
    if (target == nullptr) {
        gamepad_test_input(true);
        return;
    }
    const auto there = position_of(target);
    const float x = there.x - here.x;
    const float z = there.z - here.z;
    const float away = std::hypot(x, z);
    const auto part = [&](int column) {
        const float a = g_camera[column];
        const float b = g_camera[8 + column];
        return (x * a + z * b) / std::max(std::hypot(a, b) * std::max(away, 0.1f), 0.001f);
    };
    if (s_time > 0.42f) {
        s_time = 0;
        ++s_step;
    }
    static constexpr const char *STRIKES[]{"square", "square", "triangle", "square", "triangle"};
    const bool strike = away < 4 && s_time < 0.12f;
    const float push = away > 2 ? 1.0f : 0.0f;
    gamepad_test_input(true, part(0) * push, part(3) * push, strike ? STRIKES[s_step % 5] : nullptr);
}

// ---------------------------------------------------------------------------------------------
// Every step

// Name of what the body is doing: RUN, COMBAT, jump, hit_react ...
uint32_t state_of(void *actor)
{
    void *core = call_virtual<void *>(actor, 0x48);
    void *machine = core != nullptr ? at<void *>(core, 0x0C) : nullptr;  // my_base_machine
    void *state = machine != nullptr ? at<void *>(machine, 0x10) : nullptr;
    uint32_t name = 0;
    if (state != nullptr) {
        call_this<void *>(0x006BD4D0, state, &name);
    }
    return name;
}

constexpr int CONTROLS_UNLOCKED = 0x3DC;  // ai_player_controller

void tick(void *combat, float dt)
{
    void *actor = at<void *>(combat, COMBAT_ACTOR);
    if (!g_cfg.enabled || actor == nullptr || actor != hero() || !std::isfinite(dt) || at<uint32_t>(combat, 0) != SPIDEY_COMBAT) {
        return;
    }
    void *damage = damage_interface_of(actor);
    if (damage == nullptr) {
        return;
    }
    static bool s_arena = false;
    if (g.actor != actor || g.handle != handle_of(actor) || s_arena != arena::is_session()) {
        // Loaded, another figure, a new fight in the arena: always empty
        const bool told = g.full_told;
        attack::stop(combat);  // puts a changed move back if it still exists
        g = {};
        g.actor = actor;
        g.handle = handle_of(actor);
        g.dodges = dodge_in_time_count();
        g.full_told = told;
        s_arena = arena::is_session();
        g_show = {};
        std::fill(std::begin(g_worth), std::end(g_worth), worth_t{});
        if (g_cfg.log != 0) {
            log_line("new figure, health %.0f of %.0f, bar empty", num(health_of(damage)), num(full_health_of(damage)));
        }
    }

    tie_up_beaten(actor, dt);

    const double now = now_seconds();
    const bool fresh = now - g.last_call < 0.25;  // otherwise a menu or a cutscene lies between
    g.last_call = now;
    const bool heal_edge = pressed(g.heal, g_cfg.heal_button, g_cfg.heal_key, fresh, dt);
    const bool finish_edge = pressed(g.finish, g_cfg.finish_button, g_cfg.finish_key, fresh, dt);

    if (!(health_of(damage) > 0)) {
        if (g.level > 0 && g_cfg.log != 0) {
            log_line("defeated, bar empty");
        }
        attack::stop(combat);
        g.finishing = false;
        g.level = 0;
        g.fight = 0;
        g.nearest = 0;
        return;
    }

    g.fight = std::max(g.fight - dt, 0.0f);
    g.scan -= dt;
    if (g.scan <= 0) {
        g.scan = 0.2f;
        look_around(actor);
    }
    g.combo_left = std::max(g.combo_left - dt, 0.0f);
    if (g.combo_left <= 0) {
        g.combo = 0;
    }
    if (const auto count = dodge_in_time_count(); count != g.dodges) {
        g.dodges = count;
        if (g.dodge_counts && g.fight > 0) {
            g.dodge_counts = false;
            add(g_cfg.dodge, "dodge");
        }
    }
    if (g_cfg.test_key != 0) {
        static bool s_down = false;
        const bool down = (GetAsyncKeyState(g_cfg.test_key) & 0x8000) != 0;
        if (down && !s_down) {
            add(USE, "test key");
        }
        s_down = down;
    }

    const uint32_t state = state_of(actor);
    if (g_cfg.log > 2) {
        static uint32_t s_state = 0;
        static int s_reaction = -1;
        if (state != s_state || at<int32_t>(combat, COMBAT_REACTION) != s_reaction) {
            s_state = state;
            s_reaction = at<int32_t>(combat, COMBAT_REACTION);
            const char *known = "?";
            for (const char *name : {"RUN", "COMBAT", "jump", "hit_react", "subdued", "SWING", "crawl", "IDLE", "web_zip"}) {
                known = to_hash(name) == state ? name : known;
            }
            log_line("state %08X %s, reaction %d", static_cast<unsigned>(state), known, s_reaction);
        }
    }
    void *controller = at<void *>(actor, 0x8C);
    const bool may = fresh && !photo_is_active() && controller != nullptr && at<bool>(controller, CONTROLS_UNLOCKED) &&
                     (at<uint32_t>(actor, 8) & 0x4000) == 0 && at<int32_t>(combat, COMBAT_REACTION) == -1 && !in_paired_move(combat) &&
                     !dodge_is_active() && state != to_hash("hit_react");  // also while he lies on the ground
    if (heal_edge) {
        g.heal.wanted = 0.3f;
    }
    if (finish_edge) {
        g.finish.wanted = 0.3f;
    }
    if (g_cfg.test_auto == 1 && may && g.level >= USE && !g.finishing && g.nearest != 0) {
        static double s_next = 0;
        static bool s_heal = false;
        if (now > s_next) {
            s_next = now + 2;
            s_heal = !s_heal && health_of(damage) < 0.8f * full_health_of(damage);
            (s_heal ? g.heal : g.finish).wanted = 0.3f;
        }
    }
    if (!g.finishing && g.heal.wanted > 0 && (may || g.level < USE)) {
        g.heal.wanted = 0;
        g.level >= USE ? heal(actor) : refuse("bar is not full enough");
    }
    if (!g.finishing && g.finish.wanted > 0 && (may || g.level < USE)) {
        g.finish.wanted = 0;
        if (g.level >= USE) {
            begin_finish(combat);
        } else if (g.fight > 0) {
            refuse("bar is not full enough");
        }
    }
    advance_finish(combat, dt);
    if (g_cfg.test_auto >= 2) {
        test_fight(actor, dt);
    }
}

using advance_t = void(__fastcall *)(void *, void *, float);
advance_t g_advance = nullptr;

void __fastcall advance(void *self, void *, float dt)
{
    g_advance(self, nullptr, dt);
    tick(self, dt);
}

// ---------------------------------------------------------------------------------------------
// Hits. The report of the original only comes when the player himself has dealt damage to somebody else.

extern "C" [[gnu::used]] void __cdecl focus_on_hit(void *damage)
{
    constexpr float MOST = 10;  // of one hit, the last one of a combo says more than the enemy has left
    void *victim = at<void *>(damage, 4);
    const float amount = at<float>(damage, 0x134);
    if (!g_cfg.enabled || g.actor == nullptr || g.actor != hero() || victim == nullptr || !(amount > 0)) {
        return;
    }
    void *combat = combat_of(g.actor);
    void *other = combat_of(victim);
    if (combat == nullptr || other == nullptr || at<uint32_t>(combat, 0) != SPIDEY_COMBAT) {
        return;
    }
    const auto table = table_of(combat);
    const auto name = move_name(table, at<int32_t>(combat, COMBAT_MOVE));
    if (g_cfg.log > 1) {
        log_line("hit: %08X, damage %.2f, enemy %.1f of %.1f, attack %08X, after him %d", static_cast<unsigned>(handle_of(victim)), num(amount), num(health_of(damage)), num(full_health_of(damage)),
                 static_cast<unsigned>(name), is_after(other, g.handle) ? 1 : 0);
    }
    g.fight = std::max(g.fight, 4.0f);
    g.dodge_counts = true;

    if (g.finishing) {
        attack::on_hit(combat, victim);  // fills nothing
        return;
    }

    g.combo = g.combo_left > 0 ? g.combo + 1 : 1;
    g.combo_left = 2.5f;
    g.repeats = name != 0 && name == g.last_move ? g.repeats + 1 : 0;
    g.last_move = name;
    const float combo = 1 + 0.3f * std::clamp(static_cast<float>(g.combo - 4) / 8, 0.0f, 1.0f);
    const float repeat = g.repeats == 0 ? 1.0f : 0.5f;
    const float worth = worth_of(victim, std::min(amount, MOST), full_health_of(damage));
    if (!(health_of(damage) > 0)) {
        g_test_web = 1.6f;
    }
    if (worth > 0) {
        add(worth / g_cfg.fill * combo * repeat, "hit");
    }
}

// Instead of: mov ecx, [esi + 0x134]; mov edx, [eax]; push ecx; mov ecx, eax
[[gnu::naked, gnu::noipa]] void on_hit_hook()
{
    asm("pushad\n\t"
        "cld\n\t"
        "push esi\n\t"
        "call _focus_on_hit\n\t"
        "add esp, 4\n\t"
        "popad\n\t"
        "mov ecx, dword ptr [esi + 0x134]\n\t"
        "mov edx, dword ptr [eax]\n\t"
        "push ecx\n\t"
        "mov ecx, eax\n\t"
        "push 0x004FE313\n\t"
        "ret");
}

// ---------------------------------------------------------------------------------------------
// Picture

bool g_camera_valid = false;
uint32_t g_world_end = 0;

// End of the world scene, its camera is still the current one
void __cdecl world_end()
{
    if (const auto scene = *reinterpret_cast<const uint32_t *>(0x00971F00); scene != 0) {
        std::memcpy(g_camera, reinterpret_cast<const void *>(scene + 0x18C), sizeof(g_camera));
        g_camera_valid = true;
    }
    reinterpret_cast<void(__cdecl *)()>(g_world_end)();
}

// metre = pixels of one metre there
bool to_screen(const ui::canvas &p, vec3 v, ui::vec2 &place, float &metre)
{
    const auto &m = g_camera;
    float q[4];
    for (int i = 0; i < 4; ++i) {
        q[i] = v.x * m[i] + v.y * m[4 + i] + v.z * m[8 + i] + m[12 + i];
    }
    if (!g_camera_valid || !(q[3] > 0.5f)) {
        return false;
    }
    place = {(q[0] / q[3] * 0.5f + 0.5f) * p.width, (0.5f - q[1] / q[3] * 0.5f) * p.height};
    metre = std::clamp(std::sqrt(m[1] * m[1] + m[5] * m[5] + m[9] * m[9]) / q[3] * p.height * 0.5f, 25 * p.u, 400 * p.u);
    return true;
}

constexpr uint32_t GREEN = 0xFF3DDC5B;
constexpr uint32_t EMPTY = 0xFF122B3A;

void plus(ui::canvas &p, ui::vec2 at, float half, uint32_t color)
{
    const float t = half * 0.36f;
    const float o = half * 0.22f;
    p.box(at.x - half - o, at.y - t - o, 2 * (half + o), 2 * (t + o), 0, ui::INK);
    p.box(at.x - t - o, at.y - half - o, 2 * (t + o), 2 * (half + o), 0, ui::INK);
    p.box(at.x - half, at.y - t, 2 * half, 2 * t, 0, color);
    p.box(at.x - t, at.y - half, 2 * t, 2 * half, 0, color);
}

// Strokes as drawn with a brush that run outwards
void rays(ui::canvas &p, ui::vec2 at, float inner, float outer, int count, float thickness, uint32_t color, float turn)
{
    for (int i = 0; i < count; ++i) {
        const float angle = turn + 6.2831853f * static_cast<float>(i) / static_cast<float>(count);
        const float far_end = outer * (i % 2 == 0 ? 1.0f : 0.72f);
        const ui::vec2 d{std::cos(angle), std::sin(angle)};
        p.line({at.x + d.x * inner, at.y + d.y * inner}, {at.x + d.x * far_end, at.y + d.y * far_end}, thickness, color);
    }
}

void draw_effects(ui::canvas &p, double now, float alpha)
{
    constexpr float HEAL = 0.9f;
    constexpr float FINISH = 0.5f;
    ui::vec2 at;
    float metre = 1;
    if (const float t = static_cast<float>(now - g_show.heal) / HEAL; t < 1 && to_screen(p, position_of(g.actor), at, metre)) {
        const float grow = 1 - (1 - t) * (1 - t);
        p.alpha = alpha * (1 - t);
        p.disc(at, metre * (0.5f + 0.9f * grow), GREEN, metre * (0.38f + 0.98f * grow));
        for (int i = 0; i < 5; ++i) {
            const float side = (static_cast<float>(i) - 2) * 0.32f;
            const float up = -0.7f + 1.7f * grow + 0.35f * static_cast<float>(i % 2);
            plus(p, {at.x + side * metre, at.y - up * metre}, metre * (i % 2 == 0 ? 0.13f : 0.09f), GREEN);
        }
    }
    if (const float t = static_cast<float>(now - g_show.finish) / FINISH; t < 1 && to_screen(p, g_show.place, at, metre)) {
        const float grow = 1 - (1 - t) * (1 - t) * (1 - t);
        p.alpha = alpha * (1 - t * t);
        rays(p, at, metre * (0.35f + 0.9f * grow), metre * (0.9f + 1.5f * grow), 14, metre * 0.13f * (1 - t) + 5 * p.u, ui::INK, 0.2f);
        rays(p, at, metre * (0.42f + 0.9f * grow), metre * (0.84f + 1.42f * grow), 14, metre * 0.09f * (1 - t) + 1 * p.u, ui::YELLOW, 0.2f);
        p.disc(at, metre * (0.4f + 1.2f * grow), ui::RED, metre * (0.28f + 1.26f * grow));
    }
}

}  // namespace

bool focus::in_fight()
{
    return g_cfg.enabled && g.actor != nullptr && g.actor == hero() && now_seconds() - g.last_call < 0.25 && g.fight > 0;
}

float focus::draw(ui::canvas &p, float x, float y, float width, float size, float alpha, bool motion)
{
    const double now = now_seconds();
    const float passed = std::clamp(static_cast<float>(now - g_show.last), 0.0f, 0.1f);
    g_show.last = now;
    const bool ours = g_cfg.enabled && g.actor != nullptr && g.actor == hero() && now - g.last_call < 0.25;
    if (!ours) {
        g_show.v = 0;
        return 0;
    }
    // Only in a fight and shortly after something has changed
    const bool fight = g.fight > 0;
    const bool wanted = fight || now - g_show.changed < 3 || now - g_show.refused < 1.5;
    g_show.v = std::clamp(g_show.v + passed * (wanted ? 6.0f : -2.0f), 0.0f, 1.0f);
    g_show.shown += (g.level - g_show.shown) * (1 - std::exp(-passed / 0.07f));
    draw_effects(p, now, alpha);
    if (g_show.v <= 0) {
        return 0;
    }

    const float u = p.u * size;
    const float w = (width - 100 * u) * 0.66f;
    const float h = 14 * u;
    y -= 5 * u;
    const float gap = 7 * u;
    const float half = (w - gap) * 0.5f;
    const float refused = static_cast<float>(now - g_show.refused);
    x += 100 * u;
    if (motion && refused < 0.3f) {
        x += std::sin(refused * 70) * (0.3f - refused) * 22 * u;
    }
    p.alpha = alpha * g_show.v;
    const int full = uses(g.level);
    const float flash = std::clamp(1 - static_cast<float>(now - g_show.ready) / 0.5f, 0.0f, 1.0f);
    for (int i = 0; i < 2; ++i) {
        const float left = x + static_cast<float>(i) * (half + gap);
        const float value = std::clamp(g_show.shown / USE - static_cast<float>(i), 0.0f, 1.0f);
        const bool ready = i < full;
        const bool fresh = flash > 0 && i == full - 1;
        if (fresh && motion) {
            p.misprint(left - 4 * u, y - 4 * u, half + 8 * u, h + 8 * u, ui::TILT, (2 + 6 * flash) * u);
        }
        p.box(left, y, half, h, ui::TILT, EMPTY);
        p.bar(left, y, half, h, ui::TILT, ready ? 1.0f : value, ready ? ui::YELLOW : ui::CYAN);
        if (fresh) {
            p.box(left, y, half, h, ui::TILT, ui::with_alpha(ui::PAPER, flash));
        }
        p.frame(left, y, half, h, ui::TILT, 4 * u, ui::INK);
    }

    // What it can be used for, only while it matters
    if (full > 0 && fight) {
        const float text = 22 * u;
        const float line = y + h * 0.5f + text * 0.35f;
        float left = x + w + 22 * u;
        void *damage = damage_interface_of(g.actor);
        if (const auto key = name_of(true); !key.empty() && damage != nullptr && full_health_of(damage) - health_of(damage) > 1) {
            rich_text::draw_key(p, key, left, line, text);
            left += rich_text::key_width(p, key, text) + 14 * u;
            plus(p, {left, y + h * 0.5f}, 9 * u, GREEN);
            left += 26 * u;
        }
        if (const auto key = name_of(false); !key.empty() && g.nearest != 0) {
            rich_text::draw_key(p, key, left, line, text);
            left += rich_text::key_width(p, key, text) + 16 * u;
            const ui::vec2 star{left, y + h * 0.5f};
            rays(p, star, 2 * u, 14 * u, 8, 5 * u, ui::INK, 0.3f);
            rays(p, star, 2 * u, 12 * u, 8, 2.5f * u, ui::YELLOW, 0.3f);
        }
    }
    return 30 * u * g_show.v;
}

// ---------------------------------------------------------------------------------------------

namespace {

bool has_focus()
{
    return g_cfg.enabled;
}

constexpr settings::option NO_KEY[] = {{"none", words<"none", "aucune", "keine", "ninguna", "nessuno">}};

constexpr settings::row ROWS[] = {
    settings::toggle(settings::GAME, SECTION, "Enabled", true, words<"Focus bar", "Barre de concentration", "Fokusleiste", "Barra de concentración", "Barra concentrazione">,
                     words<"Hits and dodges at the last moment fill it, use it to heal or for a finishing attack. Spider-Man and Peter.",
                           "Coups et esquives au dernier moment la remplissent, pour te soigner ou une attaque finale. Spider-Man et Peter.",
                           "Treffer und Ausweichen im letzten Moment füllen sie, nutze sie zum Heilen oder für einen Abschlussangriff. Spider-Man und Peter.",
                           "Los golpes y esquivas en el último momento la llenan; sirve para curarte o para un ataque final. Spider-Man y Peter.",
                           "Colpi e schivate all'ultimo momento la riempiono; serve per curarti o per un attacco finale. Spider-Man e Peter.">,
                     settings::NOW, &focus::reload),
    settings::only_if(settings::key(settings::CONTROLLER, SECTION, "HealKey", "1", true, NO_KEY,
                                    words<"Heal (keyboard)", "Se soigner (clavier)", "Heilen (Tastatur)", "Curarse (teclado)", "Curarsi (tastiera)">,
                                    words<"On the controller: d-pad down.", "Sur la manette : croix bas.", "Auf dem Controller: Steuerkreuz unten.", "En el mando: cruceta abajo.", "Sul controller: D-pad giù.">,
                                    settings::NOW, &focus::reload),
                      &has_focus),
    settings::only_if(settings::key(settings::CONTROLLER, SECTION, "FinishKey", "2", true, NO_KEY,
                                    words<"Finishing attack (keyboard)", "Attaque finale (clavier)", "Abschlussangriff (Tastatur)", "Ataque final (teclado)", "Attacco finale (tastiera)">,
                                    words<"On the controller: d-pad up near an enemy.", "Sur la manette : croix haut près d'un ennemi.", "Auf dem Controller: Steuerkreuz oben nahe bei einem Gegner.", "En el mando: cruceta arriba cerca de un enemigo.", "Sul controller: D-pad su vicino a un nemico.">,
                                    settings::NOW, &focus::reload),
                      &has_focus),
};

uint32_t call_target(uint32_t address)
{
    int32_t distance = 0;
    std::memcpy(&distance, reinterpret_cast<const void *>(address + 1), 4);
    return address + 5 + static_cast<uint32_t>(distance);
}

}  // namespace

void focus::reload()
{
    load_config();
    if (!g_cfg.enabled) {
        g.level = 0;
        g.fight = 0;
    }
}

void focus::patch()
{
    load_config();
    settings::add(ROWS);

    static constexpr uint8_t REPORT[]{0x8B, 0x8E, 0x34, 0x01, 0x00, 0x00, 0x8B, 0x10, 0x51, 0x8B, 0xC8, 0xFF, 0x52, 0x74};
    static constexpr uint8_t CONSTRUCTOR[]{0xC7, 0x06, 0x00, 0xD7, 0x87, 0x00};
    if (!modern_ini::bytes_match(0x004FE308, REPORT, sizeof(REPORT)) || !modern_ini::bytes_match(0x00441EDD, CONSTRUCTOR, sizeof(CONSTRUCTOR))) {
        log_line("unknown USM.exe, nothing changed");
        g_cfg.enabled = false;
        return;
    }

    auto *slot = reinterpret_cast<advance_t *>(0x0087D71C);
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &old)) {
        return;
    }
    g_advance = *slot;  // may already be the one of another module
    *slot = &advance;
    VirtualProtect(slot, sizeof(*slot), old, &old);

    SET_JUMP(0x004FE308, on_hit_hook);
    std::memset(reinterpret_cast<void *>(0x004FE30D), 0x90, 6);

    if (*reinterpret_cast<const uint8_t *>(0x0054E56D) == 0xE8) {
        g_world_end = call_target(0x0054E56D);
        REDIRECT(0x0054E56D, world_end);
    }
    log_line("ready: enabled %d, heal %s, finish %s", g_cfg.enabled ? 1 : 0, g_cfg.heal_button.c_str(), g_cfg.finish_button.c_str());
}
