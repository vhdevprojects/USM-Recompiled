#include "carnage.h"

#include "carnage_anim.h"
#include "carnage_pack.h"
#include "carnage_sounds.h"
#include "controller_ini.h"
#include "heroes.h"
#include "suits.h"

// The new HUD, once it is part of the sources
#if __has_include("hud.h")
#include "hud.h"
#include "language.h"
#define CARNAGE_HUD_AVAILABLE
#endif

#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>

extern void set_nop(ptrdiff_t address, size_t num_bytes);

namespace {

constexpr uint32_t VENOM_HASH = 0x08909065;
constexpr const char *VENOM = "venom";
constexpr const char *SPIDER_MAN = "ultimate_spiderman";

constexpr size_t HERO_NAME_SIZE = 32;

struct config_t {
    bool force;
    bool log;
    int key;
    carnage_pack::options pack;
    int test_key;              // 0 = no test help
    std::string test_mission;  // of the global mission table
};

config_t g_cfg{};
carnage::pack_hook g_pack_hook = nullptr;

bool g_installed = false;
bool g_failed = false;            // the data files do not fit, do not offer Carnage again
bool g_requested = false;         // the running hero change is ours and leads to Carnage
bool g_loading = false;           // inside of add_player for Carnage
bool g_converted = false;         // set while loading
bool g_own_switch = false;        // the running hero change is ours: place and health bar have to follow
bool g_catch_toggle = false;      // the menu is about to start the script function toggle_hero()
const uint8_t *g_hero = nullptr;  // the entity that is Carnage, with its handle
uint32_t g_hero_handle = 0;
bool g_script_carnage = false;    // the script function toggle_hero() is under way and has to bring Carnage
bool g_swallow_toggle = false;    // the same moment, but the change is done by update_choice()
enum class change { none, carnage, venom } g_waiting = change::none;  // chosen in the menu, starts in the running game
DWORD g_chosen = 0;               // GetTickCount() of the choice
constexpr DWORD CHOICE_LIFE = 15000;
float g_place[16]{};                 // where the old figure stood
bool g_place_known = false;
char g_previous[HERO_NAME_SIZE] = "ultimate_spiderman";
char g_venom[HERO_NAME_SIZE] = "venom";  // the Venom before Carnage, a costume of the game has its own name (venom_spider)

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    if (!g_cfg.log && !g_failed) {
        return;
    }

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

template <typename T>
T &field(void *object, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

uint8_t *world()
{
    return var<uint8_t *>(0x0095C770);
}

uint8_t *missions()
{
    return var<uint8_t *>(0x00968518);
}

int player_count()
{
    return world() == nullptr ? 0 : field<int>(world(), 0x238);
}

uint8_t *hero()
{
    return player_count() > 0 ? field<uint8_t *>(world(), 0x230) : nullptr;
}

// wds+0x3E0 is the mString with the name add_player was called with.
const char *hero_name()
{
    const char *name = world() == nullptr ? nullptr : field<const char *>(world(), 0x3E8);
    return name == nullptr ? "" : name;
}

bool is_venom_name(const char *name)
{
    return _strnicmp(name, VENOM, 5) == 0;
}

bool is_real_venom()
{
    return hero() != nullptr && _stricmp(hero_name(), VENOM) == 0 && !carnage::is_active();
}

// Script variable g_mission_type of the running script: 1 = event in the city, which also goes on when the original
// menu changes the hero, 3 = race, 4 = mission
bool is_mission_running()
{
    if (field<void *>(missions(), 0x40) == nullptr) {
        return false;
    }
    using mission_type_t = int(__fastcall *)(void *, void *);
    return reinterpret_cast<mission_type_t>(0x005BAFF0)(missions(), nullptr) > 1;
}

// The steps of a hero change in mission_manager: -1 = none, 0..3 = remove, wait, wait, add
int &switch_step()
{
    return field<int>(missions(), 0xF0);
}

// ---------------------------------------------------------------------------------------------
// Loading

std::string pack_folder()
{
    return modern_ini::exe_dir() + "data\\packs\\pc\\";
}

// The jump to resource_pack_streamer::finish_data_read (0x0053E1A0): the file is in memory, nothing is unpacked yet.
void __fastcall finish_data_read(uint8_t *streamer, void *)
{
    if (g_loading && field<uint32_t>(streamer, 0x8) == VENOM_HASH) {
        auto *slot = field<uint8_t *>(streamer, 0x10);
        auto *pack = slot == nullptr ? nullptr : field<uint8_t *>(slot, 0x18);
        const auto size = field<uint32_t>(streamer, 0x80);
        g_cfg.pack.own_sounds = carnage_sounds_installed();
        const char *error = pack == nullptr ? "no memory" : carnage_pack::convert(pack, size, pack_folder(), g_cfg.pack);
        if (error == nullptr) {
            g_converted = true;
            log_line("own animations: %s, drain heal in script: %s", carnage_pack::has_own_animations() ? "yes" : "no",
                     carnage_pack::has_drain_heal() ? "yes" : "no");
            if (g_pack_hook != nullptr) {
                g_pack_hook(pack, size);
            }
        } else {
            g_failed = true;
            log_line("cannot build Carnage: %s", error);
        }
    }

    using original_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<original_t>(0x0053E1A0)(streamer, nullptr);
}

// fe_health_widget::set_hero, as the scripts call it: 0 = Spider-Man, 4 = Venom. Does nothing without that panel.
void update_health_bar(const char *name)
{
    const int panel = is_venom_name(name) ? 4 : (_stricmp(name, SPIDER_MAN) == 0 ? 0 : -1);
    auto *frontend = var<uint8_t *>(0x00937B18);
    if (panel < 0 || frontend == nullptr || hero() == nullptr) {
        return;
    }

    if (auto *widget = field<uint8_t *>(frontend, 0xC); widget != nullptr) {
        using set_hero_t = void(__fastcall *)(void *, void *, int, uint32_t);
        reinterpret_cast<set_hero_t>(0x00641BC0)(widget, nullptr, panel, field<uint32_t>(hero(), 0x1C));
    }
}

// The world matrix of an entity: rows x, y, z, position
float *matrix_of(uint8_t *entity)
{
    if ((field<uint32_t>(entity, 0x8) & 0x10000000) != 0) {
        using update_t = void(__fastcall *)(void *, void *, int);
        reinterpret_cast<update_t>(0x004DB590)(entity, nullptr, 1);
    }
    return field<float *>(entity, 0x14);
}

// add_player puts a new figure to the marker HERO_START, one metre above it. The marker is moved for that moment.
class start_place {
public:
    start_place()
    {
        if (!g_place_known) {
            return;
        }

        constexpr uint32_t HERO_START = 0x15310C1B;
        using find_marker_t = uint8_t *(__cdecl *)(const uint32_t *);
        if (auto *marker = reinterpret_cast<find_marker_t>(0x004DCE50)(&HERO_START); marker != nullptr) {
            this->matrix = matrix_of(marker);
        }
        if (this->matrix != nullptr) {
            std::memcpy(this->original, this->matrix, sizeof(this->original));
            std::memcpy(this->matrix, g_place, sizeof(g_place));
            this->matrix[13] -= 1.0f;
        }
    }

    ~start_place()
    {
        if (this->matrix != nullptr) {
            std::memcpy(this->matrix, this->original, sizeof(this->original));
        }
        g_place_known = false;
    }

    start_place(const start_place &) = delete;
    start_place &operator=(const start_place &) = delete;

private:
    float *matrix = nullptr;
    float original[16]{};
};

// The call of world_dynamics_system::add_player in mission_manager::update_hero_switch
using add_player_t = int(__fastcall *)(void *, void *, void *);
add_player_t g_add_player = nullptr;

uint32_t call_target(uint32_t address, uint8_t opcode);

// mString of the game
struct game_string {
    uint32_t data[4]{};

    explicit game_string(const char *text)
    {
        using constructor_t = void *(__fastcall *)(void *, void *, const char *);
        reinterpret_cast<constructor_t>(0x00421100)(this, nullptr, text);
    }
};

int load_carnage(void *self)
{
    game_string name{VENOM};
    g_converted = false;
    g_loading = true;
    // Always the original: the replacement of group 18 reads packs without passing finish_data_read above.
    const int result = reinterpret_cast<add_player_t>(0x0055B400)(self, nullptr, &name);
    using destructor_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<destructor_t>(0x004015C0)(&name, nullptr);
    g_loading = false;
    carnage_pack::forget_changes();

    if (g_converted && hero() != nullptr) {
        g_hero = hero();
        g_hero_handle = field<uint32_t>(hero(), 0x1C);
    }
    log_line("figure: %s", g_hero != nullptr ? "Carnage" : hero_name());
    return result;
}

int __fastcall add_player(void *self, void *, void *name)
{
    g_hero = nullptr;
    const bool ours = g_own_switch;
    g_own_switch = false;

    g_place_known = g_place_known && ours;
    const start_place place;

    int result = 0;
    if (g_requested) {
        g_requested = false;
        result = load_carnage(self);
    } else {
        result = g_add_player(self, nullptr, name);
    }

    if (ours) {
        update_health_bar(hero_name());
    }
    return result;
}

// All other places that create the figure: loading a level or savegame, script functions, the hero test menu. They
// always mean the original, whatever stands at the address of the old figure now.
struct other_call {
    uint32_t address;
    add_player_t target;
};
other_call g_other_calls[]{{0x0055CCA3, nullptr}, {0x00641C5C, nullptr}, {0x00641C97, nullptr}, {0x00676CFB, nullptr}};

void forget_carnage()
{
    if (g_hero != nullptr || g_requested || g_own_switch || g_waiting != change::none) {
        log_line("figure is created anew, Carnage ends");
    }
    g_hero = nullptr;
    g_requested = false;
    g_own_switch = false;
    g_place_known = false;
    g_script_carnage = false;
    g_waiting = change::none;
}

constexpr size_t SCRIPT_CALL = 3;  // change_hero() of the scripts

template <size_t Index>
int __fastcall add_other_player(void *self, void *, void *name)
{
    // The mString has its characters at +8.
    const char *text = field<const char *>(name, 8);
    const bool carnage = Index == SCRIPT_CALL && g_script_carnage && GetTickCount() - g_chosen < CHOICE_LIFE &&
                         text != nullptr && is_venom_name(text) && std::strlen(text) < HERO_NAME_SIZE;
    forget_carnage();
    if (carnage) {
        std::strcpy(g_venom, text);
        return load_carnage(self);
    }
    return g_other_calls[Index].target(self, nullptr, name);
}

template <size_t... Index>
void redirect_other_calls(std::index_sequence<Index...>)
{
    const auto redirect = [](other_call &call, uint32_t target, auto *function) {
        if (target != 0) {
            call.target = reinterpret_cast<add_player_t>(target);
            REDIRECT(call.address, function);
        }
    };
    (redirect(g_other_calls[Index], call_target(g_other_calls[Index].address, 0xE8), &add_other_player<Index>), ...);
}

// ---------------------------------------------------------------------------------------------
// Missions

// mission_manager::run_script compares the figure of the mission with the current one (_stricmp), 0 = keep it.
int __cdecl compare_hero(const char *wanted, const char *current)
{
    // The choice of the menu comes too late
    g_script_carnage = false;
    g_waiting = change::none;

    if (g_requested || g_own_switch) {
        g_requested = false;  // the mission is faster than our change
        g_own_switch = false;
        return 1;
    }

    if (carnage::is_active()) {
        // The test keeps Carnage in missions of Venom, both have the same name and hero type.
        const bool keep = g_cfg.test_key != 0 && _stricmp(wanted, VENOM) == 0;
        log_line("mission wants %s%s", wanted, keep ? ", test: stays Carnage" : "");
        return keep ? 0 : 1;
    }
    return _stricmp(wanted, current);
}

bool window_is_active()
{
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    return process == GetCurrentProcessId();
}

// Test help: starts a mission with many enemies by the game's own debug function mission_manager::force_mission. It
// sets the conditions of the mission by itself, so the progress of the running game is no longer the real one.
void update_test()
{
    constexpr size_t FORCED = 0x80;
    static bool was_down = false;
    static int frames_left = 0;

    const bool down = (GetAsyncKeyState(g_cfg.test_key) & 0x8000) != 0 && window_is_active();
    if (down && !was_down) {
        const bool possible = carnage::can_switch() && field<void *>(missions(), 0x40) == nullptr && !field<bool>(missions(), FORCED) &&
                              _stricmp(hero_name(), VENOM) == 0;
        if (possible) {
            using force_mission_t = void(__fastcall *)(void *, void *, int, const char *, int, const char *);
            reinterpret_cast<force_mission_t>(0x005C5A00)(missions(), nullptr, 0, g_cfg.test_mission.c_str(), 0, nullptr);
            frames_left = 600;
        }
        log_line("test: mission %s %s", g_cfg.test_mission.c_str(),
                 possible ? "requested" : "not possible now (only as Venom or Carnage, without a mission)");
    }
    was_down = down;

    // An unknown name would block all other missions
    if (frames_left > 0) {
        if (!field<bool>(missions(), FORCED)) {
            frames_left = 0;
            log_line("test: mission found, loading");
        } else if (--frames_left == 0) {
            field<bool>(missions(), FORCED) = false;
            log_line("test: mission not found or not possible here");
        }
    }
}

// Portrait and colours of the health bar. Asked every frame, because levels and scripts also change the figure.
void update_hud()
{
#ifdef CARNAGE_HUD_AVAILABLE
    static bool shown = false;
    const bool active = carnage::is_active();
    if (active != shown) {
        shown = active;
        if (active) {
            hud_set_hero(Held::carnage);
        } else {
            hud_set_hero_auto();
        }
    }
#endif
}

bool start_switch(const char *figure, bool to_carnage)
{
    char name[HERO_NAME_SIZE]{};
    std::strcpy(name, figure);
    std::memcpy(missions() + 0xD0, name, sizeof(name));
    switch_step() = 0;
    g_requested = to_carnage;
    g_own_switch = true;
    return true;
}

// The Venom to return to, with or without the symbol as chosen on the page of the costumes
const char *venom_name(const char *before)
{
    const char *model = is_venom_name(before) ? suits::venom_model() : nullptr;
    return model != nullptr ? model : before;
}

// Between Venom and Carnage, chosen in the menu. Waits while a script is being loaded.
void update_choice()
{
    if (g_waiting == change::none) {
        return;
    }
    if (GetTickCount() - g_chosen > CHOICE_LIFE || !is_venom_name(hero_name()) || g_failed) {
        log_line("menu: change given up");
        g_waiting = change::none;
    } else if (carnage::can_switch()) {
        log_line("menu: change starts");
        start_switch(g_waiting == change::carnage ? VENOM : venom_name(g_venom), g_waiting == change::carnage);
        g_waiting = change::none;
    }
}

// Runs once per frame of the running game, right before a hero change is carried on.
void __fastcall update_hero_switch(void *self, void *)
{
    if (g_cfg.key != 0) {
        static bool was_down = false;
        const bool down = (GetAsyncKeyState(g_cfg.key) & 0x8000) != 0 && window_is_active();
        if (down && !was_down) {
            const bool on = !carnage::is_active();
            const bool done = (!on || carnage::is_available()) && carnage::request_switch(on);
            log_line("key: %s %s", on ? "to Carnage" : "back", done ? "started" : "not possible now");
        }
        was_down = down;
    }

    if (g_cfg.test_key != 0) {
        update_test();
    }

    update_choice();

    // Our change went under, for example because a savegame was loaded in between
    if ((g_requested || g_own_switch) && switch_step() == -1) {
        g_requested = false;
        g_own_switch = false;
    }

    if (g_own_switch && switch_step() == 0 && hero() != nullptr) {
        std::memcpy(g_place, matrix_of(hero()), sizeof(g_place));
        g_place_known = true;
    }

    using original_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<original_t>(0x005C5790)(self, nullptr);
    update_hud();
}

// ---------------------------------------------------------------------------------------------
// Pause menu: from Venom the entry for changing heroes leads to Carnage, from Carnage to Spider-Man

constexpr int CHANGE_HERO = 8;

void set_question(uint8_t *menu)
{
    const char *question = tr<"Switch to Carnage?", "Jouer avec Carnage ?", "Zu Carnage wechseln?", "¿Cambiar a Matanza?",
                              "Passare a Carnage?">();
    auto *text = field<uint8_t *>(menu, 0xA0);
    if (text == nullptr) {
        return;
    }

    // SetTextNoLocalize takes the string by value and destroys it.
    const game_string value{question};
    using set_text_t = void(__fastcall *)(void *, void *, game_string);
    const auto *vtable = field<const uint32_t *>(text, 0);
    reinterpret_cast<set_text_t>(vtable[0x8C / 4])(text, nullptr, value);
}

using menu_event_t = void(__fastcall *)(uint8_t *, void *, int);
menu_event_t g_on_cross = nullptr;

void __fastcall on_cross(uint8_t *menu, void *, int device)
{
    const bool to_carnage = field<int>(menu, 0xB0) == CHANGE_HERO && is_real_venom() && carnage::is_available() &&
                            carnage::can_switch();
    if (!to_carnage) {
        g_on_cross(menu, nullptr, device);
        return;
    }

    // +0xF8: the question is shown, +0xF9: "yes" is selected
    const bool asked = field<bool>(menu, 0xF8);
    g_catch_toggle = asked && field<bool>(menu, 0xF9);
    g_on_cross(menu, nullptr, device);
    g_catch_toggle = false;

    if (!asked && field<bool>(menu, 0xF8)) {
        set_question(menu);
    }
}

// What pressing the button twice does: the question appears, "yes" is selected and taken
bool answer_question(uint8_t *menu)
{
    field<int>(menu, 0xB0) = CHANGE_HERO;
    g_on_cross(menu, nullptr, 0);
    if (!field<bool>(menu, 0xF8)) {
        return false;
    }
    field<bool>(menu, 0xF9) = true;
    g_swallow_toggle = g_waiting != change::none;
    g_on_cross(menu, nullptr, 0);
    g_swallow_toggle = false;
    return true;
}

// Prepares a script function (0x005028B0), the menu starts it afterwards. Without it only the menu closes.
int __cdecl prepare_script(uint32_t name, void *script)
{
    if (g_swallow_toggle) {
        return 0;  // see update_choice()
    }

    if (g_catch_toggle && carnage::request_switch(true)) {
        return 0;
    }

    using original_t = int(__cdecl *)(uint32_t, void *);
    return reinterpret_cast<original_t>(0x005028B0)(name, script);
}

// ---------------------------------------------------------------------------------------------

uint32_t call_target(uint32_t address, uint8_t opcode)
{
    const auto *code = reinterpret_cast<const uint8_t *>(address);
    uint32_t rel = 0;
    std::memcpy(&rel, code + 1, 4);
    return code[0] == opcode ? address + 5 + rel : 0;
}

bool in_exe(uint32_t address)
{
    return address >= 0x00401000 && address < 0x0086F000;
}

int parse_key(const std::string &text)
{
    if (text.size() >= 2 && (text[0] == 'F' || text[0] == 'f')) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 12 ? VK_F1 + number - 1 : 0;
    }
    return 0;
}

}  // namespace

namespace carnage {

bool is_available()
{
    if (!g_installed || g_failed || hero() == nullptr || missions() == nullptr) {
        return false;
    }
    return g_cfg.force || heroes::carnage_is_free();
}

bool has_selection()
{
    return g_installed && !g_failed && hero() != nullptr && missions() != nullptr && (g_cfg.force || heroes::venom_is_free());
}

bool is_active()
{
    return g_hero != nullptr && hero() == g_hero && field<uint32_t>(hero(), 0x1C) == g_hero_handle;
}

bool can_switch()
{
    if (!g_installed || missions() == nullptr || player_count() != 1 || hero() == nullptr) {
        return false;
    }

    // +0x3C: script waiting for its pack
    return switch_step() == -1 && field<void *>(missions(), 0x3C) == nullptr && !is_mission_running();
}

bool request_switch(bool on)
{
    if (!can_switch() || on == is_active() || (on && g_failed)) {
        return false;
    }

    if (on && _stricmp(hero_name(), ::VENOM) != 0 && std::strlen(hero_name()) < HERO_NAME_SIZE) {
        std::strcpy(g_previous, hero_name());
    }

    return start_switch(on ? ::VENOM : venom_name(g_previous), on);
}

hero_t current_hero()
{
    return is_active() ? CARNAGE : is_venom_name(hero_name()) ? VENOM : SPIDER_MAN;
}

bool can_choose(hero_t wanted)
{
    // Spider-Man <-> Venom stays as the game has it.
    const bool ours = wanted == CARNAGE || current_hero() == CARNAGE;
    return hero() != nullptr && missions() != nullptr && player_count() == 1 && (!ours || !is_mission_running()) &&
           (wanted != CARNAGE || is_available()) && heroes::may_change();
}

bool choose_in_menu(void *page, hero_t wanted)
{
    auto *menu = static_cast<uint8_t *>(page);
    const auto from = current_hero();
    if (menu == nullptr || g_on_cross == nullptr || wanted == from || !can_choose(wanted) || !has_selection()) {
        return false;
    }

    // The script function toggle_hero() changes between Spider-Man and Venom and takes care of the markers of the
    // missions and of Venom's pursuit. For Spider-Man -> Carnage it runs as well, only the pack is another one.
    if (from == VENOM && std::strlen(hero_name()) < HERO_NAME_SIZE) {
        std::strcpy(g_venom, hero_name());
    }
    g_chosen = GetTickCount();
    g_script_carnage = from == SPIDER_MAN && wanted == CARNAGE;
    g_waiting = from == SPIDER_MAN || wanted == SPIDER_MAN ? change::none
                : wanted == CARNAGE                        ? change::carnage
                                                           : change::venom;
    const bool done = answer_question(menu);
    if (!done) {
        g_script_carnage = false;
        g_waiting = change::none;
    }
    constexpr const char *NAMES[HERO_COUNT]{"Spider-Man", "Venom", "Carnage"};
    log_line("menu: %s -> %s %s", NAMES[from], NAMES[wanted], done ? "" : "refused");
    return done;
}

void set_pack_hook(pack_hook hook)
{
    g_pack_hook = hook;
}

}  // namespace carnage

void carnage_patch()
{
    using namespace modern_ini;
    if (get_int("Carnage", "Enabled", 1) == 0) {
        return;
    }

    g_cfg.force = get_int("Carnage", "Force", 0) != 0;
    g_cfg.log = get_int("Carnage", "Log", 0) != 0;
    g_cfg.key = parse_key(get_string("Carnage", "Key", ""));

    // They stand in animations only the attack set of carnage_moves.cpp uses.
    g_cfg.pack.own_animations = get_int("Carnage", "OwnAnimations", 1) != 0 && get_int("Carnage", "Moves", 1) != 0 &&
                           get_int("Carnage", "NewAnimations", 1) != 0;
    const bool moves = get_int("Carnage", "Moves", 1) != 0;
    g_cfg.pack.drain_look = moves && get_int("Carnage", "DrainLook", 1) != 0;
    g_cfg.pack.drain_heal = moves ? std::clamp(get_float("Carnage", "DrainHeal", 0.5f), 0.0f, 1.0f) : 1.0f;

    if (get_int("Carnage", "TestEnemies", 0) != 0) {
        const uint8_t *force_mission = reinterpret_cast<const uint8_t *>(0x005C5A00);
        constexpr uint8_t FORCE_MISSION[]{0x83, 0xEC, 0x20, 0x53, 0x8B, 0xC1};
        g_cfg.test_mission = get_string("Carnage", "TestMission", "vmg_hot_pursuit");
        if (g_cfg.test_mission.size() < HERO_NAME_SIZE &&
            (*force_mission == 0xE9 || bytes_match(0x005C5A00, FORCE_MISSION, sizeof(FORCE_MISSION)))) {
            g_cfg.test_key = parse_key(get_string("Carnage", "TestEnemiesKey", "F11"));
        }
    }

    constexpr uint32_t FINISH_READ = 0x005429A2;
    constexpr uint32_t ADD_PLAYER = 0x005C5889;
    constexpr uint32_t UPDATE_SWITCH = 0x005E1B32;
    constexpr uint32_t COMPARE = 0x005DF1AF;
    constexpr uint32_t PREPARE_SCRIPT = 0x00630576;
    constexpr uint32_t ON_CROSS_SLOT = 0x00893F84;
    constexpr uint8_t COMPARE_CODE[]{0xFF, 0x15, 0x08, 0xF2, 0x86, 0x00};

    // Group 18 may have replaced add_player here already.
    const uint32_t add_player_target = call_target(ADD_PLAYER, 0xE8);
    const uint32_t on_cross_target = *reinterpret_cast<const uint32_t *>(ON_CROSS_SLOT);
    if (call_target(FINISH_READ, 0xE9) != 0x0053E1A0 || add_player_target == 0 ||
        call_target(UPDATE_SWITCH, 0xE8) != 0x005C5790 || call_target(PREPARE_SCRIPT, 0xE8) != 0x005028B0 ||
        !bytes_match(COMPARE, COMPARE_CODE, sizeof(COMPARE_CODE)) ||
        (in_exe(on_cross_target) && on_cross_target != 0x00630460)) {
        g_failed = true;  // enables the log
        log_line("unexpected bytes, Carnage not installed");
        return;
    }

    if (GetFileAttributesA((pack_folder() + "CH_VWR_CARNAGE.PCPACK").c_str()) == INVALID_FILE_ATTRIBUTES) {
        g_failed = true;
        log_line("CH_VWR_CARNAGE.PCPACK is missing, Carnage not installed");
        return;
    }

    // Becomes a call, the next byte is the ret of the caller.
    REDIRECT(FINISH_READ, finish_data_read);

    g_add_player = reinterpret_cast<add_player_t>(add_player_target);
    REDIRECT(ADD_PLAYER, add_player);
    redirect_other_calls(std::make_index_sequence<std::size(g_other_calls)>());
    REDIRECT(UPDATE_SWITCH, update_hero_switch);

    set_nop(COMPARE, 6);  // call [_stricmp] is one byte longer than a direct call
    REDIRECT(COMPARE, compare_hero);

    REDIRECT(PREPARE_SCRIPT, prepare_script);
    g_on_cross = reinterpret_cast<menu_event_t>(on_cross_target);
    set_vfunc(ON_CROSS_SLOT, on_cross);

    if (g_cfg.pack.own_animations || g_cfg.pack.drain_look) {
        carnage_anim_patch();
        g_cfg.pack.own_animations = g_cfg.pack.own_animations && carnage_anim_available();
        g_cfg.pack.drain_look = g_cfg.pack.drain_look && carnage_anim_available();
    }

    g_installed = true;
    log_line("installed: Force %d, Key 0x%02X", g_cfg.force, static_cast<unsigned>(g_cfg.key));
}
