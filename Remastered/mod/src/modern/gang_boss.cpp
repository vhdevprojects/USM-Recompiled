#include "gang_boss.h"

#include "arena.h"
#include "controller_ini.h"
#include "crimes.h"
#include "hud.h"
#include "language.h"
#include "photo.h"
#include "rewards.h"
#include "side_jobs.h"
#include "suits.h"
#include "travel.h"
#include "ui_canvas.h"

#include "resource_key.h"
#include "resource_manager.h"
#include "resource_pack_location.h"
#include "script_manager.h"
#include "string_hash.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>

namespace {

constexpr const char *SECTION = "GangBoss";
constexpr const char *SCRIPT = "boss_encounter";

// Script variables that are not saved, all numbers are floats
namespace shared {
constexpr int MISSION_STATUS = 0x84;  // 0 none, 1 running, 2 won, 3 lost
constexpr int ENTITY_LIST = 0x194;    // object with all persons of the event, the boss is the first one
constexpr int HERO_NOT_ACTIVE = 0x198;  // 0 = the event does not end because nobody came
constexpr int HOOD_GANG = 0x1B0;      // 0 to 3, set by the script at its start
constexpr int MISSION_TYPE = 0x1B4;   // 1 = city event: missions, races and tours end it before they start
constexpr int ENABLE_STORY = 0x1E4;
constexpr int ENABLE_PASSERS = 0x1E8;   // g_enable_pn
constexpr int ENABLE_TOKEN_EVENT = 0x1F4;
constexpr int ENABLE_EVENTS = 0x1FC;    // g_enable_sh
constexpr int ENABLE_SCENERY = 0x200;   // g_enable_can
constexpr int ENABLE_BOSSES = 0x20C;    // g_enable_be
constexpr int FORCE_BOSS = 0x26C;       // g_force_boss_encounter
constexpr int NEXT_EVENT_TIME = 0x2E4;
constexpr int TRACK_DISTANCE = 0x2F8;   // 1 = lost beyond 200 m
constexpr int ENABLE_TRICK_RACE = 0x308;
constexpr int ENABLE_VENOM_RACE = 0x354;
constexpr int TRICK_RACE_RUNNING = 0x378;
constexpr int ENABLE_STORM_RACE = 0x604;
constexpr int TOUR_ACTIVE = 0x630;
}  // namespace shared
constexpr int SAVED_CLOCK = 0x4;  // only read

// Names of the variables behind GV 0x79C: ftb, srk, merc, skin. This is the order of rewards.h.
struct gang_t {
    const char *key;
    const char *name;          // the same in all languages
    language::phrase quarter;
    float x, z;                // the only place of this gang, from the mission tables of the districts OH, MG, EF, GK
    float y;
    const char *pack;
};
constexpr gang_t GANGS[rewards::GANGS] = {
    {"ftb", "MEI HUA BANG", words<"Downtown", "Downtown", "Downtown", "Downtown", "Downtown">, -97.2f, 947.3f, 0.8f, "city_ftb_gang"},
    {"srk", "HIGH ROLLERS", words<"Midtown", "Midtown", "Midtown", "Midtown", "Midtown">, 63.2f, 613.6f, 1.0f, "city_srk_gang"},
    {"merc", "DIE-CASTE", words<"Uptown", "Uptown", "Uptown", "Uptown", "Uptown">, 277.8f, -972.2f, 1.0f, "city_merc_gang"},
    {"skin", "YANCY STREET GANG", words<"Queens", "Queens", "Queens", "Queens", "Queens">, -616.3f, -643.3f, 1.0f, "city_skinhead_gang"},
};
constexpr int GANG_OF_HOOD[] = {1, 0, 2, 3};  // g_hood_gang: 0 srk, 1 ftb, 2 merc, 3 skin

constexpr auto BOSS = words<"GANG BOSS", "CHEF DE GANG", "BANDENBOSS", "JEFE DE BANDA", "BOSS DELLA BANDA">;

struct {
    float wait_min = 300, wait_max = 600;
    float from = 60, to = 150;
    float leave = 250;
    float longest = 480;
    bool tips = true;
    bool log = false;
    int test_key = 0;
    int win_key = 0;
    int test_gang = -1;
    bool test_now = false;
    bool test_warp = true;
    float test_win = 0;
} g_cfg;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_cfg.log) {
        return;
    }
    static const std::string s_path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(s_path.c_str(), "a")) {
        std::fprintf(file, "%10lu [GangBoss] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double precise(float value)
{
    return static_cast<double>(value);
}

template <typename T>
T &field(void *object, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

// See crimes.cpp; null while the scripts are not loaded
float *variable(uint32_t pointer, int offset)
{
    auto *owner = var<uint8_t *>(pointer);
    auto *block = owner == nullptr ? nullptr : field<uint8_t *>(owner, 4);
    return block == nullptr ? nullptr : reinterpret_cast<float *>(block + offset);
}

bool variables_ready()
{
    return variable(0x00965EEC, 0) != nullptr && variable(0x00965EF0, 0) != nullptr;
}

float &sv(int offset)
{
    return *variable(0x00965EF0, offset);
}

int flag(int offset)
{
    return static_cast<int>(sv(offset));
}

float clock_now()
{
    return *variable(0x00965EEC, SAVED_CLOCK);
}

int dice(int sides)
{
    return std::rand() % std::max(sides, 1);
}

float *matrix_of(uint8_t *entity)
{
    if ((field<uint32_t>(entity, 0x8) & 0x10000000) != 0) {
        using update_t = void(__fastcall *)(void *, void *, int);
        reinterpret_cast<update_t>(0x004DB590)(entity, nullptr, 1);
    }
    return field<float *>(entity, 0x14);
}

uint8_t *hero()
{
    auto *world = var<uint8_t *>(0x0095C770);
    return world == nullptr || field<int>(world, 0x238) <= 0 ? nullptr : field<uint8_t *>(world, 0x230);
}

const float *matrix_of_hero()
{
    auto *figure = hero();
    return figure == nullptr ? nullptr : matrix_of(figure);
}

const char *name_of(void *script)
{
    const auto *name = script == nullptr ? nullptr : field<const char *>(script, 0x8);
    return name == nullptr ? "" : name;
}

bool is_ours(void *script)
{
    return _stricmp(name_of(script), SCRIPT) == 0;
}

float distance_to(const gang_t &gang)
{
    const auto *at = matrix_of_hero();
    return at == nullptr ? 100000.0f : std::hypot(at[12] - gang.x, at[14] - gang.z);
}

// ---------------------------------------------------------------------------------------------
// Notice

struct {
    std::string tag;
    std::string title;
    std::string text;
    uint32_t color = ui::RED;
    float left = 0;
    float age = 0;
} g_notice;

[[gnu::format(printf, 5, 6)]] void show(uint32_t color, float seconds, const char *tag, const char *title, const char *format, ...)
{
    char text[160];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    g_notice = {tag, title, text, color, seconds, 0};
}

// ---------------------------------------------------------------------------------------------
// The script. It never ran in the original and has these faults, repaired in the loaded copy:
// - mission_success() never sets g_mission_status to 2: after a victory the script would wait forever, and end with
//   "FAILED!" as soon as the player is 200 m away. It also plays a cutscene without its animation (0x32F0D000 is in no
//   pack) and opens a debug message with fixed English text.
// - mission_failed() opens such a message as well.
// - breakdown_location_mission() calls prepare_open_city_vars(), the clean-up after a failed story mission: it changes
//   the number of the current mission in the savegame, the time of day and the costume, and it takes back the start of
//   a combat tour, because its variables are cleared while the tour begins.
// - The marker uses the icon 13, which nothing else uses. 15 without an arrow is the one of the other city events.

struct code_t {
    uint16_t *words = nullptr;
    int count = 0;
};

code_t find_function(uint8_t *object, const char *name)
{
    // script_object: +0x20 functions, +0x24 number; vm_executable: +0x04 full name, +0x10 code, +0x14 its size in words
    auto **functions = field<uint8_t **>(object, 0x20);
    const int count = field<int>(object, 0x24);
    const string_hash wanted{name};
    for (int i = 0; functions != nullptr && i < count && i < 512; ++i) {
        if (functions[i] != nullptr && field<uint32_t>(functions[i], 0x4) == static_cast<uint32_t>(wanted.source_hash_code)) {
            return {field<uint16_t *>(functions[i], 0x10), field<int>(functions[i], 0x14)};
        }
    }
    return {};
}

constexpr uint16_t PUSH_NUMBER = 0x1D01;
constexpr uint16_t PUSH_TEXT = 0x1D03;
constexpr uint16_t PUSH_STATIC = 0x1D08;
constexpr uint16_t PUSH_VARIABLE = 0x1D11;
constexpr uint16_t POP_VARIABLE = 0x1C11;
constexpr uint16_t JUMP = 0x0305;
constexpr uint16_t MOVE_STACK = 0x2104;
constexpr uint16_t RETURN = 0x1E04;

void put_number(uint16_t *words, float number)
{
    const auto bits = std::bit_cast<uint32_t>(number);
    words[0] = static_cast<uint16_t>(bits >> 16);
    words[1] = static_cast<uint16_t>(bits);
}

bool is_number(const uint16_t *words, float number)
{
    uint16_t wanted[2];
    put_number(wanted, number);
    return words[0] == PUSH_NUMBER && words[1] == wanted[0] && words[2] == wanted[1];
}

bool repair_script()
{
    auto *object = reinterpret_cast<uint8_t *>(script_manager::find_object(string_hash{"_boss_encounter"}));
    if (object == nullptr) {
        return false;
    }
    const auto success = find_function(object, "mission_success()");
    const auto failed = find_function(object, "mission_failed()");
    const auto breakdown = find_function(object, "breakdown_location_mission()");
    const auto place = find_function(object, "place_entities()");
    const auto marker = find_function(object, "set_entity_tracker()");
    if (success.count != 25 || failed.count != 22 || breakdown.count != 26 || place.count != 166 || marker.count != 62) {
        return false;
    }

    if (is_number(success.words, 2) && success.words[6] == RETURN && failed.words[6] == RETURN) {
        return true;  // the pack was still in memory, repaired the last time
    }

    // Offsets in words, half of those in work\gangboss\BOSS_ENCOUNTER.dis.txt
    const bool known = success.words[0] == PUSH_STATIC && success.words[23] == RETURN && is_number(failed.words, 3) &&
                       failed.words[3] == POP_VARIABLE && failed.words[6] == PUSH_TEXT && failed.words[20] == RETURN &&
                       breakdown.words[6] == PUSH_VARIABLE && is_number(breakdown.words + 18, 0) && breakdown.words[21] == POP_VARIABLE &&
                       place.words[153] == PUSH_TEXT && place.words[162] == MOVE_STACK && is_number(marker.words + 36, 13) &&
                       is_number(marker.words + 52, 1);
    if (!known) {
        return false;
    }

    // "g_mission_status = 2; return" from the code of mission_failed(), whose variable is linked already
    std::copy_n(failed.words, 6, success.words);
    put_number(success.words + 1, 2);
    success.words[6] = RETURN;
    success.words[7] = failed.words[21];
    failed.words[6] = RETURN;
    failed.words[7] = failed.words[21];

    breakdown.words[6] = JUMP;  // to "g_mission_status = 0"
    breakdown.words[7] = 0x24 - 0x10;
    place.words[153] = JUMP;    // no cutscene
    place.words[154] = 0x144 - 0x136;
    put_number(marker.words + 37, 15);
    put_number(marker.words + 53, 0);
    return true;
}

// ---------------------------------------------------------------------------------------------
// Course

struct {
    void *script = nullptr;    // null = none runs
    uint8_t *hero = nullptr;
    int gang = 0;
    bool begun = false;
    int status = 0;
    bool close = false;
    bool stopping = false;
    bool decided = false;      // won or lost, only once
    const char *stop_reason = nullptr;
    float seconds = 0;
    float ended = 0;
    float away = 0;
    float beaten = 0;          // seconds without health
    float missing = 0;         // seconds without a boss
    float fighting = 0;
    float distance = 0;
} g_run;

float g_wait = 300;
bool g_fresh = true;       // loaded or new game: full waiting time first
float g_quiet = 0;         // seconds in which nothing else happens in the city
int g_last = -1;           // gang of the last encounter
bool g_ready = false;      // may start in this frame
bool g_broken = false;     // unexpected script or no pack: never again in this session
bool g_tried_now = false;  // TestNow
float g_retry = 0;
float g_tip_left = 0;      // until the next tip
int g_loading = -1;        // frames since the game has taken it, -1 = not loading
int g_loading_gang = 0;

struct {
    bool active = false;
    int gang = 0;
    bool warped = false;
    float seconds = 0;
} g_test;

float next_wait()
{
    return g_cfg.wait_min + (g_cfg.wait_max - g_cfg.wait_min) * static_cast<float>(dice(1001)) * 0.001f;
}

bool is_free_roam(void *missions)
{
    return flag(shared::MISSION_STATUS) == 0 && flag(shared::ENABLE_EVENTS) == 1 && flag(shared::TOUR_ACTIVE) == 0 &&
           flag(shared::TRICK_RACE_RUNNING) == 0 && field<uint8_t>(missions, 0x80) == 0 && field<int>(missions, 0xF0) == -1 &&
           field<void *>(missions, 0x3C) == nullptr && field<void *>(missions, 0x40) == nullptr && matrix_of_hero() != nullptr;
}

// The script does not check whether the pack of the gang was loaded and would go on with persons that do not exist.
bool has_room(const gang_t &gang)
{
    using partition_t = uint8_t *(__cdecl *)(int);
    auto *partition = reinterpret_cast<partition_t>(0x00537AA0)(3);  // as get_available_stack_size() of the scripts
    if (partition == nullptr) {
        return false;
    }
    const int room = field<int>(partition, 0xB0) - field<int>(partition, 0xAC);
    resource_pack_location location;
    const resource_key key{string_hash{gang.pack}, RESOURCE_KEY_TYPE_PACK};
    if (!resource_manager::get_pack_file_stats(key, &location, nullptr, nullptr)) {
        log_line("no pack %s", gang.pack);
        return false;
    }
    const int needed = location.loc.m_size + 0x20000;  // and the pack of the script itself
    if (room < needed) {
        log_line("%s: %d KB needed, %d KB free", gang.pack, needed / 1024, room / 1024);
        return false;
    }
    return true;
}

struct place_t {
    int table = -1;
    uint8_t *condition = nullptr;  // mission_condition: 0 and 4 distance from and to
    int gang = -1;
    float distance = 0;
};

// The places are in the mission tables of loaded districts, see crimes.cpp
place_t find_place(uint8_t *missions)
{
    place_t best;
    const auto *at = matrix_of_hero();
    const int tables = at == nullptr ? 0 : std::clamp(field<int>(missions, 0x38), 0, 64);
    for (int i = 0; i < tables; ++i) {
        auto *table = field<uint8_t *>(missions, 0x18 + static_cast<size_t>(i) * 4);
        auto *conditions = table == nullptr ? nullptr : field<uint8_t *>(table, 0x38);
        const int count = conditions == nullptr ? 0 : field<uint16_t>(table, 0x3C);
        for (int k = 0; k < count; ++k) {
            auto *condition = conditions + k * 0x34;
            const auto *name = field<const char *>(condition, 0x18);
            auto *instances = field<uint8_t *>(condition, 0x8);
            if (name == nullptr || _stricmp(name, SCRIPT) != 0 || instances == nullptr || field<uint16_t>(condition, 0xC) != 1) {
                continue;
            }
            const auto *matrix = field<const float *>(instances, 0x4);
            if ((field<uint32_t>(instances, 0x54) & 1) == 0 || matrix == nullptr) {
                continue;
            }
            int gang = -1;
            for (int g = 0; g < rewards::GANGS; ++g) {
                if (std::hypot(matrix[12] - GANGS[g].x, matrix[14] - GANGS[g].z) < 5) {
                    gang = g;
                }
            }
            const float d = std::hypot(matrix[12] - at[12], matrix[14] - at[14]);
            const bool fits = g_test.active ? gang == g_test.gang && d <= g_cfg.to
                                            : gang != g_last && d >= g_cfg.from && d <= g_cfg.to;
            if (gang >= 0 && fits && (best.table < 0 || d < best.distance)) {
                best = {i, condition, gang, d};
            }
        }
    }
    return best;
}

using get_script_t = bool(__fastcall *)(void *, void *, void *);
using tick_t = void(__fastcall *)(void *, void *);
get_script_t g_get_script = nullptr;  // the game, crimes.cpp or side_jobs.cpp
tick_t g_tick = nullptr;

// mission_manager::get_script, called while no script runs or loads: true = `result` is loaded and started
bool __fastcall get_script(void *missions, void *, void *result)
{
    const bool ready = std::exchange(g_ready, false);
    if (!ready || !variables_ready() || arena::is_session() || !is_free_roam(missions)) {
        return g_get_script(missions, nullptr, result);
    }
    const auto place = find_place(static_cast<uint8_t *>(missions));
    if (place.table < 0) {
        return g_get_script(missions, nullptr, result);
    }
    if (!has_room(GANGS[place.gang])) {
        g_retry = 15;
        return g_get_script(missions, nullptr, result);
    }

    // The conditions are "g_enable_be == 1" and "g_force_boss_encounter == 1". All changes last only for this call.
    auto &time = sv(shared::NEXT_EVENT_TIME);
    auto &from = field<float>(place.condition, 0);
    auto &to = field<float>(place.condition, 4);
    const float old_time = time;
    const float old_from = from;
    const float old_to = to;
    time = clock_now() + 100000.0f;  // no other event
    sv(shared::ENABLE_BOSSES) = 1;
    sv(shared::FORCE_BOSS) = 1;
    from = std::max(place.distance - 1, 0.0f);
    to = place.distance + 1;
    var<int>(0x0096A550) = place.table;  // the district that is looked at in this frame

    const bool found = reinterpret_cast<get_script_t>(0x005E13D0)(missions, nullptr, result);
    from = old_from;
    to = old_to;
    sv(shared::FORCE_BOSS) = 0;
    sv(shared::ENABLE_BOSSES) = 0;
    time = old_time;

    if (found && is_ours(result)) {
        g_loading = 0;
        g_loading_gang = place.gang;
        sv(shared::MISSION_TYPE) = 1;
        log_line("starts: %s, %.0f m away%s", GANGS[place.gang].name, precise(place.distance), g_test.active ? ", test" : "");
    } else if (!found) {
        g_retry = 2;
        log_line("not taken by the game: %s, %.0f m away", GANGS[place.gang].name, precise(place.distance));
    } else {
        log_line("%s was faster", name_of(result));
    }
    return found;
}

// The way of the script function unload_script: its destructor removes the enemies.
void stop_script(void *missions, const char *why)
{
    if (!g_run.stopping) {
        log_line("ended by us: %s", why);
    }
    g_run.stopping = true;
    g_run.stop_reason = why;  // again in the next frame while something is still loading
    using busy_t = bool(__fastcall *)(void *, void *);
    auto *stack = var<void *>(0x0096851C);
    if (stack == nullptr || reinterpret_cast<busy_t>(0x005BB640)(stack, nullptr)) {
        return;
    }
    using unload_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<unload_t>(0x005BB3F0)(missions, nullptr);
}

// The boss, or null. Only while the script has its list of persons.
uint8_t *find_boss()
{
    uint8_t *list = nullptr;
    std::memcpy(&list, &sv(shared::ENTITY_LIST), sizeof(list));
    if (list == nullptr) {
        return nullptr;
    }
    const auto *first = field<const uint32_t *>(list, 4);
    const auto *end = field<const uint32_t *>(list, 8);
    if (first == nullptr || end <= first || end - first > 64) {
        return nullptr;
    }
    using find_entity_t = uint8_t *(__fastcall *)(const void *, void *);  // handle -> entity or null
    return reinterpret_cast<find_entity_t>(0x00601660)(first, nullptr);
}

void won()
{
    const int tokens = rewards::gang_boss_caught(g_run.gang);
    show(0xFF2E9E4F, 6, tr<"CAUGHT", "CAPTURÉ", "GEFANGEN", "ATRAPADO", "CATTURATO">(), GANGS[g_run.gang].name,
         tr<"Gang boss captured  +%d tokens", "Chef de gang capturé  +%d jetons", "Bandenboss gefangen  +%d Marken",
            "Jefe de banda atrapado  +%d fichas", "Boss della banda catturato  +%d gettoni">(), tokens);
    log_line("won: %s, %.0f s, %d tokens", GANGS[g_run.gang].name, precise(g_run.fighting), tokens);
}

void lost(const char *why)
{
    log_line("lost: %s, %s, %.0f m away", why, GANGS[g_run.gang].name, precise(g_run.distance));
    show(0xFF5A5470, 4, g_run.close ? tr<"FAILED", "ÉCHEC", "ENTKOMMEN", "FALLIDO", "FALLITO">() : tr<"OVER", "TERMINÉ", "VORBEI", "SE ACABÓ", "FINITO">(),
         GANGS[g_run.gang].name, "%s",
         tr<"The gang boss got away", "Le chef de gang s'est échappé", "Der Bandenboss ist entkommen", "El jefe de la banda ha escapado", "Il boss della banda è fuggito">());
}

void follow(void *missions, float dt)
{
    const int status = flag(shared::MISSION_STATUS);
    const auto *at = matrix_of_hero();
    auto *boss = status == 1 && g_run.begun ? find_boss() : nullptr;
    const auto *matrix = boss == nullptr ? nullptr : matrix_of(boss);
    if (at != nullptr) {
        const auto &gang = GANGS[g_run.gang];
        g_run.distance = matrix != nullptr ? std::hypot(at[12] - matrix[12], at[13] - matrix[13], at[14] - matrix[14])
                                           : std::hypot(at[12] - gang.x, at[13] - gang.y, at[14] - gang.z);
    }

    if (status == 1 && !g_run.begun) {
        g_run.begun = true;
        if (const int hood = flag(shared::HOOD_GANG); hood >= 0 && hood < 4) {
            if (GANG_OF_HOOD[hood] != g_run.gang) {
                log_line("the script chose %s here", GANGS[GANG_OF_HOOD[hood]].name);
            }
            g_run.gang = GANG_OF_HOOD[hood];
        }
        show(ui::RED, 7, BOSS.get(), GANGS[g_run.gang].name, "%s",
             tr<"Catch the boss of this gang", "Capture le chef de ce gang", "Fang den Boss dieser Bande", "Atrapa al jefe de esta banda", "Cattura il boss di questa banda">());
        log_line("began: %s, %.0f m away", GANGS[g_run.gang].name, precise(g_run.distance));
    } else if (g_run.begun && status != g_run.status && !g_run.decided) {
        g_run.decided = true;
        if (status == 2) {
            won();
        } else {
            lost(g_run.stopping ? g_run.stop_reason : status == 3 ? "script" : "ended by the game");
        }
    }
    if (g_run.begun) {
        g_run.status = status;
    }

    g_run.seconds += dt;
    if (g_run.stop_reason != nullptr) {
        stop_script(missions, g_run.stop_reason);
        return;
    }
    sv(shared::TRACK_DISTANCE) = 0;  // we decide about running away
    sv(shared::HERO_NOT_ACTIVE) = 0;
    if (flag(shared::MISSION_TYPE) == 0) {
        sv(shared::MISSION_TYPE) = 1;  // a mission, race or tour that starts now ends the encounter first
    }
    auto *figure = hero();
    if (figure != nullptr && figure != g_run.hero) {
        stop_script(missions, "other figure of the player");
        return;
    }
    if (!g_run.begun) {
        if (g_run.seconds > 30) {
            stop_script(missions, "does not begin");
        }
        return;
    }
    if (status != 1) {
        // The script waits here until the player has left the beaten ones behind.
        g_run.ended += dt;
        if (g_run.ended > 120 || (g_run.ended > 6 && g_run.distance > 80)) {
            stop_script(missions, "over");
        }
        return;
    }

    g_run.close = g_run.close || g_run.distance < 45;
    g_run.fighting += g_run.close ? dt : 0;
    g_run.missing = matrix == nullptr ? g_run.missing + dt : 0;
    g_run.away = g_run.distance > g_cfg.leave ? g_run.away + dt : 0;
    const float health = hud_hero_health();  // below 0 = unknown
    g_run.beaten = health >= 0 && health < 0.001f ? g_run.beaten + dt : 0;
    if (g_run.beaten > 1) {
        stop_script(missions, "player is beaten");
    } else if (g_run.missing > 8) {
        stop_script(missions, "no boss");
    } else if (g_run.away > 6) {
        stop_script(missions, "player left");
    } else if (!g_run.close && g_run.seconds > 120) {
        stop_script(missions, "nobody came");
    } else if (g_run.seconds > g_cfg.longest) {
        stop_script(missions, "takes too long");
    } else if (g_cfg.test_win > 0 && g_run.fighting > g_cfg.test_win) {
        log_line("TestWin");
        sv(shared::MISSION_STATUS) = 2;
    }
}

void begin(void *missions, void *script)
{
    g_run = {};
    g_run.script = script;
    g_run.hero = hero();
    g_run.gang = g_loading_gang;
    g_loading = -1;
    g_test = {};
    sv(shared::TRACK_DISTANCE) = 0;
    if (flag(shared::MISSION_STATUS) != 0) {
        log_line("seen late, status %d", flag(shared::MISSION_STATUS));
    }
    if (!repair_script()) {
        g_broken = true;
        stop_script(missions, "unexpected script");
        return;
    }
    log_line("script runs and is repaired");
}

// What the other city events do in their destructor, in place of prepare_open_city_vars()
void finish()
{
    if (g_run.begun && !g_run.decided && hero() != nullptr) {
        lost(g_run.stop_reason != nullptr ? g_run.stop_reason : "script gone");
    }
    if (flag(shared::MISSION_TYPE) == 1) {
        sv(shared::MISSION_TYPE) = 0;
    }
    if (flag(shared::ENABLE_STORY) == 0 && flag(shared::ENABLE_TRICK_RACE) == 0 && flag(shared::ENABLE_STORM_RACE) == 0 &&
        flag(shared::ENABLE_VENOM_RACE) == 0 && flag(shared::ENABLE_TOKEN_EVENT) == 0) {
        sv(shared::ENABLE_EVENTS) = 1;
        sv(shared::ENABLE_SCENERY) = 1;
        sv(shared::ENABLE_PASSERS) = 1;
    }
    sv(shared::NEXT_EVENT_TIME) = std::max(sv(shared::NEXT_EVENT_TIME), clock_now() + 35);
    g_last = g_run.gang;
    g_wait = next_wait();
    g_tip_left = 0;
    g_quiet = 0;
    log_line("script gone after %.0f s, next one in %.0f s", precise(g_run.seconds), precise(g_wait));
    g_run = {};
}

struct key_t {
    bool down = false;

    bool pressed(int key)
    {
        DWORD process = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &process);
        const bool now = key != 0 && (GetAsyncKeyState(key) & 0x8000) != 0 && process == GetCurrentProcessId();
        const bool result = now && !down;
        down = now;
        return result;
    }
};

int nearest_gang(int except)
{
    int best = -1;
    for (int i = 0; i < rewards::GANGS; ++i) {
        if (i != except && (best < 0 || distance_to(GANGS[i]) < distance_to(GANGS[best]))) {
            best = i;
        }
    }
    return best;
}

void start_test()
{
    g_test = {};
    g_test.active = true;
    g_test.gang = g_cfg.test_gang >= 0 ? g_cfg.test_gang : nearest_gang(-1);
    log_line("test: %s, %.0f m away", GANGS[g_test.gang].name, precise(distance_to(GANGS[g_test.gang])));
}

void follow_test(float dt)
{
    const auto &gang = GANGS[g_test.gang];
    if (g_cfg.test_warp && !g_test.warped && distance_to(gang) > g_cfg.to - 20) {
        g_test.warped = true;
        float at[3] = {gang.x + 3, gang.y + 3, gang.z + 3};
        using warp_t = void(__cdecl *)(float *, int);
        reinterpret_cast<warp_t>(0x0064D280)(at, 1);
        log_line("test: player set to %.0f %.0f %.0f", precise(at[0]), precise(at[1]), precise(at[2]));
    }
    g_test.seconds += dt;
    if (g_test.seconds > 60) {
        log_line("test: given up");
        g_test = {};
    }
}

void advance(void *missions)
{
    static DWORD s_last = GetTickCount();
    static key_t s_test;
    static key_t s_win;
    const DWORD now = GetTickCount();
    const float dt = std::min(static_cast<float>(now - s_last) * 0.001f, 0.1f);
    s_last = now;
    g_ready = false;

    if (!variables_ready() || arena::is_session()) {
        g_fresh = true;
        g_run = {};
        g_test = {};
        g_loading = -1;
        g_notice.left = 0;
        return;
    }
    g_notice.left -= dt;
    g_notice.age += dt;

    void *script = field<void *>(missions, 0x40);
    if (g_run.script != nullptr && script != g_run.script) {
        finish();
    }
    if (g_run.script == nullptr && script != nullptr && is_ours(script)) {
        begin(missions, script);
    }
    const bool test = s_test.pressed(g_cfg.test_key);
    const bool win = s_win.pressed(g_cfg.win_key);
    if (g_run.script != nullptr) {
        if (test) {
            stop_script(missions, "key");
        } else {
            if (win && g_run.begun && flag(shared::MISSION_STATUS) == 1) {
                log_line("TestWinKey");
                sv(shared::MISSION_STATUS) = 2;
            }
            follow(missions, dt);
        }
        return;
    }

    if (g_loading >= 0) {
        // Neither loading nor running: the game could not load it
        if (script == nullptr && field<void *>(missions, 0x3C) == nullptr && ++g_loading > 30) {
            log_line("cannot be loaded");
            g_broken = true;
            g_loading = -1;
            sv(shared::MISSION_TYPE) = 0;
        } else if (script != nullptr) {
            g_loading = -1;
        }
        return;
    }

    if (matrix_of_hero() == nullptr) {
        g_fresh = true;
        g_quiet = 0;
        return;
    }
    const bool free = is_free_roam(missions) && suits::playing() == suits::SPIDER && !photo_is_active() && !travel_covered();
    if (!free || g_broken) {
        if (test) {
            log_line("key: not possible now, status %d, events %d, script %s%s", flag(shared::MISSION_STATUS), flag(shared::ENABLE_EVENTS),
                     name_of(script), g_broken ? ", switched off" : "");
        }
        g_quiet = 0;
        if (g_test.active) {
            follow_test(dt);
        }
        return;
    }
    if (g_fresh) {
        g_fresh = false;
        g_wait = next_wait();
        g_last = -1;
        g_tip_left = 0;
        log_line("city is free, first one in %.0f s", precise(g_wait));
    }
    g_quiet = crimes_idle() && side_jobs_idle() ? g_quiet + dt : 0;
    g_retry -= dt;
    g_wait -= dt;

    if (test) {
        start_test();
    } else if (g_cfg.test_now && !g_tried_now && g_quiet > 5) {
        g_tried_now = true;
        start_test();
    }
    if (g_test.active) {
        follow_test(dt);
        g_ready = g_test.active && g_retry <= 0 && g_quiet > 0;
        return;
    }

    if (g_wait > 0) {
        return;
    }
    g_ready = g_retry <= 0 && g_quiet > 8;

    // There are only four places, so the player is told where to look.
    g_tip_left -= dt;
    if (g_cfg.tips && g_tip_left <= 0 && g_quiet > 8) {
        g_tip_left = 300;
        const auto &gang = GANGS[nearest_gang(g_last)];
        if (distance_to(gang) > g_cfg.to) {
            show(0xFFD98A00, 7, BOSS.get(), gang.name,
                 tr<"Seen in %s", "Repéré : %s", "Gesichtet in %s", "Visto en %s", "Avvistato: %s">(), gang.quarter.get());
            log_line("tip: %s, %.0f m away", gang.name, precise(distance_to(gang)));
        }
    }
}

// Each frame of the running game, before the hooks of side_jobs.cpp and crimes.cpp
void __fastcall tick(void *missions, void *)
{
    advance(missions);

    // No crime comes in between while a test looks for its place. side_jobs.cpp uses the same switch for its own jobs.
    static bool s_hold = false;
    if (side_jobs_idle() && (g_test.active || s_hold)) {
        s_hold = g_test.active;
        crimes_set_hold(s_hold);
    } else if (!side_jobs_idle()) {
        s_hold = false;
    }
    g_tick(missions, nullptr);
}

// ---------------------------------------------------------------------------------------------

void draw(ui::canvas &p, float y)
{
    const float u = p.u;
    const float middle = p.width * 0.5f;
    const float alpha = p.alpha;
    if (g_notice.left > 0) {
        // As the notices of crimes.cpp
        const ui::text_style lean{0, ui::INK, ui::TILT, 1.5f * u};
        const float in = std::clamp(g_notice.age * 5, 0.0f, 1.0f);
        p.alpha = alpha * std::min(in, std::clamp(g_notice.left * 3, 0.0f, 1.0f));
        const float w = std::max({p.text_width(ui::FONT_TEXT, g_notice.title.c_str(), 40 * u, 1.5f * u),
                                  p.text_width(ui::FONT_TEXT, g_notice.text.c_str(), 24 * u), 260 * u}) + 72 * u;
        const float h = 104 * u;
        const float x = middle - w * 0.5f + (1 - in) * (1 - in) * 80 * u;
        y += 22 * u;
        p.panel(x, y, w, h, ui::TILT, ui::with_alpha(ui::NIGHT, 0.85f));
        p.keyline(x, y, w, h, ui::TILT);
        p.text(ui::FONT_TEXT, g_notice.title.c_str(), x + w * 0.5f, y + 54 * u, 40 * u, ui::PAPER, 0.5f, lean);
        p.text(ui::FONT_TEXT, g_notice.text.c_str(), x + w * 0.5f, y + 87 * u, 24 * u, ui::YELLOW, 0.5f);

        const float tag = p.text_width(ui::FONT_TEXT, g_notice.tag.c_str(), 22 * u, 1.5f * u) + 28 * u;
        const float tx = x + 24 * u;
        const float ty = y - 22 * u;
        p.box(tx - 9 * u, ty + 5 * u, tag + 5 * u, 34 * u, ui::TILT, ui::CYAN);
        p.box(tx, ty, tag, 29 * u, ui::TILT, g_notice.color);
        p.frame(tx, ty, tag, 29 * u, ui::TILT, 5 * u, ui::INK);
        p.text(ui::FONT_TEXT, g_notice.tag.c_str(), tx + 14 * u, ty + 22 * u, 22 * u, ui::PAPER, 0, lean);
    } else if (g_run.script != nullptr && g_run.status == 1) {
        char text[96];
        std::snprintf(text, sizeof(text), "%s  %d m", BOSS.get(), static_cast<int>(g_run.distance));
        const ui::text_style style{3 * u, ui::INK, ui::TILT, 1 * u};
        p.text(ui::FONT_TEXT, text, middle, y + 24 * u, 26 * u, ui::PAPER, 0.5f, style);
    }
    p.alpha = alpha;
}

int parse_key(const std::string &text)
{
    if (text.size() >= 2 && (text[0] == 'F' || text[0] == 'f')) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 24 ? VK_F1 + number - 1 : 0;
    }
    return 0;
}

// Target of the call that stands there now, 0 = no call
uint32_t call_target(uint32_t address)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    int32_t distance = 0;
    std::memcpy(&distance, code + 1, sizeof(distance));
    return code[0] == 0xE8 ? address + 5 + static_cast<uint32_t>(distance) : 0;
}

}  // namespace

void gang_boss_patch()
{
    using namespace modern_ini;
    if (get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }
    g_cfg.log = get_int(SECTION, "Log", 0) != 0;
    g_cfg.wait_min = std::clamp(get_float(SECTION, "WaitMin", 300), 10.0f, 7200.0f);
    g_cfg.wait_max = std::clamp(get_float(SECTION, "WaitMax", 600), g_cfg.wait_min, 7200.0f);
    g_cfg.leave = std::clamp(get_float(SECTION, "LeaveDistance", 250), 160.0f, 2000.0f);
    g_cfg.longest = std::clamp(get_float(SECTION, "MaxMinutes", 8), 1.0f, 60.0f) * 60;
    g_cfg.tips = get_int(SECTION, "Tips", 1) != 0;
    g_cfg.test_key = parse_key(get_string(SECTION, "TestKey", ""));
    g_cfg.win_key = parse_key(get_string(SECTION, "TestWinKey", ""));
    g_cfg.test_now = get_int(SECTION, "TestNow", 0) != 0;
    g_cfg.test_warp = get_int(SECTION, "TestWarp", 1) != 0;
    g_cfg.test_win = std::max(get_float(SECTION, "TestWin", 0), 0.0f);
    const auto wanted = get_string(SECTION, "TestGang", "");
    for (int i = 0; i < rewards::GANGS; ++i) {
        if (_stricmp(wanted.c_str(), GANGS[i].key) == 0) {
            g_cfg.test_gang = i;
        }
    }

    constexpr uint8_t WARP[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF};
    constexpr uint8_t BUSY[] = {0x83, 0x39, 0x00, 0x53, 0x0F, 0x94, 0xC3};
    constexpr uint8_t UNLOAD[] = {0x8B, 0x41, 0x40, 0x85, 0xC0, 0x74, 0x12};
    constexpr uint8_t SEARCH[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF, 0x68, 0x22, 0x46, 0x83, 0x00};
    constexpr uint8_t FIND[] = {0x8B, 0x09, 0x85, 0xC9, 0x74, 0x20, 0x8B, 0xC1};
    const auto tick_target = call_target(0x005E1A65);
    const auto script_target = call_target(0x005E1B04);
    if (tick_target == 0 || script_target == 0 || !bytes_match(0x005BB640, BUSY, sizeof(BUSY)) ||
        !bytes_match(0x005BB3F0, UNLOAD, sizeof(UNLOAD)) || !bytes_match(0x0064D280, WARP, sizeof(WARP)) ||
        !bytes_match(0x005E13D0, SEARCH, sizeof(SEARCH)) || !bytes_match(0x00601660, FIND, sizeof(FIND))) {
        log_line("unexpected code, nothing changed");
        return;
    }
    g_tick = reinterpret_cast<tick_t>(tick_target);
    g_get_script = reinterpret_cast<get_script_t>(script_target);
    std::srand(GetTickCount());
    REDIRECT(0x005E1A65, tick);
    REDIRECT(0x005E1B04, get_script);
    hud_add_layer(draw);
    log_line("ready");
}
