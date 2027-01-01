#include "main_menu_entry.h"

#include "arena.h"
#include "controller_ini.h"
#include "language.h"
#include "main_menu_return.h"
#include "menu_shared.h"

#include "sound_instance_id.h"
#include "string_hash.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <cstdint>
#include <string>
#include <utility>

namespace main_menu_entry {

namespace {

using menu_shared::field;
using menu_shared::log_line;

constexpr int EXIT_GAME = 7;  // number for the game, "abort mission" during a mission

// pause_menu_root
constexpr size_t SELECTED = 0xB0;
constexpr size_t LEAVES = 0x2C;       // bool, waits for a mission to end
constexpr size_t SWITCHES = 0x30;     // int, a hero is exchanged
constexpr size_t QUESTION = 0xF8;     // bool, a question of the game is open
constexpr uintptr_t LOCKED = 0x00965C21;

using event_t = void(__fastcall *)(void *, void *, int);

struct slot {
    uintptr_t address;
    uintptr_t original;
    event_t next;
};

slot g_start{0x00893F70, 0x0061BF40, nullptr};
slot g_up{0x00893F74, 0x0061BD00, nullptr};
slot g_down{0x00893F78, 0x0061BE10, nullptr};
slot g_left{0x00893F7C, 0x0061BA50, nullptr};
slot g_right{0x00893F80, 0x0061BBA0, nullptr};
slot g_cross{0x00893F84, 0x00630460, nullptr};
slot g_back{0x00893F88, 0x00630390, nullptr};

bool g_installed = false;
bool g_chosen = false;
bool g_asking = false;
bool g_yes = false;
bool g_leaving = false;  // main_menu_return.cpp has taken over
double g_last_seen = -10.0;

bool is_chosen(void *root)
{
    return g_chosen && field<int>(root, SELECTED) == EXIT_GAME;
}

// The original ignores the keys then
bool is_busy(void *root)
{
    return var<uint8_t>(LOCKED) != 0 || field<int>(root, SWITCHES) != 0 || field<bool>(root, LEAVES) ||
           field<bool>(root, QUESTION);
}

void play(const char *name)
{
    [[maybe_unused]] const auto id = sub_60B960(string_hash{name}, 1.0f, 1.0f);
}

void choose(bool yes)
{
    if (g_yes != yes) {
        g_yes = yes;
        play("FE_WB_LRScroll");
    }
}

void __fastcall on_up(void *root, void *, int device)
{
    if (g_asking) {
        return;
    }
    if (!is_busy(root) && field<int>(root, SELECTED) == EXIT_GAME && !g_chosen) {
        g_chosen = true;
        play("FE_PS_UDScroll");
        return;
    }
    g_up.next(root, nullptr, device);
    if (!is_busy(root)) {
        g_chosen = false;
    }
}

void __fastcall on_down(void *root, void *, int device)
{
    if (g_asking) {
        return;
    }
    if (!is_busy(root) && is_chosen(root)) {
        g_chosen = false;
        play("FE_PS_UDScroll");
        return;
    }
    const int before = field<int>(root, SELECTED);
    g_down.next(root, nullptr, device);
    g_chosen = before != EXIT_GAME && field<int>(root, SELECTED) == EXIT_GAME;
}

void __fastcall on_left(void *root, void *, int device)
{
    if (!g_asking) {
        g_left.next(root, nullptr, device);
    } else if (!g_leaving) {
        choose(true);
    }
}

void __fastcall on_right(void *root, void *, int device)
{
    if (!g_asking) {
        g_right.next(root, nullptr, device);
    } else if (!g_leaving) {
        choose(false);
    }
}

void __fastcall on_cross(void *root, void *, int device)
{
    if (g_leaving) {
        return;
    }
    if (g_asking) {
        if (!g_yes) {
            g_asking = false;
        } else if (arena::return_to_main_menu()) {
            g_leaving = true;
            // The menu stays in memory and would open on "exit game" in the next game
            field<int>(root, SELECTED) = 0;
            g_chosen = false;
        } else {
            log_line("no return to the main menu");
            g_asking = false;
        }
        return;
    }
    if (!is_busy(root) && is_chosen(root)) {
        g_asking = true;
        g_yes = false;
        return;
    }
    g_cross.next(root, nullptr, device);
}

void __fastcall on_back(void *root, void *, int device)
{
    if (!g_asking) {
        g_back.next(root, nullptr, device);
    } else if (!g_leaving) {
        g_asking = false;
    }
}

void __fastcall on_start(void *root, void *, int device)
{
    // Would leave the menu with the question still open. The key for pause can be escape, which answers "no" as well.
    if (!g_asking && !field<bool>(root, QUESTION)) {
        g_start.next(root, nullptr, device);
    }
}

// Escape means "no" in every question of this menu. The game notices it by itself on pressing. This is for a press so
// short that it fell between two pictures: when the key is up again and the same question is still there.
void check_escape(void *root)
{
    static bool s_asked = false;
    static bool s_down = false;
    static double s_since = 0.0;

    const auto state = static_cast<uint16_t>(GetAsyncKeyState(VK_ESCAPE));
    const bool down = (state & 0x8000) != 0;
    const bool pressed = down || (state & 1) != 0;
    const bool asked = g_asking || field<bool>(root, QUESTION);
    const double now = menu_shared::seconds();
    if (!asked || !s_asked) {
        s_asked = asked;
        s_down = false;
        s_since = now;
        return;
    }

    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    if (process != GetCurrentProcessId()) {
        s_down = false;
        return;
    }
    s_down = s_down || pressed;
    if (s_down && !down && now - s_since > 0.1) {
        s_down = false;
        on_back(root, nullptr, 0);
    }
}

std::wstring title()
{
    return menu_shared::to_wide(tr<"MAIN MENU", "MENU PRINCIPAL", "HAUPTMENÜ", "MENÚ PRINCIPAL", "MENU PRINCIPALE">());
}

bool is_in_exe(uintptr_t address)
{
    return address >= 0x00401000 && address < 0x0086F000;
}

}  // namespace

void install()
{
    if (g_installed || modern_ini::get_int(menu_shared::SECTION, "MainMenuEntry", 1) == 0) {
        return;
    }

    const std::pair<slot *, event_t> hooks[]{{&g_start, on_start}, {&g_up, on_up},       {&g_down, on_down}, {&g_left, on_left},
                                             {&g_right, on_right}, {&g_cross, on_cross}, {&g_back, on_back}};
    for (const auto &[entry, hook] : hooks) {
        // Another module of ours may be there already (carnage.cpp) and is called afterwards.
        const auto target = static_cast<uintptr_t>(var<uint32_t>(entry->address));
        if (target != entry->original && is_in_exe(target)) {
            log_line("main menu entry: 0x%08X is not as expected, no entry", static_cast<unsigned>(entry->address));
            return;
        }
        entry->next = reinterpret_cast<event_t>(target);
    }
    for (const auto &[entry, hook] : hooks) {
        set_vfunc(entry->address, hook);
    }
    g_installed = true;
    log_line("main menu entry: ready");
}

bool is_installed()
{
    return g_installed;
}

bool is_asking()
{
    return g_asking && menu_shared::recent(g_last_seen);
}

void fill(void *root, menu_view::pause_model &model)
{
    if (!g_installed) {
        return;
    }

    // The menu was opened again
    const double now = menu_shared::seconds();
    g_leaving = g_leaving && main_menu_return::is_active();
    if (now - g_last_seen > 0.3 && !g_leaving) {
        g_chosen = false;
        g_asking = false;
    }
    g_last_seen = now;
    check_escape(root);

    auto &list = model.list;
    for (int i = list.count; i > PLACE; --i) {
        list.entries[i] = list.entries[i - 1];
    }
    ++list.count;
    list.entries[PLACE] = {title(), list.entries[PLACE + 1].visible, false};
    if (list.selected >= PLACE && !is_chosen(root)) {
        ++list.selected;
    }

    if (!g_asking) {
        return;
    }
    model.dialog = true;
    model.dialog_title = title();
    if (g_leaving) {
        model.dialog_text = {menu_shared::to_wide(tr<"One moment ...", "Un instant ...", "Einen Moment ...", "Un momento ...", "Un momento ...">())};
        model.buttons[0].clear();
        model.buttons[1].clear();
        return;
    }
    model.dialog_text = menu_view::wrap_text(menu_shared::to_wide(tr<"Return to the main menu? Any progress that is not saved will be lost.", "Retourner au menu principal ? Toute progression non sauvegardée sera perdue.", "Zurück ins Hauptmenü? Nicht gespeicherter Fortschritt geht verloren.", "¿Volver al menú principal? Se perderá el progreso no guardado.", "Tornare al menu principale? I progressi non salvati andranno persi.">()), 44);
    model.buttons[0] = menu_shared::to_wide(tr<"YES", "OUI", "JA", "SÍ", "SÌ">());
    model.buttons[1] = menu_shared::to_wide(tr<"NO", "NON", "NEIN", "NO", "NO">());
    model.selected_button = g_yes ? 0 : 1;
}

int pointer(int place)
{
    if (!g_installed || place < 0) {
        return place;
    }
    g_chosen = place == PLACE;
    return place < PLACE ? place : place - 1;
}

int pointer_button(int button)
{
    if (button < 0 || g_leaving) {
        return -1;
    }
    choose(button == 0);
    return EXIT_GAME;
}

}  // namespace main_menu_entry
