// Back to the main menu without a new process
//
// The game has no function for this, but it has both halves. At the start of the program the main menu is nothing but
// the state "load level" (0x0055D3A0) of the game process: the city is loaded and stands still until the menu is
// finished, then the state "running" follows. And start_new_game (0x0057EAB0), which every loading of a savegame goes
// through, brings the running city back to that condition: persons, districts, scripts and variables.
//
// So the first half here is that of load_game (0x0057F410): script unloaded, hero removed, some frames without him.
// Then the menu is built by the function of the game start (0x0051D260), start_new_game runs as it does for "continue"
// in the main menu, the hero of the game start is created again (for "new game") and the process is put back to the
// state "load level". The city itself stays in memory, so nothing is loaded twice.
//
// Until the city is touched every doubt leads to the old way, the new start of the game.

#include "main_menu_return.h"

#include "arena.h"
#include "controller_ini.h"
#include "language.h"
#include "load_screen.h"
#include "side_jobs.h"
#include "stats.h"
#include "storm_race.h"
#include "story_tour.h"
#include "suits.h"
#include "ui_canvas.h"

#include "entity_handle_manager.h"
#include "func_wrapper.h"
#include "input_mgr.h"
#include "resource_manager.h"
#include "resource_partition.h"
#include "rumble_manager.h"
#include "utility.h"
#include "variable.h"

#include <vector>
#include <windows.h>

#include <d3d9.h>
#include <psapi.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>

namespace {

constexpr const char *SECTION = "Menu";

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [MainMenu] ", GetTickCount());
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

template <typename T>
T *address(uint32_t value)
{
    return reinterpret_cast<T *>(value);
}

uint32_t address_of(const void *object)
{
    return reinterpret_cast<uint32_t>(object);
}

// ---------------------------------------------------------------------------------------------
// State of the game

constexpr uint32_t HEROES = 0x238;      // world: number of heroes, then their entities (+0x230) and cameras (+0x234)
constexpr uint32_t HERO_NAME = 0x3E8;   // world: name of the last hero that was created
constexpr uint32_t MATRIX = 0xC;        // entity: pointer to 16 floats
constexpr uint32_t SETTINGS = 0x340;     // game_settings: scores and options, copied as they are into savegames
constexpr uint32_t LAST_SLOT = 0x4B8;   // game_settings
constexpr uint32_t LOADED = 0x4BF;
constexpr uint32_t LOADING = 0x4C2;
constexpr uint32_t LOAD_FRAMES = 0x4C8;  // counted by 0x005802D0, which loads as soon as it is above 2
constexpr uint32_t LEVEL = 0x14;         // game: data of the level that is loaded
constexpr uint32_t LEVEL_COMPLETE = 0x4D;
constexpr uint32_t LEVEL_RUNS = 0x168;
constexpr uint32_t LOCKED = 0xCC;        // mission_manager
constexpr int STATE_LOAD_LEVEL = 5;
constexpr int STATE_RUNNING = 6;

uint8_t &g_level_is_loading = mem<uint8_t>(0x00960CB5);
uint8_t &g_first_menu = mem<uint8_t>(0x00937B78);    // the menu creates its pages
uint8_t &g_without_logos = mem<uint8_t>(0x0096B44B);  // the menu begins with its start page. The game never sets it

uint32_t game() { return var<uint32_t>(0x009682E0); }
uint32_t world() { return var<uint32_t>(0x0095C770); }
uint32_t missions() { return var<uint32_t>(0x00968518); }
uint32_t front_end() { return var<uint32_t>(0x00937B20); }
uint32_t pause_menu() { return var<uint32_t>(0x00937B1C); }
uint32_t save_games() { return game() != 0 ? mem<uint32_t>(game() + 0xC0) : 0; }

uint32_t hero()
{
    return world() != 0 && mem<int>(world() + HEROES) > 0 ? mem<uint32_t>(world() + 0x230) : 0;
}

// The process at the top of the stack, 0 = another one lies above the game itself
uint32_t main_process()
{
    const auto g = game();
    const auto end = g != 0 ? mem<uint32_t>(g + 0x74) : 0;
    return end != 0 && end - mem<uint32_t>(g + 0x70) == 0x18 ? end - 0x18 : 0;
}

int state_at(uint32_t process, int index)
{
    const auto table = mem<uint32_t>(process + 4);
    return table != 0 && index >= 0 && index < mem<int>(process + 0xC) ? mem<int>(table + static_cast<uint32_t>(index) * 4) : -1;
}

bool main_menu_is_open()
{
    return front_end() != 0 && tcall<bool>(0x0060C230, front_end());
}

uint32_t main_menu()
{
    const auto system = front_end();
    if (system == 0) {
        return 0;
    }
    const auto menus = mem<uint32_t>(system + 4);
    const auto index = mem<int>(system + 0xC);
    return menus != 0 && index >= 0 && index < 7 ? mem<uint32_t>(menus + static_cast<uint32_t>(index) * 4) : 0;
}

constexpr uint32_t START_TABLE = 0x00894648;  // the page that waits for a key

// The list with "continue" and "new game", not moving
bool is_free_list(uint32_t menu)
{
    if (menu == 0 || mem<uint32_t>(menu) != 0x008946F8) {
        return false;
    }
    const auto a = mem<uint32_t>(menu + 0xE4);
    const auto b = mem<uint32_t>(menu + 0xE8);
    return a != 0 && b != 0 && !mem<bool>(a + 0x2D) && !mem<bool>(b + 0x2D);
}

uint32_t scene_player() { return ccall<uint32_t>(0x007411C0); }

bool in_cutscene()
{
    const auto scene = scene_player();
    return scene != 0 && (mem<bool>(scene + 0xE1) || mem<bool>(scene + 0xE2));
}

bool pause_menu_is_open()
{
    // Active page, -1 = closed. 0x0060C160 only answers whether page 0, the text box, is active
    return pause_menu() != 0 && mem<int>(pause_menu() + 0xC) >= 0;
}

bool level_is_running()
{
    const auto process = main_process();
    if (process == 0 || state_at(process, 0) != STATE_LOAD_LEVEL || state_at(process, mem<int>(process + 8)) != STATE_RUNNING ||
        !mem<bool>(game() + LEVEL_RUNS) || !mem<bool>(game() + LEVEL_COMPLETE)) {
        return false;
    }
    for (const uint32_t flag : {0x161u, 0x162u, 0x163u, 0x164u, 0x165u, 0x166u, 0x167u, 0x169u, 0x16Au, 0x16Cu, 0x16Du}) {
        if (mem<bool>(game() + flag)) {
            return false;
        }
    }
    return true;
}

resource_partition *mission_partition()
{
    return resource_manager::get_partition_pointer(RESOURCE_PARTITION_MISSION);
}

// ---------------------------------------------------------------------------------------------

enum class phase {
    off,
    closing,     // the pause menu closes, nothing has been touched
    emptying,    // no hero, the packs of the mission go
    opening,     // the menu is built and goes to its list
    restarting,  // the old way: this process ends
};

phase g_phase = phase::off;
int g_frames = 0;       // since the phase began
double g_since = 0;
double g_started = 0;
int g_count = 0;        // times the main menu was reached this way
bool g_installed = false;
bool g_restart = false;  // MainMenuRestart

// The game start as the main menu saw it
struct boot_t {
    bool known = false;
    std::string hero;
    float matrix[16]{};
    int slot = -1;
    uint8_t settings[0x154]{};
};
boot_t g_boot;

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

double waited()
{
    return now_seconds() - g_since;
}

void go_to(phase next)
{
    g_phase = next;
    g_frames = 0;
    g_since = now_seconds();
}

void note_boot()
{
    if (g_boot.known && g_count == 0 && is_free_list(main_menu()) && !mem<bool>(save_games() + LOADING)) {
        std::memcpy(g_boot.settings, address<void>(save_games() + SETTINGS), sizeof(g_boot.settings));  // options may be changed here
    }
    if (g_boot.known || g_count > 0 || !main_menu_is_open() || hero() == 0 || !mem<bool>(game() + LEVEL_COMPLETE) || save_games() == 0) {
        return;
    }
    const char *name = mem<const char *>(world() + HERO_NAME);
    const auto matrix = mem<uint32_t>(hero() + MATRIX);
    if (name == nullptr || *name == '\0' || std::strlen(name) > 60 || matrix == 0) {
        return;
    }
    g_boot.hero = name;
    std::memcpy(g_boot.matrix, reinterpret_cast<const void *>(matrix), sizeof(g_boot.matrix));
    g_boot.slot = mem<int>(save_games() + LAST_SLOT);
    std::memcpy(g_boot.settings, address<void>(save_games() + SETTINGS), sizeof(g_boot.settings));
    g_boot.known = true;
    log_line("game start: hero %s at %.1f %.1f %.1f, slot %d", name, static_cast<double>(g_boot.matrix[12]),
             static_cast<double>(g_boot.matrix[13]), static_cast<double>(g_boot.matrix[14]), g_boot.slot);
}

bool restart(const char *why)
{
    log_line("the game is started again: %s", why);
    if (save_games() != 0) {
        mem<uint8_t>(save_games() + LOADING) = 0;
    }
    if (!arena::restart_process()) {
        go_to(phase::off);
        return false;
    }
    go_to(phase::restarting);
    return true;
}

// As in unload_current_level (0x00557F03)
void stop_sounds()
{
    ccall<void>(0x0065F200);
    if (!var<bool>(0x009682E4)) {
        ccall<void>(0x0079A160);
        if (const auto slots = var<uint32_t>(0x0095C830); slots != 0) {
            for (uint32_t i = 0; i < 128; ++i) {
                mem<uint32_t>(slots + i * 0x54 + 0x50) = 0;
            }
        }
    }
}

// Like the first half of load_game
void leave_city()
{
    if (auto *input = input_mgr::instance; input != nullptr && input->rumble_ptr != nullptr) {
        input->rumble_ptr->stop_vibration();
    }
    storm_race_on_level_unload();
    side_jobs_on_level_unload();

    // The original waits for three frames between its two halves and counts them. Here the counter is held.
    mem<uint8_t>(save_games() + LOADING) = 1;
    mem<int>(save_games() + LOAD_FRAMES) = 0;
    mem<uint8_t>(missions() + LOCKED) = 1;
    tcall<void>(0x005DBE60, missions());  // unload_script_now
    if (const int heroes = mem<int>(world() + HEROES); heroes > 0) {
        tcall<void>(0x00558550, world(), heroes - 1);  // remove_player
    }
    go_to(phase::emptying);
}

uint32_t call_target(uint32_t address)
{
    return mem<uint8_t>(address) == 0xE8 ? address + 5 + mem<uint32_t>(address + 1) : 0;
}

// The hero of the game start, as in load_this_level (0x0055CCA3 to 0x0055D278). "New game" expects him.
void create_hero()
{
    {
        uint32_t name[4]{};  // mString of the game
        tcall<void>(0x00421100, address_of(name), g_boot.hero.c_str());
        tcall<int>(call_target(0x0055CCA3), world(), address_of(name));  // carnage.cpp listens there
        tcall<void>(0x004015C0, address_of(name));
    }
    const auto h = hero();
    if (h == 0) {
        log_line("the hero %s could not be created", g_boot.hero.c_str());
        return;
    }
    std::memcpy(reinterpret_cast<void *>(mem<uint32_t>(h + MATRIX)), g_boot.matrix, sizeof(g_boot.matrix));
    tcall<void>(0x004BFED0, h, 0);
    if (const auto flags = mem<uint32_t>(h + 4); (flags & 0x8004) != 0) {
        tcall<void>(0x004BFF20, h);
    }
    vcall<void>(h, 0x34);
    if (const auto camera = var<uint32_t>(0x00959A70); camera != 0) {
        vcall<void>(camera, 0x2D0, 0);
    }
    const auto camera = tcall<uint32_t>(0x0050D1F0, world(), 0);
    mem<uint32_t>(game() + 0x60) = camera;
    tcall<void>(0x00514FD0, game(), camera, 1);
}

// A mission can fade to black at the moment it is left (Rhino). Its script is gone then and nobody takes the black picture
// away: the menu ran, but no picture was drawn any more.
void take_black_picture_away()
{
    constexpr uint32_t PICTURE_IS_BLACK = 0x165;
    constexpr uint32_t BLACK = 0xF4;  // in the mission manager: how black, change per second, state
    if (mem<bool>(game() + PICTURE_IS_BLACK) || mem<float>(missions() + BLACK) > 0) {
        log_line("black picture of a mission taken away: %d, %.2f, state %d", mem<bool>(game() + PICTURE_IS_BLACK),
                 static_cast<double>(mem<float>(missions() + BLACK)), mem<int>(missions() + BLACK + 8));
    }
    mem<float>(missions() + BLACK) = 0;  // as at the start of a mission, 0x005DA195
    mem<float>(missions() + BLACK + 4) = -1;
    mem<int>(missions() + BLACK + 8) = 0;
    mem<bool>(game() + PICTURE_IS_BLACK) = false;
}

void open_menu()
{
    const auto saves = save_games();
    const auto process = main_process();
    stop_sounds();
    mem<uint8_t>(saves + LOADING) = 0;
    mem<int>(saves + LOAD_FRAMES) = 0;

    // The state of the game start: the level is complete, the menu is open
    mem<int>(process + 8) = 0;
    mem<uint8_t>(game() + LEVEL_RUNS) = 0;
    take_black_picture_away();
    g_level_is_loading = 1;
    g_first_menu = 1;
    g_without_logos = 1;
    tcall<void>(0x0051D260, game() + LEVEL);  // construct_loading_widgets
    g_without_logos = 0;

    // The second half of load_game, without the data of a savegame
    tcall<void>(0x0057EAB0, saves);  // start_new_game
    std::memcpy(address<void>(saves + SETTINGS), g_boot.settings, sizeof(g_boot.settings));
    mem<uint8_t>(saves + LOADED) = 0;
    mem<int>(saves + LAST_SLOT) = g_boot.slot;
    create_hero();
    ccall<void>(0x005AF9F0, 0.0f, 1);  // the scripts go to their first waiting point

    // The modules that keep something about the savegame, in the order of game::unload_current_level
    stats::on_level_unload();
    suits::on_level_unload();
    arena::left_for_menu();
    go_to(phase::opening);
}

// What still keeps the game from being left, for the log
void log_unrest()
{
    const auto process = main_process();
    std::string flags;
    for (uint32_t flag = 0x160; flag <= 0x170; ++flag) {
        flags += mem<bool>(game() + flag) ? '1' : '0';
    }
    log_line("not at rest: process %d, states %d and %d, level complete %d, flags 160-170 %s, pause menu %d, mission %08X, saving %d, loading %d",
             process != 0, process != 0 ? state_at(process, 0) : -1, process != 0 ? state_at(process, mem<int>(process + 8)) : -1,
             mem<bool>(game() + LEVEL_COMPLETE), flags.c_str(), pause_menu_is_open(), static_cast<unsigned>(mem<uint32_t>(missions() + 0x3C)),
             var<int>(0x0098481C), mem<bool>(save_games() + LOADING));
}

bool can_close()
{
    return game() != 0 && world() != 0 && missions() != 0 && save_games() != 0 && mission_partition() != nullptr &&
           !main_menu_is_open() && !mem<bool>(save_games() + LOADING) && g_boot.known;
}

void report(const char *what);

// As in menu_speed.cpp: to the last picture of an animation and then to its end
void finish_animation(uint32_t animation)
{
    if (animation == 0 || !mem<bool>(animation + 0x2D) || mem<int>(animation + 0x28) != 0 || mem<bool>(animation + 0x2C)) {
        return;  // not running or repeated for ever
    }
    mem<float>(animation + 0x18) = mem<float>(animation + 0x20) - 0.001f;
    for (int i = 0; i < 3 && mem<bool>(animation + 0x2D); ++i) {
        tcall<void>(0x00628A40, animation, 0.01f);
    }
}

// The title fades in and the panels of the first pages slide for more than four seconds, all of it behind the cover
void hurry_menu(uint32_t menu)
{
    if (menu == 0) {
        return;
    }
    if (mem<uint32_t>(menu) == START_TABLE) {
        mem<float>(menu + 0x120) = 1;
        finish_animation(mem<uint32_t>(menu + 0xCC));
        finish_animation(mem<uint32_t>(menu + 0xD0));
    } else if (mem<uint32_t>(menu) == 0x008946F8) {
        finish_animation(mem<uint32_t>(menu + 0xE4));
        finish_animation(mem<uint32_t>(menu + 0xE8));
    }
}

void advance()
{
    ++g_frames;
    switch (g_phase) {
    case phase::closing: {
        if (pause_menu_is_open() && g_frames > 1) {
            tcall<void>(0x0060BEE0, pause_menu());  // ends the pause too
        }
        // A mission that is just being loaded and a savegame that is just being written come to their end first
        const bool calm = level_is_running() && !pause_menu_is_open() && mem<uint32_t>(missions() + 0x3C) == 0 && var<int>(0x0098481C) == 0 &&
                          !mem<bool>(save_games() + LOADING);
        if (calm && g_frames > 2) {
            leave_city();
        } else if (waited() > 8) {
            log_unrest();
            restart("the running game does not come to rest");
        }
        break;
    }
    case phase::emptying: {
        mem<int>(save_games() + LOAD_FRAMES) = 0;
        mem<uint8_t>(missions() + LOCKED) = 1;
        const bool empty = mission_partition()->get_pack_slots().empty();
        if (g_frames > 3 && empty && hero() == 0 && main_process() != 0) {
            open_menu();
        } else if (waited() > 6) {
            log_line("packs of missions: %s, hero: %s", empty ? "gone" : "left", hero() == 0 ? "gone" : "left");
            restart("the city cannot be emptied");
        }
        break;
    }
    case phase::opening:
        if (g_frames > 2) {
            hurry_menu(main_menu());
        }
        if (is_free_list(main_menu())) {
            ++g_count;
            take_black_picture_away();
            log_line("main menu %d reached after %.1f s", g_count, now_seconds() - g_started);
            report("in the menu");
            go_to(phase::off);
        } else if (const auto menu = main_menu(); menu != 0 && mem<uint32_t>(menu) == START_TABLE && mem<int>(front_end() + 0x30) == 4 &&
                                                 mem<int16_t>(menu + 0x12A) == 7) {
            // Not expected, from its state 3 the start page goes on by itself. If it waits for a key: what the key does (0x00637090)
            tcall<void>(0x00635BC0, front_end());
        } else if (waited() > 20) {
            // Another page, perhaps a question about the savegames
            if (!main_menu_is_open()) {
                restart("the main menu does not appear");
            } else {
                ++g_count;
                log_line("the list of the main menu is not reached, menu %d, state %d", mem<int>(front_end() + 0xC), mem<int>(front_end() + 0x30));
                go_to(phase::off);
            }
        }
        break;
    default: break;
    }
}

// ---------------------------------------------------------------------------------------------
// Test: loading, playing, main menu, loading ... by itself

struct test_t {
    int cycles = 0;
    float after = 10;
    int mode = 0;  // 0 = "continue", 1 = "new game", 2 = in turns
    int chosen = 0;
    double calm = 0;
    double in_list = 0;
    double silence = 0;
    bool finished = false;
};
test_t g_test;

void report(const char *what)
{
    if (g_test.cycles <= 0) {
        return;
    }
    PROCESS_MEMORY_COUNTERS counters{};
    counters.cb = sizeof(counters);
    GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters));
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    GlobalMemoryStatusEx(&status);
    DWORD handles = 0;
    GetProcessHandleCount(GetCurrentProcess(), &handles);
    int entities = 0;
    if (const auto *table = var<const uint32_t *>(0x0095A0D0); table != nullptr) {
        for (int i = 0; i < MAX_ENTITIES; ++i) {
            entities += table[i * 2] != 0;
        }
    }
    HANDLE heaps[64]{};
    const DWORD count = std::min<DWORD>(GetProcessHeaps(static_cast<DWORD>(std::size(heaps)), heaps), static_cast<DWORD>(std::size(heaps)));
    int damaged = 0;
    for (DWORD i = 0; i < count; ++i) {
        damaged += HeapValidate(heaps[i], 0, nullptr) == 0;
    }
    log_line("test %s, round %d: %lu KB used, %d MB address space free, %lu handles, %d entities, %d damaged heaps", what, g_count,
             static_cast<unsigned long>(counters.PagefileUsage / 1024), static_cast<int>(status.ullAvailVirtual >> 20), handles, entities, damaged);
}

void skip_scene()
{
    const auto player = scene_player();
    const auto scene = player != 0 ? mem<uint32_t>(player) : 0;
    if (scene != 0 && in_cutscene() && mem<bool>(scene + 0x24)) {
        mem<float>(player + 0x154) = 3.0f;
    }
}

void advance_test(double dt)
{
    if (g_test.cycles <= 0 || g_test.finished || g_phase != phase::off || arena::is_session() || story_tour::is_running()) {
        return;
    }
    g_test.silence += dt;
    if (g_test.silence > 180) {
        log_line("test: nothing goes on, menu %d, hero %d", main_menu_is_open(), hero() != 0);
        g_test.silence = 0;
    }

    if (main_menu_is_open()) {
        const auto menu = main_menu();
        g_test.calm = 0;
        if (menu == 0 || !mem<bool>(game() + LEVEL_COMPLETE)) {
            return;
        }
        if (mem<uint32_t>(menu) == START_TABLE) {  // start page
            vcall<void>(menu, 0x38, 0);
            return;
        }
        g_test.in_list = is_free_list(menu) && var<int>(0x0098481C) == 0 ? g_test.in_list + dt : 0;
        if (g_test.in_list < 3) {
            return;
        }
        g_test.in_list = 0;
        g_test.silence = 0;
        const int slot = tcall<int>(0x00573640, save_games());
        const bool fresh = slot < 0 || g_test.mode == 1 || (g_test.mode == 2 && g_test.chosen % 2 == 1);
        ++g_test.chosen;
        log_line("test: %s, savegame %d", fresh ? "new game" : "continue", slot);
        mem<int16_t>(menu + 0x104) = fresh ? 1 : 0;
        tcall<void>(0x006236C0, menu, 0);  // without the question about the difficulty
        return;
    }

    if (in_cutscene()) {
        skip_scene();
    }
    if (!level_is_running() || hero() == 0 || in_cutscene() || pause_menu_is_open()) {
        return;
    }
    g_test.calm += dt;
    if (g_test.calm < static_cast<double>(g_test.after)) {
        return;
    }
    g_test.calm = 0;
    g_test.silence = 0;
    report("in the game");
    if (g_count >= g_test.cycles) {
        log_line("test: finished after %d rounds", g_count);
        g_test.finished = true;
        return;
    }
    const bool restart_is_chosen = g_restart;
    g_restart = false;
    main_menu_return::start();
    g_restart = restart_is_chosen;
}

// ---------------------------------------------------------------------------------------------
// Hooks

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_original_step = 0;
uint32_t g_original_picture = 0;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
    note_boot();
    if (g_phase != phase::off) {
        advance();
    } else {
        advance_test(std::clamp(static_cast<double>(dt), 0.0, 0.1));
    }
}

// ---------------------------------------------------------------------------------------------
// Figures with a script that go before their script has begun

// The scripts create figures all the time, the constructor of such a script runs with the next step of the scripts. A
// mission that is unloaded before that step (it sets up its figures again after "Retry mission?") removes them without
// their constructor, but with their cleanup function. That one works with variables nobody has filled: in the mission
// against Beetle on the roofs it wrote through one of them (crash at 0x005AE724). So: no cleanup without a constructor.
bool constructor_waits(uint32_t instance)
{
    const auto object = mem<uint32_t>(instance + 0x2C);
    const auto functions = object != 0 ? mem<uint32_t>(object + 0x20) : 0;
    const auto constructor = functions != 0 ? mem<uint32_t>(functions) : 0;
    if (constructor == 0) {
        return false;
    }
    const int count = mem<int>(instance + 0x24);
    auto thread = mem<uint32_t>(instance + 0x1C);
    for (int i = 0; i < count && thread != 0; ++i, thread = mem<uint32_t>(thread)) {
        if (mem<uint32_t>(thread + 0x10) == constructor && mem<uint32_t>(thread + 0x1AC) == mem<uint32_t>(constructor + 0x10)) {
            return true;  // still at its first command
        }
    }
    return false;
}

using prepare_t = uint32_t(__cdecl *)(int, uint32_t);
prepare_t g_prepare_cleanup = nullptr;

uint32_t __cdecl prepare_cleanup(int function, uint32_t instance)
{
    if (instance != 0 && constructor_waits(instance)) {
        static int s_lines = 0;
        if (s_lines < 20) {
            ++s_lines;
            log_line("a figure goes before its script has begun: no cleanup, script %08X", static_cast<unsigned>(mem<uint32_t>(mem<uint32_t>(instance + 0x2C) + 4)));
        }
        return g_prepare_cleanup(-1, instance);  // nothing is prepared, so the call behind this one does nothing
    }
    return g_prepare_cleanup(function, instance);
}

// The same when a whole mission script is unloaded: create_destructor_instances (0x005AF320) ends all threads and gives every
// instance its cleanup, also those that have not begun. Seen on the way from the city to the main menu (crash in 0x005ADD00).
void __fastcall create_cleanups(uint32_t object, uint32_t)
{
    std::vector<uint32_t> waiting;
    const int index = mem<int>(object + 0x28);
    const auto functions = mem<uint32_t>(object + 0x20);
    const auto cleanup = index >= 0 && index < mem<int>(object + 0x24) && functions != 0 ? mem<uint32_t>(functions + index * 4) : 0;
    if (const auto list = mem<uint32_t>(object + 0x2C); list != 0 && cleanup != 0) {
        const int count = mem<int>(list + 8);
        auto instance = mem<uint32_t>(list);
        for (int i = 0; i < count && instance != 0; ++i, instance = mem<uint32_t>(instance)) {
            if (constructor_waits(instance)) {
                waiting.push_back(instance);
            }
        }
    }
    tcall<void>(0x005AF320, object);
    for (const auto instance : waiting) {
        tcall<void>(0x005AD8D0, instance, cleanup, 0);  // massacre_threads: all of this function, it cannot do without one
    }
    if (!waiting.empty()) {
        log_line("unloading: %d of script %08X had not begun, no cleanup", static_cast<int>(waiting.size()), static_cast<unsigned>(mem<uint32_t>(object)));
    }
}

void draw_cover(ui::canvas &c)
{
    const float u = c.u;
    c.box(0, 0, c.width, c.height, 0, ui::NIGHT);
    c.dots(0, c.height * 0.45f, c.width, c.height * 0.55f, 0, 0x00000000, ui::NIGHT_DOTS, 22 * u, false);
    c.box(-c.height * ui::TILT, 0, c.height * ui::TILT + 26 * u, c.height, ui::TILT, ui::RED);
    const char *text = tr<"MAIN MENU", "MENU PRINCIPAL", "HAUPTMENÜ", "MENÚ PRINCIPAL", "MENU PRINCIPALE">();
    const float room = c.width - 200 * u;
    const float width = c.text_width(ui::FONT_NARROW, text, 80 * u);
    c.title(text, c.width * 0.5f, c.height * 0.52f, width > room ? 80 * u * room / width : 80 * u, 4 * u, 0.5f);
    load_screen::draw_sign(c);
}

// Called between BeginScene and EndScene, the picture is complete
void __cdecl finish_picture()
{
    ccall<void>(g_original_picture);
    auto *dev = ui::device();
    if (g_phase == phase::off || dev == nullptr) {
        return;
    }
    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }
    if (!ui::ready(dev)) {
        IDirect3DDevice9_ColorFill(dev, back, nullptr, D3DCOLOR_XRGB(0, 0, 0));
        release(back);
        return;
    }

    static ui::canvas canvas;
    canvas.begin();
    draw_cover(canvas);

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

struct code_t {
    uint32_t address;
    uint8_t bytes[4];
};

constexpr code_t FUNCTIONS[] = {
    {0x005BB5B0, {0xC6, 0x81, 0xCC, 0x00}},  // mission_manager::lock
    {0x005DBE60, {0x56, 0x8B, 0xF1, 0x8B}},  // unload_script_now
    {0x00558550, {0x53, 0x55, 0x56, 0x57}},  // remove_player
    {0x0055B400, {0x6A, 0xFF, 0x68, 0xAF}},  // add_player
    {0x0057EAB0, {0x55, 0x8B, 0xEC, 0x83}},  // start_new_game
    {0x0051D260, {0x6A, 0xFF, 0x68, 0x64}},  // construct_loading_widgets
    {0x0050B560, {0x6A, 0xFF, 0x68, 0xB5}},  // destroy_loading_widgets
    {0x00648580, {0x6A, 0xFF, 0x68, 0x37}},  // FrontEndMenuSystem
    {0x005AF9F0, {0x8B, 0x44, 0x24, 0x04}},  // script_manager::run
    {0x00421100, {0x56, 0x8B, 0xF1, 0x33}},  // mString
    {0x004015C0, {0x6A, 0xFF, 0x68, 0xD8}},  // ~mString
    {0x004BFED0, {0x8B, 0x51, 0x08, 0x56}},
    {0x004BFF20, {0x57, 0x8B, 0xF9, 0xF6}},
    {0x00514FD0, {0x8A, 0x44, 0x24, 0x08}},
    {0x0050D1F0, {0x8B, 0x44, 0x24, 0x04}},
    {0x0065F200, {0x56, 0x57, 0x33, 0xFF}},
    {0x0079A160, {0x68, 0x40, 0x91, 0x79}},
    {0x0060BEE0, {0x56, 0x8B, 0xF1, 0x8B}},  // pause menu: close
    {0x0060C160, {0x8B, 0x51, 0x0C, 0x33}},
    {0x0060C230, {0x8B, 0x51, 0x30, 0x33}},
    {0x00573640, {0x83, 0xEC, 0x14, 0x53}},
    {0x00628A40, {0x83, 0xEC, 0x44, 0x56}},  // animation of a panel: update
    {0x00635BC0, {0x83, 0xEC, 0x08, 0x55}},  // FrontEndMenuSystem::GoNextState
    {0x006236C0, {0x6A, 0xFF, 0x68, 0x62}},
    {0x007411C0, {0x64, 0xA1, 0x00, 0x00}},
    {0x0055D3A0, {0x53, 0x56, 0x57, 0x8B}},  // advance_state_load_level
    {0x0055D3BC, {0x38, 0x1D, 0xB5, 0x0C}},  // its question whether the level is loading already
    {0x006485FC, {0x38, 0x1D, 0x78, 0x7B}},  // the two switches of the menu
    {0x006488F3, {0x38, 0x1D, 0x4B, 0xB4}},
};

bool code_is_known()
{
    for (const auto &function : FUNCTIONS) {
        // Some functions are replaced by this project, they begin with a jump
        if (mem<uint8_t>(function.address) != 0xE9 && !modern_ini::bytes_match(function.address, function.bytes, sizeof(function.bytes))) {
            log_line("unexpected code at %08X", static_cast<unsigned>(function.address));
            return false;
        }
    }
    return call_target(0x0055CCA3) != 0;
}

}  // namespace

namespace main_menu_return {

bool start()
{
    if (g_phase != phase::off) {
        return true;
    }
    g_started = now_seconds();
    if (g_restart || !g_installed) {
        return restart(g_restart ? "MainMenuRestart=1" : "the way inside the process is not installed");
    }
    if (!can_close()) {
        return restart("the state of the game is not as expected");
    }
    log_line("back to the main menu");
    arena::leave_for_menu();
    go_to(phase::closing);
    return true;
}

bool is_active()
{
    return g_phase != phase::off;
}

}  // namespace main_menu_return

void main_menu_return_patch()
{
    using namespace modern_ini;
    g_restart = get_int(SECTION, "MainMenuRestart", 0) != 0;
    g_test.cycles = std::max(get_int(SECTION, "TestMainMenu", 0), 0);
    g_test.after = std::clamp(get_float(SECTION, "TestMainMenuAfter", 10), 1.0f, 600.0f);
    g_test.mode = std::clamp(get_int(SECTION, "TestMainMenuNew", 0), 0, 2);

    // Needed by every way out of a mission, not only by the one to the main menu
    constexpr uint8_t CLEANUP[] = {0x8B, 0xC2, 0x51, 0x50, 0xE8};
    if (bytes_match(0x004EF2F6, CLEANUP, sizeof(CLEANUP)) && call_target(0x004EF2FA) != 0) {
        g_prepare_cleanup = reinterpret_cast<prepare_t>(call_target(0x004EF2FA));
        REDIRECT(0x004EF2FA, prepare_cleanup);
    } else {
        log_line("unexpected code at 004EF2F6");
    }
    constexpr uint8_t UNLOAD[] = {0x8B, 0x45, 0x28, 0x8B, 0x0C, 0xB0, 0xE8};
    if (bytes_match(0x005AF7E0, UNLOAD, sizeof(UNLOAD)) && call_target(0x005AF7E6) == 0x005AF320) {
        REDIRECT(0x005AF7E6, create_cleanups);
    } else {
        log_line("unexpected code at 005AF7E0");
    }

    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    constexpr uint8_t AFTER_PICTURE[] = {0xA1, 0x94, 0x1F, 0x97, 0x00};
    if (!bytes_match(0x005D70B1, STEP, sizeof(STEP)) || !bytes_match(0x0076E99E, AFTER_PICTURE, sizeof(AFTER_PICTURE)) ||
        call_target(0x0076E999) == 0 || !code_is_known()) {
        log_line("unexpected code, the main menu is reached by a new start of the game");
        return;
    }
    ui::prepare();
    g_original_step = call_target(0x005D70B8);
    g_original_picture = call_target(0x0076E999);
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);
    g_installed = true;
}
