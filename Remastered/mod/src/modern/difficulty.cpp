// Difficulty of the whole game: four levels, chosen for a new game and changed at any time in the options.
//
// AMAZING leaves every number of the game alone. The other levels scale
//   - damage to the hero and damage of the hero to others (same as more or less health of the enemies, but the health
//     bars and the thresholds in the boss scripts stay valid): damage_interface::apply_damage 0x004FDBD0
//   - healing, damage by scripts and the hunger of Venom: damage_interface::set_ifc_num 0x004CE940
//   - how long an attacker of a group keeps the others waiting: attack tokens, 0x006A04B0
//
// The level belongs to a savegame, whose format stays as it is: usm_difficulty.txt next to the exe holds the level
// together with date and play time of the savegame. A savegame without an entry is played as AMAZING.

#include "difficulty.h"

#include "language.h"
#include "rich_text.h"

#include "arena.h"
#include "battle_symbiote.h"
#include "controller.h"
#include "controller_ini.h"
#include "pad_names.h"
#include "pad_menu.h"
#include "ui_canvas.h"

#include "string_hash.h"
#include "utility.h"
#include "variable.h"
#include "settings_reload.h"
#include "../modapi/mod_events.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace {

using namespace difficulty;

constexpr const char *SECTION = "Difficulty";

int g_log = 0;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (g_log == 0) {
        return;
    }
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Difficulty] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename R, typename... Args>
R tcall(uint32_t address, uint32_t object, Args... args)
{
    using func_t = R(__fastcall *)(uint32_t, uint32_t, Args...);
    return reinterpret_cast<func_t>(address)(object, 0, args...);
}

template <typename R, typename... Args>
R vcall(uint32_t object, uint32_t offset, Args... args)
{
    return tcall<R>(mem<uint32_t>(mem<uint32_t>(object) + offset), object, args...);
}

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

uint32_t language()
{
    return var<uint32_t>(0x0096B430);
}

// ---------------------------------------------------------------------------------------------
// Levels

struct level_t {
    const char *name;
    language::phrase text;
};

constexpr level_t LEVELS[LEVEL_COUNT] = {
    {"FRIENDLY", words<"For the story: you take less damage, enemies go down sooner and wait longer.",
                       "Pour l'histoire : moins de dégâts, des ennemis plus faibles et plus patients.",
                       "Für die Geschichte: weniger Schaden, Gegner fallen schneller und warten länger.",
                       "Para la historia: menos daño, enemigos más débiles y más pacientes.",
                       "Per la storia: meno danni, nemici più deboli e più pazienti.">},
    {"AMAZING", words<"The original game. Nothing is changed.", "Le jeu original. Rien ne change.",
                      "Das Originalspiel. Nichts wird verändert.", "El juego original. Nada cambia.",
                      "Il gioco originale. Non cambia nulla.">},
    {"SPECTACULAR", words<"Enemies hit harder, last longer and attack more often. Healing is worth less.",
                          "Les ennemis frappent plus fort, résistent plus et attaquent plus souvent. Les soins sont moins efficaces.",
                          "Gegner schlagen härter zu, halten mehr aus und greifen öfter an. Heilung bringt weniger.",
                          "Los enemigos pegan más fuerte, aguantan más y atacan más a menudo. La curación es menos eficaz.",
                          "I nemici colpiscono più forte, resistono di più e attaccano più spesso. Le cure sono meno efficaci.">},
    {"ULTIMATE", words<"Two hits too many and it is over. For those who know every punch.",
                       "Deux coups de trop et c'est fini. Pour ceux qui connaissent tous les coups.",
                       "Zwei Treffer zu viel und es ist vorbei. Für alle, die jeden Schlag kennen.",
                       "Dos golpes de más y se acabó. Para quienes conocen cada puñetazo.",
                       "Due colpi di troppo ed è finita. Per chi conosce ogni pugno.">},
};

enum factor_id { HERO_DAMAGE, ENEMY_HEALTH, HEALING, HUNGER, ATTACK_INTERVAL, FACTOR_COUNT };

struct factor_t {
    const char *key;
    float values[LEVEL_COUNT];
};

factor_t g_factors[FACTOR_COUNT] = {
    {"HeroDamage", {0.6f, 1, 1.4f, 2.0f}},
    {"EnemyHealth", {0.75f, 1, 1.3f, 1.6f}},
    {"Healing", {1.5f, 1, 0.8f, 0.6f}},
    {"VenomHunger", {0.6f, 1, 1.3f, 1.7f}},
    {"AttackInterval", {1.4f, 1, 0.75f, 0.55f}},
};

int g_level = AMAZING;
int g_default = AMAZING;
int g_test_level = -1;
bool g_test_in_arena = false;

bool in_arena()
{
    return arena::is_session() && !g_test_in_arena;
}

float factor(factor_id id)
{
    return g_factors[id].values[level()];
}

// ---------------------------------------------------------------------------------------------
// State of the game

uint32_t game()
{
    return var<uint32_t>(0x009682E0);
}

uint32_t world()
{
    return var<uint32_t>(0x0095C770);
}

uint32_t save_games()
{
    return game() != 0 ? mem<uint32_t>(game() + 0xC0) : 0;
}

uint32_t hero()
{
    return world() != 0 && mem<int>(world() + 0x238) > 0 ? mem<uint32_t>(world() + 0x230) : 0;
}

bool hero_is_venom()
{
    const char *name = world() != 0 ? mem<const char *>(world() + 0x3E8) : nullptr;
    return name != nullptr && (_stricmp(name, "venom") == 0 || _stricmp(name, "venom_spider") == 0);
}

double now_seconds()
{
    return static_cast<double>(GetTickCount64()) * 0.001;
}

uint32_t front_end()
{
    return var<uint32_t>(0x00937B20);
}

bool main_menu_is_open()
{
    return front_end() != 0 && tcall<bool>(0x0060C230, front_end());
}

// The list of the main menu, 0 = something else is shown or it is moving
uint32_t free_main_menu()
{
    constexpr uint32_t LIST_TABLE = 0x008946F8;
    if (!main_menu_is_open()) {
        return 0;
    }
    const auto menus = mem<uint32_t>(front_end() + 4);
    const auto index = mem<int>(front_end() + 0xC);
    const auto menu = menus != 0 && index >= 0 && index < 5 ? mem<uint32_t>(menus + static_cast<uint32_t>(index) * 4) : 0;
    if (menu == 0 || mem<uint32_t>(menu) != LIST_TABLE) {
        return 0;
    }
    const auto a = mem<uint32_t>(menu + 0xE4);
    const auto b = mem<uint32_t>(menu + 0xE8);
    return a != 0 && b != 0 && !mem<bool>(a + 0x2D) && !mem<bool>(b + 0x2D) ? menu : 0;
}

// ---------------------------------------------------------------------------------------------
// Levels of the savegames

constexpr int SLOT_COUNT = 3;
constexpr size_t ENTRIES_PER_SLOT = 6;  // older ones stay for a savegame that could not be written or was put back

using mark_t = std::array<uint32_t, 4>;  // date and time of saving, play time

struct entry_t {
    int slot = 0;
    int level = AMAZING;
    mark_t mark{};
    uint32_t playthrough = 0;  // 0 = from before there were numbers
};

std::vector<entry_t> g_entries;  // the newest ones at the end
int g_slot = -1;                 // savegame of the running game, -1 = new game that was never saved

std::string list_path()
{
    return modern_ini::exe_dir() + "usm_difficulty.txt";
}

bool read_mark(int slot, mark_t &mark)
{
    const auto saves = save_games();
    if (saves == 0 || slot < 0 || slot >= SLOT_COUNT || !mem<bool>(saves + 0x4BC + static_cast<uint32_t>(slot))) {
        return false;
    }
    std::memcpy(mark.data(), reinterpret_cast<const void *>(saves + 0x28C + static_cast<uint32_t>(slot) * 0x3C), sizeof(mark));
    return true;
}

void load_entries()
{
    FILE *file = std::fopen(list_path().c_str(), "r");
    if (file == nullptr) {
        return;
    }
    char line[160];
    while (std::fgets(line, sizeof(line), file) != nullptr && g_entries.size() < 100) {
        entry_t e;
        char text[24]{};
        unsigned m[4]{};
        unsigned run = 0;
        if (std::sscanf(line, "%d|%23[A-Z]|%x-%x-%x-%x|%u", &e.slot, text, &m[0], &m[1], &m[2], &m[3], &run) < 6 || e.slot < 0 || e.slot >= SLOT_COUNT) {
            continue;
        }
        std::copy(std::begin(m), std::end(m), e.mark.begin());
        e.playthrough = run;
        for (int i = 0; i < LEVEL_COUNT; ++i) {
            if (std::strcmp(text, LEVELS[i].name) == 0) {
                e.level = i;
                g_entries.push_back(e);
            }
        }
    }
    std::fclose(file);
}

void write_entries()
{
    const auto part = list_path() + ".tmp";
    FILE *file = std::fopen(part.c_str(), "w");
    bool ok = file != nullptr;
    if (file != nullptr) {
        for (const auto &e : g_entries) {
            ok = std::fprintf(file, "%d|%s|%x-%x-%x-%x|%u\n", e.slot, LEVELS[e.level].name, static_cast<unsigned>(e.mark[0]), static_cast<unsigned>(e.mark[1]),
                              static_cast<unsigned>(e.mark[2]), static_cast<unsigned>(e.mark[3]), static_cast<unsigned>(e.playthrough)) > 0 && ok;
        }
        ok = std::fclose(file) == 0 && ok;
    }
    if (!ok || MoveFileExA(part.c_str(), list_path().c_str(), MOVEFILE_REPLACE_EXISTING) == 0) {
        DeleteFileA(part.c_str());
        log_line("usm_difficulty.txt could not be written");
    }
}

int stored_level(int slot)
{
    mark_t mark;
    if (read_mark(slot, mark)) {
        for (auto e = g_entries.rbegin(); e != g_entries.rend(); ++e) {
            if (e->slot == slot && e->mark == mark) {
                return e->level;
            }
        }
        // Played on without this module: the newest entry of the same playthrough, a new game in the slot has none
        const auto run = mod_events::playthrough_of(slot);
        for (auto e = g_entries.rbegin(); e != g_entries.rend(); ++e) {
            if (e->slot == slot && run != 0 && (e->playthrough != 0 ? e->playthrough : mod_events::first_playthrough_of(slot)) == run) {
                return e->level;
            }
        }
    }
    return -1;
}

void store_level(int slot, int new_level, uint32_t run)
{
    mark_t mark;
    if (!read_mark(slot, mark)) {
        return;
    }
    const auto same = [&](const entry_t &e) { return e.slot == slot && e.mark == mark; };
    g_entries.erase(std::remove_if(g_entries.begin(), g_entries.end(), same), g_entries.end());
    g_entries.push_back({slot, new_level, mark, run});
    const auto of_slot = [slot](const entry_t &e) { return e.slot == slot; };
    while (static_cast<size_t>(std::count_if(g_entries.begin(), g_entries.end(), of_slot)) > ENTRIES_PER_SLOT) {
        g_entries.erase(std::find_if(g_entries.begin(), g_entries.end(), of_slot));
    }
    write_entries();
}

// The savegame "continue" takes, -1 = none
int recent_slot()
{
    const auto saves = save_games();
    const int slot = saves != 0 ? tcall<int>(0x00573640, saves) : -1;
    return slot >= 0 && slot < SLOT_COUNT ? slot : -1;
}

// In the main menu the options show and change the level of the savegame that "continue" takes.
int edited_level()
{
    if (g_test_level >= 0) {
        return g_test_level;
    }
    if (main_menu_is_open()) {
        if (const int slot = recent_slot(); slot >= 0) {
            const int stored = stored_level(slot);
            return stored >= 0 ? stored : static_cast<int>(AMAZING);
        }
    }
    return g_level;
}

void edit_level(int new_level)
{
    if (g_test_level >= 0) {
        g_test_level = new_level;
        log_line("TestLevel: %s", LEVELS[new_level].name);
        return;
    }
    const bool menu = main_menu_is_open();
    const int slot = menu ? recent_slot() : g_slot;
    if (!menu || slot < 0) {
        g_level = new_level;
    }
    // The arena puts a savegame of its own into a slot.
    if (!arena::is_session()) {
        store_level(slot, new_level, mod_events::playthrough_of(slot));
    }
    log_line("options: %s, savegame %d%s", LEVELS[new_level].name, slot, menu ? ", main menu" : "");
}

// Without any savegame the choice in the options counts.
int suggested_level()
{
    return recent_slot() < 0 && g_slot < 0 ? g_level : g_default;
}

void begin_new_game(int new_level)
{
    g_level = new_level;
    g_slot = -1;
    log_line("new game: %s", LEVELS[g_level].name);
}

extern "C" [[gnu::used]] void __cdecl difficulty_on_loaded(int slot)
{
    if (arena::is_session()) {
        log_line("loaded by the arena, original values");
        return;
    }
    const int stored = stored_level(slot);
    g_slot = slot;
    g_level = stored >= 0 ? stored : static_cast<int>(AMAZING);
    log_line("savegame %d loaded: %s%s", slot, LEVELS[g_level].name, stored >= 0 ? "" : " (no entry)");
}

extern "C" [[gnu::used]] void __cdecl difficulty_on_saved(int slot)
{
    if (arena::is_session()) {
        return;
    }
    g_slot = slot;
    store_level(slot, g_level, mod_events::playthrough_saved(slot));
    log_line("savegame %d saved: %s", slot, LEVELS[g_level].name);
}

// Both take the place of "mov [ebp+0x4B8], ebx" at the end of loading and saving.
[[gnu::naked, gnu::noipa]] void loaded_hook()
{
    asm("mov dword ptr [ebp + 0x4B8], ebx\n\t"
        "pushfd\n\t"
        "pushad\n\t"
        "cld\n\t"
        "push ebx\n\t"
        "call _difficulty_on_loaded\n\t"
        "add esp, 4\n\t"
        "popad\n\t"
        "popfd\n\t"
        "ret");
}

[[gnu::naked, gnu::noipa]] void saved_hook()
{
    asm("mov dword ptr [ebp + 0x4B8], ebx\n\t"
        "pushfd\n\t"
        "pushad\n\t"
        "cld\n\t"
        "push ebx\n\t"
        "call _difficulty_on_saved\n\t"
        "add esp, 4\n\t"
        "popad\n\t"
        "popfd\n\t"
        "ret");
}

// ---------------------------------------------------------------------------------------------
// Damage

constexpr uint32_t APPLY_DAMAGE = 0x004FDBD0;
constexpr float INSTANT_KILL = 1000;  // the game kills with 100000

using damage_t = int(__fastcall *)(uint32_t, uint32_t, uint32_t, float, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                   uint32_t, uint32_t, uint32_t);

// The first instructions of the original, then on with the rest
[[gnu::naked, gnu::noipa]] void original_damage()
{
    asm("sub esp, 0x10\n\t"
        "push ebx\n\t"
        "mov ebx, dword ptr [esp + 0x20]\n\t"
        "push 0x004FDBD8\n\t"  // APPLY_DAMAGE + 8
        "ret");
}

// Whoever threw the thing, as at 0x004FDD64
uint32_t owner_of(uint32_t attacker)
{
    if (attacker != 0 && (vcall<uint32_t>(attacker, 0xDC) & 0xFF) != 0) {
        const auto owner = vcall<uint32_t>(attacker, 0x2DC);
        return owner != 0 ? owner : attacker;
    }
    return attacker;
}

int __fastcall apply_damage(uint32_t self, uint32_t, uint32_t attacker, float damage, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6, uint32_t a7,
                            uint32_t a8, uint32_t a9, uint32_t a10, uint32_t a11, uint32_t a12, uint32_t a13)
{
    const auto original = reinterpret_cast<damage_t>(original_damage);
    const auto target = mem<uint32_t>(self + 4);
    const auto player = hero();
    float scaled = damage;
    const char *kind = nullptr;
    if (player != 0 && target != 0 && damage > 0 && damage < INSTANT_KILL && !in_arena() && (level() != AMAZING || g_log != 0)) {
        if (target == player) {
            kind = "hero hit";
            scaled = damage * factor(HERO_DAMAGE);
        } else if (owner_of(attacker) == player && vcall<uint32_t>(target, 0x48) != 0) {
            kind = "enemy hit";
            scaled = damage / factor(ENEMY_HEALTH);
        }
    }
    const float before = mem<float>(self + 0x1FC);
    const int result = original(self, 0, attacker, scaled, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13);
    if (kind != nullptr) {
        log_line("%s: %s, raw %.2f, factor %.3f, result %.2f, health %.1f -> %.1f of %.1f, type %u", LEVELS[level()].name, kind, static_cast<double>(damage),
                 static_cast<double>(scaled / damage), static_cast<double>(scaled), static_cast<double>(before), static_cast<double>(mem<float>(self + 0x1FC)),
                 static_cast<double>(mem<float>(self + 0x204)), static_cast<unsigned>(a3));
    }
    return result;
}

// ---------------------------------------------------------------------------------------------
// Healing, hunger and damage by scripts. Scripts read the health and set the new value.

constexpr uint32_t SET_NUMBER = 0x004CE940;
constexpr float SCRIPT_DAMAGE = 6;  // larger losses are part of the story

void log_health(const char *kind, float delta, float scaled, float old_value)
{
    // Venom feeds a little in every frame
    static double s_last = 0;
    if (g_log == 0 || (g_log < 2 && std::abs(delta) < 0.99f && now_seconds() - s_last < 1)) {
        return;
    }
    s_last = now_seconds();
    log_line("%s: %s, raw %+.2f, factor %.3f, result %+.2f, health was %.1f", LEVELS[level()].name, kind, static_cast<double>(delta),
             static_cast<double>(scaled / delta), static_cast<double>(scaled), static_cast<double>(old_value));
}

bool __fastcall set_number(uint32_t self, uint32_t, const uint32_t *key, float value, uint32_t flag)
{
    constexpr uint32_t HIT_POINTS = to_hash("HIT_POINTS");
    const auto player = hero();
    const float before = player != 0 ? mem<float>(self + 0x1FC) : 0;
    const bool is_hunger = player != 0 && mem<uint32_t>(self + 4) == player && key != nullptr && key[0] == HIT_POINTS && hero_is_venom() &&
                           std::abs(value - before + 1) < 0.01f;
    if (player != 0 && mem<uint32_t>(self + 4) == player && key != nullptr && key[0] == HIT_POINTS && !in_arena() && (level() != AMAZING || g_log != 0)) {
        const float old_value = mem<float>(self + 0x1FC);
        const float most = mem<float>(self + 0x204);
        const float delta = value - old_value;
        // Exactly the maximum = full health after a mission or a new start, 0 = killed by the script
        if (old_value > 0 && value > 0 && std::abs(value - most) > 0.01f && std::abs(delta) > 0) {
            float scaled = delta;
            const char *kind = nullptr;
            if (delta > 0) {
                kind = "healing";
                scaled = delta * factor(HEALING);
            } else if (delta >= -SCRIPT_DAMAGE) {
                const bool hunger = hero_is_venom() && std::abs(delta + 1) < 0.01f;
                kind = hunger ? "hunger" : "script damage";
                scaled = delta * factor(hunger ? HUNGER : HERO_DAMAGE);
            }
            if (kind != nullptr) {
                log_health(kind, delta, scaled, old_value);
                if (level() != AMAZING) {
                    value = old_value + scaled;
                }
            }
        }
    }
    if (is_hunger) {
        battle_symbiote::add_hunger((before - value) / std::max(mem<float>(self + 0x204) - mem<float>(self + 0x200), 1.0f));  // no wound for the battle damage
    }
    return (tcall<uint32_t>(SET_NUMBER, self, key, value, flag) & 0xFF) != 0;
}

// ---------------------------------------------------------------------------------------------
// Groups attack one after the other: who strikes holds a token for a while (6 s), then it is free for the next one.

constexpr uint32_t REDEEM_CALL = 0x0047749E;
constexpr uint32_t REDEEM_TOKEN = 0x006A04B0;

uint32_t __cdecl redeem_token(uint32_t soldier)
{
    const auto token = soldier != 0 ? mem<uint32_t>(soldier + 0x20) : 0;
    const bool fresh = token != 0 && !mem<bool>(token + 0x10);
    const auto result = reinterpret_cast<uint32_t(__cdecl *)(uint32_t)>(REDEEM_TOKEN)(soldier);
    if (fresh && mem<uint32_t>(soldier + 0x20) == token && hero() != 0 && mem<uint32_t>(token + 4) == mem<uint32_t>(hero() + 0x1C) && !in_arena()) {
        const float before = mem<float>(token + 0xC);
        const float scale = factor(ATTACK_INTERVAL);
        if (level() != AMAZING) {
            mem<float>(token + 0xC) = before * scale;
        }
        log_line("%s: attack, raw %.2f s, factor %.3f, result %.2f s", LEVELS[level()].name, static_cast<double>(before), static_cast<double>(scale),
                 static_cast<double>(before * scale));
    }
    return result;
}

// ---------------------------------------------------------------------------------------------
// Entry in the options, third tab. Same way as look_menu.cpp, which is in the second one.

struct item_list {
    int allocator;
    void **begin;
    void **end;
    void **capacity;
};
static_assert(sizeof(item_list) == 0x10);

using item_callback = void(__cdecl *)(uint32_t item, int message, void *user);

constexpr uint32_t ITEM_DIALOG = 0x1C;
constexpr uint32_t ITEM_CALLBACK = 0x48;
constexpr uint32_t ITEM_USER = 0x4C;
constexpr uint32_t ITEM_VISIBLE = 0x51;
constexpr uint32_t ITEM_SELECTED = 0xAC;
constexpr int MESSAGE_CLICK = 2;
constexpr int UNUSED_SELECTOR_ID = 0x18;  // steps to the next value with a sound, has no setting of the game

constexpr uint32_t CONTROL_ITEMS = 0x00966FD4;
constexpr uint32_t CONTROL_SELECTABLE = 0x0096600C;

constexpr uint32_t ADD_LAST_CALL = 0x005A94CE;  // appends "back" to the selectable rows of the tab
constexpr uint32_t PUSH_BACK = 0x005B6330;
constexpr uint32_t LEFT_CALL = 0x005B73AA;
constexpr uint32_t RIGHT_CALL = 0x005B74A3;
constexpr uint32_t PLAY_SOUND = 0x0060B960;

uint32_t g_item = 0;
uint32_t g_left = PLAY_SOUND;
uint32_t g_right = PLAY_SOUND;

void show_level(int shown)
{
    tcall<void>(0x0059E4C0, g_item, shown);
}

void __cdecl on_item_event(uint32_t item, int message, void *user)
{
    const bool ours = item != 0 && item == g_item && message == MESSAGE_CLICK && mem<bool>(item + ITEM_VISIBLE);
    if (ours) {
        show_level(edited_level());
    }
    reinterpret_cast<item_callback>(0x005A4080)(item, message, user);
    if (ours) {
        edit_level(std::clamp(mem<int>(item + ITEM_SELECTED), 0, LEVEL_COUNT - 1));
    }
}

void step_current(int direction)
{
    if (g_item == 0 || var<uint32_t>(0x0096192C) != g_item || var<uint32_t>(0x00961928) != CONTROL_SELECTABLE || !mem<bool>(g_item + ITEM_VISIBLE)) {
        return;
    }
    const int next = (edited_level() + direction + LEVEL_COUNT) % LEVEL_COUNT;
    show_level(next);
    edit_level(next);
}

using play_sound_t = void *(__cdecl *)(void *, uint32_t, uint32_t, uint32_t);

void *__cdecl on_left(void *result, uint32_t name, uint32_t volume, uint32_t pitch)
{
    step_current(-1);
    return reinterpret_cast<play_sound_t>(g_left)(result, name, volume, pitch);
}

void *__cdecl on_right(void *result, uint32_t name, uint32_t volume, uint32_t pitch)
{
    step_current(1);
    return reinterpret_cast<play_sound_t>(g_right)(result, name, volume, pitch);
}

uint32_t create_item(uint32_t dialog)
{
    static constexpr const char *LABELS[]{"Difficulty", "Difficult\xE9", "Schwierigkeit", "Dificultad", "Difficolt\xE0"};
    static constexpr const char *VALUES[LEVEL_COUNT]{"Friendly", "Amazing", "Spectacular", "Ultimate"};
    const auto allocate = reinterpret_cast<void *(__cdecl *)(size_t)>(0x00822046);

    // The constructor frees the list with the delete of the game.
    item_list values{};
    values.begin = static_cast<void **>(allocate(sizeof(VALUES)));
    const auto memory = reinterpret_cast<uint32_t>(allocate(0xB0));
    if (values.begin == nullptr || memory == 0) {
        return 0;
    }
    std::memcpy(values.begin, VALUES, sizeof(VALUES));
    values.end = values.begin + LEVEL_COUNT;
    values.capacity = values.end;

    using constructor = uint32_t(__fastcall *)(uint32_t, uint32_t, uint32_t, int, const char *, item_list, int, int);
    const auto item = reinterpret_cast<constructor>(0x005A3260)(memory, 0, dialog, UNUSED_SELECTOR_ID, "data\\packs\\select_btn.dat", values, edited_level(), 0x32);
    vcall<void>(item, 0x2C, LABELS[language() < std::size(LABELS) ? language() : 0]);
    vcall<void>(item, 0x24, 0x13, 0x140, 0x259, 0x1D);  // free place between the camera and "advanced"
    mem<item_callback>(item + ITEM_CALLBACK) = on_item_event;
    mem<void *>(item + ITEM_USER) = nullptr;
    vcall<void>(item, 0x18, 0);
    vcall<void>(item, 0x4C, 0);
    vcall<void>(item, 0x34, 0xFFE6823Fu);
    vcall<void>(item, 0x38, 0xFFE6D03Fu);
    vcall<void>(item, 0x44, 1.25f, 1.25f);
    return item;
}

void __fastcall add_last_row(uint32_t list, uint32_t, void **row)
{
    // The dialog is built anew every time and deletes its rows.
    g_item = 0;
    if (const auto camera_row = var<uint32_t>(0x00961938); camera_row != 0 && list == CONTROL_SELECTABLE) {
        g_item = create_item(mem<uint32_t>(camera_row + ITEM_DIALOG));
    }
    if (g_item != 0) {
        tcall<void>(PUSH_BACK, CONTROL_ITEMS, &g_item);
        tcall<void>(PUSH_BACK, CONTROL_SELECTABLE, &g_item);
        auto &rows = var<item_list>(CONTROL_SELECTABLE);
        if (rows.end - rows.begin >= 2) {
            std::swap(rows.end[-1], rows.end[-2]);  // before "advanced"
        }
    }
    tcall<void>(PUSH_BACK, list, row);
}

// ---------------------------------------------------------------------------------------------
// Page before a new game

enum key_id { KEY_UP, KEY_DOWN, KEY_OK, KEY_BACK, KEY_CLICK, KEY_COUNT };
enum { PLACE_NONE = -1, PLACE_BACK = 100 };

struct area_t {
    float x0, y0, x1, y1;
    int place;
};

struct page_t {
    bool open = false;
    bool free = false;    // the keys that opened the page were let go
    int selected = AMAZING;
    int decided = PLACE_NONE;  // level or PLACE_BACK
    double since = 0;     // of the last change of the state
};

page_t g_page;
std::vector<area_t> g_areas;
float g_pointer_x = -1;  // 0..1
float g_pointer_y = -1;
double g_pointer_moved = -100;
bool g_ask = true;
int g_test_page = -1;

constexpr uint32_t SELECTED = 0x104;
constexpr int NEW_GAME = 1;
constexpr uint32_t ON_UP = 0x00894734;
constexpr uint32_t ON_DOWN = 0x00894738;
constexpr uint32_t ON_CROSS = 0x00894744;

using menu_event_t = void(__fastcall *)(uint32_t, uint32_t, int);
menu_event_t g_on_up = nullptr;
menu_event_t g_on_down = nullptr;
menu_event_t g_on_cross = nullptr;

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_step = 0;
uint32_t g_picture = 0;

using hit_t = int(__fastcall *)(void *, uint32_t, void **, int, int, int, int);
uint32_t g_hit[2]{};

void open_page()
{
    g_page = {};
    g_page.open = true;
    g_page.selected = suggested_level();
    g_page.since = now_seconds();
    log_line("page opened");
}

void __fastcall on_up(uint32_t menu, uint32_t, int device)
{
    if (!g_page.open) {
        g_on_up(menu, 0, device);
    }
}

void __fastcall on_down(uint32_t menu, uint32_t, int device)
{
    if (!g_page.open) {
        g_on_down(menu, 0, device);
    }
}

void __fastcall on_cross(uint32_t menu, uint32_t, int device)
{
    if (g_page.open) {
        return;
    }
    if (mem<int16_t>(menu + SELECTED) == NEW_GAME && !arena::menu_selected() && !arena::is_session()) {
        if (g_ask && menu == free_main_menu() && ui::ready(ui::device())) {
            open_page();
            return;
        }
        begin_new_game(suggested_level());
    }
    g_on_cross(menu, 0, device);
}

// The menu below the page does not see the pointer.
template <int INDEX>
int __fastcall hit_entry(void *cursor, uint32_t, void **texts, int count, int right, int start, int left)
{
    return g_page.open ? -1 : reinterpret_cast<hit_t>(g_hit[INDEX])(cursor, 0, texts, count, right, start, left);
}

struct input_t {
    bool pressed[KEY_COUNT]{};
    bool any = false;
};

input_t read_input()
{
    static bool s_down[KEY_COUNT]{};
    const auto window = var<HWND>(0x00971F98);
    const bool front = window != nullptr && GetForegroundWindow() == window;
    const auto key = [front](int code) { return front && (GetAsyncKeyState(code) & 0x8000) != 0; };
    bool down[KEY_COUNT]{};
    down[KEY_UP] = key(VK_UP) || key('W') || pad_menu_down(menu_direction::up);
    down[KEY_DOWN] = key(VK_DOWN) || key('S') || pad_menu_down(menu_direction::down);
    down[KEY_OK] = key(VK_RETURN) || key(VK_SPACE) || gamepad_button_down("cross");
    down[KEY_BACK] = key(VK_ESCAPE) || key(VK_BACK) || gamepad_button_down("circle");
    down[KEY_CLICK] = key(VK_LBUTTON);

    input_t in;
    for (int i = 0; i < KEY_COUNT; ++i) {
        in.pressed[i] = down[i] && !s_down[i];
        in.any = in.any || down[i];
        s_down[i] = down[i];
    }

    static pad_menu_repeat s_repeat;
    const int held = down[KEY_UP] ? KEY_UP : down[KEY_DOWN] ? KEY_DOWN : -1;
    if (s_repeat.step(held, now_seconds())) {
        in.pressed[held] = true;
    }

    POINT point{};
    RECT client{};
    if (front && GetCursorPos(&point) != 0 && ScreenToClient(window, &point) != 0 && GetClientRect(window, &client) != 0 && client.right > 0 && client.bottom > 0) {
        const float x = static_cast<float>(point.x) / static_cast<float>(client.right);
        const float y = static_cast<float>(point.y) / static_cast<float>(client.bottom);
        if (std::abs(x - g_pointer_x) + std::abs(y - g_pointer_y) > 0.0005f) {
            g_pointer_moved = g_pointer_x < 0 ? -100 : now_seconds();
            g_pointer_x = x;
            g_pointer_y = y;
        }
    }
    return in;
}

int place_under_pointer()
{
    for (const auto &a : g_areas) {
        if (g_pointer_x >= a.x0 && g_pointer_x < a.x1 && g_pointer_y >= a.y0 && g_pointer_y < a.y1) {
            return a.place;
        }
    }
    return PLACE_NONE;
}

void decide(int place)
{
    g_page.decided = place;
    g_page.since = now_seconds();
}

void use_page()
{
    static double s_last_moved = -100;
    const auto in = read_input();
    const double waited = now_seconds() - g_page.since;
    if (!main_menu_is_open()) {
        g_page.open = false;
        return;
    }

    // Waits for free keys, otherwise the game would see them
    if (g_page.decided != PLACE_NONE) {
        if (in.any && waited < 1.5) {
            return;
        }
        const auto menu = free_main_menu();
        if (g_page.decided != PLACE_BACK && menu == 0 && waited < 3) {
            return;
        }
        g_page.open = false;
        if (g_page.decided == PLACE_BACK || menu == 0) {
            log_line("page closed");
            return;
        }
        begin_new_game(g_page.decided);
        mem<int16_t>(menu + SELECTED) = NEW_GAME;
        g_on_cross(menu, 0, 0);
        return;
    }

    if (g_test_page >= 0 && g_test_page < LEVEL_COUNT && waited > 3) {
        g_page.selected = g_test_page;
        g_test_page = -1;
        decide(g_page.selected);
        return;
    }
    if (!g_page.free) {
        g_page.free = !in.any;
        return;
    }

    const int place = place_under_pointer();
    if (g_pointer_moved > s_last_moved && place >= 0 && place < LEVEL_COUNT) {
        g_page.selected = place;
    }
    s_last_moved = g_pointer_moved;
    if (in.pressed[KEY_UP]) {
        g_page.selected = (g_page.selected + LEVEL_COUNT - 1) % LEVEL_COUNT;
    } else if (in.pressed[KEY_DOWN]) {
        g_page.selected = (g_page.selected + 1) % LEVEL_COUNT;
    } else if (in.pressed[KEY_OK]) {
        decide(g_page.selected);
    } else if (in.pressed[KEY_BACK]) {
        decide(PLACE_BACK);
    } else if (in.pressed[KEY_CLICK] && place != PLACE_NONE) {
        decide(place);
    }
}

void add_area(const ui::canvas &c, float x, float y, float w, float h, int place)
{
    g_areas.push_back({x / c.width, y / c.height, (x + w) / c.width, (y + h) / c.height, place});
}

void draw_page(ui::canvas &c)
{
    const float u = c.u;
    const float margin = ui::standard_margin(c.width, c.height) + 24 * u;
    const float w = std::min(c.width - 2 * margin, 1720 * u);
    const float left = (c.width - w) * 0.5f;

    c.box(0, 0, c.width, c.height, 0, ui::NIGHT);
    c.dots(0, c.height * 0.45f, c.width, c.height * 0.55f, 0, 0x00000000, ui::NIGHT_DOTS, 22 * u, false);
    c.box(-c.height * ui::TILT, 0, c.height * ui::TILT + 26 * u, c.height, ui::TILT, ui::RED);
    c.title(tr<"DIFFICULTY", "DIFFICULTÉ", "SCHWIERIGKEIT", "DIFICULTAD", "DIFFICOLTÀ">(), left, 124 * u, 112 * u, 5 * u);

    const float h = 146 * u;
    for (int i = 0; i < LEVEL_COUNT; ++i) {
        const float x = left + 14 * u;
        const float y = (196 + static_cast<float>(i) * 178) * u;
        const float row = w - 28 * u;
        const bool chosen = i == g_page.selected;
        if (chosen) {
            c.misprint(x, y, row, h, ui::TILT, 7 * u);
            c.panel(x, y, row, h, ui::TILT, ui::RED, false);
            c.dots(x + row * 0.66f, y + 2 * u, row * 0.34f - 2 * u, h - 4 * u, ui::TILT, ui::RED, ui::RED_DARK, 12 * u, true);
        } else {
            c.panel(x, y, row, h, ui::TILT, ui::NIGHT_LIGHT, false);
        }
        c.text(ui::FONT_TEXT, LEVELS[i].name, x + 44 * u, y + 66 * u, 56 * u, chosen ? ui::PAPER : ui::MUTED);
        const char *text = LEVELS[i].text.get();
        const float room = row - 90 * u;
        const float width = c.text_width(ui::FONT_NARROW, text, 33 * u);
        c.text(ui::FONT_NARROW, text, x + 40 * u, y + 115 * u, 33 * u * std::min(1.0f, room / std::max(width, 1.0f)), chosen ? ui::PAPER : ui::MUTED);
        // Webs like stars: 1 to 4
        for (int k = 0; k < LEVEL_COUNT; ++k) {
            c.symbol(ui::SYM_SPIDER, {x + row - (50 + static_cast<float>(LEVEL_COUNT - 1 - k) * 56) * u, y + 46 * u}, 22 * u,
                     ui::with_alpha(k <= i ? (chosen ? ui::YELLOW : ui::MUTED) : ui::INK, k <= i ? 1.0f : 0.45f));
        }
        add_area(c, x, y, row, h, i);
    }

    const char *back = tr<"BACK", "RETOUR", "ZURÜCK", "ATRÁS", "INDIETRO">();
    const float bw = c.text_width(ui::FONT_TEXT, back, 32 * u) + 50 * u;
    c.panel(left + 8 * u, c.height - 84 * u, bw, 52 * u, ui::TILT, ui::NIGHT_LIGHT, false);
    c.text(ui::FONT_TEXT, back, left + 8 * u + bw * 0.5f, c.height - 47 * u, 32 * u, ui::PAPER, 0.5f);
    add_area(c, left, c.height - 84 * u, bw, 52 * u, PLACE_BACK);
    c.text(ui::FONT_NARROW, tr<"You can change this at any time in the options.", "Modifiable à tout moment dans les options.", "Jederzeit in den Optionen änderbar.", "Puedes cambiarlo cuando quieras en las opciones.", "Puoi cambiarlo in ogni momento nelle opzioni.">(), left + bw + 46 * u,
           c.height - 46 * u, 30 * u, ui::MUTED);

    gamepad_usage usage{};
    const std::string hint =
        gamepad_last_used(usage) ? tr<"Cross / A: start     Circle / B: back", "Croix / A : jouer     Rond / B : retour", "Kreuz / A: Start     Kreis / B: zurück", "Cruz / A: empezar     Círculo / B: atrás", "Croce / A: inizia     Cerchio / B: indietro">()
                                 : tr<"Enter: start     Esc: back", "Entrée : jouer     Échap : retour", "Eingabe: Start     Esc: zurück", "Intro: empezar     Esc: atrás", "Invio: inizia     Esc: indietro">();
    rich_text::draw_hint(c, hint, left + w, c.height - 46 * u, 28 * u, w * 0.5f, ui::MUTED, 1);

    if (now_seconds() - g_pointer_moved < 4) {
        c.symbol(ui::SYM_POINTER, {g_pointer_x * c.width, g_pointer_y * c.height}, 16 * u, ui::YELLOW, -0.6f);
    }
}

void __cdecl finish_picture()
{
    reinterpret_cast<void(__cdecl *)()>(g_picture)();
    if (!g_page.open) {
        return;
    }
    auto *dev = ui::device();
    IDirect3DSurface9 *back = nullptr;
    if (dev == nullptr || !ui::ready(dev) || FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }

    static ui::canvas canvas;
    canvas.begin();
    g_areas.clear();
    draw_page(canvas);

    IDirect3DSurface9 *old_target = nullptr;
    IDirect3DSurface9 *old_depth = nullptr;
    D3DVIEWPORT9 view{};
    IDirect3DDevice9_GetRenderTarget(dev, 0, &old_target);
    IDirect3DDevice9_GetDepthStencilSurface(dev, &old_depth);
    IDirect3DDevice9_GetViewport(dev, &view);
    IDirect3DDevice9_SetDepthStencilSurface(dev, nullptr);
    IDirect3DDevice9_SetRenderTarget(dev, 0, back);
    canvas.render(dev);
    IDirect3DDevice9_SetRenderTarget(dev, 0, old_target);
    IDirect3DDevice9_SetDepthStencilSurface(dev, old_depth);
    IDirect3DDevice9_SetViewport(dev, &view);
    release(old_target);
    release(old_depth);
    release(back);
}

// ---------------------------------------------------------------------------------------------
// Tests

float g_test_hit = 0;

// Damage and healing in turns, through the same functions as in the game. Arguments as in the script function 0x00666EE9.
void advance_test_hit()
{
    static double s_next = 0;
    static bool s_heal = false;
    const auto player = hero();
    if (g_test_hit <= 0 || now_seconds() < s_next || player == 0 || main_menu_is_open() || (vcall<uint32_t>(player, 0x114) & 0xFF) == 0) {
        return;
    }
    if (s_next <= 0) {
        s_next = now_seconds() + 10;
        return;
    }
    s_next = now_seconds() + static_cast<double>(g_test_hit);
    const auto damage = vcall<uint32_t>(player, 0x118);
    if (damage == 0 || mem<float>(damage + 0x1FC) < 60) {
        return;
    }
    s_heal = !s_heal;
    if (!s_heal) {
        const uint32_t key[2] = {to_hash("HIT_POINTS"), 0x43};
        vcall<uint32_t>(damage, 8, &key[0], mem<float>(damage + 0x1FC) + 10, 1u);
        return;
    }
    static float s_direction[3] = {0, 0, 1};
    static float s_up[3] = {0, 1, 0};
    static float s_place[3]{};
    const auto direction = reinterpret_cast<uint32_t>(s_direction);
    tcall<int>(APPLY_DAMAGE, damage, 0u, 20.0f, 1u, 0x0096BB58u, reinterpret_cast<uint32_t>(s_place), 0u, direction, reinterpret_cast<uint32_t>(s_up),
               reinterpret_cast<uint32_t>(s_place), 0u, 0x0096BB58u, 0x11u, 0u);
}

void advance_test_page()
{
    static double s_since = 0;
    static bool s_done = false;
    if (g_test_page < 0 || s_done) {
        return;
    }
    const auto menu = free_main_menu();
    if (menu == 0) {
        s_since = now_seconds();
    } else if (now_seconds() - s_since > 4 && ui::ready(ui::device())) {
        s_done = true;
        mem<int16_t>(menu + SELECTED) = NEW_GAME;
        on_cross(menu, 0, 0);
    }
}

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    if (g_page.open) {
        use_page();
    }
    advance_test_page();
    advance_test_hit();
    reinterpret_cast<step_t>(g_step)(self, 0, dt);
}

// ---------------------------------------------------------------------------------------------
// Installation. Every part checks the original code and stays away on its own if something is different.

uint32_t call_target(uint32_t address)
{
    int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void *>(address + 1), 4);
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + static_cast<uint32_t>(rel) : 0;
}

bool is_own_code(uint32_t address)
{
    HMODULE module = nullptr;
    HMODULE own = nullptr;
    constexpr DWORD FLAGS = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    return GetModuleHandleExA(FLAGS, reinterpret_cast<const char *>(address), &module) != 0 &&
           GetModuleHandleExA(FLAGS, reinterpret_cast<const char *>(&g_level), &own) != 0 && module == own;
}

// The original function or a hook of another module, which is called on
bool is_known(uint32_t target, uint32_t original)
{
    return target != 0 && (target == original || is_own_code(target));
}

bool failed(const char *part)
{
    const int before = g_log;
    g_log = 1;
    log_line("unexpected code, off: %s", part);
    g_log = before;
    return false;
}

template <size_t N>
bool matches(uint32_t address, const uint8_t (&bytes)[N])
{
    return modern_ini::bytes_match(address, bytes, N);
}

template <typename F>
void redirect_six(uint32_t address, F function)
{
    REDIRECT(static_cast<std::ptrdiff_t>(address), function);
    mem<uint8_t>(address + 5) = 0x90;
}

bool install_saves()
{
    constexpr uint8_t STORE_SLOT[] = {0x89, 0x9D, 0xB8, 0x04, 0x00, 0x00};
    constexpr uint8_t RECENT[] = {0x83, 0xEC, 0x14, 0x53, 0x55, 0x56};
    if (!matches(0x0057F54C, STORE_SLOT) || !matches(0x0057D65B, STORE_SLOT) || !matches(0x00573640, RECENT)) {
        return failed("savegames");
    }
    load_entries();
    redirect_six(0x0057F54C, loaded_hook);
    redirect_six(0x0057D65B, saved_hook);
    return true;
}

bool install_damage()
{
    constexpr uint8_t START[] = {0x83, 0xEC, 0x10, 0x53, 0x8B, 0x5C, 0x24, 0x20};
    if (!matches(APPLY_DAMAGE, START)) {
        return failed("damage");
    }
    SET_JUMP(APPLY_DAMAGE, apply_damage);
    mem<uint8_t>(APPLY_DAMAGE + 5) = 0x90;
    mem<uint8_t>(APPLY_DAMAGE + 6) = 0x90;
    mem<uint8_t>(APPLY_DAMAGE + 7) = 0x90;
    return true;
}

bool install_health()
{
    constexpr uint32_t SLOT = 0x00883978;
    constexpr uint8_t START[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x10};
    if (var<uint32_t>(SLOT) != SET_NUMBER || !matches(SET_NUMBER, START)) {
        return failed("healing");
    }
    set_vfunc(SLOT, set_number);
    return true;
}

bool install_attacks()
{
    constexpr uint8_t START[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF};
    if (call_target(REDEEM_CALL) != REDEEM_TOKEN || !matches(REDEEM_TOKEN, START)) {
        return failed("attacks");
    }
    REDIRECT(REDEEM_CALL, redeem_token);
    return true;
}

bool install_option()
{
    if (call_target(ADD_LAST_CALL) != PUSH_BACK || !is_known(call_target(LEFT_CALL), PLAY_SOUND) || !is_known(call_target(RIGHT_CALL), PLAY_SOUND)) {
        return failed("option");
    }
    g_left = call_target(LEFT_CALL);
    g_right = call_target(RIGHT_CALL);
    REDIRECT(ADD_LAST_CALL, add_last_row);
    REDIRECT(LEFT_CALL, on_left);
    REDIRECT(RIGHT_CALL, on_right);
    return true;
}

bool install_page()
{
    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    constexpr uint8_t AFTER_PICTURE[] = {0xA1, 0x94, 0x1F, 0x97, 0x00};
    constexpr uint32_t HITS[] = {0x006238BB, 0x00623914};
    constexpr uint32_t HIT_TEXT = 0x00581CD0;
    if (!matches(0x005D70B1, STEP) || !matches(0x0076E99E, AFTER_PICTURE) || call_target(0x0076E999) == 0 || !is_known(call_target(HITS[0]), HIT_TEXT) ||
        !is_known(call_target(HITS[1]), HIT_TEXT) || !is_known(var<uint32_t>(ON_UP), 0x00623500) || !is_known(var<uint32_t>(ON_DOWN), 0x006235E0) ||
        !is_known(var<uint32_t>(ON_CROSS), 0x006236C0)) {
        return failed("page");
    }
    ui::prepare();
    g_step = call_target(0x005D70B8);
    g_picture = call_target(0x0076E999);
    g_hit[0] = call_target(HITS[0]);
    g_hit[1] = call_target(HITS[1]);
    g_on_up = var<menu_event_t>(ON_UP);
    g_on_down = var<menu_event_t>(ON_DOWN);
    g_on_cross = var<menu_event_t>(ON_CROSS);
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);
    REDIRECT(HITS[0], hit_entry<0>);
    REDIRECT(HITS[1], hit_entry<1>);
    set_vfunc(ON_UP, on_up);
    set_vfunc(ON_DOWN, on_down);
    set_vfunc(ON_CROSS, on_cross);
    return true;
}

void read_factors()
{
    for (auto &f : g_factors) {
        float v[LEVEL_COUNT]{};
        const auto text = modern_ini::get_string(SECTION, f.key, "");
        if (std::sscanf(text.c_str(), "%f , %f , %f , %f", &v[0], &v[1], &v[2], &v[3]) == LEVEL_COUNT) {
            for (int i = 0; i < LEVEL_COUNT; ++i) {
                f.values[i] = i == AMAZING ? 1.0f : std::clamp(v[i], 0.1f, 10.0f);
            }
        }
    }
}

int read_level(const char *key, int missing)
{
    const int number = modern_ini::get_int(SECTION, key, missing);
    return number >= 0 && number < LEVEL_COUNT ? number : missing;
}

}  // namespace

namespace difficulty {

int level()
{
    return in_arena() ? static_cast<int>(AMAZING) : g_test_level >= 0 ? g_test_level : g_level;
}

const char *name(int level)
{
    return LEVELS[std::clamp(level, 0, LEVEL_COUNT - 1)].name;
}

}  // namespace difficulty

void difficulty_patch()
{
    using namespace modern_ini;
    if (get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }
    g_log = get_int(SECTION, "Log", 0);
    g_default = read_level("DefaultLevel", AMAZING);
    g_level = g_default;
    g_test_level = read_level("TestLevel", -1);
    g_test_in_arena = get_int(SECTION, "TestInArena", 0) != 0;
    g_test_hit = get_float(SECTION, "TestHit", 0);
    g_test_page = get_int(SECTION, "TestNewGame", -1);
    g_ask = get_int(SECTION, "AskOnNewGame", 1) != 0;
    read_factors();

    // Without knowing which savegame runs no level may be applied.
    if (!install_saves()) {
        return;
    }
    const bool damage = install_damage();
    const bool health = install_health();
    const bool attacks = install_attacks();
    const bool option = get_int(SECTION, "MenuEntry", 1) != 0 && install_option();
    const bool page = install_page();
    log_line("ready: damage %d, healing %d, attacks %d, option %d, page %d, %u entries, TestLevel %d", damage, health, attacks, option, page,
             static_cast<unsigned>(g_entries.size()), g_test_level);
}

void reload::difficulty()
{
    read_factors();
    g_default = read_level("DefaultLevel", ::difficulty::AMAZING);
}

int difficulty::chosen_level()
{
    return edited_level();
}

void difficulty::choose_level(int level)
{
    if (level != edited_level()) {
        edit_level(std::clamp(level, 0, LEVEL_COUNT - 1));
    }
}
