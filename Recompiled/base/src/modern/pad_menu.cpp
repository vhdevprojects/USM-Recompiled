// Directions, confirming and going back in the menus of the game.
//
// The options and the questions ("really quit?") are dialogs with a loop of their own (0x005A4F40). It turns the
// actions of the menus into key messages, for keyboard and pad alike: a direction that is held is sent again after 10
// passes of the loop, the first time as well. One pass is one picture, so a tap of 0.1 s is one step at 60 pictures per
// second and three at 240. That part of the loop is replaced by one that measures the time.
//
// All other menus (FEMenuSystem) step once per press and did not repeat, except for the message log.

#include "pad_menu.h"
#include "render.h"

#include "controller.h"

#include "variable.h"
#include "settings_reload.h"
#include "controller_ini.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>

namespace {

constexpr auto *SECTION = "Controller";

double g_delay = 0.4;
double g_interval = 0.12;
bool g_after_dialog = false;

double now_seconds()
{
    LARGE_INTEGER counter;
    LARGE_INTEGER frequency;
    QueryPerformanceCounter(&counter);
    QueryPerformanceFrequency(&frequency);
    return static_cast<double>(counter.QuadPart) / static_cast<double>(frequency.QuadPart);
}

template <typename T>
T &field(void *object, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<void *>(static_cast<uint8_t *>(object) + offset));
}

//--------------------------------------------------------------------------------------------- sticks

constexpr float PRESSED = 0.5f;  // as in the original
constexpr float RELEASED = 0.3f;

// One axis as -1, 0 or 1. previous: result of the last time, other: the second axis
int digital(float value, float other, int previous)
{
    if (previous != 0 && value * static_cast<float>(previous) > RELEASED) {
        return previous;
    }
    if (std::abs(value) <= PRESSED || std::abs(value) < std::abs(other) * 0.95f) {
        return 0;
    }
    return value > 0 ? 1 : -1;
}

// 0x00618A40: controls 106 and 107 or 110 and 111 (up/down, left/right) of a device for the menus
int __cdecl hook_axis(int control, int port)
{
    using control_t = float(__fastcall *)(void *, void *, int, int);
    const auto get = reinterpret_cast<control_t>(0x005D86D0);
    auto *manager = var<void *>(0x009685DC);
    const int device = port + 1000000;
    const float value = get(manager, nullptr, control, device);
    const bool first = control == 106 || control == 110;
    if ((!first && control != 107 && control != 111) || port < 0 || port >= 8) {
        return value > 0.5f ? 1 : value < -0.5f ? -1 : 0;
    }

    static int s_previous[4][8]{};
    auto &previous = s_previous[(control >= 110 ? 2 : 0) + (first ? 0 : 1)][port];
    previous = digital(value, get(manager, nullptr, first ? control + 1 : control - 1, device), previous);
    return previous;
}

//-------------------------------------------------------------------------------------------- dialogs

enum dialog_key { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_ENTER, KEY_ESCAPE, KEY_COUNT };

struct key_info {
    int code;        // virtual key
    uint32_t action;  // InputAction
};

// Table of the original (0x009228C0)
constexpr key_info KEYS[KEY_COUNT]{{VK_UP, 16}, {VK_DOWN, 17}, {VK_LEFT, 18}, {VK_RIGHT, 19}, {VK_RETURN, 4}, {VK_ESCAPE, 7}};

// Which dialog is in front (0x009659A8)
constexpr int QUESTION = 0;
constexpr int MESSAGE = 2;

void send(void *dialog, uint32_t message, int key)
{
    using handler_t = void(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t);
    reinterpret_cast<handler_t>(field<void **>(dialog, 0)[0])(dialog, nullptr, message, static_cast<uint32_t>(key), 0);
}

// Time of the dialogs, milliseconds
uint32_t dialog_ticks()
{
    return reinterpret_cast<uint32_t(__stdcall *)()>(var<uint32_t>(0x0086F1C0))();
}

// Escape straight from Windows: a short press between two slow pictures is missing in the state of the game.
struct escape_key {
    bool down = false;
    bool tapped = false;  // pressed and released since the last call
};

escape_key read_escape()
{
    const auto state = static_cast<uint16_t>(GetAsyncKeyState(VK_ESCAPE));
    DWORD process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &process);
    if (process != GetCurrentProcessId()) {
        return {};
    }
    return {(state & 0x8000) != 0, (state & 0x8001) == 1};
}

// The handler ignores escape in questions and messages.
void go_back(void *dialog)
{
    const int kind = var<int>(0x009659A8);
    if (kind == MESSAGE) {
        send(dialog, WM_KEYUP, VK_RETURN);
    } else if (auto *no = var<void *>(0x009659AC); kind == QUESTION && no != nullptr) {
        // Same as the right mouse button there
        reinterpret_cast<void(__cdecl *)(void *, int, int)>(0x00594E60)(no, 2, 0);
    } else {
        send(dialog, WM_KEYUP, VK_ESCAPE);
    }
}

extern "C" void __cdecl pad_menu_dialog_keys(void *dialog)
{
    modern_render_limit_dialog();
    enum class state { up, down, ignored };
    static state s_keys[KEY_COUNT]{};
    static void *s_dialog = nullptr;
    static uint32_t s_last = 0;  // dialog_ticks
    static pad_menu_repeat s_repeat;

    gamepad_refresh();
    bool down[KEY_COUNT]{};
    auto *settings = var<uint8_t *>(0x00965C0C);
    for (int i = 0; i < KEY_COUNT; ++i) {
        using state_t = float(__fastcall *)(void *, void *, uint32_t);
        down[i] = settings != nullptr && reinterpret_cast<state_t>(0x00821E90)(settings + 0x18, nullptr, KEYS[i].action) > 0.5f;
        if (i <= KEY_RIGHT) {
            down[i] = down[i] || pad_menu_down(static_cast<menu_direction>(i));
        }
    }
    down[KEY_ENTER] = down[KEY_ENTER] || gamepad_button_down("cross");
    const auto escape = read_escape();
    down[KEY_ESCAPE] = down[KEY_ESCAPE] || escape.down || gamepad_button_down(gamepad_circle_is_back() ? "circle" : "triangle");

    // A key that is held while the dialog opens has done its work already. The same after waiting for a new key in the
    // table of the controls: this function does not run in the meantime.
    // The dialog notes its time (+0x28) when it is made and after every pass. It fits our last pass unless one of the two
    // happened. The time between two passes says nothing: with less than ten pictures per second every key would count
    // as held and escape did nothing in "really quit?".
    const double now = now_seconds();
    const auto noted = static_cast<double>(field<float>(dialog, 0x28));
    const bool opened = dialog != s_dialog;
    const bool resumed = std::abs(noted - s_last * 0.001) > 0.1 + noted * 2.5e-7;  // a float gets coarse after days
    s_last = dialog_ticks();
    s_dialog = dialog;
    g_after_dialog = true;
    if (opened || resumed) {
        for (int i = 0; i < KEY_COUNT; ++i) {
            if (down[i] && (opened || s_keys[i] == state::up)) {
                s_keys[i] = state::ignored;
                // The game expects to see these keys released and drops the next release.
                if (i == KEY_ENTER) {
                    var<bool>(0x00965DFC) = false;
                } else if (i == KEY_ESCAPE) {
                    var<bool>(0x00965DFD) = false;
                }
            } else if (opened) {
                s_keys[i] = state::up;
            }
        }
        if (opened || var<int>(0x009659A8) == QUESTION) {
            var<bool>(0x00922994) = false;  // questions: drops the first release of any key
        }
        s_repeat = {};
    }

    int held = -1;
    for (int i = 0; i <= KEY_RIGHT && held < 0; ++i) {
        held = down[i] && s_keys[i] != state::ignored ? i : -1;
    }
    const bool step = s_repeat.step(held, now);

    if (escape.tapped && !opened && !resumed && !down[KEY_ESCAPE] && s_keys[KEY_ESCAPE] == state::up) {
        go_back(dialog);
        return;
    }

    for (int i = 0; i < KEY_COUNT; ++i) {
        auto &key = s_keys[i];
        if (!down[i]) {
            const auto before = key;
            key = state::up;
            if (before == state::down) {
                if (i == KEY_ESCAPE) {
                    go_back(dialog);
                } else {
                    send(dialog, WM_KEYUP, KEYS[i].code);
                }
            }
        } else if (key != state::ignored && ((i <= KEY_RIGHT && i == held && step) || (i > KEY_RIGHT && key == state::up))) {
            key = state::down;
            send(dialog, WM_KEYDOWN, KEYS[i].code);
        }
    }
}

//---------------------------------------------------------------------------------------- FEMenuSystem

constexpr int DIRECTIONS[]{0x04, 0x08, 0x10, 0x20};  // up, down, left, right
constexpr uintptr_t UPDATE_BUTTONS = 0x006298D0;

void __fastcall hook_update_buttons(void *system, void *)
{
    using update_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<update_t>(UPDATE_BUTTONS)(system, nullptr);

    static void *s_system = nullptr;
    static int s_index = -1;
    static double s_last = -10;
    static pad_menu_repeat s_repeat;

    const double now = now_seconds();
    const int index = field<int>(system, 0x0C);
    const bool other = system != s_system || index != s_index || now - s_last > 0.25;
    s_system = system;
    s_index = index;
    s_last = now;

    int port = -1;
    int held = -1;
    for (int p = 0; p < 8 && held < 0; ++p) {
        const int buttons = field<uint16_t>(system, 0x18 + static_cast<size_t>(p) * 2);
        for (int i = 0; i < 4 && held < 0; ++i) {
            if ((buttons & DIRECTIONS[i]) != 0) {
                held = i;
                port = p;
            }
        }
    }

    if (other) {
        s_repeat = {};
    }
    const bool pressed = held != s_repeat.last;  // the original has taken care of the first step
    if (!s_repeat.step(held, now) || pressed || index < 0) {
        return;
    }

    auto *menu = field<void **>(system, 0x04)[index];
    // The message log and the page for names repeat by themselves.
    if (menu == nullptr || (field<uint8_t>(menu, 0x28) & 0x80) != 0) {
        return;
    }

    // Characters and costumes load a figure with every step.
    if (const auto table = field<uint32_t>(menu, 0); table == 0x008949C8 || table == 0x00894B40) {
        s_repeat.next = now + std::max(g_interval, 0.25);
    }

    using press_t = void(__fastcall *)(void *, void *, int, int);
    reinterpret_cast<press_t>(field<void **>(system, 0)[0x38 / 4])(system, nullptr, DIRECTIONS[held], port);
}

//------------------------------------------------------------------------------------------ patches

void write_relative(uint8_t *at, uint8_t opcode, uintptr_t target)
{
    *at = opcode;
    const auto relative = static_cast<uint32_t>(target - reinterpret_cast<uintptr_t>(at) - 5);
    std::memcpy(at + 1, &relative, sizeof(relative));
}

}  // namespace

bool pad_menu_down(menu_direction direction)
{
    static int s_x = 0;
    static int s_y = 0;
    static constexpr const char *NAMES[]{"dpad_up", "dpad_down", "dpad_left", "dpad_right"};
    float sticks[4]{};
    float l2 = 0;
    float r2 = 0;
    if (!gamepad_axes(sticks, l2, r2)) {
        return false;
    }

    s_x = digital(sticks[0], sticks[1], s_x);
    s_y = digital(sticks[1], sticks[0], s_y);
    const bool stick = direction == menu_direction::up     ? s_y > 0
                       : direction == menu_direction::down ? s_y < 0
                       : direction == menu_direction::left ? s_x < 0
                                                           : s_x > 0;
    return stick || gamepad_button_down(NAMES[static_cast<int>(direction)]);
}

double pad_menu_delay()
{
    return g_delay;
}

double pad_menu_interval()
{
    return g_interval;
}

bool pad_menu_after_dialog()
{
    return std::exchange(g_after_dialog, false);
}

void reload::menu_repeat()
{
    using namespace modern_ini;
    g_delay = std::clamp(static_cast<double>(get_float(SECTION, "MenuRepeatDelay", 0.4f)), 0.1, 2.0);
    g_interval = std::clamp(static_cast<double>(get_float(SECTION, "MenuRepeatInterval", 0.12f)), 0.03, 1.0);
    if (get_int(SECTION, "MenuRepeat", 1) == 0) {
        g_interval = 0;  // pages of the DLL: no repetition
    }
}

// MenuRepeat=0: the keys of the original stay, only its loop without any wait is kept at the picture limit
[[gnu::naked, gnu::noipa]] static void limit_dialog_only()
{
    asm("pushfd\n\t"
        "pushad\n\t"
        "cld\n\t"
        "call %P0\n\t"
        "popad\n\t"
        "popfd\n\t"
        "mov esi, 0x9228C8\n\t"  // the instruction the call replaces
        "ret"
        :
        : "i"(&modern_render_limit_dialog));
}

void pad_menu_patch()
{
    using namespace modern_ini;
    reload::menu_repeat();
    static constexpr uint8_t LOOP[]{0xBE, 0xC8, 0x28, 0x92, 0x00, 0xEB, 0x06, 0x8D, 0x9B, 0x00, 0x00, 0x00, 0x00, 0x8B, 0x46, 0xFC};
    if (get_int(SECTION, "MenuRepeat", 1) == 0) {
        if (bytes_match(0x005A5063, LOOP, sizeof(LOOP))) {
            write_relative(reinterpret_cast<uint8_t *>(0x005A5063), 0xE8, reinterpret_cast<uintptr_t>(&limit_dialog_only));
        }
        return;
    }

    // Loop of the dialogs: call the function with the dialog (edi) and go on behind the original part
    if (bytes_match(0x005A5063, LOOP, sizeof(LOOP))) {
        auto *at = reinterpret_cast<uint8_t *>(0x005A5063);
        at[0] = 0x57;  // push edi
        write_relative(at + 1, 0xE8, reinterpret_cast<uintptr_t>(&pad_menu_dialog_keys));
        at[6] = 0x83;  // add esp, 4
        at[7] = 0xC4;
        at[8] = 0x04;
        write_relative(at + 9, 0xE9, 0x005A5123);
    }

    static constexpr uint8_t AXIS[]{0x8B, 0x44, 0x24, 0x08, 0x8B, 0x4C, 0x24, 0x04};
    if (bytes_match(0x00618A40, AXIS, sizeof(AXIS))) {
        write_relative(reinterpret_cast<uint8_t *>(0x00618A40), 0xE9, reinterpret_cast<uintptr_t>(&hook_axis));
    }

    // FEMenuSystem, PauseMenuSystem, FrontEndMenuSystem. The last one calls its function directly.
    for (const uintptr_t slot : {0x00893AB0u, 0x00893E18u, 0x0089A288u}) {
        if (auto &entry = *reinterpret_cast<uint32_t *>(slot); entry == UPDATE_BUTTONS) {
            entry = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&hook_update_buttons));
        }
    }
    uint8_t call[5]{0xE8};
    const uint32_t relative = static_cast<uint32_t>(UPDATE_BUTTONS - 0x0062F1B2 - 5);
    std::memcpy(call + 1, &relative, sizeof(relative));
    if (bytes_match(0x0062F1B2, call, sizeof(call))) {
        write_relative(reinterpret_cast<uint8_t *>(0x0062F1B2), 0xE8, reinterpret_cast<uintptr_t>(&hook_update_buttons));
    }
}
