// Arena
//
// A session is an ordinary load of a savegame: load_game (0x0057F410) gets a changed copy of the player's data
// instead of his own, then mission_manager::force_mission starts the wanted mission. While a session lasts nothing is
// written to a savegame. The way back to the main menu is that of main_menu_return.cpp. Waves come from the combat tours of the game, whose script data is changed so that they never end.

#include "arena.h"

#include "modapi/mod_loader.h"

#include "arena_sable.h"
#include "main_menu_return.h"
#include "menu_shared.h"
#include "moves_page.h"
#include "rewards.h"
#include "stats.h"
#include "story_tour.h"
#include "suits.h"

#include "carnage.h"
#include "controller.h"
#include "controller_ini.h"
#include "pad_names.h"
#include "pad_menu.h"
#include "photo.h"
#include "func_wrapper.h"
#include "language.h"
#include "load_screen.h"
#include "rich_text.h"
#include "string_hash.h"
#include "ui_canvas.h"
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

constexpr const char *SECTION = "Arena";
constexpr const char *PARENT_VARIABLE = "USM_ARENA_PARENT";

bool g_log = true;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_log) {
        return;
    }
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Arena] ", GetTickCount());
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

template <typename R, typename... Args>
R ccall(uint32_t address, Args... args)
{
    using func_t = R(__cdecl *)(Args...);
    return reinterpret_cast<func_t>(address)(args...);
}

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

struct vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

float distance(vec3 a, vec3 b)
{
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

// ---------------------------------------------------------------------------------------------
// What can be played

enum hero_id { HERO_SPIDER, HERO_VENOM, HERO_CARNAGE, HERO_COUNT };

constexpr language::phrase HERO_NAMES[] = {names::SPIDER_MAN, names::VENOM, names::CARNAGE};
constexpr ui::symbol_id HERO_SYMBOLS[] = {ui::SYM_SPIDER, ui::SYM_VENOM, ui::SYM_CARNAGE};

// Figures of their own that the mission puts the player into; suits have no effect on them.
// s01 calls swap_hero_costume("peter_hooded") at its start, the mission table names peter_parker for s10.
// s02 changes to Peter as well, but only before checkpoint 18.
enum costume_t { OWN_SUIT, HOODED, CIVILIAN };

struct fight_t {
    const char *id;  // for the ini and the list of the best
    language::phrase name;
    const char *mission;
    int step;  // of the story, see STORY_STEPS
    hero_id hero;
    int checkpoint;        // g_story_checkpoint of the first try, with the scene before the fight
    int again_checkpoint;  // directly to the fight: all others, with SkipScenes also the first
    const char *portrait;  // file in mods/textures (U_I_BIG_* of the game)
    float par;             // seconds for the best rank, estimated
    costume_t costume = OWN_SUIT;
};

// In the order of the story. stats.cpp stores the numbers of these fights, so further ones only go to the end.
constexpr fight_t FIGHTS[] = {
    {"venom", names::VENOM, "s01_fathers_pride", 0, HERO_SPIDER, 0, 2, "012dda52", 240, HOODED},
    {"shocker", names::SHOCKER, "s02_workout", 1, HERO_SPIDER, 18, 18, "242a035c", 240},
    {"wolverine", names::WOLVERINE, "v02_wolverine", 5, HERO_VENOM, 0, 1, "6374a468", 180},
    {"rhino", names::RHINO, "s04_rhino_beatdown", 8, HERO_SPIDER, 0, 1, "00e7080d", 240},
    {"electro", names::ELECTRO, "v08_electro_finale", 15, HERO_VENOM, 0, 1, "2659b24a", 300},
    {"beetle", names::BEETLE, "s06_skyscraper_battle", 19, HERO_SPIDER, 0, 1, "f83d1e1e", 240},
    {"goblin", names::GREEN_GOBLIN, "s07_gg_vs_spidey", 24, HERO_SPIDER, 0, 1, "854711d9", 360},
    {"beetle2", words<"BEETLE II", "LE SCARABÉE II", "BEETLE II", "ESCARABAJO II", "BEETLE II">,
     "v10_Beetle_Battle", 26, HERO_VENOM, 0, 1, "f83d1e1e", 240},
    {"sable", names::SILVER_SABLE, "s10_spidey_vs_sable", 27, HERO_SPIDER, 0, 1, "00f52bd4", 300, CIVILIAN},
    {"carnage", names::CARNAGE, "v12_Venvscar", 29, HERO_VENOM, 0, 1, "446e423e", 240},
    {"finale", words<"VENOM: FINALE", "VENOM : FINAL", "VENOM: FINALE", "VENENO: FINAL", "VENOM: FINALE">,
     "s13_final_battle", 30, HERO_SPIDER, 0, 1, "012dda52", 360},
    // Venom against her and her soldiers, instead of the cut mission V04. Only the first part of the mission, see arena_sable.h.
    {"sable2", words<"SABLE & WILD PACK", "SABLE & WILD PACK", "SABLE & WILD PACK", "SABLE Y WILD PACK", "SABLE & WILD PACK">,
     arena_sable::MISSION, 21, HERO_VENOM, 0, 1, "00f52bd4", 210},
};
constexpr int FIGHT_COUNT = static_cast<int>(std::size(FIGHTS));
constexpr int SABLE_FIGHT = FIGHT_COUNT - 1;

bool g_sable_fight = true;    // offered
bool g_sable_in_rush = true;

int fight_count()
{
    return g_sable_fight ? FIGHT_COUNT : SABLE_FIGHT;
}

constexpr const char *HERO_PORTRAITS[] = {"20adcafb", "012dda52", "446e423e"};

// gv_num_current_story -> progress, from convert_to_progression_step of the scripts. The numbers are not in order.
constexpr int STORY_STEPS[][2] = {{1, 0}, {2, 1}, {3, 4}, {4, 5}, {5, 7}, {6, 8}, {7, 10}, {8, 18}, {9, 19}, {10, 24}, {11, 11},
                                  {15, 14}, {16, 15}, {17, 21}, {18, 26}, {19, 27}, {20, 28}, {22, 30}, {23, 29}, {24, 32}, {25, 16},
                                  {27, 23}, {28, 25}, {30, 9}, {31, 13}, {32, 20}, {33, 22}, {34, 17}, {35, 2}, {36, 3}, {38, 12},
                                  {40, 6}, {41, 31}};

int story_step(float story)
{
    for (const auto &entry : STORY_STEPS) {
        if (entry[0] == static_cast<int>(std::lround(story))) {
            return entry[1];
        }
    }
    return -1;
}

struct place_t {
    const char *id;
    language::phrase name;
    const char *mission;
    int tour;  // number in the table of difficulties
};

constexpr place_t PLACES[] = {
    {"midtown", same_words<"MIDTOWN">, "midtown_combat_tour", 2},
    {"rooftop", words<"MIDTOWN ROOFTOP", "TOIT DE MIDTOWN", "DACH IN MIDTOWN", "AZOTEA DE MIDTOWN", "TETTO DI MIDTOWN">,
     "midtown_combat_tour3", 10},
    {"downtown", same_words<"DOWNTOWN">, "downtown_combat_tour", 3},
    {"harbor", words<"DOWNTOWN SOUTH", "DOWNTOWN SUD", "DOWNTOWN SÜD", "DOWNTOWN SUR", "DOWNTOWN SUD">,
     "downtown_combat_tour2", 7},
    {"uptown", same_words<"UPTOWN">, "uptown_combat_tour", 1},
    {"queens", same_words<"QUEENS">, "queens_combat_tour2", 4},
};

struct level_t {
    const char *id;
    language::phrase name;
    int difficulty;  // gv_tour_difficulty
    int last;        // index of the last wave of the tour
    float health;    // of the enemies, growth per wave from the end of the tour on
};

constexpr level_t LEVELS[] = {
    {"normal", words<"NORMAL", "NORMAL", "NORMAL", "NORMAL", "NORMALE">, 0, 4, 0.05f},
    {"hard", words<"HARD", "DIFFICILE", "SCHWER", "DIFÍCIL", "DIFFICILE">, 1, 5, 0.08f},
    {"master", words<"MASTER", "MAÎTRE", "MEISTER", "MAESTRO", "MAESTRO">, 2, 7, 0.10f},
    {"bosses", words<"GANG BOSSES", "CHEFS DE GANG", "BANDENBOSSE", "JEFES DE BANDAS", "BOSS DELLE BANDE">,
     3, 8, 0.10f},
};

int story_at(int step)
{
    for (const auto &entry : STORY_STEPS) {
        if (entry[1] == step) {
            return entry[0];
        }
    }
    return 1;
}

std::string rush_key();

struct choice_t {
    bool waves = false;
    bool rush = false;  // fight = the current one
    int fight = 0;
    int place = 0;
    int level = 0;
    int hero = HERO_SPIDER;  // waves only

    hero_id wanted_hero() const { return waves ? static_cast<hero_id>(hero) : FIGHTS[fight].hero; }
    bool is_sable() const { return !waves && fight == SABLE_FIGHT; }
    const char *mission() const { return waves ? PLACES[place].mission : FIGHTS[fight].mission; }
    const char *title() const { return (waves ? PLACES[place].name : FIGHTS[fight].name).get(); }
    std::string key() const
    {
        if (rush) {
            return rush_key();
        }
        if (!waves) {
            return std::string{"boss."} + FIGHTS[fight].id;
        }
        constexpr const char *HEROES[] = {"spider", "venom", "carnage"};
        return std::string{"waves."} + PLACES[place].id + "." + LEVELS[level].id + "." + HEROES[hero];
    }
};

// ---------------------------------------------------------------------------------------------
// List of the best: own file next to the exe, never the savegame

constexpr size_t BEST_COUNT = 5;

struct score_t {
    std::string key;
    long value = 0;  // waves: points, otherwise 1/100 s
    int wave = 0;
    std::string date;
    uint32_t playthrough = 0;  // 0 = without a savegame
};

constexpr uint32_t OLD_RESULT = 0xFFFFFFFF;  // from before there were numbers: goes to the first savegame that is looked at
uint32_t own_playthrough();

std::vector<score_t> g_scores;

std::string score_path()
{
    return modern_ini::exe_dir() + "usm_arena.txt";
}

bool is_better(const score_t &a, const score_t &b)
{
    return a.key.compare(0, 6, "waves.") != 0 ? a.value < b.value : a.value > b.value;
}

std::vector<score_t> best_of(const std::string &key)
{
    std::vector<score_t> result;
    const auto own = own_playthrough();
    std::copy_if(g_scores.begin(), g_scores.end(), std::back_inserter(result), [&](const score_t &s) { return s.key == key && s.playthrough == own; });
    std::stable_sort(result.begin(), result.end(), is_better);
    return result;
}

void load_scores()
{
    FILE *file = std::fopen(score_path().c_str(), "r");
    if (file == nullptr) {
        return;
    }
    char line[256];
    while (std::fgets(line, sizeof(line), file) != nullptr && g_scores.size() < 2000) {
        char key[80]{};
        char date[24]{};
        unsigned run = OLD_RESULT;
        score_t s;
        if (std::sscanf(line, "%79[^|]|%ld|%d|%23[^|\r\n]|%u", key, &s.value, &s.wave, date, &run) >= 4) {
            s.key = key;
            s.playthrough = run;
            s.date = date;
            g_scores.push_back(s);
        }
    }
    std::fclose(file);
}

// Returns the place, 0 = best, -1 = not in the list
int add_score(score_t score)
{
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char date[24]{};
    std::snprintf(date, sizeof(date), "%04d-%02d-%02d", t.wYear, t.wMonth, t.wDay);
    score.date = date;
    score.playthrough = own_playthrough();

    auto list = best_of(score.key);
    const auto place = static_cast<size_t>(std::count_if(list.begin(), list.end(), [&](const score_t &s) { return !is_better(score, s); }));
    if (place >= BEST_COUNT) {
        return -1;
    }
    list.insert(list.begin() + static_cast<std::ptrdiff_t>(place), score);
    list.resize(std::min(list.size(), BEST_COUNT));
    g_scores.erase(std::remove_if(g_scores.begin(), g_scores.end(), [&](const score_t &s) { return s.key == score.key && s.playthrough == score.playthrough; }), g_scores.end());
    g_scores.insert(g_scores.end(), list.begin(), list.end());

    const auto part = score_path() + ".tmp";
    if (FILE *file = std::fopen(part.c_str(), "w")) {
        bool ok = true;
        for (const auto &s : g_scores) {
            ok = std::fprintf(file, "%s|%ld|%d|%s|%u\n", s.key.c_str(), s.value, s.wave, s.date.c_str(), static_cast<unsigned>(s.playthrough)) > 0 && ok;
        }
        ok = std::fclose(file) == 0 && ok;
        if (!ok || MoveFileExA(part.c_str(), score_path().c_str(), MOVEFILE_REPLACE_EXISTING) == 0) {
            DeleteFileA(part.c_str());
            log_line("list of the best could not be written");
        }
    }
    return static_cast<int>(place);
}

std::string time_text(double seconds)
{
    const long hundredths = std::lround(seconds * 100);
    char text[32];
    std::snprintf(text, sizeof(text), "%ld:%02ld.%02ld", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
    return text;
}

// ---------------------------------------------------------------------------------------------
// State of the game

uint32_t game() { return var<uint32_t>(0x009682E0); }
uint32_t world() { return var<uint32_t>(0x0095C770); }
uint32_t missions() { return var<uint32_t>(0x00968518); }
uint32_t front_end() { return var<uint32_t>(0x00937B20); }
uint32_t hud_widgets() { return var<uint32_t>(0x00937B18); }

uint32_t save_games()
{
    return game() != 0 ? mem<uint32_t>(game() + 0xC0) : 0;
}

uint32_t hero()
{
    return world() != 0 && mem<int>(world() + 0x238) > 0 ? mem<uint32_t>(world() + 0x230) : 0;
}

const char *hero_name()
{
    const char *name = world() != 0 ? mem<const char *>(world() + 0x3E8) : nullptr;
    return name != nullptr ? name : "";
}

vec3 position_of(uint32_t entity)
{
    if ((mem<uint32_t>(entity + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    const auto matrix = mem<uint32_t>(entity + 0x14);
    return matrix != 0 ? mem<vec3>(matrix + 0x30) : vec3{};
}

// Script variables, all numbers are floats. Shared ones are not part of a savegame, game variables are.
constexpr uint32_t SV_MISSION_STATUS = 0x84;
constexpr uint32_t SV_CHECKPOINT = 0x190;
constexpr uint32_t SV_TOUR_ACTIVE = 0x630;
constexpr uint32_t SV_TOUR_SUCCESS = 0x634;
constexpr uint32_t SV_TOUR_EVADED = 0x1E0;
constexpr uint32_t GV_STORY = 0x28;
constexpr uint32_t GV_STORY_FINISHED = 0x3C;
constexpr uint32_t GV_TOUR_DIFFICULTY = 0x1570;
constexpr uint32_t GV_GOALS_DONE = 0x1750;  // gv_master_prog, the markers of the missions wait for it
constexpr int GOAL_COUNT = 13;
constexpr int TOUR_COUNT = 16;

float *shared_variable(uint32_t offset)
{
    return var<uint32_t>(0x00965EF0) != 0 ? ccall<float *>(0x0058F470, static_cast<int>(offset)) : nullptr;
}

float shared_value(uint32_t offset)
{
    const auto *value = shared_variable(offset);
    return value != nullptr ? *value : 0;
}

int shared_number(uint32_t offset)
{
    return static_cast<int>(std::lround(shared_value(offset)));
}

// Current and highest health, null = none
float *health_of(uint32_t entity)
{
    if (entity == 0 || (vcall<int>(entity, 0x114) & 0xFF) == 0) {
        return nullptr;
    }
    const auto damage = vcall<uint32_t>(entity, 0x118);
    return damage != 0 ? &mem<float>(damage + 0x1FC) : nullptr;  // now, lowest, highest
}

bool in_cutscene()
{
    const auto scene = ccall<uint32_t>(0x007411C0);
    return scene != 0 && (mem<bool>(scene + 0xE1) || mem<bool>(scene + 0xE2));
}

bool level_is_running()
{
    const auto g = game();
    if (g == 0 || !mem<bool>(g + 0x168) || mem<bool>(g + 0x16C) || mem<bool>(g + 0x16D)) {
        return false;
    }
    const auto last = mem<uint32_t>(g + 0x74);  // end of the list of processes
    if (last == 0 || last == mem<uint32_t>(g + 0x70)) {
        return false;
    }
    const auto table = mem<uint32_t>(last - 0x14);
    const auto index = mem<int>(last - 0x10);
    return table != 0 && index >= 0 && index < mem<int>(last - 0x0C) && mem<int>(table + static_cast<uint32_t>(index) * 4) == 6;
}

// Active page of the pause menu: -1 none, 0 text box, 2 list
int pause_page()
{
    const auto menu = var<uint32_t>(0x00937B1C);
    return menu != 0 ? mem<int>(menu + 0x0C) : -1;
}

// The menu draws the hero, who is gone while a level is loaded
void close_pause_menu()
{
    if (const int page = pause_page(); page >= 0) {
        log_line("pause menu closed, page %d", page);
        tcall<void>(0x0060BEE0, var<uint32_t>(0x00937B1C));
    }
}

// The same as holding the button; only scenes that the game allows to skip
void skip_scene()
{
    const auto player = ccall<uint32_t>(0x007411C0);
    const auto scene = player != 0 ? mem<uint32_t>(player) : 0;
    if (scene != 0 && in_cutscene() && mem<bool>(scene + 0x24)) {
        mem<float>(player + 0x154) = 3.0f;
    }
}

bool boss_bar_is_shown()
{
    const auto widget = hud_widgets() != 0 ? mem<uint32_t>(hud_widgets() + 8) : 0;
    return widget != 0 && mem<bool>(widget + 0x54);
}

// Health of the boss whose bar is shown, -1 = none
float boss_health()
{
    const auto widget = hud_widgets() != 0 && boss_bar_is_shown() ? mem<uint32_t>(hud_widgets() + 8) : 0;
    const uint32_t handle = widget != 0 ? mem<uint32_t>(widget + 0x30) : 0;
    const auto *health = handle != 0 ? health_of(tcall<uint32_t>(0x00601660, reinterpret_cast<uint32_t>(&handle))) : nullptr;
    return health != nullptr ? health[0] : -1;
}

// Numbers and handles of the script of Rhino's mission, 0 = it is not loaded
uint32_t rhino_data()
{
    const uint32_t hash = to_hash("_s04_rhino_beatdown");
    const auto object = var<uint32_t>(0x00965EE4) != 0 ? ccall<uint32_t>(0x0059ED20, &hash) : 0;
    return object != 0 && mem<uint32_t>(object + 0x10) >= 160 ? mem<uint32_t>(object + 0x14) : 0;
}

// In the first part of his mission Rhino cannot be hurt, he has to be led to the crane. The script shows his bar only
// from the chase on and does it itself then. In the arena it is there from the beginning, always full in this part.
void show_rhino_bar(bool allowed)
{
    static uint32_t shown = 0;  // handle of the Rhino of the first part
    const auto widget = hud_widgets() != 0 ? mem<uint32_t>(hud_widgets() + 8) : 0;
    const auto data = rhino_data();
    if (widget == 0 || data == 0) {
        shown = 0;
        return;
    }
    const auto handle = mem<uint32_t>(data + 84);
    const auto *checkpoint = shared_variable(SV_CHECKPOINT);
    const bool first_part = checkpoint != nullptr && *checkpoint < 1.5f && handle != 0 &&
                            tcall<uint32_t>(0x00601660, reinterpret_cast<uint32_t>(&handle)) != 0;
    if (allowed && first_part && !boss_bar_is_shown()) {
        tcall<void>(0x00641BC0, widget, 5, handle);  // as in turn_on_boss_health(5, entity)
        tcall<void>(0x0061A3F0, widget, 1);
        shown = handle;
        log_line("Rhino: health bar on");
    } else if (shown != 0 && (!allowed || !first_part)) {
        if (checkpoint != nullptr && *checkpoint < 1.5f) {  // later the bar belongs to the script
            tcall<void>(0x0061A3F0, widget, 0);
        }
        shown = 0;
    }
}

// Chases (Goblin, Rhino, both Beetles): 100 = at the opponent, 0 = he is gone and the script counts it as a defeat
float chase_part()
{
    const auto widget = mem<uint32_t>(hud_widgets() + 0x18);
    const float from = mem<float>(widget + 0x3C);
    const float to = mem<float>(widget + 0x4C);
    return std::abs(to - from) > 0.001f ? 100 * (mem<float>(widget + 0x5C) - from) / (to - from) : 0;
}

// Distance to the opponent, at the top in the middle
bool chase_meter_is_shown()
{
    const auto widget = hud_widgets() != 0 ? mem<uint32_t>(hud_widgets() + 0x18) : 0;
    return widget != 0 && mem<bool>(widget + 0x6C);
}

// Gauge with an arrow and a green part, for pressing two buttons by turns (fe_track_and_field)
bool rhythm_gauge_is_shown()
{
    const auto widget = hud_widgets() != 0 ? mem<uint32_t>(hud_widgets() + 0x14) : 0;
    return widget != 0 && mem<bool>(widget + 0x4C) && mem<float>(widget + 0x48) <= 0;  // the time until it is drawn
}

bool pause_menu_is_open()
{
    const auto menu = var<uint32_t>(0x00937B1C);
    // Active page, -1 = closed. 0x0060C160 only answers whether page 0, the text box, is active
    return menu != 0 && mem<int>(menu + 0x0C) >= 0;
}

// The player controls the hero
bool in_normal_play()
{
    if (!level_is_running() || hero() == 0 || mem<uint32_t>(hero() + 0x14) == 0 || in_cutscene() || pause_menu_is_open()) {
        return false;
    }
    for (const uint32_t flag : {0x161u, 0x162u, 0x164u, 0x165u, 0x167u, 0x172u}) {
        if (mem<bool>(game() + flag)) {
            return false;
        }
    }
    if (const auto menu = front_end(); menu != 0 && tcall<bool>(0x0060C230, menu)) {
        return false;
    }
    return missions() == 0 || mem<float>(missions() + 0xF4) <= 0.01f;
}

// mission_manager_script_data starts with the name of the script (mString, text at +8)
bool is_script(uint32_t offset, const char *name)
{
    const auto data = missions() != 0 ? mem<uint32_t>(missions() + offset) : 0;
    const char *text = data != 0 ? mem<const char *>(data + 8) : nullptr;
    return text != nullptr && _stricmp(text, name) == 0;
}

// ---------------------------------------------------------------------------------------------

enum class phase {
    off,       // ordinary game
    page,      // choice in the main menu
    loading,   // load_game is under way
    starting,  // the mission is requested
    fight,
    result,    // the world is stopped
    leaving,   // back to the main menu
    tour,      // story_tour.cpp has the free city
};

enum class outcome { none, won, lost, left, failed };

enum result_item { ITEM_AGAIN, ITEM_OTHER, ITEM_MENU, ITEM_COUNT };

struct state_t {
    phase now = phase::off;
    choice_t choice;
    bool session = false;     // no saving
    bool in_game = false;     // a session has begun since the main menu was left
    bool started_load = false;
    bool first_try = true;
    int slot = 0;
    int tokens = 0;           // earned with this fight, see suits.h
    bool on_suit = false;     // page of the bosses: the line with the suit is selected
    bool asked_again = false;  // for the load
    bool faked_slot = false;
    double wait = 0;          // since the phase began
    double since_end = 0;
    double outside = 0;       // running mission without a cutscene since the end
    double dead = 0;
    double time = 0;          // of the fight
    double test_time = 0;     // since the boss is on the screen
    double chase_noted = 0;   // time of the last line about the chase
    bool boss_seen = false;
    float boss_left = -1;     // his health as long as his bar was shown
    int last_status = -1;     // of the mission, for the log
    double leave_held = 0;
    int force_tries = 0;
    bool forced = false;
    bool locked = false;      // other missions, by this module
    bool hero_requested = false;
    vec3 place;               // of the mission, from its table
    bool place_known = false;
    double moved = -100;      // time of the last move of the hero
    double calm = 0;          // cover of the picture
    uint32_t changed_condition = 0;
    outcome end = outcome::none;
    outcome pending = outcome::none;

    // waves
    uint32_t data = 0;        // of the script
    int last_index = -1;
    int last_dead = 0;
    int last_spawned = 0;
    double spawn_age = 0;     // since the last enemy of the wave appeared
    double pause = 0;         // between two waves, seconds left
    bool cleared = false;
    int wave = 0;
    int alive = 0;
    int kills = 0;
    long points = 0;
    int combo = 0;
    int best_combo = 0;
    double combo_left = 0;
    double wave_note = 0;
    uint32_t scaled[11]{};
    bool positions_set = false;
    int turned = 0;           // 1 = to the place of the enemies, 2 = to the enemies
    vec3 turned_at;           // place of the hero

    float health_left = 1;    // part of the highest value
    bool health_set = false;

    // pages
    int row = 0;
    bool on_tabs = false;
    bool choosing = false;    // in the result: page of the choice
    choice_t result_choice;
    int next = -1;            // result_item that waits until the keys are free
    double next_wait = 0;
    int rank = -1;
};

state_t g;

// Session of story_tour.cpp
struct {
    bool active = false;
    bool failed = false;
    int story = 0;
} g_tour;
std::vector<uint8_t> g_template;
std::vector<uint8_t> g_original_data;  // copy of the player's data of the first session
bool g_enabled = false;
bool g_story_finished = false;
bool g_all_bosses = false;
bool g_check_heaps = false;
bool g_skip_scenes = true;
bool g_restart_fights = false;  // every further fight in a new process instead of loading again
bool g_handed_over = false;     // this process continues the session of the one before
bool g_beaten[FIGHT_COUNT]{};

struct rush_t {
    std::vector<int> list;
    size_t index = 0;
    double time = 0;   // of the fights before
    float health = 1;  // left after the last one
    int tokens = 0;    // for suits
};
rush_t g_rush;

// For the rush
int rush_fight_count()
{
    return g_sable_in_rush ? fight_count() : SABLE_FIGHT;
}

std::vector<int> beaten_fights()
{
    std::vector<int> result;
    for (int i = 0; i < rush_fight_count(); ++i) {
        if (g_beaten[i]) {
            result.push_back(i);
        }
    }
    return result;
}

// The rush with the additional fight has lists of its own, the times of the others stay comparable
std::string rush_key()
{
    const auto list = g_rush.list.empty() ? beaten_fights() : g_rush.list;
    const bool more = std::find(list.begin(), list.end(), SABLE_FIGHT) != list.end();
    return "rush." + std::to_string(list.size() - (more ? 1 : 0)) + (more ? "+1" : "");
}

struct test_t {
    std::string start;
    float lose_after = 0;
    float win_after = 0;
    float checkpoint = -1;
    std::vector<std::string> then;
    size_t step = 0;
    double wait = 0;
};
test_t g_test;

double now_seconds()
{
    static LARGE_INTEGER frequency{};
    if (frequency.QuadPart == 0) {
        QueryPerformanceFrequency(&frequency);
    }
    LARGE_INTEGER count{};
    QueryPerformanceCounter(&count);
    return static_cast<double>(count.QuadPart) / static_cast<double>(frequency.QuadPart);
}

void go_to(phase next)
{
    g.now = next;
    g.wait = 0;
}

// ---------------------------------------------------------------------------------------------
// Session

// The slot "continue" would take, -1 = none
int recent_slot(uint32_t saves)
{
    const int slot = tcall<int>(0x00573640, saves);
    return slot >= 0 && slot < 3 ? slot : -1;
}

constexpr uint32_t SLOT_BUFFERS = 0x49C;
constexpr uint32_t SLOT_VALID = 0x4BC;
constexpr uint32_t HEADERS = 0x28C;
constexpr uint32_t HEADER_SIZE = 0x3C;
constexpr uint32_t DATA_START = 0x190;  // two copies of the game variables follow
constexpr uint32_t LOAD_FRAMES = 0x4C8;  // counted up by 0x005802D0, which loads as soon as it is above 2
constexpr uint32_t LOAD_SLOT = 0x4C4;
// The game treats every buffer as at least this large and fills all of it, whatever the size of the data is
constexpr uint32_t SMALLEST_BUFFER = 0x4000;
constexpr uint32_t LOADING = 0x4C2;

uint32_t own_playthrough()
{
    const auto saves = save_games();
    const int slot = saves == 0 || g.faked_slot ? -1 : g.session ? g.slot : recent_slot(saves);
    const auto own = slot >= 0 ? mod_events::playthrough_of(slot) : 0;
    if (own != 0 && own == mod_events::first_playthrough_of(slot)) {  // not to a new game that was begun without the mod
        for (auto &s : g_scores) {
            s.playthrough = s.playthrough == OLD_RESULT ? own : s.playthrough;
        }
    }
    return own;
}

// 0 = idle, 1 = reads the savegames, 2 = writes one
bool saves_are_busy()
{
    return var<int>(0x0098481C) != 0;
}

bool make_template(uint32_t saves, bool &from_player)
{
    static bool s_from_player = false;
    if (!s_from_player && recent_slot(saves) >= 0) {
        g_original_data.clear();  // so far only the values of a new game
    }
    auto &size = mem<uint32_t>(saves + 0x4B4);
    if (size == 0) {
        size = static_cast<uint32_t>(ccall<int>(0x0058F4C0, 0));
    }
    if (size < GV_TOUR_DIFFICULTY + TOUR_COUNT * 4 || size > 0x100000) {
        log_line("size of the game variables %u is not possible", static_cast<unsigned>(size));
        return false;
    }

    if (g_original_data.empty()) {
        const int slot = recent_slot(saves);
        const auto buffer = slot >= 0 ? mem<uint32_t>(saves + SLOT_BUFFERS + static_cast<uint32_t>(slot) * 4) : 0;
        g_original_data.assign(DATA_START + 2 * size, 0);
        from_player = buffer != 0;
        s_from_player = from_player;
        if (buffer != 0) {
            std::memcpy(g_original_data.data(), reinterpret_cast<const void *>(buffer), g_original_data.size());
        } else {
            std::memcpy(g_original_data.data() + HEADER_SIZE, reinterpret_cast<const void *>(saves + 0x340), 0x154);
            ccall<int>(0x0058F4C0, g_original_data.data() + DATA_START);
            std::memcpy(g_original_data.data() + DATA_START + size, g_original_data.data() + DATA_START, size);
        }
        float finished = 0;
        std::memcpy(&finished, g_original_data.data() + DATA_START + GV_STORY_FINISHED, 4);
        g_story_finished = std::abs(finished) > 0.5f;
    }

    g_template = g_original_data;
    g_template.resize(std::max<size_t>(g_template.size(), SMALLEST_BUFFER));
    for (uint32_t copy = 0; copy < 2; ++copy) {
        auto *variables = reinterpret_cast<float *>(g_template.data() + DATA_START + copy * size);
        if (g_tour.active) {
            variables[GV_STORY / 4] = static_cast<float>(std::max(g_tour.story, 2));
            variables[GV_STORY_FINISHED / 4] = 0;
            std::fill_n(variables + GV_GOALS_DONE / 4, GOAL_COUNT, 1.0f);
            continue;
        }
        // With 1 the script of the city would not create a hero. The conditions of the mission set the real number.
        const float story = g.choice.waves ? variables[GV_STORY / 4] : static_cast<float>(story_at(FIGHTS[g.choice.fight].step));
        variables[GV_STORY / 4] = std::max(story, 2.0f);
        for (int i = 0; i < TOUR_COUNT; ++i) {
            variables[GV_TOUR_DIFFICULTY / 4 + static_cast<uint32_t>(i)] = static_cast<float>(LEVELS[g.choice.level].difficulty);
        }
    }
    return true;
}

void restore_condition()
{
    if (g.changed_condition != 0) {
        mem<uint32_t>(g.changed_condition + 0x28) ^= 0x8000 | 0x4000;
        g.changed_condition = 0;
    }
}

// The savegame of the player is in front of load_game again
void restore_slot()
{
    const auto saves = save_games();
    if (saves != 0 && g.faked_slot) {
        mem<uint8_t>(saves + SLOT_VALID + static_cast<uint32_t>(g.slot)) = 0;
        g.faked_slot = false;
    }
}

// The copy takes the place of the slot only while the game copies out of it, at the end of one step. The menu reads
// all savegames again in the background (0x00579790): with the copy in the slot that would overwrite the copy.
class swapped_slot {
public:
    swapped_slot()
    {
        const auto saves = save_games();
        if (g.now != phase::loading || g_template.empty() || saves == 0 || !mem<bool>(saves + LOADING) ||
            mem<int>(saves + LOAD_FRAMES) < 2) {
            return;
        }
        const auto slot = mem<uint32_t>(saves + LOAD_SLOT);
        if (slot < 3) {
            place_ = saves + SLOT_BUFFERS + slot * 4;
            real_ = mem<uint32_t>(place_);
            mem<uint32_t>(place_) = reinterpret_cast<uint32_t>(g_template.data());
        }
    }
    ~swapped_slot()
    {
        if (place_ != 0) {
            mem<uint32_t>(place_) = real_;
        }
    }
    swapped_slot(const swapped_slot &) = delete;
    swapped_slot &operator=(const swapped_slot &) = delete;

private:
    uint32_t place_ = 0;
    uint32_t real_ = 0;
};

// For the search of errors: is the memory of the game and of this file still in order?
void check_heaps(const char *where)
{
    if (!g_check_heaps) {
        return;
    }
    HANDLE heaps[64]{};
    const DWORD count = std::min<DWORD>(GetProcessHeaps(static_cast<DWORD>(std::size(heaps)), heaps), static_cast<DWORD>(std::size(heaps)));
    int bad = 0;
    for (DWORD i = 0; i < count; ++i) {
        if (HeapValidate(heaps[i], 0, nullptr) == 0) {
            log_line("heap check: heap %lu is DAMAGED, %s", static_cast<unsigned long>(i), where);
            ++bad;
        }
    }
    if (bad == 0) {
        log_line("heap check: %lu heaps in order, %s", static_cast<unsigned long>(count), where);
    }
}

bool prepare_session()
{
    const auto saves = save_games();
    if (saves == 0 || missions() == 0 || mem<bool>(saves + LOADING)) {
        return false;
    }

    bool from_player = false;
    const bool first = g_original_data.empty();
    if (!make_template(saves, from_player)) {
        return false;
    }
    if (first) {
        log_line("own data: %s", from_player ? "copy of the last savegame" : "new game");
    }

    int slot = recent_slot(saves);
    if (slot < 0) {
        slot = 0;
        g.faked_slot = true;
        mem<uint8_t>(saves + SLOT_VALID) = 1;
        // Any date is enough to be the latest one
        constexpr uint16_t DATE[6] = {2000, 1, 1, 0, 0, 0};
        std::memcpy(reinterpret_cast<void *>(saves + HEADERS), DATE, sizeof(DATE));
    }
    g.slot = slot;
    mod_events::hold_savegames(true);
    return true;
}

void reset_fight()
{
    restore_condition();
    if (g.locked && missions() != 0) {
        mem<bool>(missions() + 0xCC) = false;
    }
    state_t fresh;
    fresh.choice = g.choice;
    fresh.session = true;
    fresh.in_game = true;
    fresh.first_try = g.first_try;
    fresh.slot = g.slot;
    fresh.faked_slot = g.faked_slot;
    g = fresh;
    arena_sable::reset();
    go_to(phase::loading);
}

uint32_t main_menu()
{
    const auto system = front_end();
    if (system == 0) {
        return 0;
    }
    const auto menus = mem<uint32_t>(system + 4);
    const auto index = mem<int>(system + 0xC);
    return menus != 0 && index >= 0 && index < 5 ? mem<uint32_t>(menus + static_cast<uint32_t>(index) * 4) : 0;
}

constexpr uint32_t LIST_TABLE = 0x008946F8;
constexpr uint32_t START_TABLE = 0x00894648;

bool is_free_list(uint32_t menu)
{
    if (menu == 0 || mem<uint32_t>(menu) != LIST_TABLE) {
        return false;
    }
    const auto a = mem<uint32_t>(menu + 0xE4);
    const auto b = mem<uint32_t>(menu + 0xE8);
    return a != 0 && b != 0 && !mem<bool>(a + 0x2D) && !mem<bool>(b + 0x2D);
}

using menu_event_t = void(__fastcall *)(uint32_t, uint32_t, int);
menu_event_t g_on_up = nullptr;
menu_event_t g_on_down = nullptr;
menu_event_t g_on_cross = nullptr;

// From the main menu: "continue" with the own data. Later: like "load" in the pause menu.
bool restart_game();
std::string session_text();
constexpr const char *NEXT_VARIABLE = "USM_ARENA_NEXT";

bool begin_session()
{
    check_heaps("before the session");
    const char *kind = g.choice.waves ? "waves" : g.choice.rush ? "rush" : "boss";
    if (g.in_game && g_restart_fights && !g_tour.active) {
        SetEnvironmentVariableA(NEXT_VARIABLE, session_text().c_str());
        if (!restart_game()) {
            return false;
        }
        g_handed_over = true;  // for the picture until the end of this process
        go_to(phase::leaving);
        return true;
    }
    if (g.in_game) {
        if (!prepare_session()) {
            log_line("no new session possible");
            return false;
        }
        close_pause_menu();
        reset_fight();
        tcall<void>(0x0057F410, save_games(), g.slot);
    } else {
        const auto menu = main_menu();
        if (!is_free_list(menu) || !prepare_session()) {
            log_line("no session possible from the menu");
            return false;
        }
        reset_fight();
        mem<int16_t>(menu + 0x104) = 0;
        mem<uint8_t>(menu + 0x10A) = 0;  // "continue" is locked without a savegame
        g_on_cross(menu, 0, 0);
    }
    if (g_tour.active) {
        log_line("session: test of the story, step %d", g_tour.story);
        return true;
    }
    log_line("session: %s %s, mission %s, hero %s", kind, g.choice.key().c_str(), g.choice.mission(), HERO_NAMES[g.choice.wanted_hero()].in_english());
    return true;
}

void end_session_unexpected(const char *why)
{
    log_line("session ends: %s", why);
    g_tour = {};
    restore_slot();
    mod_events::hold_savegames(false);
    suits::look_at_slot(-1);
    restore_condition();
    const auto choice = g.choice;
    g = {};
    g.choice = choice;
    g.in_game = true;
    arena_sable::reset();
}

// ---------------------------------------------------------------------------------------------
// Start of the mission

uint32_t find_condition(const char *name)
{
    const auto table = mem<uint32_t>(missions() + 0x14);
    const auto list = table != 0 ? mem<uint32_t>(table + 0x38) : 0;
    const uint32_t count = table != 0 ? mem<uint16_t>(table + 0x3C) : 0u;
    for (uint32_t i = 0; list != 0 && i < count; ++i) {
        const auto condition = list + i * 0x34;
        const char *text = mem<const char *>(condition + 0x18);
        if (text != nullptr && _stricmp(text, name) == 0) {
            return condition;
        }
    }
    return 0;
}

bool force()
{
    const char *name = g.choice.mission();
    const auto condition = find_condition(name);
    if (condition == 0) {
        log_line("mission %s is not in the table", name);
        return false;
    }

    // Combat tours are only meant for Spider-Man
    if (g.choice.waves && g.choice.wanted_hero() != HERO_SPIDER && g.changed_condition == 0 &&
        (mem<uint32_t>(condition + 0x28) & (0x8000 | 0x4000)) == 0x8000) {
        mem<uint32_t>(condition + 0x28) ^= 0x8000 | 0x4000;
        g.changed_condition = condition;
    }

    using force_t = void(__fastcall *)(uint32_t, uint32_t, int, const char *, int, const char *);
    reinterpret_cast<force_t>(0x005C5A00)(missions(), 0, 0, name, 0, nullptr);
    g.forced = true;
    ++g.force_tries;
    return true;
}

// "Is the region at this place loaded?" for missions with a place. The hero has to be brought there first.
bool __cdecl mission_place(const vec3 *place)
{
    if (g.now == phase::starting && place != nullptr) {
        g.place = *place;
        g.place_known = true;
        if (hero() != 0 && distance(position_of(hero()), *place) > 40) {
            return false;
        }
    }
    return ccall<bool>(0x00538570, place);
}

bool hero_is_right()
{
    switch (g.choice.wanted_hero()) {
    case HERO_CARNAGE: return carnage::is_active();
    case HERO_VENOM: return _strnicmp(hero_name(), "venom", 5) == 0 && !carnage::is_active();
    default: return _strnicmp(hero_name(), "venom", 5) != 0;
    }
}

void change_hero()
{
    if (g.hero_requested || mem<int>(missions() + 0xF0) != -1 || mem<uint32_t>(missions() + 0x3C) != 0 || mem<uint32_t>(missions() + 0x40) != 0) {
        return;
    }
    if (g.choice.wanted_hero() == HERO_CARNAGE) {
        if (!carnage::is_available() || !carnage::request_switch(true)) {
            return;
        }
    } else {
        char name[32]{};
        std::strcpy(name, g.choice.wanted_hero() == HERO_VENOM ? "venom" : "ultimate_spiderman");
        std::memcpy(reinterpret_cast<void *>(missions() + 0xD0), name, sizeof(name));
        mem<int>(missions() + 0xF0) = 0;
    }
    g.hero_requested = true;
    log_line("hero is changed to %s", HERO_NAMES[g.choice.wanted_hero()].in_english());
}

void finish(outcome end);

void advance_loading()
{
    const auto saves = save_games();
    const bool loading = saves != 0 && mem<bool>(saves + LOADING);
    if (loading) {
        g.started_load = true;
    } else if (!g.started_load && !g.asked_again && g.wait > 3 && saves != 0) {
        // While the menu reads the savegames again there is no latest one for a moment and "continue" does nothing
        g.asked_again = true;
        log_line("the load is requested again");
        tcall<void>(0x0057F410, saves, g.slot);
    } else if (g.started_load) {
        restore_slot();
        log_line("data loaded after %.1f s", g.wait);
        check_heaps("data loaded");
        // Left over from a fight that was broken off; a tour does not begin while another one seems to run
        for (const uint32_t offset : {SV_MISSION_STATUS, SV_TOUR_ACTIVE, SV_TOUR_SUCCESS, SV_TOUR_EVADED}) {
            if (auto *value = shared_variable(offset); value != nullptr) {
                *value = 0;
            }
        }
        if (g_tour.active) {
            go_to(phase::tour);
            return;
        }
        go_to(phase::starting);
        if (!force()) {
            finish(outcome::failed);
        }
        return;
    }
    if (g.wait > 60) {
        log_line("loading takes too long");
        restore_slot();
        finish(outcome::failed);
    }
}

void advance_starting()
{
    if (auto *checkpoint = shared_variable(SV_CHECKPOINT); checkpoint != nullptr && !g.choice.waves && shared_number(SV_MISSION_STATUS) != 7) {
        const auto &fight = FIGHTS[g.choice.fight];
        const int wanted = g.first_try && !g_skip_scenes ? fight.checkpoint : fight.again_checkpoint;
        *checkpoint = g_test.checkpoint >= 0 ? g_test.checkpoint : static_cast<float>(wanted);
    }

    const char *name = g.choice.mission();
    const bool running = is_script(0x40, name);
    if (running) {
        restore_condition();
        const bool begun = g.choice.waves || shared_number(SV_MISSION_STATUS) == 7 || g.wait > 20;
        if (begun) {
            log_line("mission runs after %.1f s", g.wait);
            check_heaps("mission runs");
            g.first_try = false;
            go_to(phase::fight);
        }
        return;
    }

    const bool ready = !mem<bool>(missions() + 0xCC) && level_is_running() && hero() != 0;
    if (ready && !is_script(0x3C, name)) {
        if (!hero_is_right()) {
            change_hero();
        } else if (g.place_known && now_seconds() - g.moved > 5 && distance(position_of(hero()), g.place) > 40) {
            g.moved = now_seconds();
            const vec3 place{g.place.x, g.place.y + 1.5f, g.place.z};
            ccall<void>(0x0064D280, &place, 1);
            log_line("hero moved to %.0f %.0f %.0f", static_cast<double>(place.x), static_cast<double>(place.y), static_cast<double>(place.z));
        } else if (!mem<bool>(missions() + 0x80) && mem<uint32_t>(missions() + 0x40) == 0 && mem<uint32_t>(missions() + 0x3C) == 0 &&
                   g.wait > 3 * g.force_tries && g.force_tries < 8) {
            log_line("mission is requested again");
            force();
        }
    }

    if (g.wait > 90) {
        log_line("mission did not start: lock %d, forced %d, hero %s, script %d/%d", mem<bool>(missions() + 0xCC), mem<bool>(missions() + 0x80),
                 hero_name(), mem<uint32_t>(missions() + 0x3C) != 0, mem<uint32_t>(missions() + 0x40) != 0);
        mem<bool>(missions() + 0x80) = false;
        finish(outcome::failed);
    }
}

// ---------------------------------------------------------------------------------------------
// Waves: data of the script *_combat_tour*

constexpr uint32_t TOUR_DATA_SIZE = 472;
constexpr uint32_t TOUR_INDEX = 4;
constexpr uint32_t TOUR_PLACES = 16;
constexpr uint32_t TOUR_SPAWNED = 136;
constexpr uint32_t TOUR_DEAD = 140;
constexpr uint32_t TOUR_ENEMIES = 164;
constexpr double COMBO_TIME = 7;
constexpr double PAUSE_TIME = 4;
constexpr float PAUSE_HEALTH = 0.2f;
constexpr uint32_t FACING_NATIVE = 0x006830E0;

uint32_t find_tour_data()
{
    if (var<uint32_t>(0x00965EE4) == 0) {
        return 0;
    }
    const uint32_t hash = to_hash((std::string{"_"} + g.choice.mission()).c_str());
    const auto object = ccall<uint32_t>(0x0059ED20, &hash);
    if (object == 0 || mem<uint32_t>(object + 0x10) != TOUR_DATA_SIZE) {
        return 0;
    }
    return mem<uint32_t>(object + 0x14);
}

int number(uint32_t offset)
{
    return static_cast<int>(std::lround(mem<float>(g.data + offset)));
}

void count_kills(int count)
{
    for (int i = 0; i < count; ++i) {
        ++g.kills;
        ++g.combo;
        g.combo_left = COMBO_TIME;
        g.best_combo = std::max(g.best_combo, g.combo);
        g.points += 100L * std::min(g.combo, 10);
    }
}

// Later waves are the last ones of the tour with stronger enemies
void strengthen(int index)
{
    const int extra = g.wave - LEVELS[g.choice.level].last - 1;
    for (int i = 0; i < std::min(index, 11); ++i) {
        const auto handle = g.data + TOUR_ENEMIES + static_cast<uint32_t>(i) * 4;
        if (g.scaled[i] == mem<uint32_t>(handle)) {
            continue;
        }
        g.scaled[i] = mem<uint32_t>(handle);
        auto *health = extra > 0 ? health_of(tcall<uint32_t>(0x00601660, handle)) : nullptr;
        if (health != nullptr && health[0] > 0) {
            const float factor = 1 + LEVELS[g.choice.level].health * static_cast<float>(std::min(extra, 40));
            health[2] *= factor;
            health[0] *= factor;
        }
    }
}

// The script function entity.set_abs_xz_facing(vector3d), then the camera goes behind the hero
void turn_hero(vec3 target)
{
    // vm_stack: the pointer to its end is at +0x184
    alignas(8) uint32_t stack[0x190 / 4]{};
    stack[0] = mem<uint32_t>(hero() + 0x1C);
    std::memcpy(&stack[1], &target, sizeof(target));
    stack[0x184 / 4] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&stack[4]));
    using native_t = bool(__fastcall *)(uint32_t, uint32_t, void *, int);
    reinterpret_cast<native_t>(FACING_NATIVE)(0, 0, stack, 0);
    if (const auto camera = var<uint32_t>(0x00959A70); camera != 0) {
        using correct_t = void(__fastcall *)(uint32_t, uint32_t, float);
        reinterpret_cast<correct_t>(mem<uint32_t>(mem<uint32_t>(camera) + 0x2D0))(camera, 0, 0.0f);
    }
    log_line("hero turned to %.0f %.0f %.0f", static_cast<double>(target.x), static_cast<double>(target.y), static_cast<double>(target.z));
}

// First wave: looks to the place where the enemies appear, then to the enemies. Not any more once the player has moved.
void face_enemies()
{
    if (g.turned >= 2 || g.wave > 1) {
        return;
    }
    const auto at = position_of(hero());
    const auto flat = [&at](const vec3 &p) { return std::hypot(p.x - at.x, p.z - at.z); };
    if (g.turned == 0) {
        g.turned = 1;
        g.turned_at = at;
        const auto place = mem<vec3>(g.data + TOUR_PLACES);
        if (const float far_away = flat(place); far_away > 3 && far_away < 80) {
            turn_hero(place);
        }
        return;
    }
    if (flat(g.turned_at) > 1.5f) {
        g.turned = 2;
        return;
    }
    if (g.last_spawned == 0 || g.spawn_age < 0.3) {
        return;
    }
    vec3 middle;
    int count = 0;
    for (int i = 0; i < std::min(g.last_spawned, 11); ++i) {
        const auto enemy = tcall<uint32_t>(0x00601660, g.data + TOUR_ENEMIES + static_cast<uint32_t>(i) * 4);
        if (enemy == 0) {
            continue;
        }
        const auto p = position_of(enemy);
        if (flat(p) < 80) {
            middle = {middle.x + p.x, middle.y + p.y, middle.z + p.z};
            ++count;
        }
    }
    g.turned = 2;
    if (count > 0) {
        const auto n = static_cast<float>(count);
        middle = {middle.x / n, middle.y / n, middle.z / n};
        if (flat(middle) > 1) {
            turn_hero(middle);
        }
    }
}

void advance_waves(double dt)
{
    if (shared_number(SV_TOUR_ACTIVE) == 0) {
        return;
    }
    if (g.data == 0) {
        g.data = find_tour_data();
        if (g.data == 0) {
            if (g.wait > 20) {
                log_line("data of the tour not found");
                finish(outcome::failed);
            }
            return;
        }
        log_line("tour data at %08X", static_cast<unsigned>(g.data));
    }
    if (!g.positions_set) {
        for (uint32_t i = 1; i < 10; ++i) {
            mem<vec3>(g.data + TOUR_PLACES + i * 12) = mem<vec3>(g.data + TOUR_PLACES);
        }
        g.positions_set = true;
    }

    if (g.combo_left > 0 && !g.cleared) {
        g.combo_left -= dt;
        if (g.combo_left <= 0) {
            g.combo = 0;
        }
    }
    g.wave_note = std::max(g.wave_note - dt, 0.0);

    // The script begins the next wave as soon as both counters are equal. One defeated enemy is held back in its
    // counter from the start of the wave on, so it waits until the break is over.
    const int last = LEVELS[g.choice.level].last;
    const int index = number(TOUR_INDEX);
    if (index != g.last_index) {
        if (g.last_index >= 0) {
            g.points += 250L * g.wave;
        }
        ++g.wave;
        g.wave_note = 2.5;
        g.last_dead = 0;
        g.last_spawned = 0;
        g.spawn_age = 0;
        g.cleared = false;
        mem<float>(g.data + TOUR_DEAD) -= 1;
        std::fill(std::begin(g.scaled), std::end(g.scaled), 0u);
        log_line("wave %d (index %d), %ld points", g.wave, index, g.points);

        // The tour would be won after its last wave: goes back three waves
        g.last_index = index;
        if (index >= last) {
            g.last_index = std::max(last - 3, 0);
            mem<float>(g.data + TOUR_INDEX) = static_cast<float>(g.last_index);
        }
    }

    const int dead = number(TOUR_DEAD) + 1;
    const int spawned = number(TOUR_SPAWNED);
    if (dead > g.last_dead) {
        count_kills(std::min(dead - g.last_dead, 11));
    }
    g.last_dead = dead;
    g.spawn_age = spawned != g.last_spawned ? 0 : g.spawn_age + dt;
    g.last_spawned = spawned;
    g.alive = std::max(spawned - dead, 0);
    strengthen(spawned);
    face_enemies();

    // The enemies appear one after another
    if (spawned == 0 || dead < spawned || g.spawn_age < 1) {
        g.cleared = false;
    } else if (!g.cleared) {
        g.cleared = true;
        g.pause = PAUSE_TIME;
        if (auto *health = health_of(hero()); health != nullptr && health[0] > 0) {
            health[0] = std::max(health[0], std::min(health[0] + PAUSE_HEALTH * health[2], health[2]));
        }
        log_line("wave %d cleared, %d enemies", g.wave, dead);
    } else if (g.pause > 0) {
        g.pause -= dt;
        if (g.pause <= 0) {
            mem<float>(g.data + TOUR_DEAD) = mem<float>(g.data + TOUR_SPAWNED);
            g.last_dead = spawned + 1;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Fight and result

// The mission S10 goes on after the fight: four people have to be saved from their cars in time, and each of them can
// still lose it. In the arena only the boss counts. The script moves its checkpoint on as soon as she is beaten.
bool sable_is_beaten(int status)
{
    return !g.choice.waves && std::strcmp(FIGHTS[g.choice.fight].id, "sable") == 0 && status == 7 && g.time > 1 && g_test.checkpoint < 2 &&
           shared_number(SV_CHECKPOINT) == 2;
}

// The mission S02 goes on after Shocker with two waves of muggers in an alley, and only then reports the victory. The script
// sets this number first of all when he is beaten, no matter by what: start_mugger_fight().
bool is_shocker()
{
    return !g.choice.waves && std::strcmp(FIGHTS[g.choice.fight].id, "shocker") == 0;
}

bool shocker_is_beaten(int status)
{
    if (!is_shocker() || status != 7 || !g.boss_seen) {
        return false;
    }
    const uint32_t hash = to_hash("_s02_workout");
    const auto object = var<uint32_t>(0x00965EE4) != 0 ? ccall<uint32_t>(0x0059ED20, &hash) : 0;
    const auto data = object != 0 && mem<uint32_t>(object + 0x10) >= 80 ? mem<uint32_t>(object + 0x14) : 0;
    return data != 0 && mem<float>(data + 76) > 0.5f;
}

// Many missions end behind a black picture (script function blackscreen_on). The script stands still during the result and
// never takes it away again: only a black screen would be seen instead of the result.
void take_black_picture_away()
{
    constexpr uint32_t BLACK = 0xF4;  // in the mission manager: how black, change per second, state (3 and 4 = loading)
    const auto manager = missions();
    if (game() == 0 || manager == 0 || !mem<bool>(game() + 0x165)) {
        return;
    }
    if (mem<int>(manager + BLACK + 8) < 3 && mem<float>(manager + BLACK) > 0) {
        log_line("black picture of the mission's end taken away");
        mem<float>(manager + BLACK) = 0;  // as at the start of a mission, 0x005DA195
        mem<float>(manager + BLACK + 4) = -1;
        mem<int>(manager + BLACK + 8) = 0;
    }
    mem<bool>(game() + 0x165) = false;
}

// Films of the scripts run in a loop of their own, no step of the arena is called meanwhile. After Electro one lasts most of
// a minute. In the rush the next boss follows at once, the script goes on as after the end of the film.
constexpr uint32_t FILM_CALL = 0x00663B7B;  // the only call by the scripts
constexpr uint32_t PLAY_FILM = 0x006299E0;

bool __cdecl play_film(const char *name, const char *text, bool flag)
{
    if (g_skip_scenes && g.session && g.choice.rush) {
        log_line("rush: film %s left out", name != nullptr ? name : "?");
        return false;
    }
    return ccall<bool>(PLAY_FILM, name, text, flag);
}

void finish(outcome end)
{
    if (g_tour.active) {
        g_tour.failed = true;
        go_to(phase::tour);
        return;
    }
    close_pause_menu();
    if (g.choice.is_sable()) {
        arena_sable::leave();
        if (end == outcome::won) {
            rewards::sable_beaten();
        }
    }
    g.end = end;
    g.rank = -1;
    if (g.choice.waves) {
        g.tokens = suits::arena_waves(g.wave - 1);
        stats::arena_waves(g.choice.level, g.wave - 1, g.kills, g.best_combo, g.time);
    } else if (end == outcome::won) {
        g.tokens = suits::arena_won(1);
        stats::arena_boss(g.choice.fight, g.time);
        g_rush.tokens += g.tokens;
    }
    if (g.choice.rush) {
        if (end == outcome::won) {
            g_rush.time += g.time;
            g_rush.health = g.health_left;
            ++g_rush.index;
            log_line("rush: %u of %u done, %.2f s, health %.2f", static_cast<unsigned>(g_rush.index), static_cast<unsigned>(g_rush.list.size()), g_rush.time, static_cast<double>(g_rush.health));
            if (g_rush.index >= g_rush.list.size()) {
                stats::arena_rush(static_cast<int>(g_rush.list.size()));
                g.rank = add_score({g.choice.key(), std::lround(g_rush.time * 100), 0, ""});
            } else {
                restore_condition();
                g.choice.fight = g_rush.list[g_rush.index];
                if (begin_session()) {
                    return;
                }
                g.end = outcome::failed;
            }
        }
    } else if (g.choice.waves && g.points > 0) {
        g.rank = add_score({g.choice.key(), g.points, g.wave, ""});
    } else if (!g.choice.waves && end == outcome::won) {
        g.rank = add_score({g.choice.key(), std::lround(g.time * 100), 0, ""});
    }
    constexpr const char *NAMES[] = {"none", "won", "lost", "left", "failed"};
    check_heaps("result");
    log_line("result: %s, %.2f s, wave %d, %d kills, %ld points, place %d", NAMES[static_cast<int>(g.end)], g.time, g.wave, g.kills, g.points, g.rank + 1);
    restore_condition();
    g.row = 0;
    g.choosing = false;
    g.result_choice = g.choice;
    g.next = -1;
    g_test.wait = 0;
    go_to(phase::result);
}

void advance_fight(double dt, bool leave)
{
    const bool play = in_normal_play();
    const bool cutscene = in_cutscene();
    const auto status = shared_number(SV_MISSION_STATUS);
    const bool ended = g.pending != outcome::none;
    auto *health = health_of(hero());

    if (play && !ended && (g.choice.waves ? g.data != 0 : status == 7) && (!g.choice.is_sable() || arena_sable::has_begun())) {
        g.time += dt;
    }
    if (!g.choice.waves && std::strcmp(FIGHTS[g.choice.fight].id, "rhino") == 0) {
        show_rhino_bar(!ended && !cutscene && status == 7);
    }
    if (!g.choice.waves && !ended) {
        if (const float left = boss_health(); left >= 0) {
            g.boss_left = left;
        }
        if (status != g.last_status) {
            log_line("status %d after %.1f s, boss %.0f", status, g.time, static_cast<double>(g.boss_left));
            g.last_status = status;
        }
    }
    // For the test the time runs from the first picture of the boss on, also in scenes and menus
    if (!g.boss_seen && !g.choice.waves && !cutscene && (boss_bar_is_shown() || g.time > 1)) {
        g.boss_seen = true;
        log_line("boss is there after %.1f s%s", g.wait, boss_bar_is_shown() ? "" : ", without health bar");
    }
    g.test_time += g.boss_seen ? dt : 0;
    if (play && !ended && !g.choice.waves && g.time - g.chase_noted >= 1 && chase_meter_is_shown()) {
        g.chase_noted = g.time;
        log_line("chase: %.0f %% left after %.1f s", static_cast<double>(chase_part()), g.time);
    }
    if (g.choice.waves && !ended && play) {
        advance_waves(dt);
        if (g.now != phase::fight) {
            return;
        }
    }
    // Nothing else may begin: waves have no other missions, after a boss the story would go on
    if (g.choice.waves || ended) {
        g.locked = g.locked || !mem<bool>(missions() + 0xCC);
        mem<bool>(missions() + 0xCC) = true;
    }

    if (play && !ended && health != nullptr && health[2] > 0) {
        // Rush: what was left and half of the highest value
        if (g.choice.rush && g_rush.index > 0 && !g.health_set && g.time > 0.5) {
            g.health_set = true;
            health[0] = std::min(health[0], std::min(g_rush.health + 0.5f, 1.0f) * health[2]);
        }
        g.health_left = std::clamp(health[0] / health[2], 0.0f, 1.0f);
    }

    if (g_test.win_after > 0 && !ended && g.test_time > static_cast<double>(g_test.win_after)) {
        log_line("test: counts as won");
        if (g.choice.is_sable()) {
            arena_sable::knock_out();
        }
        g.pending = outcome::won;
        return;
    }
    if (g_test.lose_after > 0 && g.time > static_cast<double>(g_test.lose_after) && health != nullptr && health[0] > 0) {
        log_line("test: hero loses");
        health[0] = 0;
    }

    g.dead = play && health != nullptr && health[0] <= 0 ? g.dead + dt : 0;
    if (!ended) {
        const auto sable = g.choice.is_sable() && g.dead <= 0 ? arena_sable::advance(static_cast<float>(dt), play) : arena_sable::progress::running;
        if (sable == arena_sable::progress::beaten) {
            arena_sable::knock_out();
            g.pending = outcome::won;
        } else if (sable == arena_sable::progress::gone) {
            g.pending = outcome::left;
        } else if (!g.choice.waves && status == 2) {
            g.pending = outcome::won;
        } else if (sable_is_beaten(status)) {
            log_line("Sable is beaten, the rescues after her do not count here");
            g.pending = outcome::won;
        } else if (shocker_is_beaten(status)) {
            log_line("Shocker is beaten, the muggers after him do not count here");
            g.pending = outcome::won;
        } else if (!g.choice.waves && status == 3) {
            g.pending = outcome::lost;
        } else if (g.dead > 0.3) {
            g.pending = outcome::lost;
        } else if (g.choice.waves && g.data != 0 && shared_number(SV_TOUR_ACTIVE) == 0) {
            g.pending = shared_number(SV_TOUR_EVADED) != 0 ? outcome::left : outcome::lost;
        } else if (!g.choice.waves && g.wait > 5 && status != 7 && mem<uint32_t>(missions() + 0x40) == 0 && mem<uint32_t>(missions() + 0x3C) == 0 && !cutscene) {
            g.outside += dt;
            // Wolverine's mission reports the victory and clears it again before anybody can see it
            if (g.outside > 0.5 && g.boss_left >= 0 && g.boss_left <= 1 && health != nullptr && health[0] > 0) {
                log_line("the boss is beaten and the mission is over");
                g.pending = outcome::won;
            } else if (g.outside > 20) {
                log_line("the mission is gone, status %d", status);
                g.pending = outcome::left;
            }
        } else {
            g.outside = 0;
        }
        if (g.pending != outcome::none) {
            log_line("end: status %d, health %.0f, %.2f s", status, health != nullptr ? static_cast<double>(health[0]) : -1.0, g.time);
            if (g.pending == outcome::lost && !g.choice.waves && health != nullptr && health[0] > 0) {
                if (chase_meter_is_shown() && chase_part() < 5) {
                    log_line("the opponent got away");
                } else {
                    log_line("the script counts it as lost, the hero lives");
                }
            }
            g.outside = 0;
        } else if (leave && play) {
            g.leave_held += dt;
            if (g.leave_held > 1) {
                finish(outcome::left);
            }
        } else {
            g.leave_held = 0;
        }
        return;
    }

    // The scene of the victory is shown to its end. The question of the game after a defeat comes after 4.6 s.
    g.since_end += dt;
    g.outside = cutscene ? 0 : g.outside + dt;
    const double shown = g.pending == outcome::won ? 2.5 : 1.5;
    if ((g.since_end > shown && g.outside > shown * 0.6) || g.since_end > (g.pending == outcome::won ? 90 : 4)) {
        finish(g.pending);
    }
}

DWORD WINAPI end_process(void *)
{
    Sleep(8000);
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}

// Everything the next process has to know about the session
std::string session_text()
{
    char text[256];
    const auto &c = g.choice;
    std::snprintf(text, sizeof(text), "%d %d %d %d %d %d %d %u %u %.3f %.4f", c.waves, c.rush, c.fight, c.place, c.level, c.hero, g.first_try,
                  static_cast<unsigned>(g_test.step), static_cast<unsigned>(g_rush.index), g_rush.time, static_cast<double>(g_rush.health));
    std::string result{text};
    for (const int fight : g_rush.list) {
        result += " " + std::to_string(fight);
    }
    return result;
}

bool read_session(const char *text)
{
    int waves = 0;
    int rush = 0;
    int first = 0;
    unsigned step = 0;
    unsigned index = 0;
    int used = 0;
    choice_t c;
    rush_t r;
    if (std::sscanf(text, "%d %d %d %d %d %d %d %u %u %lf %f%n", &waves, &rush, &c.fight, &c.place, &c.level, &c.hero, &first, &step, &index,
                    &r.time, &r.health, &used) != 11) {
        return false;
    }
    c.waves = waves != 0;
    c.rush = rush != 0;
    for (const char *rest = text + used; *rest != '\0' && r.list.size() < std::size(FIGHTS);) {
        char *end = nullptr;
        const long fight = std::strtol(rest, &end, 10);
        if (end == rest) {
            break;
        }
        if (fight < 0 || fight >= FIGHT_COUNT) {
            return false;
        }
        r.list.push_back(static_cast<int>(fight));
        rest = end;
    }
    r.index = index;
    if (c.fight < 0 || c.fight >= FIGHT_COUNT || c.place < 0 || c.place >= static_cast<int>(std::size(PLACES)) || c.level < 0 ||
        c.level >= static_cast<int>(std::size(LEVELS)) || c.hero < HERO_SPIDER || c.hero > HERO_CARNAGE || (c.rush && r.index >= r.list.size())) {
        return false;
    }
    g.choice = c;
    g.first_try = first != 0;
    g_rush = r;
    g_test.step = step;
    return true;
}

// The next process waits for the end of this one.
bool restart_game()
{
    char pid[16];
    std::snprintf(pid, sizeof(pid), "%lu", GetCurrentProcessId());
    SetEnvironmentVariableA(PARENT_VARIABLE, pid);

    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH - 1);
    std::wstring line{GetCommandLineW()};
    line.push_back(L'\0');
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION info{};
    const bool ok = CreateProcessW(exe, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &info) != 0;
    SetEnvironmentVariableA(PARENT_VARIABLE, nullptr);
    SetEnvironmentVariableA(NEXT_VARIABLE, nullptr);
    if (!ok) {
        log_line("the game could not be started again, error %lu", GetLastError());
        return false;
    }
    AllowSetForegroundWindow(info.dwProcessId);
    log_line("the game starts anew: process %lu", info.dwProcessId);
    CloseHandle(info.hThread);
    CloseHandle(info.hProcess);
    var<uint8_t>(0x0095C178) = 1;  // end of the program, like "quit" in the main menu
    if (const auto thread = CreateThread(nullptr, 0, end_process, nullptr, 0, nullptr); thread != nullptr) {
        CloseHandle(thread);
    }
    return true;
}

void wait_for_parent()
{
    char pid[16]{};
    if (GetEnvironmentVariableA(PARENT_VARIABLE, pid, sizeof(pid)) == 0) {
        return;
    }
    SetEnvironmentVariableA(PARENT_VARIABLE, nullptr);
    g_test.start.clear();
    char next[512]{};
    const DWORD length = GetEnvironmentVariableA(NEXT_VARIABLE, next, sizeof(next));
    SetEnvironmentVariableA(NEXT_VARIABLE, nullptr);
    if (length > 0 && length < sizeof(next)) {
        g_handed_over = read_session(next);
        log_line("session handed over: %s, %s", next, g_handed_over ? "ok" : "not readable");
    }
    if (const auto process = OpenProcess(SYNCHRONIZE, FALSE, std::strtoul(pid, nullptr, 10)); process != nullptr) {
        WaitForSingleObject(process, 20000);
        CloseHandle(process);
    }
}

// ---------------------------------------------------------------------------------------------
// Input

enum key_id { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_OK, KEY_BACK, KEY_CLICK, KEY_TAB_LEFT, KEY_TAB_RIGHT, KEY_COUNT };

struct input_t {
    bool down[KEY_COUNT]{};
    bool pressed[KEY_COUNT]{};
    bool leave = false;
    bool any = false;
};

struct pointer_t {
    float x = -1;  // 0..1
    float y = -1;
    double moved = -100;
};
pointer_t g_pointer;

input_t read_input()
{
    static bool s_down[KEY_COUNT]{};
    input_t in;
    const auto window = var<HWND>(0x00971F98);
    const bool front = window != nullptr && GetForegroundWindow() == window;
    const auto key = [front](int code) { return front && (GetAsyncKeyState(code) & 0x8000) != 0; };
    const auto pad = [](const char *name) { return gamepad_button_down(name); };

    in.down[KEY_UP] = key(VK_UP) || key('W') || pad_menu_down(menu_direction::up);
    in.down[KEY_DOWN] = key(VK_DOWN) || key('S') || pad_menu_down(menu_direction::down);
    in.down[KEY_LEFT] = key(VK_LEFT) || key('A') || pad_menu_down(menu_direction::left);
    in.down[KEY_RIGHT] = key(VK_RIGHT) || key('D') || pad_menu_down(menu_direction::right);
    in.down[KEY_OK] = key(VK_RETURN) || key(VK_SPACE) || pad("cross");
    in.down[KEY_BACK] = key(VK_ESCAPE) || key(VK_BACK) || pad("circle");
    in.down[KEY_CLICK] = key(VK_LBUTTON);
    in.down[KEY_TAB_LEFT] = key('Q') || pad("l1");
    in.down[KEY_TAB_RIGHT] = key('E') || pad("r1");
    in.leave = key(VK_BACK) || (pad("l3") && pad("r3"));
    for (int i = 0; i < KEY_COUNT; ++i) {
        in.pressed[i] = in.down[i] && !s_down[i];
        s_down[i] = in.down[i];
        in.any = in.any || in.down[i];
    }

    static pad_menu_repeat s_repeat;
    const auto held = static_cast<int>(std::find(in.down, in.down + KEY_RIGHT + 1, true) - in.down);
    if (s_repeat.step(held <= KEY_RIGHT ? held : -1, now_seconds())) {
        in.pressed[held] = true;
    }

    POINT point{};
    RECT client{};
    if (front && GetCursorPos(&point) != 0 && ScreenToClient(window, &point) != 0 && GetClientRect(window, &client) != 0 && client.right > 0 && client.bottom > 0) {
        const float x = static_cast<float>(point.x) / static_cast<float>(client.right);
        const float y = static_cast<float>(point.y) / static_cast<float>(client.bottom);
        if (std::abs(x - g_pointer.x) + std::abs(y - g_pointer.y) > 0.0005f) {
            g_pointer = {x, y, g_pointer.x < 0 ? -100 : now_seconds()};
        }
    }
    return in;
}

// ---------------------------------------------------------------------------------------------
// Pages

// Numbers of the places on the pages, also for the pointer
enum { TAB = 100, CARD = 200, BACK = 300, SUIT = 400 };  // SUIT + hero
enum wave_row { ROW_PLACE, ROW_LEVEL, ROW_HERO, ROW_SUIT, ROW_START, ROW_COUNT };
enum mode_id { MODE_BOSS, MODE_RUSH, MODE_WAVES, MODE_COUNT };

constexpr int COLUMNS = 6;

struct area_t {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int row = -1;
};
std::vector<area_t> g_areas;  // of the page shown last, 0..1

int mode()
{
    return g.choice.waves ? MODE_WAVES : g.choice.rush ? MODE_RUSH : MODE_BOSS;
}

// Suits (suits.h): the ones for the arena are remembered on their own, the city keeps the equipped one.
bool has_suits(int hero)
{
    const auto &all = suits::all();
    return std::any_of(all.begin(), all.end(), [&](const auto &suit) { return static_cast<int>(suit.figure) == hero; });
}

bool suit_counts(const fight_t &fight)
{
    return fight.costume == OWN_SUIT && has_suits(fight.hero);
}

void change_suit(int hero, int step)
{
    const auto figure = static_cast<suits::figure_t>(hero);
    suits::choose_arena_suit(figure, suits::neighbour(figure, suits::arena_suit(figure), step));
}

// Lines of the rush: start, then a suit for every hero who has a fight in it
std::vector<int> rush_rows()
{
    std::vector<int> rows{ROW_START};
    const auto list = beaten_fights();
    for (int hero = 0; hero < HERO_COUNT; ++hero) {
        if (has_suits(hero) && std::any_of(list.begin(), list.end(), [&](int fight) { return FIGHTS[fight].hero == hero && suit_counts(FIGHTS[fight]); })) {
            rows.push_back(SUIT + hero);
        }
    }
    return rows;
}

void show_mode(int mode)
{
    g.on_suit = false;
    g.choice.waves = mode == MODE_WAVES;
    g.choice.rush = mode == MODE_RUSH;
    g.row = mode == MODE_BOSS ? g.choice.fight : mode == MODE_RUSH ? ROW_START : 0;
}

bool hero_is_possible(int hero)
{
    return hero != HERO_CARNAGE || g_story_finished || modern_ini::get_int("Carnage", "Force", 0) != 0;
}

void change(int row, int step)
{
    auto &c = g.choice;
    const auto turn = [step](int &value, int count) { value = (value + step + count) % count; };
    switch (row) {
    case ROW_PLACE: turn(c.place, static_cast<int>(std::size(PLACES))); break;
    case ROW_LEVEL: turn(c.level, static_cast<int>(std::size(LEVELS))); break;
    case ROW_HERO:
        do {
            turn(c.hero, HERO_COUNT);
        } while (!hero_is_possible(c.hero));
        break;
    case ROW_SUIT: change_suit(c.hero, step); break;
    default: break;
    }
}

int row_under_pointer()
{
    if (now_seconds() - g_pointer.moved > 4) {
        return -1;
    }
    for (auto a = g_areas.rbegin(); a != g_areas.rend(); ++a) {
        if (g_pointer.x >= a->x0 && g_pointer.x < a->x1 && g_pointer.y >= a->y0 && g_pointer.y < a->y1) {
            return a->row;
        }
    }
    return -1;
}

// Which bosses are beaten in the last savegame? Later sessions change nothing about it.
void read_progress()
{
    static bool s_done = false;
    const auto saves = save_games();
    if (s_done || saves == 0) {
        return;
    }
    s_done = true;
    const int slot = recent_slot(saves);
    const auto buffer = slot >= 0 ? mem<uint32_t>(saves + SLOT_BUFFERS + static_cast<uint32_t>(slot) * 4) : 0;
    const float story = buffer != 0 ? mem<float>(buffer + DATA_START + GV_STORY) : 0;
    g_story_finished = buffer != 0 && std::abs(mem<float>(buffer + DATA_START + GV_STORY_FINISHED)) > 0.5f;
    const int step = story_step(story);
    int count = 0;
    for (int i = 0; i < FIGHT_COUNT; ++i) {
        g_beaten[i] = g_all_bosses || g_story_finished || step > FIGHTS[i].step;
        count += g_beaten[i] ? 1 : 0;
    }
    g_beaten[SABLE_FIGHT] = g_beaten[SABLE_FIGHT] && g_sable_fight;
    log_line("savegame: slot %d, story %.0f, step %d, finished %d, %d bosses open", slot, static_cast<double>(story), step, g_story_finished, count);
}

void open_page()
{
    log_line("page opened");
    read_progress();
    suits::look_at_slot(save_games() != 0 ? recent_slot(save_games()) : -1);
    go_to(phase::page);
    g.on_tabs = false;
    show_mode(mode());
}

// Waits for free keys, otherwise the game would see them
void choose_next(int item)
{
    g.next = item;
    g.next_wait = 0;
}

void start_choice()
{
    if ((mode() == MODE_BOSS && !g_beaten[g.choice.fight]) || (mode() == MODE_RUSH && beaten_fights().empty())) {
        return;
    }
    g.first_try = true;
    choose_next(ITEM_AGAIN);
}

void leave_choice_page()
{
    if (g.now == phase::page) {
        suits::release_icons();
        suits::look_at_slot(-1);
        go_to(phase::off);
    } else {
        // The result still belongs to the fight before
        g.choice = g.result_choice;
        g.choosing = false;
        g.row = 0;
    }
}

void use_choice_page(const input_t &in)
{
    const int hit = row_under_pointer();
    const bool moved = now_seconds() - g_pointer.moved < 0.1;
    const bool click = in.pressed[KEY_CLICK] && hit >= 0;
    if (in.pressed[KEY_BACK] || (click && hit == BACK)) {
        leave_choice_page();
        return;
    }
    const int tab = (in.pressed[KEY_TAB_RIGHT] ? 1 : 0) - (in.pressed[KEY_TAB_LEFT] ? 1 : 0);
    if (tab != 0) {
        show_mode((mode() + tab + MODE_COUNT) % MODE_COUNT);
        return;
    }
    if (click && hit >= TAB && hit < TAB + MODE_COUNT) {
        show_mode(hit - TAB);
        g.on_tabs = false;
        return;
    }

    const int down = (in.pressed[KEY_DOWN] ? 1 : 0) - (in.pressed[KEY_UP] ? 1 : 0);
    const int right = (in.pressed[KEY_RIGHT] ? 1 : 0) - (in.pressed[KEY_LEFT] ? 1 : 0);
    const bool on_page = hit >= 0 && hit != BACK && (hit < TAB || hit >= CARD);
    if (g.on_tabs) {
        if (right != 0) {
            show_mode((mode() + right + MODE_COUNT) % MODE_COUNT);
            return;
        }
        if (down > 0 || in.pressed[KEY_OK]) {
            g.on_tabs = false;
            return;
        }
        if (!on_page || !(moved || click)) {
            return;
        }
        g.on_tabs = false;
    }

    if (mode() == MODE_BOSS) {
        auto &fight = g.choice.fight;
        const bool on_card = hit >= CARD && hit < CARD + fight_count();
        if (on_card && (moved || click)) {
            fight = hit - CARD;
            g.on_suit = false;
        }
        const int hero = FIGHTS[fight].hero;
        const bool on_suit_row = hit >= SUIT && hit < SUIT + HERO_COUNT;
        g.on_suit = (g.on_suit || (on_suit_row && (moved || click))) && suit_counts(FIGHTS[fight]);
        if (g.on_suit) {
            if (click && on_suit_row) {
                change_suit(hero, 1);
            } else if (right != 0) {
                change_suit(hero, right);
            } else if (down < 0) {
                g.on_suit = false;
            } else if (in.pressed[KEY_OK]) {
                start_choice();
            }
            return;
        }
        if (down > 0 && fight >= fight_count() - COLUMNS && suit_counts(FIGHTS[fight])) {
            g.on_suit = true;
            return;
        }
        if (right != 0) {
            fight = (fight + right + fight_count()) % fight_count();
        } else if (down < 0 && fight < COLUMNS) {
            g.on_tabs = true;
        } else if (down != 0) {
            fight = std::clamp(fight + down * COLUMNS, 0, fight_count() - 1);
        }
        if (in.pressed[KEY_OK] || (click && on_card)) {
            start_choice();
        }
    } else if (mode() == MODE_RUSH) {
        const auto rows = rush_rows();
        if (std::find(rows.begin(), rows.end(), hit) != rows.end() && (moved || click)) {
            g.row = hit;
        }
        const auto here = std::find(rows.begin(), rows.end(), g.row);
        const int at = here != rows.end() ? static_cast<int>(here - rows.begin()) : 0;
        if (down < 0 && at == 0) {
            g.on_tabs = true;
            return;
        }
        g.row = rows[static_cast<size_t>(std::clamp(at + down, 0, static_cast<int>(rows.size()) - 1))];
        if (g.row >= SUIT && (right != 0 || (click && hit == g.row))) {
            change_suit(g.row - SUIT, right != 0 ? right : 1);
        } else if (in.pressed[KEY_OK] || (click && hit == ROW_START)) {
            start_choice();
        }
    } else {
        const bool on_row = hit >= 0 && hit < ROW_COUNT;
        if (on_row && (moved || click)) {
            g.row = hit;
        }
        if (down < 0 && g.row == 0) {
            g.on_tabs = true;
            return;
        }
        g.row = std::clamp(g.row + down, 0, ROW_COUNT - 1);
        if (g.row == ROW_SUIT && !has_suits(g.choice.hero)) {
            g.row += down < 0 ? -1 : 1;
        }
        if (right != 0) {
            change(g.row, right);
        } else if (in.pressed[KEY_OK] || (click && on_row)) {
            if (g.row == ROW_START) {
                start_choice();
            } else {
                change(g.row, 1);
            }
        }
    }
}

void use_result_page(const input_t &in)
{
    if (g.wait < 0.6) {
        return;
    }
    const int hit = row_under_pointer();
    if (hit >= 0 && now_seconds() - g_pointer.moved < 0.1) {
        g.row = hit;
    }
    g.row = (g.row + (in.pressed[KEY_DOWN] ? 1 : 0) - (in.pressed[KEY_UP] ? 1 : 0) + ITEM_COUNT) % ITEM_COUNT;
    if (in.pressed[KEY_CLICK] && hit >= 0) {
        g.row = hit;
        choose_next(g.row);
    } else if (in.pressed[KEY_OK]) {
        choose_next(g.row);
    }
}

void do_next()
{
    const int item = g.next;
    g.next = -1;
    if (item == ITEM_OTHER) {
        g.choosing = true;
        g.on_tabs = false;
        show_mode(mode());
    } else if (item == ITEM_MENU) {
        if (main_menu_return::start()) {
            go_to(phase::leaving);
        }
    } else {
        if (g.choice.rush) {
            g_rush = {};
            g_rush.list = beaten_fights();
            if (g_rush.list.empty()) {
                log_line("no boss is beaten yet");
                return;
            }
            g.choice.fight = g_rush.list.front();
            g.first_try = false;
        }
        if (!begin_session() && g.in_game) {
            finish(outcome::failed);
        }
    }
}

bool set_choice(const std::string &text)
{
    auto &c = g.choice;
    c.rush = _stricmp(text.c_str(), "rush") == 0;
    if (c.rush) {
        c.waves = false;
        return true;
    }
    for (int i = 0; i < fight_count(); ++i) {
        if (_stricmp(text.c_str(), FIGHTS[i].id) == 0) {
            c.waves = false;
            c.fight = i;
            return true;
        }
    }

    // place[.level[.hero]]
    std::vector<std::string> parts{""};
    for (const char letter : text) {
        if (letter == '.') {
            parts.emplace_back();
        } else {
            parts.back() += letter;
        }
    }
    bool found = false;
    for (size_t i = 0; i < std::size(PLACES); ++i) {
        if (_stricmp(parts[0].c_str(), PLACES[i].id) == 0) {
            c.waves = true;
            c.place = static_cast<int>(i);
            found = true;
        }
    }
    for (size_t i = 0; parts.size() > 1 && i < std::size(LEVELS); ++i) {
        if (_stricmp(parts[1].c_str(), LEVELS[i].id) == 0) {
            c.level = static_cast<int>(i);
        }
    }
    if (parts.size() > 2) {
        c.hero = _stricmp(parts[2].c_str(), "venom") == 0 ? HERO_VENOM : _stricmp(parts[2].c_str(), "carnage") == 0 ? HERO_CARNAGE : HERO_SPIDER;
    }
    return found;
}

// Test: goes through the start screen by itself
void advance_auto_start()
{
    if ((g_test.start.empty() && !g_handed_over) || g.now != phase::off || g.in_game) {
        return;
    }
    if (g_handed_over && g.wait > 60) {
        log_line("the session handed over could not begin");
        g_handed_over = false;
        return;
    }
    const auto menu = main_menu();
    if (menu == 0 || !tcall<bool>(0x0060C230, front_end()) || now_seconds() < g_test.wait) {
        return;
    }
    g_test.wait = now_seconds() + 1;
    if (mem<uint32_t>(menu) == START_TABLE) {
        vcall<void>(menu, 0x38, 0);
    } else if (is_free_list(menu) && !saves_are_busy()) {
        if (g_handed_over) {
            read_progress();
            g_handed_over = !begin_session();
            return;
        }
        const auto text = g_test.start;
        g_test.start.clear();
        read_progress();
        if (!set_choice(text)) {
            log_line("test: %s is unknown", text.c_str());
            return;
        }
        log_line("test: starts %s", text.c_str());
        g.first_try = true;
        g.next = ITEM_AGAIN;
        do_next();
    }
}

void advance_test_result(double dt)
{
    g_test.wait += dt;
    if (g.now != phase::result || g.next >= 0 || g_test.step >= g_test.then.size() || g_test.wait < 4) {
        return;
    }
    const auto what = g_test.then[g_test.step++];
    log_line("test: %s", what.c_str());
    if (what == "again") {
        choose_next(ITEM_AGAIN);
    } else if (what == "menu") {
        choose_next(ITEM_MENU);
    } else if (set_choice(what)) {
        g.first_try = true;
        choose_next(ITEM_AGAIN);
    }
}

// ---------------------------------------------------------------------------------------------
// Hooks of the main menu

double g_entry_shown = -10;
bool g_entry_selected = false;

constexpr uint32_t SELECTED = 0x104;
constexpr int LOAD = 2;
constexpr int OPTIONS = 3;

bool entry_is_shown()
{
    return now_seconds() - g_entry_shown < 0.5;
}

// The sound and the time without input come from the original
void select_entry(uint32_t menu, menu_event_t original, int device, bool entry)
{
    const int before = mem<int16_t>(menu + SELECTED);
    original(menu, 0, device);
    if (mem<int16_t>(menu + SELECTED) != before) {
        mem<int16_t>(menu + SELECTED) = LOAD;
        tcall<void>(0x00623340, menu);
        g_entry_selected = entry;
    }
}

bool menu_is_blocked()
{
    return g.now != phase::off;
}

void __fastcall on_up(uint32_t menu, uint32_t, int device)
{
    if (menu_is_blocked()) {
        return;
    }
    if (entry_is_shown() && g_entry_selected) {
        select_entry(menu, g_on_up, device, false);
    } else if (entry_is_shown() && mem<int16_t>(menu + SELECTED) == OPTIONS) {
        select_entry(menu, g_on_up, device, true);
    } else {
        g_on_up(menu, 0, device);
    }
}

void __fastcall on_down(uint32_t menu, uint32_t, int device)
{
    if (menu_is_blocked()) {
        return;
    }
    if (entry_is_shown() && !g_entry_selected && mem<int16_t>(menu + SELECTED) == LOAD) {
        select_entry(menu, g_on_down, device, true);
    } else {
        g_on_down(menu, 0, device);
        g_entry_selected = g_entry_selected && mem<int16_t>(menu + SELECTED) == LOAD;
    }
}

void __fastcall on_cross(uint32_t menu, uint32_t, int device)
{
    if (menu_is_blocked()) {
        return;
    }
    if (g_entry_selected && entry_is_shown()) {
        if (is_free_list(menu)) {
            open_page();
        }
    } else {
        g_on_cross(menu, 0, device);
    }
}

// ---------------------------------------------------------------------------------------------
// Step of the game

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_original_step = 0;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    const double passed = std::clamp(static_cast<double>(dt), 0.0, 0.1);
    const auto in = read_input();
    g.wait += passed;
    advance_auto_start();
    if (story_tour::is_running() && !main_menu_return::is_active()) {
        story_tour::advance(passed);
    }

    if (g.now == phase::page || g.now == phase::result) {
        if (g.next >= 0) {
            g.next_wait += passed;
            if ((!in.any || g.next_wait > 1.5) && (!saves_are_busy() || g.next_wait > 10)) {
                do_next();
            }
        } else if (g.now == phase::page || g.choosing) {
            use_choice_page(in);
        } else {
            use_result_page(in);
        }
        advance_test_result(passed);
    }

    if (g.now == phase::result) {
        take_black_picture_away();
        ccall<void>(0x00551C20, dt);  // the sounds go on
        return;
    }

    // The scene of the victory stays, except in the rush. After Shocker it is half a minute about the muggers who are left out.
    if (g_skip_scenes && g.session &&
        (g.now == phase::starting || (g.now == phase::fight && (g.pending == outcome::none || g.choice.rush || is_shocker())))) {
        skip_scene();
    }
    if (g.now == phase::loading && pause_page() > 0) {
        close_pause_menu();
    }
    {
        const swapped_slot swap;
        reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
    }
    if (g.now == phase::leaving) {
        take_black_picture_away();  // the script goes on, the way to the main menu waits for the normal picture
    }
    if (missions() == 0) {
        return;
    }

    // "Load" in the pause menu takes a real savegame
    if (g.session && g.now != phase::loading && g.now != phase::leaving && save_games() != 0 && mem<bool>(save_games() + LOADING)) {
        end_session_unexpected("a savegame is loaded");
        return;
    }
    switch (g.now) {
    case phase::loading: advance_loading(); break;
    case phase::starting: advance_starting(); break;
    case phase::fight: advance_fight(passed, in.leave); break;
    default: break;
    }
}

// ---------------------------------------------------------------------------------------------
// Saving

// Called by the menu for saving, which asks for the last error afterwards and shows it.
void __fastcall save_game(uint32_t saves, uint32_t, int slot)
{
    if (g.session || story_tour::is_running()) {
        log_line("saving refused, the session belongs to the arena");
        ccall<void>(0x007B0BE0, -1);
        return;
    }
    tcall<void>(0x0057D460, saves, slot);
}

// Second lock right in front of the file
int __cdecl write_save(void *data, uint32_t size)
{
    if (g.session || story_tour::is_running()) {
        log_line("writing a savegame refused");
        ccall<void>(0x007B0BE0, -1);
        return -1;
    }
    return ccall<int>(0x007B1FF0, data, size);
}

// ---------------------------------------------------------------------------------------------
// Picture

void draw_background(ui::canvas &c, float alpha)
{
    c.box(0, 0, c.width, c.height, 0, ui::with_alpha(ui::NIGHT, alpha));
    c.dots(0, c.height * 0.45f, c.width, c.height * 0.55f, 0, 0x00000000, ui::NIGHT_DOTS, 22 * c.u, false);
    c.box(-c.height * ui::TILT, 0, c.height * ui::TILT + 26 * c.u, c.height, ui::TILT, ui::RED);
}

void add_area(const ui::canvas &c, float x, float y, float w, float h, int row)
{
    g_areas.push_back({x / c.width, y / c.height, (x + w) / c.width, (y + h) / c.height, row});
}

struct portrait_t {
    const char *id = nullptr;
    IDirect3DTexture9 *texture = nullptr;
};
std::vector<portrait_t> g_portraits;

// DXT1 file as the texture module uses it. The memory is managed, a lost device needs nothing.
IDirect3DTexture9 *load_dds(IDirect3DDevice9 *dev, const std::string &path)
{
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return nullptr;
    }
    uint32_t header[32]{};
    IDirect3DTexture9 *texture = nullptr;
    constexpr uint32_t DDS = 0x20534444;
    constexpr uint32_t DXT1 = 0x31545844;
    if (std::fread(header, sizeof(header), 1, file) == 1 && header[0] == DDS && header[21] == DXT1) {
        uint32_t height = header[3];
        uint32_t width = header[4];
        const uint32_t levels = std::clamp<uint32_t>(header[7], 1, 12);
        if (width >= 4 && height >= 4 && width <= 2048 && height <= 2048 &&
            SUCCEEDED(IDirect3DDevice9_CreateTexture(dev, width, height, levels, 0, D3DFMT_DXT1, D3DPOOL_MANAGED, &texture, nullptr))) {
            bool ok = true;
            for (uint32_t level = 0; ok && level < levels; ++level) {
                const uint32_t line = std::max<uint32_t>((width + 3) / 4, 1) * 8;
                D3DLOCKED_RECT lock{};
                ok = SUCCEEDED(IDirect3DTexture9_LockRect(texture, level, &lock, nullptr, 0));
                if (!ok) {
                    break;
                }
                for (uint32_t y = 0; ok && y < std::max<uint32_t>((height + 3) / 4, 1); ++y) {
                    ok = std::fread(static_cast<uint8_t *>(lock.pBits) + static_cast<size_t>(y) * static_cast<size_t>(lock.Pitch), line, 1, file) == 1;
                }
                IDirect3DTexture9_UnlockRect(texture, level);
                width = std::max<uint32_t>(width / 2, 1);
                height = std::max<uint32_t>(height / 2, 1);
            }
            if (!ok) {
                release(texture);
            }
        }
    }
    std::fclose(file);
    return texture;
}

void load_portraits(IDirect3DDevice9 *dev)
{
    if (!g_portraits.empty()) {
        return;
    }
    const auto add = [dev](const char *id) {
        const bool known = std::any_of(g_portraits.begin(), g_portraits.end(), [id](const portrait_t &p) { return std::strcmp(p.id, id) == 0; });
        if (!known) {
            g_portraits.push_back({id, load_dds(dev, mod_loader::find_file(std::string{"textures\\"} + id + ".dds"))});
        }
    };
    for (const auto &fight : FIGHTS) {
        add(fight.portrait);
    }
    for (const char *id : HERO_PORTRAITS) {
        add(id);
    }
    const auto count = std::count_if(g_portraits.begin(), g_portraits.end(), [](const portrait_t &p) { return p.texture != nullptr; });
    log_line("%u of %u portraits", static_cast<unsigned>(count), static_cast<unsigned>(g_portraits.size()));
}

// Square picture, without the file a symbol
void draw_portrait(ui::canvas &c, const char *id, ui::symbol_id symbol, float x, float y, float size, uint32_t color = 0xFFFFFFFF)
{
    for (const auto &p : g_portraits) {
        if (p.texture != nullptr && std::strcmp(p.id, id) == 0) {
            const ui::vec2 corners[4] = {{x, y}, {x + size, y}, {x, y + size}, {x + size, y + size}};
            constexpr ui::vec2 UV[4] = {{0.01f, 0.01f}, {0.99f, 0.01f}, {0.01f, 0.99f}, {0.99f, 0.99f}};
            c.image(p.texture, corners, UV, color);
            return;
        }
    }
    c.box(x, y, size, size, 0, ui::NIGHT_LIGHT);
    c.symbol(symbol, {x + size * 0.5f, y + size * 0.5f}, size * 0.32f, color);
}

void draw_fight_portrait(ui::canvas &c, float x, float y, float size)
{
    if (g.choice.waves) {
        draw_portrait(c, HERO_PORTRAITS[g.choice.hero], HERO_SYMBOLS[g.choice.hero], x, y, size);
    } else {
        const auto &f = FIGHTS[g.choice.fight];
        draw_portrait(c, f.portrait, HERO_SYMBOLS[f.hero], x, y, size);
    }
}

const char *boss_rank(double time, double par)
{
    const double part = time / par;
    return part <= 1 ? "S" : part <= 1.5 ? "A" : part <= 2.2 ? "B" : part <= 3.2 ? "C" : "D";
}

const char *wave_rank(int wave)
{
    return wave >= 15 ? "S" : wave >= 10 ? "A" : wave >= 7 ? "B" : wave >= 4 ? "C" : "D";
}

void draw_rank(ui::canvas &c, const char *rank, float x, float y, float size)
{
    const uint32_t color = rank[0] == 'S' ? ui::YELLOW : rank[0] == 'A' ? ui::CYAN : rank[0] == 'B' ? ui::MAGENTA : ui::MUTED;
    c.panel(x, y, size, size, ui::TILT, ui::NIGHT);
    c.text(ui::FONT_TEXT, rank, x + size * 0.5f, y + size * 0.82f, size * 0.92f, color, 0.5f);
}

float text_fit(const ui::canvas &c, const char *text, float size, float room, ui::font font = ui::FONT_TEXT)
{
    const float width = c.text_width(font, text, size);
    return width > room ? size * room / width : size;
}

// One line of a page: name on the left, value with arrows on the right. Without a value: button
void draw_row(ui::canvas &c, float x, float y, float w, const char *name, const char *value, bool selected, int row)
{
    const float u = c.u;
    const float h = 66 * u;
    if (selected) {
        c.misprint(x, y, w, h, ui::TILT, 7 * u);
        c.panel(x, y, w, h, ui::TILT, ui::RED, false);
        c.dots(x + w * 0.62f, y + 2 * u, w * 0.38f - 2 * u, h - 4 * u, ui::TILT, ui::RED, ui::RED_DARK, 12 * u, true);
    } else {
        c.panel(x, y, w, h, ui::TILT, ui::NIGHT_LIGHT, false);
    }
    const float line = y + 47 * u;
    if (value == nullptr) {
        c.text(ui::FONT_TEXT, name, x + w * 0.5f, line, text_fit(c, name, 40 * u, w - 70 * u), ui::PAPER, 0.5f);
    } else {
        c.text(ui::FONT_TEXT, name, x + 34 * u, line, text_fit(c, name, 34 * u, w * 0.5f - 145 * u), selected ? ui::PAPER : ui::MUTED);
        const float right = x + w - 56 * u;
        const float size = text_fit(c, value, 38 * u, w * 0.5f);
        c.text(ui::FONT_TEXT, value, right, line, size, ui::PAPER, 1);
        if (selected) {
            const float left = right - c.text_width(ui::FONT_TEXT, value, size) - 26 * u;
            c.symbol(ui::SYM_TRIANGLE, {right + 26 * u, y + h * 0.5f}, 11 * u, ui::YELLOW, 1.5708f);
            c.symbol(ui::SYM_TRIANGLE, {left, y + h * 0.5f}, 11 * u, ui::YELLOW, -1.5708f);
        }
    }
    add_area(c, x, y, w, h, row);
}

void draw_best(ui::canvas &c, float x, float y, float w, int mark)
{
    const float u = c.u;
    const auto list = best_of(g.choice.key());
    const char *heading = g.choice.waves ? tr<"HIGH SCORES", "MEILLEURS SCORES", "BESTENLISTE", "RÉCORDS", "PUNTEGGI RECORD">()
                                         : tr<"BEST TIMES", "MEILLEURS TEMPS", "BESTZEITEN", "MEJORES TIEMPOS", "MIGLIORI TEMPI">();
    c.panel(x, y, w, 350 * u, 0, ui::NIGHT);
    c.dots(x, y, w, 58 * u, 0, ui::NIGHT_LIGHT, ui::NIGHT_DOTS, 12 * u, true);
    c.text(ui::FONT_TEXT, heading, x + 24 * u, y + 42 * u, text_fit(c, heading, 34 * u, w - 48 * u), ui::CYAN);
    for (size_t i = 0; i < BEST_COUNT; ++i) {
        const float line = y + (104 + static_cast<float>(i) * 54) * u;
        const bool own = static_cast<int>(i) == mark;
        if (own) {
            c.box(x + 10 * u, line - 37 * u, w - 20 * u, 50 * u, 0, ui::RED);
        }
        c.text(ui::FONT_TEXT, std::to_string(i + 1).c_str(), x + 28 * u, line, 34 * u, ui::YELLOW);
        if (i >= list.size()) {
            c.text(ui::FONT_TEXT, "-", x + 76 * u, line, 34 * u, ui::MUTED);
            continue;
        }
        const auto &s = list[i];
        std::string text = g.choice.waves ? std::to_string(s.value) : time_text(static_cast<double>(s.value) / 100);
        c.text(ui::FONT_TEXT, text.c_str(), x + 76 * u, line, 34 * u, ui::PAPER);
        text = g.choice.waves ? std::string{tr<"wave ", "vague ", "Welle ", "oleada ", "ondata ">()} + std::to_string(s.wave) + "   " + s.date : s.date;
        c.text(ui::FONT_NARROW, text.c_str(), x + w - 26 * u, line, 28 * u, own ? ui::PAPER : ui::MUTED, 1);
    }
}

bool uses_pad()
{
    gamepad_usage usage{};
    float sticks[4]{};
    float l2 = 0;
    float r2 = 0;
    return gamepad_axes(sticks, l2, r2) && gamepad_last_used(usage);
}

// The hint on the right and a note on the left share the line, both get smaller when there is no room.
void draw_hint(ui::canvas &c, float right, bool with_tabs, float left = 0, const char *note = nullptr)
{
    const bool pad = uses_pad();
    std::string text = pad ? tr<"Cross / A: OK     Circle / B: back", "Croix / A : OK     Rond / B : retour", "Kreuz / A: OK     Kreis / B: zurück", "Equis / A: OK     Círculo / B: atrás", "Croce / A: OK     Cerchio / B: indietro">()
                           : tr<"Enter: OK     Esc: back", "Entrée : OK     Échap : retour", "Eingabe: OK     Esc: zurück", "Intro: OK     Esc: atrás", "Invio: OK     Esc: indietro">();
    if (!with_tabs) {
        text = pad ? tr<"Cross / A: OK", "Croix / A : OK", "Kreuz / A: OK", "Equis / A: OK", "Croce / A: OK">() : tr<"Enter: OK", "Entrée : OK", "Eingabe: OK", "Intro: OK", "Invio: OK">();
    } else {
        text = std::string{pad ? tr<"L1 / R1: mode     ", "L1 / R1 : mode     ", "L1 / R1: Modus     ", "L1 / R1: modo     ", "L1 / R1: modalità     ">()
                               : tr<"Q / E: mode     ", "Q / E : mode     ", "Q / E: Modus     ", "Q / E: modo     ", "Q / E: modalità     ">()} + text;
    }
    float size = 30 * c.u;
    float space = right - left;
    if (note != nullptr) {
        const float room = right - left - 40 * c.u;
        const float needed = c.text_width(ui::FONT_NARROW, text.c_str(), size) * 1.15f + c.text_width(ui::FONT_NARROW, note, size);
        size *= std::min(1.0f, room / needed);
        c.text(ui::FONT_NARROW, note, left, c.height - 46 * c.u, size, ui::MUTED);
        space = room - c.text_width(ui::FONT_NARROW, note, size);
    }
    rich_text::draw_hint(c, text, right, c.height - 46 * c.u, size, space, ui::MUTED, 1);
}

void draw_card(ui::canvas &c, int fight, float x, float y, float size, bool selected)
{
    const float u = c.u;
    const auto &f = FIGHTS[fight];
    const char *name = f.name.get();
    const bool open = g_beaten[fight];
    const float strip = size * 0.27f;
    add_area(c, x, y, size, size + strip, CARD + fight);
    if (selected) {
        const float grow = size * 0.035f;
        x -= grow;
        y -= grow;
        size += 2 * grow;
        c.misprint(x, y, size, size + strip, 0, 9 * u);
    }
    c.panel(x, y, size, size + strip, 0, selected ? (open ? ui::RED : ui::NIGHT_LIGHT) : ui::NIGHT);
    draw_portrait(c, f.portrait, HERO_SYMBOLS[f.hero], x, y, size, !open ? 0xFF1C1830 : selected ? 0xFFFFFFFF : 0xFFB8B8D0);
    c.box(x, y + size - 4 * u, size, 4 * u, 0, ui::INK);
    if (!open) {
        c.title("?", x + size * 0.5f, y + size * 0.76f, size * 0.72f, 4 * u, 0.5f);
        c.text(ui::FONT_TEXT, "? ? ?", x + size * 0.5f, y + size + strip * 0.68f, strip * 0.5f, ui::MUTED, 0.5f);
        return;
    }

    c.text(ui::FONT_TEXT, name, x + 14 * u, y + size + strip * 0.46f, text_fit(c, name, strip * 0.46f, size - 28 * u), ui::PAPER);
    const auto list = best_of(std::string{"boss."} + f.id);
    const double best = list.empty() ? 0 : static_cast<double>(list.front().value) / 100;
    c.text(ui::FONT_NARROW, list.empty() ? "--:--" : time_text(best).c_str(), x + 14 * u, y + size + strip * 0.88f, strip * 0.4f, selected ? ui::PAPER : ui::YELLOW);
    c.symbol(HERO_SYMBOLS[f.hero], {x + size - 26 * u, y + size + strip * 0.73f}, strip * 0.18f, ui::PAPER);
    if (!list.empty()) {
        draw_rank(c, boss_rank(best, static_cast<double>(f.par)), x + size - 64 * u, y + 12 * u, 50 * u);
    }
}

// Line with the suit for a hero, its picture on the left
void draw_suit_row(ui::canvas &c, float x, float y, float w, int hero, const char *name, bool selected, int row)
{
    const float u = c.u;
    const float size = 66 * u;
    const auto *suit = suits::arena_suit(static_cast<suits::figure_t>(hero));
    c.panel(x, y, size, size, 0, ui::NIGHT_LIGHT, false);
    auto *icon = suits::icon_of(static_cast<suits::figure_t>(hero), suit);
    if (icon != nullptr) {
        c.image(icon, {{x, y}, {x + size, y}, {x, y + size}, {x + size, y + size}}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}});
    } else {
        c.symbol(HERO_SYMBOLS[hero], {x + size * 0.5f, y + size * 0.5f}, size * 0.32f, ui::PAPER);
    }
    draw_row(c, x + size + 22 * u, y, w - size - 22 * u, name, suit != nullptr ? suit->name.c_str() : tr<"Original", "Original", "Original", "Original", "Originale">(), selected, row);
}

void draw_boss_page(ui::canvas &c, float left, float right, float top)
{
    const float u = c.u;
    const float gap = 26 * u;
    const float size = std::min((right - left - gap * (COLUMNS - 1)) / COLUMNS, 262 * u);
    // The selected card lies above its neighbours
    for (const bool selected : {false, true}) {
        for (int i = 0; i < fight_count(); ++i) {
            if ((i == g.choice.fight) == selected) {
                draw_card(c, i, left + static_cast<float>(i % COLUMNS) * (size + gap), top + static_cast<float>(i / COLUMNS) * (size * 1.27f + gap), size, selected && !g.on_tabs && !g.on_suit);
            }
        }
    }

    const auto &f = FIGHTS[g.choice.fight];
    const bool open = g_beaten[g.choice.fight];
    const std::string text = open ? std::string{HERO_NAMES[f.hero].get()} + tr<"  AGAINST  ", "  CONTRE  ", "  GEGEN  ", "  CONTRA  ", "  CONTRO  ">() + f.name.get()
                                  : std::string{tr<"Defeat this boss in the story first.", "Bats d'abord ce boss dans l'histoire.", "Besiege diesen Boss zuerst in der Geschichte.", "Primero vence a este jefe en la historia.", "Prima sconfiggi questo boss nella storia.">()};
    const float below = top + 2 * (size * 1.27f + gap);
    const bool suit = open && suit_counts(f);
    const bool fixed = open && f.costume != OWN_SUIT && has_suits(f.hero);
    const float suit_width = suit || fixed ? std::min((right - left) * 0.52f, 860 * u) : 0;
    c.text(ui::FONT_TEXT, text.c_str(), left, below + 40 * u, text_fit(c, text.c_str(), 40 * u, right - left - suit_width - (suit || fixed ? 40 * u : 0)), open ? ui::YELLOW : ui::MUTED);
    if (suit) {
        draw_suit_row(c, right - suit_width, below - 6 * u, suit_width, f.hero, tr<"SUIT", "COSTUME", "ANZUG", "TRAJE", "COSTUME">(), g.on_suit && !g.on_tabs, SUIT + f.hero);
    } else if (fixed) {
        const std::string hint = std::string{tr<"Fixed costume in this fight: ", "Costume imposé dans ce combat : ", "Festes Kostüm in diesem Kampf: ", "Traje fijo en este combate: ", "Costume fisso in questo scontro: ">()} +
                                 (f.costume == HOODED ? tr<"Peter with a hood", "Peter à capuche", "Peter mit Kapuze", "Peter con capucha", "Peter col cappuccio">() : "Peter Parker");
        c.text(ui::FONT_TEXT, hint.c_str(), right, below + 38 * u, text_fit(c, hint.c_str(), 32 * u, suit_width), ui::MUTED, 1);
    }
}

void draw_rush_page(ui::canvas &c, float left, float right, float top)
{
    const float u = c.u;
    const auto list = beaten_fights();
    const float side = std::min((right - left) * 0.38f, 640 * u);
    const float width = right - left - side - 70 * u;
    const float gap = 16 * u;
    const float size = std::min((width - gap * (COLUMNS - 1)) / COLUMNS, 164 * u);
    for (int i = 0; i < rush_fight_count(); ++i) {
        const float x = left + static_cast<float>(i % COLUMNS) * (size + gap);
        const float y = top + static_cast<float>(i / COLUMNS) * (size + gap);
        c.panel(x, y, size, size, 0, ui::NIGHT);
        draw_portrait(c, FIGHTS[i].portrait, HERO_SYMBOLS[FIGHTS[i].hero], x, y, size, g_beaten[i] ? 0xFFFFFFFF : 0xFF1C1830);
        if (g_beaten[i]) {
            const auto place = std::find(list.begin(), list.end(), i) - list.begin() + 1;
            c.box(x, y, 42 * u, 40 * u, 0, ui::RED);
            c.text(ui::FONT_TEXT, std::to_string(place).c_str(), x + 21 * u, y + 31 * u, 30 * u, ui::PAPER, 0.5f);
        } else {
            c.text(ui::FONT_TEXT, "?", x + size * 0.5f, y + size * 0.74f, size * 0.66f, ui::MUTED, 0.5f);
        }
    }

    float y = top + 2 * (size + gap) + 56 * u;
    const auto line = [&](const std::string &text, uint32_t color, float height) {
        c.text(ui::FONT_TEXT, text.c_str(), left, y, text_fit(c, text.c_str(), height * u, width), color);
        y += height * 1.45f * u;
    };
    if (list.empty()) {
        line(tr<"Defeat bosses in the story to face them here.", "Bats des boss dans l'histoire pour les affronter ici.", "Besiege Bosse in der Geschichte, dann warten sie hier.", "Vence a jefes en la historia para enfrentarte a ellos aquí.", "Sconfiggi i boss nella storia per affrontarli qui.">(), ui::MUTED, 34);
    } else {
        line(std::to_string(list.size()) + tr<" BOSSES, ONE CLOCK", " BOSS, UN SEUL CHRONO", " BOSSE, EINE UHR", " JEFES, UN SOLO RELOJ", " BOSS, UN SOLO CRONOMETRO">(), ui::YELLOW, 46);
        line(tr<"You keep your health and get half of it back after every win.", "Tu gardes ta santé et en récupères la moitié après chaque victoire.", "Gesundheit bleibt, nach jedem Sieg kommt die Hälfte dazu.", "Conservas la salud y recuperas la mitad tras cada victoria.", "Mantieni la salute e ne recuperi metà dopo ogni vittoria.">(), ui::PAPER, 32);
        line(tr<"One defeat ends the run.", "Une seule défaite et c'est fini.", "Eine Niederlage beendet den Lauf.", "Una derrota y se acaba.", "Una sconfitta e finisce tutto.">(), ui::PAPER, 32);
        draw_row(c, left + 14 * u, y, std::min(width - 14 * u, 640 * u), tr<"START BOSS RUSH", "LANCER LE BOSS RUSH", "BOSS RUSH STARTEN", "EMPEZAR BOSS RUSH", "INIZIA BOSS RUSH">(), nullptr, !g.on_tabs && g.row == ROW_START, ROW_START);
        for (const int row : rush_rows()) {
            if (row >= SUIT) {
                y += 76 * u;
                draw_suit_row(c, left, y, std::min(width, 654 * u), row - SUIT, HERO_NAMES[row - SUIT].get(), !g.on_tabs && g.row == row, row);
            }
        }
    }
    draw_best(c, right - side, top, side, -1);
}

void draw_waves_page(ui::canvas &c, float left, float right, float top)
{
    const float u = c.u;
    const auto &choice = g.choice;
    const float side = std::min((right - left) * 0.38f, 640 * u);
    const float width = right - left - side - 70 * u;
    float y = top;
    const auto row = [&](int id, const char *name, const char *value) {
        draw_row(c, left + 14 * u, y, width - 14 * u, name, value, !g.on_tabs && g.row == id, id);
        y += 86 * u;
    };
    row(ROW_PLACE, tr<"PLACE", "LIEU", "ORT", "LUGAR", "LUOGO">(), PLACES[choice.place].name.get());
    row(ROW_LEVEL, tr<"DIFFICULTY", "DIFFICULTÉ", "SCHWIERIGKEIT", "DIFICULTAD", "DIFFICOLTÀ">(), LEVELS[choice.level].name.get());
    row(ROW_HERO, tr<"FIGHTER", "PERSONNAGE", "FIGUR", "PERSONAJE", "PERSONAGGIO">(), HERO_NAMES[choice.hero].get());
    if (has_suits(choice.hero)) {
        draw_suit_row(c, left, y, width, choice.hero, tr<"SUIT", "COSTUME", "ANZUG", "TRAJE", "COSTUME">(), !g.on_tabs && g.row == ROW_SUIT, ROW_SUIT);
        y += 86 * u;
    }
    row(ROW_START, tr<"START FIGHT", "COMMENCER LE COMBAT", "KAMPF STARTEN", "EMPEZAR COMBATE", "INIZIA SCONTRO">(), nullptr);

    y += 24 * u;
    const float size = 270 * u;
    c.panel(left, y, size, size, 0, ui::NIGHT);
    draw_fight_portrait(c, left, y, size);
    const float x = left + size + 36 * u;
    c.text(ui::FONT_TEXT, HERO_NAMES[choice.hero].get(), x, y + 48 * u, 48 * u, ui::YELLOW);
    const char *const lines[] = {tr<"Wave after wave, each one stronger.", "Vague après vague, toujours plus forte.", "Welle auf Welle, jede stärker.", "Oleada tras oleada, cada vez más fuertes.", "Ondata dopo ondata, sempre più forti.">(),
                                 tr<"Short break and some health in between.", "Entre deux : une courte pause et un peu de santé.", "Dazwischen kurze Pause und etwas Heilung.", "Entre medias, una pausa y algo de salud.", "Nel mezzo una breve pausa e un po' di salute.">(),
                                 tr<"Gang bosses join in every few waves.", "De temps en temps, un chef de gang arrive.", "Alle paar Wellen kommt ein Bandenboss.", "Cada pocas oleadas aparece un jefe de banda.", "Ogni tanto arriva il boss di una banda.">(),
                                 tr<"Quick knockouts raise the combo to x10.", "Des K.-O. rapides : combo jusqu'à x10.", "Schnell besiegen: Kombo bis x10.", "Derrotas rápidas: combo hasta x10.", "KO rapidi: combo fino a x10.">()};
    float line_size = 32 * u;
    for (const char *line : lines) {
        line_size = std::min(line_size, text_fit(c, line, 32 * u, left + width - x));
    }
    for (size_t i = 0; i < std::size(lines); ++i) {
        c.text(ui::FONT_TEXT, lines[i], x, y + (106 + static_cast<float>(i) * 48) * u, line_size, ui::PAPER);
    }
    draw_best(c, right - side, top, side, -1);
}

// Not wider than needed, so that nothing lies at the outer edges of very wide screens
void page_edges(const ui::canvas &c, float &left, float &right)
{
    const float margin = ui::standard_margin(c.width, c.height) + 24 * c.u;
    const float width = std::min(c.width - 2 * margin, 1720 * c.u);
    left = (c.width - width) * 0.5f;
    right = left + width;
}

void draw_choice_page(ui::canvas &c)
{
    const float u = c.u;
    float left = 0;
    float right = 0;
    page_edges(c, left, right);
    draw_background(c, 1);
    c.title(tr<"ARENA", "ARÈNE", "ARENA", "ARENA", "ARENA">(), left, 124 * u, 112 * u, 5 * u);

    const char *names[MODE_COUNT] = {tr<"BOSS FIGHT", "COMBAT DE BOSS", "BOSSKAMPF", "COMBATE CON JEFE", "BOSS">(), "BOSS RUSH",
                                     tr<"WAVES", "VAGUES", "WELLEN", "OLEADAS", "ONDATE">()};
    float x = right + 14 * u;
    for (int i = MODE_COUNT - 1; i >= 0; --i) {
        const float w = c.text_width(ui::FONT_TEXT, names[i], 38 * u) + 64 * u;
        const bool active = mode() == i;
        x -= w + 14 * u;
        if (active && g.on_tabs) {
            c.misprint(x, 62 * u, w, 62 * u, ui::TILT, 7 * u);
        }
        c.panel(x, 62 * u, w, 62 * u, ui::TILT, !active ? ui::NIGHT_LIGHT : g.on_tabs ? ui::RED : ui::PAPER, false);
        c.text(ui::FONT_TEXT, names[i], x + w * 0.5f, 106 * u, 38 * u, !active ? ui::MUTED : g.on_tabs ? ui::PAPER : ui::INK, 0.5f);
        add_area(c, x, 62 * u, w, 62 * u, TAB + i);
    }

    const float top = 190 * u;
    switch (mode()) {
    case MODE_BOSS: draw_boss_page(c, left, right, top); break;
    case MODE_RUSH: draw_rush_page(c, left, right, top); break;
    default: draw_waves_page(c, left, right, top); break;
    }

    const char *back = tr<"BACK", "RETOUR", "ZURÜCK", "ATRÁS", "INDIETRO">();
    const float w = c.text_width(ui::FONT_TEXT, back, 32 * u) + 50 * u;
    c.panel(left + 8 * u, c.height - 84 * u, w, 52 * u, ui::TILT, ui::NIGHT_LIGHT, false);
    c.text(ui::FONT_TEXT, back, left + 8 * u + w * 0.5f, c.height - 47 * u, 32 * u, ui::PAPER, 0.5f);
    add_area(c, left, c.height - 84 * u, w, 52 * u, BACK);
    draw_hint(c, right, true, left + w + 46 * u,
              tr<"Your savegame stays untouched.", "Ta sauvegarde reste intacte.", "Dein Spielstand bleibt unverändert.", "Tu partida guardada no cambia.", "Il tuo salvataggio resta intatto.">());
}

void draw_result_page(ui::canvas &c)
{
    const float u = c.u;
    float left = 0;
    float right = 0;
    page_edges(c, left, right);
    draw_background(c, 0.9f);

    const auto &choice = g.choice;
    const char *title = tr<"ARENA", "ARÈNE", "ARENA", "ARENA", "ARENA">();
    switch (g.end) {
    case outcome::won: title = choice.rush ? tr<"ALL DEFEATED", "TOUS VAINCUS", "ALLE BESIEGT", "TODOS VENCIDOS", "TUTTI SCONFITTI">()
                                                 : tr<"VICTORY", "VICTOIRE", "SIEG", "VICTORIA", "VITTORIA">(); break;
    case outcome::lost: title = choice.waves ? tr<"FIGHT OVER", "COMBAT TERMINÉ", "KAMPF VORBEI", "FIN DEL COMBATE", "SCONTRO FINITO">()
                                               : tr<"DEFEATED", "DÉFAITE", "NIEDERLAGE", "DERROTA", "SCONFITTA">(); break;
    case outcome::left: title = tr<"FIGHT ENDED", "COMBAT ARRÊTÉ", "KAMPF BEENDET", "COMBATE TERMINADO", "SCONTRO INTERROTTO">(); break;
    case outcome::failed: title = tr<"NOT AVAILABLE", "INDISPONIBLE", "NICHT VERFÜGBAR", "NO DISPONIBLE", "NON DISPONIBILE">(); break;
    default: break;
    }
    c.title(title, left, 150 * u, text_fit(c, title, 124 * u, right - left - 620 * u, ui::FONT_NARROW), 5 * u);

    std::string text = choice.title();
    if (choice.waves) {
        text += std::string{"  /  "} + LEVELS[choice.level].name.get() + "  /  " + HERO_NAMES[choice.hero].get();
    } else if (choice.rush) {
        text = std::string{"BOSS RUSH  /  "} + text;
    }
    // Next to the big rank, below "new record"
    const char *record = tr<"NEW RECORD!", "NOUVEAU RECORD !", "NEUER REKORD!", "¡NUEVO RÉCORD!", "NUOVO RECORD!">();
    const float text_room = right - left - 260 * u - (g.rank == 0 ? c.text_width(ui::FONT_TEXT, record, 40 * u) : 0);
    c.text(ui::FONT_TEXT, text.c_str(), left, 212 * u, text_fit(c, text.c_str(), 36 * u, text_room), ui::YELLOW);

    const float side = std::min((right - left) * 0.4f, 660 * u);
    const float room = right - left - side - 70 * u;
    const float size = 264 * u;
    const float top = 266 * u;
    c.panel(left, top, size, size, 0, ui::NIGHT);
    draw_fight_portrait(c, left, top, size);

    struct value_t {
        const char *name;
        std::string value;
    };
    std::vector<value_t> values;
    const double time = choice.rush ? g_rush.time + (g.end == outcome::won ? 0 : g.time) : g.time;
    double par = static_cast<double>(FIGHTS[choice.fight].par);
    if (choice.waves) {
        values = {{tr<"SCORE", "SCORE", "PUNKTE", "PUNTUACIÓN", "PUNTEGGIO">(), std::to_string(g.points)},
                  {tr<"WAVE", "VAGUE", "WELLE", "OLEADA", "ONDATA">(), std::to_string(g.wave)},
                  {tr<"DEFEATED", "VAINCUS", "BESIEGT", "VENCIDOS", "SCONFITTI">(), std::to_string(g.kills)},
                  {tr<"BEST COMBO", "MEILLEUR COMBO", "BESTE KOMBO", "MEJOR COMBO", "MIGLIOR COMBO">(), "x" + std::to_string(g.best_combo)}};
    } else if (choice.rush) {
        par = 0;
        for (const int fight : g_rush.list) {
            par += static_cast<double>(FIGHTS[fight].par);
        }
        values.push_back({tr<"BOSSES", "BOSS", "BOSSE", "JEFES", "BOSS">(), std::to_string(g_rush.index) + " / " + std::to_string(g_rush.list.size())});
    }
    values.push_back({tr<"TIME", "TEMPS", "ZEIT", "TIEMPO", "TEMPO">(), time_text(time)});
    if (!choice.waves && g.end == outcome::won) {
        values.push_back({tr<"HEALTH LEFT", "SANTÉ RESTANTE", "GESUNDHEIT", "SALUD RESTANTE", "SALUTE RIMASTA">(), std::to_string(std::lround(g.health_left * 100)) + " %"});
    }
    if (const int tokens = choice.rush ? g_rush.tokens : g.tokens; tokens > 0) {
        values.push_back({tr<"SUIT TOKENS", "JETONS DE COSTUME", "ANZUG-MARKEN", "FICHAS DE TRAJE", "GETTONI COSTUME">(), "+" + std::to_string(tokens)});
    }
    float y = top + 42 * u;
    for (const auto &v : values) {
        const float space = room - size - 64 * u - c.text_width(ui::FONT_TEXT, v.value.c_str(), 40 * u);
        c.text(ui::FONT_TEXT, v.name, left + size + 36 * u, y, text_fit(c, v.name, 34 * u, space), ui::MUTED);
        c.text(ui::FONT_TEXT, v.value.c_str(), left + room, y, 40 * u, ui::PAPER, 1);
        y += 53 * u;
    }

    y = 600 * u;
    const char *names[ITEM_COUNT] = {tr<"AGAIN", "REJOUER", "NOCHMAL", "OTRA VEZ", "ANCORA">(),
                                     tr<"OTHER FIGHT", "AUTRE COMBAT", "ANDERER KAMPF", "OTRO COMBATE", "ALTRO SCONTRO">(),
                                     tr<"MAIN MENU", "MENU PRINCIPAL", "HAUPTMENÜ", "MENÚ PRINCIPAL", "MENU PRINCIPALE">()};
    for (int i = 0; i < ITEM_COUNT; ++i, y += 88 * u) {
        draw_row(c, left + 14 * u, y, room - 14 * u, names[i], nullptr, g.row == i, i);
    }

    if (g.end == outcome::won || (choice.waves && g.wave > 0)) {
        const char *rank = choice.waves ? wave_rank(g.wave) : boss_rank(time, par);
        const float x = right - 186 * u;
        c.misprint(x, 56 * u, 160 * u, 160 * u, ui::TILT, 9 * u);
        draw_rank(c, rank, x, 56 * u, 160 * u);
        c.text(ui::FONT_TEXT, tr<"RANK", "RANG", "RANG", "RANGO", "GRADO">(), x - 34 * u, 122 * u, 44 * u, ui::PAPER, 1);
        if (g.rank == 0) {
            c.text(ui::FONT_TEXT, record, x - 40 * u, 184 * u, 40 * u, ui::YELLOW, 1);
        }
    }
    draw_best(c, right - side, top, side, g.rank);
    draw_hint(c, right, false);
}

void draw_cover(ui::canvas &c, bool leaving)
{
    const float u = c.u;
    c.box(0, 0, c.width, c.height, 0, ui::NIGHT);
    draw_background(c, 1);
    const float middle = c.width * 0.5f;
    if (leaving) {
        const char *text = tr<"BACK TO THE MAIN MENU", "RETOUR AU MENU PRINCIPAL", "ZURÜCK ZUM HAUPTMENÜ", "VUELTA AL MENÚ PRINCIPAL", "RITORNO AL MENU PRINCIPALE">();
        c.title(text, middle, c.height * 0.52f, text_fit(c, text, 80 * u, c.width - 200 * u, ui::FONT_NARROW), 4 * u, 0.5f);
        return;
    }
    if (g_tour.active) {
        const auto text = "STORY TEST " + std::to_string(g_tour.story);
        c.title(text.c_str(), middle, c.height * 0.52f, 80 * u, 4 * u, 0.5f);
        return;
    }
    const float size = 300 * u;
    c.misprint(middle - size * 0.5f, c.height * 0.1f, size, size, 0, 10 * u);
    c.panel(middle - size * 0.5f, c.height * 0.1f, size, size, 0, ui::NIGHT);
    draw_fight_portrait(c, middle - size * 0.5f, c.height * 0.1f, size);
    c.title(g.choice.title(), middle, c.height * 0.52f, text_fit(c, g.choice.title(), 120 * u, c.width - 200 * u, ui::FONT_NARROW), 5 * u, 0.5f);
    const std::string below = g.choice.waves ? std::string{tr<"WAVES", "VAGUES", "WELLEN", "OLEADAS", "ONDATE">()} + "  -  " + LEVELS[g.choice.level].name.get() :
                              g.choice.rush  ? std::string{tr<"BOSS ", "BOSS ", "BOSS ", "JEFE ", "BOSS ">()} + std::to_string(g_rush.index + 1) + " / " + std::to_string(g_rush.list.size()) :
                                               std::string{tr<"BOSS FIGHT", "COMBAT DE BOSS", "BOSSKAMPF", "COMBATE CON JEFE", "SCONTRO CON BOSS">()};
    c.text(ui::FONT_TEXT, below.c_str(), middle, c.height * 0.52f + 76 * u, 44 * u, ui::YELLOW, 0.5f);
    load_screen::draw_sign(c, HERO_SYMBOLS[g.choice.wanted_hero()]);
}

// What the explanation of the script says, which the arena leaves out: Rhino is not beaten by striking alone, and when he
// has torn out the gas tank, the fight is lost whatever the health is.
// Carnage flees through three doors that Venom has to force open. The game explains the gauge in the missions of Wolverine and
// Sable (text 90 of the scripts), not here: the same words, with the buttons that are bound.
const char *boss_hint()
{
    if (g.choice.waves || g.pending != outcome::none) {
        return nullptr;
    }
    if (std::strcmp(FIGHTS[g.choice.fight].id, "carnage") == 0) {
        return !rhythm_gauge_is_shown() ? nullptr :
                                          tr<"Rapidly alternate ~web and ~swing to move the arrow into the green!",
                                             "Alterne rapidement ~web et ~swing pour déplacer la flèche dans le vert !",
                                             "Drücke schnell abwechselnd ~web und ~swing : Pfeil in den grünen Bereich!",
                                             "¡Alterna rápido ~web y ~swing para mover la flecha a la zona verde!",
                                             "Alterna rapidamente la pressione di ~web e ~swing per restare sul verde!">();
    }
    if (std::strcmp(FIGHTS[g.choice.fight].id, "rhino") != 0) {
        return nullptr;
    }
    const auto data = rhino_data();
    const auto *checkpoint = shared_variable(SV_CHECKPOINT);
    if (data == 0 || checkpoint == nullptr) {
        return nullptr;
    }
    constexpr uint32_t STUCK = 124;
    constexpr uint32_t PULL_SOUND = 132;  // created when he grabs the tank for the first time
    constexpr uint32_t TANK_SAFE = 136;   // 0 while he tears at it, 1 after an interruption
    constexpr uint32_t BACK_OPEN = 156;
    if (*checkpoint < 1.5f) {
        if (mem<float>(data + STUCK) > 0.5f) {
            return tr<"He is stuck! Quick, to the crane and ~grab", "Il est coincé ! Vite, à la grue et ~grab", "Er steckt fest! Schnell zum Kran und ~grab",
                      "¡Está atrapado! Rápido, a la grúa y ~grab", "È bloccato! Presto, alla gru e ~grab">();
        }
        if (mem<uint32_t>(data + PULL_SOUND) != 0 && mem<float>(data + TANK_SAFE) < 0.5f) {
            return tr<"Stop him before he tears out the tank! Jump on his back ~jump ~grab and strike ~punch",
                      "Arrête-le avant qu'il n'arrache la citerne ! Saute sur son dos ~jump ~grab et frappe ~punch",
                      "Stopp ihn, bevor er den Tank herausreißt! Auf seinen Rücken ~jump ~grab und zuschlagen ~punch",
                      "¡Detenlo antes de que arranque el tanque! Salta a su espalda ~jump ~grab y golpea ~punch",
                      "Fermalo prima che strappi il serbatoio! Salta sulla sua schiena ~jump ~grab e colpisci ~punch">();
        }
        return tr<"Lure Rhino into the wet cement", "Attire Rhino dans le ciment frais", "Locke Rhino in den nassen Zement", "Atrae a Rhino al cemento fresco",
                  "Attira Rhino nel cemento fresco">();
    }
    if (mem<float>(data + BACK_OPEN) > 0.5f && boss_bar_is_shown() && !chase_meter_is_shown()) {
        return tr<"His back is open! Jump on it ~jump ~grab and strike ~punch", "Son dos est à découvert ! Saute dessus ~jump ~grab et frappe ~punch",
                  "Sein Rücken ist offen! Spring auf ~jump ~grab und schlag zu ~punch", "¡Su espalda está al descubierto! Salta encima ~jump ~grab y golpea ~punch",
                  "La sua schiena è scoperta! Saltaci sopra ~jump ~grab e colpisci ~punch">();
    }
    return nullptr;
}

void draw_boss_hint(ui::canvas &c)
{
    const char *text = boss_hint();
    if (text == nullptr) {
        return;
    }
    const float u = c.u;
    const auto words = moves_page_text(text, menu_shared::current_style());
    const auto lines = rich_text::arrange(c, {words}, 34 * u, c.width * 0.7f);
    const float w = lines.width + 56 * u;
    const float h = lines.height + 18 * u;
    const float x = (c.width - w) * 0.5f;
    // Above the box for messages at the left when there is no room beside it
    const float y = c.height - (x < 600 * u ? 270 : 70) * u - h;
    c.panel(x, y, w, h, ui::TILT, ui::with_alpha(ui::NIGHT, 0.85f));
    rich_text::draw(c, lines, c.width * 0.5f, y + 9 * u, ui::PAPER, 0.5f);
}

// Right end of the health bar at the top left at its longest, as in hud.cpp
float health_bar_end(const ui::canvas &c)
{
    static const float s_size = std::clamp(modern_ini::get_float("Hud", "HealthSize", 0.8f), 0.5f, 1.5f) * std::clamp(modern_ini::get_float("Hud", "Scale", 1), 0.5f, 2.0f);
    const float margin = ui::standard_margin(c.width, c.height);
    return margin + 16 * c.u + std::min(560 * c.u * s_size, (c.width - 2 * margin) * 0.34f);
}

void draw_board(ui::canvas &c)
{
    const float u = c.u;
    const float middle = c.width * 0.5f;
    float top = std::max(ui::standard_margin(c.width, c.height) * 0.5f, 24 * u);
    if (!g.choice.waves) {
        if (chase_meter_is_shown()) {
            // The meter of the HUD ends about 64 units below its upper margin of 48
            static const float s_scale = std::clamp(modern_ini::get_float("Hud", "Scale", 1), 0.5f, 2.0f);
            top = 48 * u + 76 * u * s_scale;
        }
        // On 4:3 the number of the rush would lie on the bar of the boss: then both panels share the middle
        const bool narrow = g.choice.rush && middle + 256 * u > c.width - health_bar_end(c);
        const float at = narrow ? middle - 68 * u : middle;
        const auto time = time_text(g.time + (g.choice.rush ? g_rush.time : 0));
        if (g.choice.rush) {
            const auto count = std::to_string(g_rush.index + 1) + " / " + std::to_string(g_rush.list.size());
            c.panel(at + 126 * u, top, 120 * u, 54 * u, ui::TILT, ui::RED);
            c.text(ui::FONT_TEXT, count.c_str(), at + 186 * u, top + 38 * u, 32 * u, ui::PAPER, 0.5f);
        }
        c.panel(at - 110 * u, top, 220 * u, 54 * u, ui::TILT, ui::with_alpha(ui::NIGHT, 0.85f));
        c.symbol(ui::SYM_CLOCK, {at - 78 * u, top + 27 * u}, 17 * u, ui::CYAN);
        c.text(ui::FONT_TEXT, time.c_str(), at + 88 * u, top + 39 * u, 36 * u, ui::PAPER, 1);
    } else {
        // On 4:3 the health bar reaches further to the middle
        const float at = std::max(middle, health_bar_end(c) + 324 * u);
        const std::string wave = std::string{tr<"WAVE ", "VAGUE ", "WELLE ", "OLEADA ", "ONDATA ">()} + std::to_string(g.wave);
        const std::string rest = std::to_string(g.alive) + tr<" LEFT", " RESTANTS", " ÜBRIG", " RESTANTES", " RIMASTI">();
        c.panel(at - 300 * u, top, 600 * u, 54 * u, ui::TILT, ui::with_alpha(ui::NIGHT, 0.85f));
        c.text(ui::FONT_TEXT, wave.c_str(), at - 272 * u, top + 39 * u, text_fit(c, wave.c_str(), 36 * u, 185 * u), ui::YELLOW);
        c.text(ui::FONT_TEXT, std::to_string(g.points).c_str(), at, top + 39 * u, 38 * u, ui::PAPER, 0.5f);
        c.text(ui::FONT_NARROW, rest.c_str(), at + 272 * u, top + 38 * u, text_fit(c, rest.c_str(), 32 * u, 175 * u, ui::FONT_NARROW), ui::CYAN, 1);
        if (g.combo > 1) {
            const std::string combo = std::string{tr<"COMBO x", "COMBO x", "KOMBO x", "COMBO x", "COMBO x">()} + std::to_string(std::min(g.combo, 10));
            const auto part = static_cast<float>(std::clamp(g.combo_left / COMBO_TIME, 0.0, 1.0));
            c.title(combo.c_str(), at, top + 112 * u, 46 * u, 3 * u, 0.5f);
            c.bar(at - 90 * u, top + 124 * u, 180 * u, 8 * u, ui::TILT, part, ui::MAGENTA);
        }
        if (g.wave_note > 0 || g.cleared) {
            const bool cleared = g.cleared;
            const std::string note = cleared ? std::string{tr<"WAVE CLEARED!", "VAGUE TERMINÉE !", "WELLE GESCHAFFT!", "¡OLEADA SUPERADA!", "ONDATA SUPERATA!">()} : wave;
            const double rest_time = cleared ? g.pause : g.wave_note;
            const double age = cleared ? PAUSE_TIME - g.pause : 2.5 - g.wave_note;
            const auto pop = static_cast<float>(1 + 0.5 * std::max(1 - age * 7, 0.0));
            const float size = text_fit(c, note.c_str(), (cleared ? 92.0f : 128.0f) * u, c.width * 0.8f - 150 * u, ui::FONT_NARROW) * pop;
            const float w = c.text_width(ui::FONT_NARROW, note.c_str(), size) + 150 * u;
            const float y = c.height * 0.33f;
            const uint32_t color = cleared ? ui::NIGHT : ui::RED;
            c.alpha = static_cast<float>(std::clamp(rest_time * 3, 0.0, 1.0));
            c.misprint(middle - w * 0.5f, y - size * 0.86f, w, size * 1.12f, ui::TILT, 10 * u);
            c.panel(middle - w * 0.5f, y - size * 0.86f, w, size * 1.12f, ui::TILT, color);
            c.dots(middle, y - size * 0.86f, w * 0.5f, size * 1.12f, ui::TILT, color, cleared ? ui::NIGHT_DOTS : ui::RED_DARK, 14 * u, true);
            c.title(note.c_str(), middle, y, size, 5 * u, 0.5f);
            if (cleared) {
                const std::string next = std::string{tr<"Next wave in ", "Prochaine vague dans ", "Nächste Welle in ", "Siguiente oleada en ", "Prossima ondata tra ">()} + std::to_string(static_cast<int>(std::ceil(std::max(g.pause, 0.0))));
                const float half = c.text_width(ui::FONT_TEXT, next.c_str(), 38 * u) * 0.5f + 30 * u;
                c.panel(middle - half, y + 40 * u, 2 * half, 54 * u, ui::TILT, ui::NIGHT);
                c.text(ui::FONT_TEXT, next.c_str(), middle, y + 80 * u, 38 * u, ui::YELLOW, 0.5f);
            }
            c.alpha = 1;
        }
    }
    if (g.leave_held > 0.1) {
        c.bar(middle - 150 * u, c.height * 0.8f, 300 * u, 16 * u, ui::TILT, static_cast<float>(std::min(g.leave_held, 1.0)), ui::RED);
        c.text(ui::FONT_NARROW, tr<"End the fight", "Arrêter le combat", "Kampf beenden", "Terminar el combate", "Interrompi lo scontro">(), middle, c.height * 0.8f - 14 * u, 32 * u, ui::PAPER, 0.5f);
    }
}

void draw_fight(ui::canvas &c)
{
    const float u = c.u;
    if (pause_menu_is_open()) {
        const char *text = tr<"ARENA: hold Backspace (L3 + R3) during the fight to end it. Saving is off.",
                              "ARÈNE : maintiens Retour arrière (L3 + R3) pendant le combat pour l'arrêter. Sauvegarde désactivée.",
                              "ARENA: im Kampf Rücktaste (L3 + R3) halten beendet ihn. Speichern ist aus.",
                              "ARENA: mantén Retroceso (L3 + R3) durante el combate para terminarlo. No se guarda.",
                              "ARENA: tieni premuto Backspace (L3 + R3) durante lo scontro per finirlo. Non si salva.">();
        const float size = text_fit(c, text, 30 * u, c.width - 110 * u, ui::FONT_NARROW);
        const float w = c.text_width(ui::FONT_NARROW, text, size) + 50 * u;
        // At the right: the help for the buttons of the menu is at the left
        const float at = c.width - w * 0.5f - 40 * u;
        c.panel(at - w * 0.5f, c.height - 74 * u, w, 48 * u, ui::TILT, ui::with_alpha(ui::NIGHT, 0.9f));
        c.text(ui::FONT_NARROW, text, at, c.height - 40 * u, size, ui::PAPER, 0.5f);
        return;
    }
    if (in_normal_play() && !photo_is_active() && (!g.choice.waves || g.data != 0)) {
        draw_board(c);
        draw_boss_hint(c);
    }
}

// bring_up_dialog_box_title(num,num,num,...) of the scripts: text, kind (1 = only "OK"), title, ..., number of values.
// Explanations are left out during a session, questions stay.
using native_t = bool(__fastcall *)(uint32_t, uint32_t, uint32_t, int);
constexpr uint32_t DIALOG_SLOT = 0x0089BC34;
constexpr uint32_t DIALOG_NATIVE = 0x00673240;

bool __fastcall show_dialog(uint32_t self, uint32_t, uint32_t stack, int entry)
{
    if ((g_skip_scenes || g_tour.active) && g.session && entry == 0) {
        auto &end = mem<uint32_t>(stack + 0x184);
        const int count = static_cast<int>(std::lround(mem<float>(end - 4)));
        if (count >= 3 && count < 16) {
            const uint32_t values = end - 4 - static_cast<uint32_t>(count) * 4;
            if (std::lround(mem<float>(values + 4)) == 1) {
                log_line("explanation %d left out", static_cast<int>(mem<float>(values)));
                mem<float>(values) = 2;  // the answer of a box without a question
                end = values + 4;
                return true;
            }
        }
    }
    return reinterpret_cast<native_t>(DIALOG_NATIVE)(self, 0, stack, entry);
}

uint32_t g_original_picture = 0;

// Called between BeginScene and EndScene, the picture is complete
void __cdecl finish_picture()
{
    ccall<void>(g_original_picture);
    auto *dev = ui::device();
    if (g.now == phase::tour) {
        if (dev != nullptr) {
            story_tour::picture(dev);
        }
        return;
    }
    if ((g.now == phase::off && !g_handed_over) || dev == nullptr || !ui::ready(dev)) {
        return;
    }

    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }

    static ui::canvas canvas;
    canvas.begin();
    g_areas.clear();
    load_portraits(dev);
    const bool choice = g.now == phase::page || (g.now == phase::result && g.choosing);
    if (g.now == phase::fight) {
        draw_fight(canvas);
    } else if (choice) {
        draw_choice_page(canvas);
    } else if (g.now == phase::result) {
        draw_result_page(canvas);
    } else {
        draw_cover(canvas, g.now == phase::leaving && !g_handed_over);
    }
    if ((choice || g.now == phase::result) && now_seconds() - g_pointer.moved < 4) {
        canvas.symbol(ui::SYM_POINTER, {g_pointer.x * canvas.width, g_pointer.y * canvas.height}, 16 * canvas.u, ui::YELLOW, -0.6f);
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
    release(old_target);
    release(old_depth);
    release(back);
}

// ---------------------------------------------------------------------------------------------

uint32_t call_target(uint32_t address)
{
    int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void *>(address + 1), 4);
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + static_cast<uint32_t>(rel) : 0;
}

bool code_is_known()
{
    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    constexpr uint8_t AFTER_PICTURE[] = {0xA1, 0x94, 0x1F, 0x97, 0x00};
    constexpr uint8_t LOAD_GAME[] = {0x55, 0x8B, 0xE9, 0x8A, 0x85, 0xC2, 0x04, 0x00, 0x00};
    if (!modern_ini::bytes_match(0x005D70B1, STEP, sizeof(STEP)) || !modern_ini::bytes_match(0x0076E99E, AFTER_PICTURE, sizeof(AFTER_PICTURE)) ||
        call_target(0x0076E999) == 0 || !modern_ini::bytes_match(0x0057F410, LOAD_GAME, sizeof(LOAD_GAME))) {
        return false;
    }

    struct call_t {
        uint32_t address;
        uint32_t target;
    };
    for (const auto &call : {call_t{0x0062C98B, 0x0057D460}, call_t{0x0057D63E, 0x007B1FF0}, call_t{0x005DD99A, 0x00538570}}) {
        if (call_target(call.address) != call.target) {
            log_line("unexpected call at %08X", static_cast<unsigned>(call.address));
            return false;
        }
    }
    for (const auto &entry : {call_t{0x00894734, 0x00623500}, call_t{0x00894738, 0x006235E0}, call_t{0x00894744, 0x006236C0}}) {
        if (var<uint32_t>(entry.address) != entry.target) {
            log_line("unexpected table at %08X", static_cast<unsigned>(entry.address));
            return false;
        }
    }
    return true;
}

}  // namespace

// ---------------------------------------------------------------------------------------------

namespace arena {

bool is_loading()
{
    return g.now == phase::loading || g.now == phase::starting;
}

bool draw_loading(ui::canvas &c)
{
    if (!g.session || g_tour.active || (!is_loading() && g.now != phase::fight)) {
        return false;
    }
    load_portraits(ui::device());
    draw_cover(c, false);
    return true;
}

bool is_session()
{
    return g.session || g_handed_over;
}

bool menu_entry()
{
    if (g_enabled) {
        g_entry_shown = now_seconds();
    }
    return g_enabled;
}

bool menu_selected()
{
    return g_entry_selected;
}

int menu_pointer(int place)
{
    if (!g_enabled || place < 0) {
        return place;
    }
    if (menu_is_blocked()) {
        return -1;
    }
    g_entry_selected = place == MENU_PLACE;
    return place < MENU_PLACE ? place : place - 1;
}

bool return_to_main_menu()
{
    return main_menu_return::start();
}

bool restart_process()
{
    return restart_game();
}

void leave_for_menu()
{
    // The session itself lasts until the city is empty, so that nothing of it is stored on the way
    restore_condition();
    if (g.session) {
        go_to(phase::leaving);
    }
}

void left_for_menu()
{
    if (g.session) {
        log_line("session ends: main menu");
    }
    restore_slot();
    mod_events::hold_savegames(false);
    suits::look_at_slot(-1);
    const auto choice = g.choice;
    g = {};
    g.choice = choice;
    g_tour = {};
    g_entry_selected = false;
    g_original_data.clear();  // the player may have saved since
    arena_sable::reset();
}

tour_state tour_now()
{
    if (!g_tour.active || !g.session) {
        return tour_state::off;
    }
    return g_tour.failed ? tour_state::failed : g.now == phase::tour ? tour_state::playing : tour_state::loading;
}

bool tour_load(int story)
{
    if (!g_enabled || (g.session && !g_tour.active)) {
        return false;
    }
    const auto before = g_tour;
    g_tour = {true, false, story};
    g.choice = {};
    g.first_try = true;
    if (!begin_session()) {
        g_tour = before;
        return false;
    }
    return true;
}

bool menu_is_ready()
{
    static double s_next = 0;
    const auto menu = main_menu();
    if (menu == 0 || g.now != phase::off || !tcall<bool>(0x0060C230, front_end())) {
        return false;
    }
    if (mem<uint32_t>(menu) == START_TABLE) {
        if (now_seconds() >= s_next) {
            s_next = now_seconds() + 1;
            vcall<void>(menu, 0x38, 0);
        }
        return false;
    }
    return is_free_list(menu) && !saves_are_busy();
}

}  // namespace arena

void arena_patch()
{
    using namespace modern_ini;
    g_log = get_int(SECTION, "Log", 1) != 0;
    g_test.start = get_string(SECTION, "TestStart", "");
    g_sable_fight = get_int(SECTION, "SableFight", 1) != 0;
    g_sable_in_rush = get_int(SECTION, "SableInRush", 1) != 0;
    arena_sable::configure();
    story_tour::configure(GetEnvironmentVariableA(PARENT_VARIABLE, nullptr, 0) != 0);
    wait_for_parent();
    if (get_int(SECTION, "Enabled", 1) == 0) {
        story_tour::cancel("[Arena] Enabled=0");
        return;
    }
    if (!code_is_known()) {
        log_line("unexpected code, the arena is off");
        story_tour::cancel("the arena is off");
        return;
    }
    if (story_tour::is_running()) {
        g_test.start.clear();
    }

    g_all_bosses = get_int(SECTION, "AllBosses", 0) != 0;
    g_check_heaps = get_int(SECTION, "TestHeap", 0) != 0;
    g_skip_scenes = get_int(SECTION, "SkipScenes", 1) != 0;
    g_restart_fights = get_int(SECTION, "RestartFights", 0) != 0;
    g_test.checkpoint = get_float(SECTION, "TestCheckpoint", -1);
    g_test.win_after = get_float(SECTION, "TestWinAfter", 0);
    g_test.lose_after = get_float(SECTION, "TestLoseAfter", 0);
    std::string name;
    for (const char letter : get_string(SECTION, "TestThen", "") + ",") {
        if (letter != ',') {
            name += letter == ' ' ? "" : std::string(1, letter);
        } else if (!name.empty()) {
            g_test.then.push_back(name);
            name.clear();
        }
    }

    load_scores();
    ui::prepare();
    g_original_step = call_target(0x005D70B8);
    g_original_picture = call_target(0x0076E999);
    g_on_up = reinterpret_cast<menu_event_t>(0x00623500);
    g_on_down = reinterpret_cast<menu_event_t>(0x006235E0);
    g_on_cross = reinterpret_cast<menu_event_t>(0x006236C0);
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);
    REDIRECT(0x0062C98B, save_game);
    REDIRECT(0x0057D63E, write_save);
    REDIRECT(0x005DD99A, mission_place);
    if (call_target(FILM_CALL) == PLAY_FILM) {  // the tour through the story leaves all films out by itself
        REDIRECT(FILM_CALL, play_film);
    }
    set_vfunc(0x00894734, on_up);
    set_vfunc(0x00894738, on_down);
    set_vfunc(0x00894744, on_cross);
    if (g_skip_scenes || story_tour::is_running()) {
        if (var<uint32_t>(DIALOG_SLOT) == DIALOG_NATIVE) {
            set_vfunc(DIALOG_SLOT, show_dialog);
        } else {
            log_line("unexpected table at %08X, explanations stay", static_cast<unsigned>(DIALOG_SLOT));
        }
    }
    g_enabled = true;
    log_line("ready, %u results in the list", static_cast<unsigned>(g_scores.size()));
}

void reload::arena()
{
    g_all_bosses = modern_ini::get_int("Arena", "AllBosses", 0) != 0;
    g_skip_scenes = modern_ini::get_int("Arena", "SkipScenes", 1) != 0;
    arena_sable::configure();
}
