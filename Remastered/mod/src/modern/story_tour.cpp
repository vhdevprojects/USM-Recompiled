// Test of the story
//
// For every mission: a copy of the savegame is loaded that stands at its step, the hero is chosen, then the mission is
// asked for in the way of the game. If its marker stands in the city, the hero is put into it and the script of the marker
// does the rest (mission_start_point::hero_in_trig). Steps without a marker follow directly on another mission in the
// story; for them this file does what the marker does: gv_num_current_story, g_enable_story, kill_shenanigans(). The
// mission manager then finds the mission by its own conditions, nothing is forced.

#include "story_tour.h"

#include "arena.h"
#include "controller_ini.h"
#include "heroes.h"
#include "main_menu_return.h"
#include "photo.h"

#include "entity_handle_manager.h"
#include "func_wrapper.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <psapi.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>

namespace {

constexpr const char *SECTION = "StoryTest";
constexpr const char *NEXT_VARIABLE = "USM_STORY_TOUR";

std::string log_path()
{
    return modern_ini::exe_dir() + "usm_modern.log";
}

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (FILE *file = std::fopen(log_path().c_str(), "a")) {
        std::fprintf(file, "%10lu [StoryTest] ", GetTickCount());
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
// Missions, in the order of the story (mission_handler::mission_success of the city script). Between them stand three
// steps without a mission: 35 the race against Johnny Storm, 40 the combat tour, 24 the end.

struct mission_t {
    int step;  // gv_num_current_story
    const char *name;
    bool venom;
};

constexpr mission_t MISSIONS[] = {
    {1, "s01_fathers_pride", false},     {2, "s02_workout", false},
    {36, "v01_opening_igc", true},       {3, "v01_feeding_time", true},
    {4, "v02_wolverine", true},          {5, "s03_rhino_rampage_enc", false},
    {6, "s04_rhino_beatdown", false},    {30, "v03_opening_igc", true},
    {7, "v03_throw_down", true},         {11, "s08_class_trip", false},
    {38, "s09_igc1", false},             {31, "v07_opening_igc", true},
    {15, "v07_electro_chase", true},     {16, "v08_electro_finale", true},
    {25, "s05_opening_igc", false},      {8, "s05_sky_chase", false},
    {9, "s06_skyscraper_battle", false}, {32, "v09_opening_igc", true},
    {17, "v09_great_escape", true},      {33, "v09_ending_igc", true},
    {27, "s07_opening_igc", false},      {10, "s07_gg_vs_spidey", false},
    {28, "s07_ending_igc", false},       {18, "v10_Beetle_Battle", true},
    {19, "s10_spidey_vs_sable", false},  {20, "s11_defend_sable", false},
    {23, "v12_Venvscar", true},          {22, "s13_final_battle", false},
    {41, "s13_ending_igc", false},       {42, "credits", false},
};
constexpr int MISSION_COUNT = static_cast<int>(std::size(MISSIONS));

// Where the markers of the missions stand: Daily Bugle, Peter's house, school (mission_handler::mission_handler)
constexpr vec3 MARKERS[] = {{134, 106, 343}, {-1293.16f, 3, -782.45f}, {-985.093f, 17, -737.607f}};

// ---------------------------------------------------------------------------------------------
// State of the game

constexpr uint32_t SCRIPT_TO_LOAD = 0x3C;  // mission_manager
constexpr uint32_t SCRIPT = 0x40;
constexpr uint32_t LOCKED = 0xCC;
constexpr uint32_t HERO_SWITCH = 0xF0;
constexpr uint32_t FADE = 0xF4;  // 1 = the picture is black

constexpr uint32_t GV_STORY = 0x28;
constexpr uint32_t SV_MISSION_STATUS = 0x84;  // 7 = running, 2 = done, 3 = failed
constexpr uint32_t SV_ENABLE_STORY = 0x1E4;
constexpr uint32_t SV_ENABLE_EVENTS = 0x1FC;  // g_enable_sh

uint32_t game() { return var<uint32_t>(0x009682E0); }
uint32_t world() { return var<uint32_t>(0x0095C770); }
uint32_t missions() { return var<uint32_t>(0x00968518); }

uint32_t hero()
{
    return world() != 0 && mem<int>(world() + 0x238) > 0 ? mem<uint32_t>(world() + 0x230) : 0;
}

const char *hero_name()
{
    const char *name = world() != 0 ? mem<const char *>(world() + 0x3E8) : nullptr;
    return name != nullptr ? name : "";
}

bool is_venom()
{
    return _strnicmp(hero_name(), "venom", 5) == 0;
}

float *variable(uint32_t owner_address, uint32_t offset)
{
    const auto owner = var<uint32_t>(owner_address);
    const auto block = owner != 0 ? mem<uint32_t>(owner + 4) : 0;
    return block != 0 ? &mem<float>(block + offset) : nullptr;
}

float *game_variable(uint32_t offset) { return variable(0x00965EEC, offset); }
float *shared_variable(uint32_t offset) { return variable(0x00965EF0, offset); }

int number(const float *value)
{
    return value != nullptr ? static_cast<int>(std::lround(*value)) : -1;
}

void set(float *value, int to)
{
    if (value != nullptr) {
        *value = static_cast<float>(to);
    }
}

// Name of the script that runs or loads, "" = none
std::string script_name(uint32_t offset)
{
    const auto data = missions() != 0 ? mem<uint32_t>(missions() + offset) : 0;
    const char *text = data != 0 ? mem<const char *>(data + 8) : nullptr;
    return text != nullptr ? text : "";
}

vec3 position_of(uint32_t entity)
{
    if ((mem<uint32_t>(entity + 8) >> 28 & 1) != 0) {
        tcall<void>(0x004DB590, entity, 1);
    }
    const auto matrix = mem<uint32_t>(entity + 0x14);
    return matrix != 0 ? mem<vec3>(matrix + 0x30) : vec3{};
}

// -1 = unknown
float health()
{
    const auto h = hero();
    if (h == 0 || (vcall<int>(h, 0x114) & 0xFF) == 0) {
        return -1;
    }
    const auto damage = vcall<uint32_t>(h, 0x118);
    return damage != 0 ? mem<float>(damage + 0x1FC) : -1;
}

uint32_t scene_player() { return ccall<uint32_t>(0x007411C0); }

bool in_cutscene()
{
    const auto scene = scene_player();
    return scene != 0 && (mem<bool>(scene + 0xE1) || mem<bool>(scene + 0xE2));
}

// The same as holding the button; only scenes that the game allows to skip
void skip_scene()
{
    const auto player = scene_player();
    const auto scene = player != 0 ? mem<uint32_t>(player) : 0;
    if (scene != 0 && mem<bool>(scene + 0x24)) {
        mem<float>(player + 0x154) = 3.0f;
    }
}

float fade()
{
    return missions() != 0 ? mem<float>(missions() + FADE) : 0;
}

// The city is free: hero there, no script, scene or change of the figure, the picture is visible
bool is_calm()
{
    return game() != 0 && missions() != 0 && hero() != 0 && mem<uint32_t>(hero() + 0x14) != 0 && mem<bool>(game() + 0x168) &&
           !mem<bool>(game() + 0x16C) && !in_cutscene() && mem<int>(missions() + HERO_SWITCH) == -1 && fade() < 0.02f &&
           mem<uint32_t>(missions() + SCRIPT_TO_LOAD) == 0;
}

// Is there a marker of a mission? They are dots of the minimap.
const vec3 *find_marker()
{
    const auto front = var<uint32_t>(0x00937B18);
    const auto widget = front != 0 ? mem<uint32_t>(front + 4) : 0;
    const auto first = widget != 0 ? mem<uint32_t>(widget + 0x368) : 0;
    const auto last = widget != 0 ? mem<uint32_t>(widget + 0x36C) : 0;
    for (auto i = first; first != 0 && i < last; i += 4) {
        const auto dot = mem<uint32_t>(i);
        if (dot == 0 || mem<uint8_t>(dot + 0x24) == 0) {
            continue;
        }
        for (const auto &place : MARKERS) {
            if (distance(mem<vec3>(dot + 0x14), place) < 4) {
                return &place;
            }
        }
    }
    return nullptr;
}

uint32_t find_condition(const char *name)
{
    const auto table = missions() != 0 ? mem<uint32_t>(missions() + 0x14) : 0;
    const auto list = table != 0 ? mem<uint32_t>(table + 0x38) : 0;
    const uint32_t count = table != 0 ? mem<uint16_t>(table + 0x3C) : 0u;
    for (uint32_t i = 0; list != 0 && i < count; ++i) {
        const char *text = mem<const char *>(list + i * 0x34 + 0x18);
        if (text != nullptr && _stricmp(text, name) == 0) {
            return list + i * 0x34;
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
// Errors that other parts write to their logs meanwhile

struct log_mark {
    long modern = 0;
    long asserts = 0;
};

long size_of(const std::string &path)
{
    WIN32_FILE_ATTRIBUTE_DATA data{};
    return GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data) != 0 ? static_cast<long>(data.nFileSizeLow) : 0;
}

std::string assert_path()
{
    return modern_ini::exe_dir() + "usm_asserts.log";
}

log_mark mark_logs()
{
    return {size_of(log_path()), size_of(assert_path())};
}

// Lines since the mark. With tags only those that have one of them.
int count_lines(const std::string &path, long from, bool tags)
{
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return 0;
    }
    int count = 0;
    char line[512];
    std::fseek(file, from, SEEK_SET);
    while (std::fgets(line, sizeof(line), file) != nullptr) {
        count += !tags || std::strstr(line, " [Crash] ") != nullptr || std::strstr(line, " [Pools] ") != nullptr ||
                 std::strstr(line, " [Guard] ") != nullptr;
    }
    std::fclose(file);
    return count;
}

// ---------------------------------------------------------------------------------------------

enum class phase {
    off,
    menu,      // waits for the list of the main menu
    loading,   // the copy of the savegame is loaded
    settling,  // the city comes to rest
    changing,  // Venom is chosen
    looking,   // for the marker
    walking,   // the hero is put into the marker
    asking,    // the variables are set here
    starting,  // the mission is wanted
    running,
    leaving,   // scenes and loading come to their end
};

struct {
    int first = 0;
    int last = MISSION_COUNT - 1;
    float seconds = 25;
    bool venom = false;
    bool shots = true;
    bool main_menu = false;
} g_cfg;

phase g_phase = phase::off;
int g_index = 0;
double g_wait = 0;  // since the phase began
int g_ran = 0;
int g_wrong = 0;    // started, but with the wrong hero
std::string g_failed;

struct run_t {
    std::string before;    // hero before the start
    std::string way;       // how the mission was asked for
    const vec3 *marker = nullptr;
    int step = 0;          // of the phase asking
    int tries = 0;         // in the marker, or requests to load
    double calm = 0;
    double asked = 0;      // since the mission is wanted
    double started = 0;    // the same at the moment it ran
    std::string hero;      // three seconds after the start
    bool runs = false;     // still
    double ended = -1;     // seconds after the start
    double nothing = 0;    // no script, nothing loads
    std::string next;      // script that followed by itself
    std::string next_hero;
    double scenes = 0;
    int scene_count = 0;
    double scene = 0;      // the one that runs
    double black = 0;
    double dead = 0;
    int status = 0;        // the last one of the mission
    int shot = 0;          // 1 = wanted, 2 = being saved, 3 = saved, 4 = failed
    double shot_wait = 0;
    double play = 0;  // in a row: the mission runs, no scene, the picture is visible
    log_mark logs;
    int64_t last_frame = 0;
    int64_t window = 0;    // start of the current second
    int window_frames = 0;
    int frames = 0;
    int64_t frame_time = 0;
    int64_t longest = 0;
    int lowest = -1;
};
run_t g_run;

const mission_t &mission()
{
    return MISSIONS[g_index];
}

void go_to(phase next)
{
    g_phase = next;
    g_wait = 0;
}

int64_t counter()
{
    LARGE_INTEGER value{};
    QueryPerformanceCounter(&value);
    return value.QuadPart;
}

int64_t frequency()
{
    static LARGE_INTEGER value{};
    if (value.QuadPart == 0) {
        QueryPerformanceFrequency(&value);
    }
    return value.QuadPart;
}

// Pictures per second, the lowest value of a full second. The first two seconds belong to the loading.
void measure()
{
    auto &r = g_run;
    const auto now = counter();
    if (r.last_frame != 0) {
        r.longest = std::max(r.longest, now - r.last_frame);
        r.frame_time += now - r.last_frame;
        ++r.frames;
        ++r.window_frames;
    } else {
        r.window = now;
    }
    r.last_frame = now;
    if (now - r.window >= frequency()) {
        const int rate = static_cast<int>(r.window_frames * frequency() / (now - r.window));
        r.lowest = r.lowest < 0 ? rate : std::min(r.lowest, rate);
        r.window = now;
        r.window_frames = 0;
    }
}

std::string memory_text()
{
    PROCESS_MEMORY_COUNTERS counters{};
    counters.cb = sizeof(counters);
    GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters));
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    int entities = 0;
    int slots = 0;
    if (const auto *table = var<const uint32_t *>(0x0095A0D0); table != nullptr) {
        slots = MAX_ENTITIES;
        for (int i = 0; i < slots; ++i) {
            entities += table[i * 2] != 0;
        }
    }
    char text[128];
    std::snprintf(text, sizeof(text), "memory %lu MB, address space free %d MB, entities %d of %d", static_cast<unsigned long>(counters.PagefileUsage >> 20),
                  static_cast<int>(status.ullAvailVirtual >> 20), entities, slots);
    return text;
}

bool wanted_hero_is_there(const std::string &name)
{
    return mission().step == 42 || (_strnicmp(name.c_str(), "venom", 5) == 0) == mission().venom;
}

void note_failure(const char *text)
{
    g_failed += (g_failed.empty() ? "" : ", ") + std::to_string(mission().step) + " " + mission().name + " (" + text + ")";
}

void report()
{
    auto &r = g_run;
    const bool right = wanted_hero_is_there(r.hero);
    const float left = health();
    ++g_ran;
    if (!right) {
        ++g_wrong;
        note_failure("wrong hero");
    } else if (r.black > 10) {
        note_failure("picture black");
    }

    std::string text;
    if (r.ended >= 0) {
        char part[160];
        std::snprintf(part, sizeof(part), ", ended by itself after %.0f s", r.ended);
        text += part;
        if (!r.next.empty()) {
            text += ", then " + r.next + " with " + r.next_hero;
        }
    }
    if (r.status == 3) {
        text += ", the mission was lost";
    }
    if (r.black > 5) {
        text += ", picture black for " + std::to_string(static_cast<int>(r.black)) + " s";
    }
    constexpr const char *SHOTS[] = {"", "", "", ", picture saved", ", picture FAILED"};
    text += SHOTS[r.shot];

    const int asserts = count_lines(assert_path(), r.logs.asserts, false);
    const int errors = count_lines(log_path(), r.logs.modern, true);
    const int rate = r.frame_time > 0 ? static_cast<int>(r.frames * frequency() / r.frame_time) : 0;
    log_line("RESULT %s: %s, step %d, by %s, hero wanted %s, before %s, found %s%s, runs after %.1f s, scenes %d (%.0f s), hero %s (health %.0f, status %d), "
             "fps %d, lowest %d, longest picture %d ms, %s, errors %d, asserts %d%s",
             right ? "ok" : "WRONG HERO", mission().name, mission().step, r.way.c_str(), mission().venom ? "Venom" : "Spider-Man", r.before.c_str(),
             r.hero.empty() ? "none" : r.hero.c_str(), right ? "" : " (WRONG)", r.started, r.scene_count, r.scenes, r.dead > 0 ? "DEAD" : "alive",
             static_cast<double>(left), r.status, rate, r.lowest, static_cast<int>(r.longest * 1000 / frequency()), memory_text().c_str(), errors, asserts,
             text.c_str());
}

// The manager asks for these things in this order (0x005DDD80)
std::string reason()
{
    const auto condition = find_condition(mission().name);
    if (condition == 0) {
        return "it is not in the table of the missions";
    }
    if (hero() == 0) {
        return "there is no hero";
    }
    const auto flags = mem<uint32_t>(condition + 0x28);
    const auto info = mem<uint32_t>(hero() + 0x8C);
    const int kind = info != 0 ? mem<int>(info + 0x420) : 0;  // 1 Spider-Man, 2 Venom, 3 Peter
    const uint32_t allowed = kind == 1 ? 0x8000 : kind == 2 ? 0x4000 : kind == 3 ? 0x10000 : 0;
    std::string text;
    const auto add = [&text](const char *part) { text += (text.empty() ? "" : ", ") + std::string{part}; };
    if ((flags & allowed) == 0) {
        add("it is not meant for this hero");
    }
    if (number(shared_variable(SV_ENABLE_STORY)) != 1) {
        add("g_enable_story is not 1");
    }
    if (number(shared_variable(SV_ENABLE_EVENTS)) != 0) {
        add("g_enable_sh is not 0");
    }
    if (number(game_variable(GV_STORY)) != mission().step) {
        add("gv_num_current_story is another one");
    }
    if (mem<bool>(missions() + LOCKED)) {
        add("the missions are locked");
    }
    if (mem<int>(missions() + HERO_SWITCH) != -1) {
        add("the change of the figure does not end");
    }
    if (const auto name = script_name(SCRIPT_TO_LOAD); !name.empty()) {
        add(("its pack or sounds do not get ready: " + name).c_str());
    } else if (const auto other = script_name(SCRIPT); !other.empty()) {
        add(("another script runs: " + other).c_str());
    }
    return text.empty() ? "all conditions are met, reason unknown" : text;
}

void set_next_process(int index)
{
    if (index < 0) {
        SetEnvironmentVariableA(NEXT_VARIABLE, nullptr);
    } else {
        SetEnvironmentVariableA(NEXT_VARIABLE, std::to_string(index).c_str());
    }
}

void finish()
{
    log_line("finished: %d of %d missions ran, %d with the wrong hero%s%s", g_ran, g_index - g_cfg.first, g_wrong,
             g_failed.empty() ? "" : ". To look at: ", g_failed.c_str());
    set_next_process(-1);
    go_to(phase::off);
    if (arena::tour_now() != arena::tour_state::off) {
        main_menu_return::start();
    }
}

void next_mission()
{
    ++g_index;
    set_next_process(g_index);
    go_to(phase::leaving);
}

void give_up(const char *why)
{
    log_line("RESULT NOT STARTED: %s, step %d, by %s, hero %s: %s. story %d, g_enable_story %d, g_enable_sh %d, black %.1f, %s", mission().name,
             mission().step, g_run.way.empty() ? "-" : g_run.way.c_str(), hero() != 0 ? hero_name() : "none", why, number(game_variable(GV_STORY)),
             number(shared_variable(SV_ENABLE_STORY)), number(shared_variable(SV_ENABLE_EVENTS)), static_cast<double>(fade()), memory_text().c_str());
    note_failure("not started");
    next_mission();
}

void to_main_menu(const char *why)
{
    log_line("to the main menu: %s", why);
    if (!main_menu_return::start()) {
        story_tour::cancel("the main menu cannot be reached");
        return;
    }
    go_to(phase::menu);
}

// false = not possible yet
bool load()
{
    if (!arena::tour_load(mission().step)) {
        return false;
    }
    const int tries = g_run.tries;
    g_run = {};
    g_run.tries = tries;
    log_line("%d of %d: step %d, %s", g_index - g_cfg.first + 1, g_cfg.last - g_cfg.first + 1, mission().step, mission().name);
    go_to(phase::loading);
    return true;
}

// ---------------------------------------------------------------------------------------------
// Phases

void advance_menu()
{
    if (g_index > g_cfg.last) {
        finish();
    } else if (g_wait > 2 && arena::menu_is_ready()) {
        load();
    } else if (g_wait > 180) {
        story_tour::cancel("the main menu does not get ready");
    }
}

void wait_for_calm(double dt, double needed, phase next, const char *what)
{
    g_run.calm = is_calm() ? g_run.calm + dt : 0;
    if (g_run.calm >= needed) {
        g_run.calm = 0;
        go_to(next);
    } else if (g_wait > 60) {
        give_up(what);
    }
}

void advance_change(double dt)
{
    if (!g_cfg.venom || is_venom()) {
        g_run.before = hero_name();
        wait_for_calm(dt, 1.5, phase::looking, "the city does not come to rest after the change of the figure");
        return;
    }
    g_run.calm = 0;
    if (g_wait > 30) {
        give_up("Venom could not be chosen");
    } else if (g_run.step == 0 && heroes::change_by_hand()) {
        g_run.step = 1;
        log_line("Venom is chosen as in the pause menu");
    }
}

// The mission is wanted from now on
void ask()
{
    g_run.step = 0;
    g_run.asked = 0;
    g_run.logs = mark_logs();
}

void advance_looking()
{
    // prepare_open_city_vars() goes back to the first step of a chain: then the marker belongs to another mission
    if (number(game_variable(GV_STORY)) == mission().step) {
        g_run.marker = find_marker();
    }
    if (g_run.marker != nullptr) {
        g_run.way = "marker";
        g_run.tries = 0;
        ask();
        go_to(phase::walking);
    } else if (g_wait > 6 || (g_wait > 1 && number(game_variable(GV_STORY)) != mission().step)) {
        g_run.way = "variables";
        ask();
        go_to(phase::asking);
    }
}

void advance_walking()
{
    if (number(shared_variable(SV_ENABLE_STORY)) == 1) {
        go_to(phase::starting);
        return;
    }
    if (hero() == 0) {
        return;
    }
    const vec3 to{g_run.marker->x, g_run.marker->y + 1, g_run.marker->z};
    if (g_run.tries == 0 || (g_wait > 4 * g_run.tries && distance(position_of(hero()), to) > 2.5f)) {
        ++g_run.tries;
        ccall<void>(0x0064D280, &to, 1);
        return;
    }
    if (g_wait > 20) {
        log_line("the marker does nothing, the variables are set instead");
        g_run.way = "variables, the marker did nothing";
        go_to(phase::asking);
    }
}

// mission_start_point::story_request() and venom_request(), one function of the scripts in every step
void advance_asking()
{
    switch (g_run.step++) {
    case 0:
        // The number first: with the old one the mission before would be found
        set(game_variable(GV_STORY), mission().step);
        set(shared_variable(SV_ENABLE_STORY), 1);
        break;
    case 1: heroes::start_city_function("kill_shenanigans()"); break;
    case 2: heroes::start_city_function("disable_mission_tokens()"); break;
    default:
        if (g_wait < 1) {
            break;
        }
        // Only the marker of a mission of Venom changes the figure. Back to Spider-Man is the task of heroes.cpp.
        if (mission().venom && !is_venom()) {
            heroes::start_city_function("switch_to_venom()");
        }
        go_to(phase::starting);
        break;
    }
}

void advance_starting()
{
    if (_stricmp(script_name(SCRIPT).c_str(), mission().name) == 0) {
        g_run.started = g_run.asked;
        g_run.runs = true;
        go_to(phase::running);
    } else if (g_wait > 60) {
        give_up(reason().c_str());
    }
}

void advance_scene(double dt)
{
    auto &r = g_run;
    if (!in_cutscene()) {
        r.scene = 0;
        return;
    }
    r.scene_count += r.scene <= 0;
    r.scene += dt;
    r.scenes += dt;
    if (r.scene > 4) {
        skip_scene();
    }
}

void advance_running(double dt)
{
    auto &r = g_run;
    advance_scene(dt);
    if (g_wait > 2) {
        measure();
    }
    // The missions that name a hero in the table change him right after their start
    if (g_wait > 3 && r.hero.empty() && hero() != 0) {
        r.hero = hero_name();
    }
    r.black = fade() > 0.9f ? r.black + dt : 0;
    if (const float left = health(); left > -0.5f && left <= 0) {
        r.dead += dt;
    }
    if (const int status = number(shared_variable(SV_MISSION_STATUS)); status > 0) {
        r.status = status;
    }

    const auto name = script_name(SCRIPT);
    if (r.runs && _stricmp(name.c_str(), mission().name) != 0) {
        r.runs = false;
        r.ended = g_wait;
        if (r.hero.empty()) {
            r.hero = hero_name();
        }
    }
    if (!r.runs && !name.empty() && hero() != 0) {
        r.next = r.next.empty() ? name : r.next;
        r.next_hero = hero_name();
    }
    const bool nothing = name.empty() && script_name(SCRIPT_TO_LOAD).empty() && !in_cutscene();
    r.nothing = nothing ? r.nothing + dt : 0;

    // The next mission of a chain may still have to appear
    const bool over = g_wait > static_cast<double>(g_cfg.seconds) || (!r.runs && r.nothing > 10);
    // Nobody plays, so some missions are lost after a few seconds: the picture is taken before
    const bool plays = r.runs && r.status != 3 && hero() != 0 && !in_cutscene() && fade() < 0.1f;
    r.play = plays ? r.play + dt : 0;
    if (g_cfg.shots && r.shot == 0 && (over || r.play > 3)) {
        r.shot = 1;
    }
    if (r.shot == 1 || r.shot == 2) {
        r.shot_wait += dt;
        if (r.shot == 2) {
            const auto result = photo_save_result();
            r.shot = result == photo_save::done ? 3 : result == photo_save::busy ? 2 : 4;
        }
        if (r.shot_wait > 15) {
            r.shot = 4;
        }
        if (over && r.shot < 3) {
            return;
        }
    }
    if (over) {
        report();
        next_mission();
    }
}

void advance_leaving(double dt)
{
    // Loading in the middle of a scene or of a pack is nothing the game knows
    advance_scene(dt);
    // The question after a defeat stops the game, and with it a scene. The loading closes it.
    const auto pause = var<uint32_t>(0x00937B1C);
    const bool stopped = pause != 0 && tcall<bool>(0x0060C160, pause);
    const bool busy = (in_cutscene() && !stopped) || mem<uint32_t>(missions() + SCRIPT_TO_LOAD) != 0 || mem<int>(missions() + HERO_SWITCH) != -1;
    if (busy && g_wait < 20) {
        return;
    }
    if (busy && g_wait - dt < 20) {
        log_line("a scene or a change does not end, going on all the same");
    }
    if (g_index > g_cfg.last) {
        finish();
    } else if (g_cfg.main_menu) {
        to_main_menu("MainMenu=1");
    } else if (!load() && g_wait > 60) {
        to_main_menu("loading is not possible");
    }
}

// Step of the story -> place in the list, -1 = unknown
int place_of(const char *key, int def)
{
    const auto text = modern_ini::get_string(SECTION, key, "");
    if (text.empty()) {
        return def;
    }
    const int step = std::atoi(text.c_str());
    for (int i = 0; i < MISSION_COUNT; ++i) {
        if (MISSIONS[i].step == step) {
            return i;
        }
    }
    log_line("%s=%s is no mission of the story", key, text.c_str());
    return -1;
}

}  // namespace

namespace story_tour {

bool is_running()
{
    return g_phase != phase::off;
}

namespace {

// A movie runs in a loop of its own and lasts for minutes at the end of the story. The script goes on as after its end.
bool __cdecl leave_out_movie(const char *name, const char *, bool)
{
    log_line("movie left out: %s", name != nullptr ? name : "?");
    return false;
}

}

void configure(bool child)
{
    using namespace modern_ini;
    if (get_int(SECTION, "Tour", 0) == 0) {
        return;
    }
    char next[16]{};
    const bool handed_over = GetEnvironmentVariableA(NEXT_VARIABLE, next, sizeof(next)) != 0;
    if (child && !handed_over) {
        return;  // the tour is done, or the player went back to the main menu
    }
    g_cfg.first = place_of("From", 0);
    g_cfg.last = place_of("To", MISSION_COUNT - 1);
    g_cfg.seconds = std::clamp(get_float(SECTION, "Seconds", 25), 5.0f, 600.0f);
    g_cfg.venom = _stricmp(get_string(SECTION, "Hero", "").c_str(), "venom") == 0;
    g_cfg.shots = get_int(SECTION, "Shots", 1) != 0;
    g_cfg.main_menu = get_int(SECTION, "MainMenu", 0) != 0;
    if (g_cfg.first < 0 || g_cfg.last < g_cfg.first) {
        log_line("off: From and To are not in the order of the story");
        return;
    }
    g_index = g_cfg.first;
    if (child) {
        g_index = std::clamp(std::atoi(next), g_cfg.first, g_cfg.last + 1);
        log_line("goes on in a new process");
    }
    log_line("on: %d missions, %.0f s each, hero %s", g_cfg.last - g_index + 1, static_cast<double>(g_cfg.seconds),
             g_cfg.venom ? "Venom chosen by hand" : "as the game wants");
    if (get_int(SECTION, "Movies", 0) == 0) {
        // The only call by the scripts: call 0x006299E0
        const uint32_t call = 0x00663B7B;
        const auto *code = reinterpret_cast<const uint8_t *>(call);
        int32_t rel = 0;
        std::memcpy(&rel, code + 1, 4);
        if (code[0] == 0xE8 && call + 5 + static_cast<uint32_t>(rel) == 0x006299E0) {
            REDIRECT(call, leave_out_movie);
        }
    }
    set_next_process(g_index);
    go_to(phase::menu);
}

void cancel(const char *why)
{
    if (g_phase != phase::off) {
        log_line("cancelled: %s", why);
        set_next_process(-1);
        go_to(phase::off);
    }
}

void advance(double dt)
{
    g_wait += dt;
    g_run.asked += dt;
    if (g_phase == phase::menu) {
        advance_menu();
        return;
    }

    switch (arena::tour_now()) {
    case arena::tour_state::off: cancel("the session was ended, perhaps by loading a savegame"); return;
    case arena::tour_state::loading: return;
    case arena::tour_state::failed:
        log_line("RESULT NOT STARTED: %s, step %d: the copy of the savegame could not be loaded", mission().name, mission().step);
        note_failure("not loaded");
        ++g_index;
        set_next_process(g_index);
        to_main_menu("loading failed");
        return;
    case arena::tour_state::playing: break;
    }
    if (missions() == 0) {
        return;
    }

    switch (g_phase) {
    case phase::loading: go_to(phase::settling); break;
    case phase::settling:
        advance_scene(dt);
        wait_for_calm(dt, 2, phase::changing, "the city does not come to rest after loading");
        break;
    case phase::changing: advance_change(dt); break;
    case phase::looking: advance_looking(); break;
    case phase::walking: advance_walking(); break;
    case phase::asking: advance_asking(); break;
    case phase::starting: advance_starting(); break;
    case phase::running: advance_running(dt); break;
    case phase::leaving: advance_leaving(dt); break;
    default: break;
    }
}

void picture(IDirect3DDevice9 *dev)
{
    if (g_phase != phase::running || g_run.shot != 1 || photo_save_result() == photo_save::busy) {
        return;
    }
    wchar_t name[96]{};
    std::swprintf(name, std::size(name), L"story_%d_%hs%hs", mission().step, mission().name, g_cfg.venom ? "_venom" : "");
    photo_save_picture(dev, name);
    g_run.shot = 2;
}

}  // namespace story_tour
