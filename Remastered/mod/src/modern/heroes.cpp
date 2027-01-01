#include "heroes.h"

#include "arena.h"
#include "carnage.h"
#include "controller_ini.h"
#include "hud.h"
#include "language.h"
#include "photo.h"
#include "settings_reload.h"
#include "story_tour.h"
#include "travel.h"
#include "ui_canvas.h"

#include "script_manager.h"
#include "string_hash.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>

namespace {

constexpr const char *SECTION = "Heroes";

// Script variables, all numbers are floats
namespace saved {  // only read
constexpr int STORY = 0x28;  // gv_num_current_story
constexpr int STORY_FINISHED = 0x3C;
}  // namespace saved
namespace shared {  // not saved
constexpr int MISSION_TYPE = 0x1B4;  // 1 = city event
constexpr int ENABLE_STORY = 0x1E4;
constexpr int ENABLE_TOKEN_EVENT = 0x1F4;
constexpr int ENABLE_EVENTS = 0x1FC;
constexpr int ENABLE_TRICK_RACE = 0x308;
constexpr int ENABLE_VENOM_RACE = 0x354;
constexpr int TRICK_RACE_RUNNING = 0x378;
constexpr int ENABLE_STORM_RACE = 0x604;
constexpr int TOUR_ACTIVE = 0x630;
}  // namespace shared

// Numbers of the story after "The Great Escape" (17, second part 33). They are not in order, see STORY_STEPS in arena.cpp
constexpr int AFTER_ESCAPE[] = {27, 10, 28, 18, 19, 20, 23, 22, 41, 42, 24};
// Missions and their scenes in which the player is Venom, from the mission table
constexpr int VENOM_STORIES[] = {3, 4, 7, 15, 16, 17, 18, 23, 30, 31, 32, 33, 36, 1402, 1403, 1502, 1602, 2001, 2007, 2008, 2009, 3200, 3201, 3202, 3301, 3333};

struct {
    bool unlock = true;
    bool log = false;
    int test_stage = -1;  // -1 = real
} g_cfg;

bool g_installed = false;
bool g_unknown_script = false;  // the script of the city is another one: as in the original
bool g_free = false;            // the player chose Venom before the end of the story
bool g_was_venom = false;       // the change has happened
float g_waiting = 0;            // seconds since the choice without Venom
float g_request = 0;            // seconds in which a mission is wanted and nothing loads
bool g_rescued = false;         // turned back into Spider-Man for this request
bool g_help = false;            // the free Venom has touched the marker of a mission

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_cfg.log && !story_tour::is_running()) {
        return;
    }
    static const std::string s_path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(s_path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Heroes] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

template <typename T>
T &field(void *object, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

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

int gv(int offset)
{
    return static_cast<int>(std::lround(*variable(0x00965EEC, offset)));
}

int sv(int offset)
{
    return static_cast<int>(std::lround(*variable(0x00965EF0, offset)));
}

uint8_t *missions()
{
    return var<uint8_t *>(0x00968518);
}

uint8_t *hero()
{
    auto *world = var<uint8_t *>(0x0095C770);
    return world == nullptr || field<int>(world, 0x238) <= 0 ? nullptr : field<uint8_t *>(world, 0x230);
}

// Also true for Carnage, who is Venom for the game
bool is_venom()
{
    auto *world = var<uint8_t *>(0x0095C770);
    const char *name = world == nullptr ? nullptr : field<const char *>(world, 0x3E8);
    return name != nullptr && _strnicmp(name, "venom", 5) == 0;
}

// The test of the story has the arena's session, but the rules of the ordinary game
bool in_arena()
{
    return arena::is_session() && !story_tour::is_running();
}

bool story_is_over()
{
    return variables_ready() && gv(saved::STORY_FINISHED) != 0;
}

template <size_t N>
bool contains(const int (&list)[N], int value)
{
    return std::find(std::begin(list), std::end(list), value) != std::end(list);
}

// 0 = only Spider-Man, 1 = Venom as well, 2 = story finished. TestStage does not count in the arena.
int stage()
{
    if (!variables_ready()) {
        return 0;
    }
    if (story_tour::is_running()) {
        return g_cfg.unlock && g_installed && !g_unknown_script ? 1 : 0;  // Venom at every step
    }
    if (g_cfg.unlock && g_cfg.test_stage >= 0 && !in_arena()) {
        return g_cfg.test_stage;
    }
    if (story_is_over()) {
        return 2;
    }
    return g_cfg.unlock && g_installed && !g_unknown_script && contains(AFTER_ESCAPE, gv(saved::STORY)) ? 1 : 0;
}

// Nothing is loading, no change of the figure
bool is_calm()
{
    auto *m = missions();
    return m != nullptr && field<void *>(m, 0x3C) == nullptr && field<uint8_t>(m, 0x80) == 0 && field<int>(m, 0xF0) == -1;
}

bool is_race_or_tour()
{
    return sv(shared::ENABLE_TOKEN_EVENT) != 0 || sv(shared::ENABLE_TRICK_RACE) != 0 || sv(shared::ENABLE_VENOM_RACE) != 0 ||
           sv(shared::TRICK_RACE_RUNNING) != 0 || sv(shared::ENABLE_STORM_RACE) != 0 || sv(shared::TOUR_ACTIVE) != 0;
}

// ---------------------------------------------------------------------------------------------
// Scripts

struct code_t {
    uint16_t *words = nullptr;
    int count = 0;
};

// See gang_boss.cpp
code_t find_function(uint8_t *object, const char *name)
{
    auto **functions = object == nullptr ? nullptr : field<uint8_t **>(object, 0x20);
    const int count = functions == nullptr ? 0 : field<int>(object, 0x24);
    const string_hash wanted{name};
    for (int i = 0; i < count && i < 512; ++i) {
        if (functions[i] != nullptr && field<uint32_t>(functions[i], 0x4) == static_cast<uint32_t>(wanted.source_hash_code)) {
            return {field<uint16_t *>(functions[i], 0x10), field<int>(functions[i], 0x14)};
        }
    }
    return {};
}

constexpr uint16_t NOT_NUMBER = 0x1200;
constexpr uint16_t DROP_NUMBER = 0x1C00;
constexpr uint16_t BRANCH_IF_NOT = 0x0205;
constexpr uint16_t JUMP = 0x0305;
constexpr uint16_t CALL_FUNCTION = 0x0509;
constexpr uint16_t PUSH_VARIABLE = 0x1D11;
constexpr uint16_t RETURN = 0x1E04;

// prepare_open_city_vars() cleans up after missions, races and changes of the figure. It begins with
//     if (!gv_story_finished) { update_open_city_times(); if (!is_hero_spidey()) switch_to_spiderman(); }
// keep: "is_hero_spidey(); jump behind it" instead. Both forms have the same length. false = another script
bool keep_figure(uint8_t *object, bool keep)
{
    const auto code = find_function(object, "prepare_open_city_vars()");
    if (code.words == nullptr || code.count < 100) {
        return false;
    }
    auto *w = code.words;
    const bool original = w[12] == NOT_NUMBER && w[13] == BRANCH_IF_NOT;
    const bool ours = w[12] == DROP_NUMBER && w[13] == JUMP;
    if (w[0] != PUSH_VARIABLE || w[3] != NOT_NUMBER || w[4] != BRANCH_IF_NOT || w[5] != 0x18 || w[14] != 6 || w[15] != CALL_FUNCTION ||
        (!original && !ours)) {
        return false;
    }
    if (keep != ours) {
        w[12] = keep ? DROP_NUMBER : NOT_NUMBER;
        w[13] = keep ? JUMP : BRANCH_IF_NOT;
        log_line("script: %s", keep ? "the chosen figure stays" : "original");
    }
    return true;
}

// Venom's pursuit after an exploded car. toggle_hero() arms it, and nothing disarms it again: later, in a mission of
// Spider-Man, it would switch off the story. So it does nothing before the end of the story, as in the original.
bool hold_pursuit(uint8_t *object, bool hold)
{
    static uint16_t s_original[2]{};
    const auto code = find_function(object, "run_hot_pursuit()");
    if (code.words == nullptr || code.count != 69) {
        return false;
    }
    auto *w = code.words;
    const bool ours = w[0] == RETURN && w[1] == 0;
    if ((!ours && w[0] != PUSH_VARIABLE) || w[3] != NOT_NUMBER || (ours && s_original[0] == 0)) {
        return false;
    }
    if (hold && !ours) {
        std::copy_n(w, 2, s_original);
        w[0] = RETURN;
        w[1] = 0;
    } else if (!hold && ours) {
        std::copy_n(s_original, 2, w);
    }
    return true;
}

// Crimes, accidents and other events of the city. One may run while the marker of a mission is touched, the script of the
// marker ends it a second later.
bool is_city_event(uint8_t *script)
{
    const char *name = script == nullptr ? nullptr : field<const char *>(script, 0x8);
    if (name == nullptr) {
        return false;
    }
    for (const char *start : {"pn", "sh", "ca0", "boss_encounter", "vmg_"}) {
        if (_strnicmp(name, start, std::strlen(start)) == 0) {
            return true;
        }
    }
    return false;
}

bool is_race_of_venom(uint8_t *script)
{
    const char *name = script == nullptr ? nullptr : field<const char *>(script, 0x8);
    return name != nullptr && _stricmp(name, "venom_trick_race") == 0;
}

uint8_t *city_script()
{
    auto *instance = var<uint8_t *>(0x0096BB50);
    return instance == nullptr ? nullptr : field<uint8_t *>(instance, 0x2C);
}

void update_scripts()
{
    auto *city = city_script();
    if (city == nullptr) {
        return;
    }
    const bool hold = g_cfg.unlock && !g_unknown_script && !in_arena() && !story_is_over();
    if (!keep_figure(city, g_free) || !hold_pursuit(city, hold)) {
        if (!g_unknown_script) {
            log_line("unexpected script of the city, Venom stays locked until the end of the story");
        }
        g_unknown_script = true;
        g_free = false;
        return;
    }
    // The race of Venom has a copy of its own. It brings back no other figure if a story mission is about to begin.
    if (is_race_of_venom(field<uint8_t *>(missions(), 0x40))) {
        keep_figure(reinterpret_cast<uint8_t *>(script_manager::find_object(string_hash{"_venom_trick_race"})), g_free);
    }
}

// Function of the city script without parameters, as the pause menu starts toggle_hero()
bool start_function(const char *name)
{
    const auto script = var<uint32_t>(0x0096BB50);
    if (script == 0) {
        return false;
    }
    using find_t = int(__cdecl *)(uint32_t, uint32_t, int);
    using prepare_t = void *(__cdecl *)(int, uint32_t);
    using start_t = bool(__cdecl *)(int);
    const int function = reinterpret_cast<find_t>(0x0064E4F0)(to_hash(name), var<uint32_t>(script + 0x2C), 0);
    return function >= 0 && reinterpret_cast<prepare_t>(0x0064E520)(function, script) != nullptr &&
           reinterpret_cast<start_t>(0x0064E740)(0);
}

void end_free(const char *why)
{
    if (g_free) {
        log_line("free Venom ends: %s", why);
    }
    g_free = false;
    g_was_venom = false;
    g_waiting = 0;
}

// Spider-Man's missions do not begin for Venom, and their markers do not change the figure: the picture would stay black
// forever. The marker of a mission of Venom does change it.
void help_request(float dt)
{
    const bool story = sv(shared::ENABLE_STORY) != 0;
    const bool other = sv(shared::ENABLE_TOKEN_EVENT) != 0 || sv(shared::ENABLE_TRICK_RACE) != 0 || sv(shared::ENABLE_STORM_RACE) != 0;
    auto *script = field<uint8_t *>(missions(), 0x40);
    if (script != nullptr && !is_race_of_venom(script) && !is_city_event(script)) {
        g_help = false;  // it runs
    }
    if ((!story && !other) || (!g_free && !g_help)) {
        g_request = 0;
        g_rescued = false;
        g_help = false;
        return;
    }
    if (hero() == nullptr || !is_calm() || script != nullptr) {
        g_request = 0;
        return;
    }
    g_request += dt;
    const bool wants_venom = story && contains(VENOM_STORIES, gv(saved::STORY));
    if (g_request < 2.5f || wants_venom == is_venom() || (wants_venom && !g_rescued)) {
        return;  // the marker sets the number of the mission after about a second in the dark
    }
    g_request = 0;
    g_rescued = true;
    g_help = true;
    const bool done = start_function(wants_venom ? "switch_to_venom()" : "switch_to_spiderman()");
    log_line("story %d needs %s: %s", gv(saved::STORY), wants_venom ? "Venom" : "Spider-Man", done ? "changed" : "failed");
}

// ---------------------------------------------------------------------------------------------
// Notice

struct {
    std::string title;
    float left = 0;
    float age = 0;
} g_notice;

int g_seen = -1;       // highest stage of this savegame, -1 = just loaded
int g_announce = 0;    // stage that waits for its notice, 0 = none

// Own small file: a savegame that is past the mission already is told about it once
std::string told_path()
{
    return modern_ini::exe_dir() + "usm_heroes.txt";
}

bool was_told()
{
    return GetFileAttributesA(told_path().c_str()) != INVALID_FILE_ATTRIBUTES;
}

void remember_told()
{
    if (g_cfg.test_stage < 0) {
        if (FILE *file = std::fopen(told_path().c_str(), "w")) {
            std::fputs("Venom before the end of the story has been announced.\n", file);
            std::fclose(file);
        }
    }
}

bool is_loading_savegame()
{
    auto *game = var<uint8_t *>(0x009682E0);
    auto *saves = game == nullptr ? nullptr : field<uint8_t *>(game, 0xC0);
    return saves != nullptr && field<bool>(saves, 0x4C2);
}

void update_notice(float dt)
{
    g_notice.left -= dt;
    g_notice.age += dt;

    const int now = stage();
    if (g_seen < 0) {
        static bool s_tested = false;
        if (g_cfg.test_stage > 0 && !s_tested) {
            s_tested = true;
            g_announce = now;
        } else if (now == 1 && !was_told()) {
            g_announce = 1;
        }
        log_line("stage %d, story %d, finished %d", now, gv(saved::STORY), gv(saved::STORY_FINISHED));
    } else if (now > g_seen) {
        g_announce = now;
        log_line("stage %d -> %d, story %d", g_seen, now, gv(saved::STORY));
    }
    g_seen = std::max(g_seen, now);

    if (g_announce == 0 || !is_calm() || field<void *>(missions(), 0x40) != nullptr || sv(shared::ENABLE_EVENTS) != 1 ||
        sv(shared::ENABLE_STORY) != 0 || is_race_or_tour() || photo_is_active() || travel_covered()) {
        return;
    }
    const bool carnage = g_announce == 2 && carnage::is_available();
    if (stage() >= g_announce && (g_announce == 1 || carnage)) {
        // Without the switch, both become free at the end
        g_notice.title = carnage ? names::CARNAGE.get() : names::VENOM.get();
        if (carnage && !g_cfg.unlock) {
            g_notice.title = std::string{names::VENOM.get()} + " + " + g_notice.title;
        }
        g_notice.left = 9;
        g_notice.age = 0;
        log_line("notice: %s", g_notice.title.c_str());
    }
    if (g_announce == 1) {
        remember_told();
    }
    g_announce = 0;
}

void draw(ui::canvas &p, float y)
{
    if (g_notice.left <= 0) {
        return;
    }
    // As the notices of gang_boss.cpp
    const float u = p.u;
    const float alpha = p.alpha;
    const ui::text_style lean{0, ui::INK, ui::TILT, 1.5f * u};
    const char *tag = tr<"NOW PLAYABLE", "MAINTENANT JOUABLE", "JETZT SPIELBAR", "AHORA JUGABLE", "ORA GIOCABILE">();
    const char *text = tr<"Pause > Change Hero", "Pause > Changer de héros", "Pause > Held wechseln", "Pausa > Cambiar de héroe", "Pausa > Cambia eroe">();
    const float in = std::clamp(g_notice.age * 5, 0.0f, 1.0f);
    p.alpha = alpha * std::min(in, std::clamp(g_notice.left * 3, 0.0f, 1.0f));
    const float tag_width = p.text_width(ui::FONT_TEXT, tag, 22 * u, 1.5f * u) + 28 * u;
    const float w = std::max({p.text_width(ui::FONT_TEXT, g_notice.title.c_str(), 40 * u, 1.5f * u), p.text_width(ui::FONT_TEXT, text, 24 * u),
                              tag_width, 260 * u}) + 72 * u;
    const float h = 104 * u;
    const float x = p.width * 0.5f - w * 0.5f + (1 - in) * (1 - in) * 80 * u;
    y += 22 * u;
    p.panel(x, y, w, h, ui::TILT, ui::with_alpha(ui::NIGHT, 0.85f));
    p.keyline(x, y, w, h, ui::TILT);
    p.text(ui::FONT_TEXT, g_notice.title.c_str(), x + w * 0.5f, y + 54 * u, 40 * u, ui::PAPER, 0.5f, lean);
    p.text(ui::FONT_TEXT, text, x + w * 0.5f, y + 87 * u, 24 * u, ui::YELLOW, 0.5f);
    const float tx = x + 24 * u;
    const float ty = y - 22 * u;
    p.box(tx - 9 * u, ty + 5 * u, tag_width + 5 * u, 34 * u, ui::TILT, ui::CYAN);
    p.box(tx, ty, tag_width, 29 * u, ui::TILT, ui::RED);
    p.frame(tx, ty, tag_width, 29 * u, ui::TILT, 5 * u, ui::INK);
    p.text(ui::FONT_TEXT, tag, tx + 14 * u, ty + 22 * u, 22 * u, ui::PAPER, 0, lean);
    p.alpha = alpha;
}

// ---------------------------------------------------------------------------------------------
// Each frame of the running game

using tick_t = void(__fastcall *)(void *, void *);
tick_t g_tick = nullptr;  // the game or another module

void advance()
{
    static DWORD s_last = GetTickCount();
    const DWORD now = GetTickCount();
    const float dt = std::min(static_cast<float>(now - s_last) * 0.001f, 0.1f);
    s_last = now;

    if (!variables_ready() || city_script() == nullptr) {
        g_seen = -1;
        g_free = false;
        return;
    }
    if (in_arena() || is_loading_savegame()) {
        g_seen = -1;
        g_announce = 0;
        g_notice.left = 0;
        end_free("savegame or arena");
        g_help = false;
        update_scripts();
        return;
    }

    if (g_free) {
        if (hero() != nullptr && is_venom()) {
            g_was_venom = true;
        } else if (hero() != nullptr) {
            g_waiting += dt;
        }
        if (story_is_over()) {
            end_free("story finished");
        } else if (sv(shared::ENABLE_STORY) != 0) {
            end_free("a mission of the story begins");
            // Missions show Venom without the symbol. With all costumes unlocked he may have it already
            if (const char *name = field<const char *>(var<uint8_t *>(0x0095C770), 0x3E8);
                name != nullptr && _stricmp(name, "venom_spider") == 0 && !carnage::is_active()) {
                log_line("symbol taken off: %d", start_function("switch_to_venom()"));
            }
            g_help = true;
        } else if (!g_cfg.unlock) {
            end_free("switched off");
        } else if (hero() != nullptr && !is_venom() && (g_was_venom || g_waiting > 15)) {
            end_free("other figure");
        }
    }
    update_scripts();
    if (hero() == nullptr) {
        return;
    }
    if (g_cfg.unlock && !g_unknown_script && !story_is_over()) {
        help_request(dt);
    }
    if (!story_tour::is_running()) {
        update_notice(dt);
    }
}

void __fastcall tick(void *missions, void *)
{
    advance();
    g_tick(missions, nullptr);
}

// ---------------------------------------------------------------------------------------------
// Pause menu

bool __fastcall hides_entry(void *, void *)
{
    return heroes::is_entry_hidden();
}

using prepare_script_t = int(__cdecl *)(uint32_t, void *);
prepare_script_t g_prepare_script = nullptr;  // the game or carnage.cpp

// The menu prepares toggle_hero(), which starts right afterwards. 0 = it does not, carnage.cpp makes the change.
int __cdecl prepare_script(uint32_t name, void *script)
{
    const int result = g_prepare_script(name, script);
    if (result != 0 && variables_ready() && !story_is_over() && !in_arena()) {
        end_free("chosen in the menu");
        g_free = !is_venom() && heroes::venom_is_free() && !g_unknown_script;
        log_line("menu: to %s", is_venom() ? "Spider-Man" : g_free ? "Venom, stays" : "Venom");
        update_scripts();
    }
    return result;
}

uint32_t call_target(uint32_t address)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    int32_t distance = 0;
    std::memcpy(&distance, code + 1, sizeof(distance));
    return code[0] == 0xE8 ? address + 5 + static_cast<uint32_t>(distance) : 0;
}

void read_settings()
{
    using namespace modern_ini;
    g_cfg.unlock = get_int(SECTION, "Unlock", 1) != 0;
    g_cfg.log = get_int(SECTION, "Log", 0) != 0;
    const auto test = get_string(SECTION, "TestStage", "");
    g_cfg.test_stage = test.size() == 1 && test[0] >= '0' && test[0] <= '2' ? test[0] - '0' : -1;
}

}  // namespace

namespace heroes {

bool venom_is_free()
{
    return stage() >= 1;
}

bool carnage_is_free()
{
    return stage() >= 2;
}

bool may_change()
{
    if (!variables_ready() || story_is_over() || !g_installed) {
        return true;
    }
    auto *m = missions();
    if (hero() == nullptr || !is_calm() || sv(shared::ENABLE_STORY) != 0 || is_race_or_tour()) {
        return false;
    }
    // City events end when the figure changes, missions must not
    return field<void *>(m, 0x40) != nullptr ? sv(shared::MISSION_TYPE) == 1 : sv(shared::ENABLE_EVENTS) == 1;
}

bool is_entry_hidden()
{
    // In the arena the fight decides who plays
    return in_arena() || !venom_is_free() || !may_change();
}

bool change_by_hand()
{
    const auto script = var<uint32_t>(0x0096BB50);
    if (!g_installed || script == 0 || is_entry_hidden() ||
        prepare_script(to_hash("toggle_hero()"), reinterpret_cast<void *>(script)) == 0) {
        return false;
    }
    reinterpret_cast<bool(__cdecl *)(int)>(0x0064E740)(0);
    return true;
}

bool start_city_function(const char *name)
{
    return start_function(name);
}

}  // namespace heroes

namespace reload {

void heroes()
{
    if (g_installed) {
        read_settings();
    }
}

}  // namespace reload

void heroes_patch()
{
    read_settings();

    constexpr uint32_t TICK = 0x005E1A65;
    constexpr uint32_t PREPARE_SCRIPT = 0x00630576;
    // "Is the story still running?" where the entry of the pause menu is skipped (up, down), drawn, shown and used
    constexpr uint32_t ENTRY_CALLS[] = {0x0061BD6B, 0x0061BE87, 0x0061C41C, 0x006302FC, 0x00630EAB};

    const auto tick_target = call_target(TICK);
    const auto prepare_target = call_target(PREPARE_SCRIPT);
    bool known = tick_target != 0 && prepare_target != 0 && call_target(0x005028C8) == 0x0064E4F0 && call_target(0x005028D6) == 0x0064E520 &&
                 call_target(0x0063057C) == 0x0064E740;
    for (const auto address : ENTRY_CALLS) {
        known = known && call_target(address) == 0x005BAF50;
    }
    if (!known) {
        log_line("unexpected code, nothing changed");
        return;
    }

    g_tick = reinterpret_cast<tick_t>(tick_target);
    REDIRECT(TICK, tick);
    g_prepare_script = reinterpret_cast<prepare_script_t>(prepare_target);
    REDIRECT(PREPARE_SCRIPT, prepare_script);
    for (const auto address : ENTRY_CALLS) {
        REDIRECT(address, hides_entry);
    }
    hud_add_layer(draw);
    g_installed = true;
    log_line("ready: Unlock %d, TestStage %d", g_cfg.unlock, g_cfg.test_stage);
}
