// The pause menu of the game answers late for two reasons:
//
// 1. Between opening and first page, between two pages and before closing the menu "pause_menu_transition" (number 1 of
//    PauseMenuSystem) is active and waits for the animations of the old panels. They are 0.83, 0.37 and 0.47 s long
//    (pause_menu_interface in GAME.PCPACK) and no button does anything meanwhile. The new look does not even show them.
//    Here they are finished early, in the way time would have done it.
// 2. The first page looks for new controllers with DirectInput (0x00582AD0) before it goes on, and leaving waits for the
//    thread that repeats this every second (0x00582A30). Each search takes more than 0.1 s. Here a thread does it alone.

#include "menu_speed.h"

#include "controller_ini.h"
#include "utility.h"
#include "variable.h"

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

constexpr const char *SECTION = "Menu";

constexpr uint32_t SYSTEM = 0x00937B1C;  // PauseMenuSystem *
constexpr int TRANSITION = 1;
constexpr int FIRST_PAGE = 2;
constexpr int OPENING = 0;  // kinds of the transition
constexpr int CLOSING = 17;  // and above: 17-20 from another page, 21 from the first one

bool g_fast = false;
int64_t g_frequency = 1;
int64_t g_open_time = 0;  // microseconds
int64_t g_page_time = 0;

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename T, typename... Args>
T tcall(uint32_t address, uint32_t self, Args... args)
{
    return reinterpret_cast<T(__fastcall *)(uint32_t, uint32_t, Args...)>(address)(self, 0, args...);
}

int64_t now()
{
    const auto ticks = menu_speed::begin();  // the product of all of them would not fit after ten days
    return ticks / g_frequency * 1'000'000 + ticks % g_frequency * 1'000'000 / g_frequency;
}

int menu_index()
{
    const auto system = var<uint32_t>(SYSTEM);
    return system != 0 ? mem<int>(system + 0x0C) : -1;
}

void log_line(const char *format, ...) __attribute__((format(printf, 1, 2)));

void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [MenuTime] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

// ---------------------------------------------------------------------------------------------
// Measurement

std::string ms(int64_t us)
{
    char text[32];
    const auto tenths = static_cast<int>((us + 50) / 100);
    std::snprintf(text, sizeof(text), "%d.%d", tenths / 10, tenths % 10);
    return text;
}

struct part_t {
    const char *name = nullptr;
    int64_t longest = 0;
};

enum class event { none, opening, page, closing };

struct measure_t {
    event now = event::none;
    int kind = 0;          // of the transition
    int64_t start = 0;     // the button was seen
    int64_t picture = 0;   // first picture with the menu is on its way to the screen
    int64_t slowest = 0;   // picture
    int64_t before = 0;    // picture in which the button was pressed: it may have waited that long
    int ignored = 0;       // buttons without effect
    part_t parts[8];

    int64_t waits_for_button = 0;  // start of the last opening, until a button is accepted
};
measure_t g_measure;
int64_t g_last_frame = 0;
int64_t g_last_length = 0;

void start_event(event what, int kind, int64_t start)
{
    if (!menu_speed::g_timing || g_measure.now == event::opening) {
        return;  // the opening goes on until the first page
    }
    g_measure = {};
    g_measure.now = what;
    g_measure.kind = kind;
    g_measure.start = start;
    g_measure.before = g_last_length;
}

void end_event(int64_t time)
{
    auto &m = g_measure;
    auto parts = m.parts;
    std::sort(parts, parts + std::size(m.parts), [](const part_t &a, const part_t &b) { return a.longest > b.longest; });
    std::string text;
    for (const auto &p : m.parts) {
        if (p.name != nullptr && p.longest >= 100) {
            text += std::string(text.empty() ? "" : ", ") + p.name + " " + ms(p.longest);
        }
    }

    const char *what = m.now == event::opening ? "opened" : m.now == event::closing ? "closed" : "page changed";
    log_line("%s (kind %d, now %d): menu on screen %s ms, finished %s ms, slowest picture %s, picture before %s, ignored buttons %d; longest: %s",
             what, m.kind, menu_index(), ms(m.picture != 0 ? m.picture - m.start : 0).c_str(), ms(time - m.start).c_str(),
             ms(m.slowest).c_str(), ms(m.before).c_str(), m.ignored, text.empty() ? "-" : text.c_str());

    const auto start = m.start;
    const bool opened = m.now == event::opening;
    m = {};
    m.waits_for_button = opened ? start : 0;
}

}  // namespace

bool menu_speed::g_timing = false;

int64_t menu_speed::begin()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

void menu_speed::part(const char *name, int64_t start)
{
    if (g_measure.now == event::none) {
        return;
    }
    const auto time = (begin() - start) * 1'000'000 / g_frequency;
    for (auto &p : g_measure.parts) {
        if (p.name == nullptr || p.name == name) {
            p.name = name;
            p.longest = std::max(p.longest, time);
            return;
        }
    }
}

void menu_speed::frame()
{
    if (!g_timing) {
        return;
    }
    const auto time = now();
    g_last_length = g_last_frame != 0 ? time - g_last_frame : 0;
    g_last_frame = time;

    auto &m = g_measure;
    if (m.now == event::none) {
        return;
    }
    const int index = menu_index();
    m.slowest = std::max(m.slowest, g_last_length);
    if (m.picture == 0 && index >= 0) {
        m.picture = time;
    }
    if (index < 0 || (index != TRANSITION && m.picture != 0)) {
        end_event(time);
        g_last_frame = now();  // without the writing
    } else if (time - m.start > 10'000'000) {
        log_line("given up after 10 s, page %d", index);
        m = {};
    }
}

namespace {

// ---------------------------------------------------------------------------------------------
// Animations of the old panels

constexpr uint32_t UPDATE_ANIMATION = 0x00628A40;

struct transition_t {
    int64_t start = 0;
    int steps = 0;
    uint8_t buttons[16]{};
    bool active = false;
};
transition_t g_transition;

// To the last picture and then to its end, two steps like in the game
void finish(uint32_t animation)
{
    if (animation == 0 || !mem<bool>(animation + 0x2D) || mem<int>(animation + 0x28) != 0 || mem<bool>(animation + 0x2C)) {
        return;  // not running or repeated for ever
    }
    mem<float>(animation + 0x18) = mem<float>(animation + 0x20) - 0.001f;
    for (int i = 0; i < 3 && mem<bool>(animation + 0x2D); ++i) {
        tcall<void>(UPDATE_ANIMATION, animation, 0.01f);
    }
}

bool may_finish(uint32_t self)
{
    auto &t = g_transition;
    const auto system = mem<uint32_t>(self + 0x2C);
    const auto passed = now() - t.start;
    ++t.steps;

    // Buttons as the menu saw them last, one bit each
    const auto &held = mem<uint8_t[16]>(system + 0x18);
    const bool same = std::memcmp(held, t.buttons, sizeof(held)) == 0;
    std::memcpy(t.buttons, held, sizeof(held));

    if (mem<int>(self + 0x48) == OPENING) {
        // The button that opened the menu must be over for it before the first page listens. One change is seen per step.
        return passed >= g_open_time && t.steps > 2 && (same || passed > g_open_time + 100'000);
    }
    if (mem<int>(self + 0x48) >= CLOSING) {
        // Neither should the hero jump because of the button that closed it
        const bool any = std::any_of(std::begin(held), std::end(held), [](uint8_t b) { return b != 0; });
        return passed >= g_page_time && (!any || passed > g_page_time + 120'000);
    }
    return passed >= g_page_time;
}

void __fastcall transition_update(uint32_t self, uint32_t, float dt)
{
    if (g_fast && g_transition.active && may_finish(self)) {
        // Number 3 only blinks. New ones may be started by the original, they end in the next step.
        for (const uint32_t offset : {0x30u, 0x34u, 0x38u, 0x40u, 0x44u}) {
            finish(mem<uint32_t>(self + offset));
        }
    }
    tcall<void>(0x0061C680, self, dt);
}

void __fastcall transition_activate(uint32_t self, uint32_t)
{
    const auto start = now();
    const int kind = mem<int>(self + 0x48);
    if (menu_speed::g_timing && kind != OPENING) {
        start_event(kind >= CLOSING ? event::closing : event::page, kind, start);
    }
    {
        const menu_speed::scope time{"start of the page"};
        tcall<void>(0x006392B0, self);
    }
    g_transition = {};
    g_transition.start = start;
    g_transition.active = true;
    std::memcpy(g_transition.buttons, &mem<uint8_t>(mem<uint32_t>(self + 0x2C) + 0x18), sizeof(g_transition.buttons));
}

// ---------------------------------------------------------------------------------------------
// Search for controllers

constexpr uint32_t INPUT = 0x00965DDC;         // own object of the search
constexpr uint32_t CHANGED = 0x00965950;       // bool, behind the critical section
constexpr uint32_t SECTION_ADDRESS = 0x009618F4;
constexpr uint32_t NAMES = 0x00965C68;         // of the ten devices seen last
constexpr uint32_t NAME_SIZE = 0x25;

HANDLE g_wake = nullptr;
std::atomic<bool> g_searching{false};
std::atomic<bool> g_first{false};

void set_changed(bool value)
{
    auto *section = &mem<CRITICAL_SECTION>(SECTION_ADDRESS);
    EnterCriticalSection(section);
    mem<bool>(CHANGED) = value;
    LeaveCriticalSection(section);
}

DWORD WINAPI search_thread(void *)
{
    while (true) {
        WaitForSingleObject(g_wake, g_searching ? 1000 : INFINITE);
        if (!g_searching) {
            continue;
        }
        const bool first = g_first.exchange(false);
        const auto input = var<uint32_t>(INPUT);
        if (first) {
            tcall<void>(0x00821490, input, 0);
        }
        tcall<void>(0x00821490, input, 1);  // Input::reset_devices
        bool changed = false;
        for (uint32_t i = 0; i < 10; ++i) {
            auto *known = &mem<char>(NAMES + i * NAME_SIZE);
            const char *name = tcall<const char *>(0x0081FD40, input, i);
            if (name != nullptr && std::strncmp(known, name, NAME_SIZE) != 0) {
                std::snprintf(known, NAME_SIZE, "%s", name);
                changed = true;
            }
        }
        // As in the game, the first look only learns what is there
        if (changed && !first && g_searching) {
            set_changed(true);
        }
    }
}

// 0x00582AD0: the first page of the pause menu and the main menu
void __cdecl start_search()
{
    if (g_searching) {
        return;
    }
    if (var<uint32_t>(INPUT) == 0) {
        auto *memory = reinterpret_cast<void *(__cdecl *)(uint32_t)>(0x00822046)(0x129E8);
        if (memory == nullptr) {
            return;
        }
        const auto input = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(memory));
        tcall<void>(0x0081F9A0, input);
        tcall<void>(0x00821800, input, var<HWND>(0x009874C4));
        var<uint32_t>(INPUT) = input;
    }
    set_changed(false);
    g_first = true;
    g_searching = true;
    SetEvent(g_wake);
}

// 0x00582A30: the thread ends its search alone
void __cdecl stop_search()
{
    g_searching = false;
}

// 0x00582BB0: in every picture of a menu
void __cdecl use_changes()
{
    if (!mem<bool>(CHANGED)) {
        return;
    }
    set_changed(false);
    reinterpret_cast<bool(__cdecl *)(const char *, void *)>(0x005A6880)(&mem<const char>(0x0088E640), nullptr);
    tcall<void>(0x00821490, var<uint32_t>(0x00987948), 1);
    reinterpret_cast<void(__cdecl *)()>(0x005828B0)();
}

bool install_search()
{
    using modern_ini::bytes_match;
    constexpr uint8_t START[] = {0x6A, 0xFF, 0x68, 0x6B, 0x27, 0x83, 0x00, 0x64, 0xA1};
    constexpr uint8_t STOP[] = {0xA1, 0x5C, 0x5C, 0x96, 0x00, 0x56, 0x50, 0xFF, 0x15};
    constexpr uint8_t USE[] = {0x53, 0x68, 0xF4, 0x18, 0x96, 0x00, 0xFF, 0x15};
    if (!bytes_match(0x00582AD0, START, sizeof(START)) || !bytes_match(0x00582A30, STOP, sizeof(STOP)) ||
        !bytes_match(0x00582BB0, USE, sizeof(USE))) {
        return false;
    }
    g_wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (g_wake == nullptr) {
        return false;
    }
    const auto thread = CreateThread(nullptr, 0, search_thread, nullptr, 0, nullptr);
    if (thread == nullptr) {
        CloseHandle(g_wake);
        return false;
    }
    CloseHandle(thread);
    SET_JUMP(0x00582AD0, start_search);
    SET_JUMP(0x00582A30, stop_search);
    SET_JUMP(0x00582BB0, use_changes);
    return true;
}

// ---------------------------------------------------------------------------------------------
// Only for the measurement

void __fastcall check_pause(uint32_t self, uint32_t)
{
    const auto start = now();
    const auto ticks = menu_speed::begin();
    const bool closed = menu_index() < 0;
    tcall<void>(0x00629F80, self);
    if (closed && menu_index() >= 0) {
        start_event(event::opening, OPENING, start);
        menu_speed::part("pausing the game", ticks);
    }
}

void __fastcall first_page(uint32_t self, uint32_t)
{
    const menu_speed::scope time{"first page"};
    tcall<void>(0x006302D0, self);
}

void __cdecl timed_start_search()
{
    const menu_speed::scope time{"search for controllers"};
    reinterpret_cast<void(__cdecl *)()>(0x00582AD0)();
}

void __cdecl timed_stop_search()
{
    const menu_speed::scope time{"end of the search for controllers"};
    reinterpret_cast<void(__cdecl *)()>(0x00582A30)();
}

void __fastcall button_press(uint32_t self, uint32_t, int button, int player)
{
    auto &m = g_measure;
    const int index = menu_index();
    if (m.now != event::none && index == TRANSITION) {
        ++m.ignored;
    } else if (m.waits_for_button != 0 && index == FIRST_PAGE) {
        log_line("first accepted button 0x%x, %s ms after opening", static_cast<unsigned>(button), ms(now() - m.waits_for_button).c_str());
        m.waits_for_button = 0;
    }
    tcall<void>(0x00618FC0, self, button, player);
}

bool is_call(uint32_t address, uint32_t target)
{
    int32_t distance = 0;
    std::memcpy(&distance, &mem<uint8_t>(address + 1), 4);
    return mem<uint8_t>(address) == 0xE8 && address + 5 + static_cast<uint32_t>(distance) == target;
}

void install_timing()
{
    if (is_call(0x00641604, 0x00629F80)) {
        REDIRECT(0x00641604, check_pause);
    }
    if (mem<uint32_t>(0x00893F64) == 0x006302D0) {
        set_vfunc(0x00893F64, first_page);
    }
    if (is_call(0x00630356, 0x00582AD0)) {
        REDIRECT(0x00630356, timed_start_search);
    }
    for (const uint32_t address : {0x00639960u, 0x00639A92u}) {
        if (is_call(address, 0x00582A30)) {
            REDIRECT(address, timed_stop_search);
        }
    }
    if (mem<uint32_t>(0x00893E38) == 0x00618FC0) {
        set_vfunc(0x00893E38, button_press);
    }
}

}  // namespace

void menu_speed::read_times()
{
    g_open_time = std::clamp(modern_ini::get_int(SECTION, "OpenMs", 30), 0, 1000) * 1000;
    g_page_time = std::clamp(modern_ini::get_int(SECTION, "PageMs", 110), 0, 1000) * 1000;
}

void menu_speed_patch()
{
    g_fast = modern_ini::get_int(SECTION, "FastPause", 1) != 0;
    menu_speed::g_timing = modern_ini::get_int(SECTION, "Timing", 0) != 0;
    if (!g_fast && !menu_speed::g_timing) {
        return;
    }
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    g_frequency = frequency.QuadPart;
    menu_speed::read_times();

    const bool known = mem<uint32_t>(0x00894008) == 0x0061C680 && mem<uint32_t>(0x00894014) == 0x006392B0;
    if (known) {
        set_vfunc(0x00894008, transition_update);
        set_vfunc(0x00894014, transition_activate);
    }
    const bool search = g_fast && install_search();
    if (menu_speed::g_timing) {
        install_timing();
    }
    log_line("quick pause menu %s, transitions %s, controllers in the background %s, measurement %s", g_fast ? "on" : "off",
             known ? "known" : "unknown code", search ? "yes" : "no", menu_speed::g_timing ? "on" : "off");
}
