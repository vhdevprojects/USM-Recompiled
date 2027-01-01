#include "start_wish.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "controller_ini.h"
#include "func_wrapper.h"
#include "utility.h"

namespace {

constexpr uint32_t STEP = 0x005D70B8;
constexpr uint32_t RECENT = 0x00573640;  // the savegame "continue" takes
constexpr uint32_t START_TABLE = 0x00894648;
constexpr uint32_t LIST_TABLE = 0x008946F8;

int g_slot = -1;       // -1 = the latest one
bool g_wanted = false;
float g_waited = 0;
float g_calm = 0;
uint32_t g_original_step = 0;

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

void log_line(const char *text)
{
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
        std::fprintf(file, "%10lu [Start] %s\n", GetTickCount(), text);
        std::fclose(file);
    }
}

uint32_t save_games()
{
    const auto game = mem<uint32_t>(0x009682E0);
    return game != 0 ? mem<uint32_t>(game + 0xC0) : 0;
}

int __fastcall recent(uint32_t saves, uint32_t)
{
    if (g_wanted && g_slot >= 0 && mem<bool>(saves + 0x4BC + static_cast<uint32_t>(g_slot))) {
        return g_slot;
    }
    return reinterpret_cast<int(__fastcall *)(uint32_t, uint32_t)>(RECENT)(saves, 0);
}

uint32_t main_menu()
{
    const auto system = mem<uint32_t>(0x00937B20);
    if (system == 0 || !reinterpret_cast<bool(__fastcall *)(uint32_t, uint32_t)>(0x0060C230)(system, 0)) {
        return 0;
    }
    const auto menus = mem<uint32_t>(system + 4);
    const auto index = mem<int>(system + 0xC);
    return menus != 0 && index >= 0 && index < 5 ? mem<uint32_t>(menus + static_cast<uint32_t>(index) * 4) : 0;
}

void advance(float seconds)
{
    g_waited += seconds;
    const auto saves = save_games();
    if (saves != 0 && mem<bool>(saves + 0x4C2)) {  // loading has begun
        g_wanted = false;
        log_line("the savegame is being loaded");
        return;
    }
    if (g_waited > 60) {
        g_wanted = false;
        log_line("no savegame could be loaded, the menu stays");
        return;
    }
    const auto menu = main_menu();
    if (menu == 0 || saves == 0) {
        return;
    }
    if (mem<uint32_t>(menu) == START_TABLE) {
        reinterpret_cast<void(__fastcall *)(uint32_t, uint32_t, int)>(mem<uint32_t>(mem<uint32_t>(menu) + 0x38))(menu, 0, 0);
        return;
    }
    // The list has to stand still, the savegames have to be read
    const auto a = mem<uint32_t>(menu) == LIST_TABLE ? mem<uint32_t>(menu + 0xE4) : 0;
    const auto b = a != 0 ? mem<uint32_t>(menu + 0xE8) : 0;
    const bool is_free = b != 0 && !mem<bool>(a + 0x2D) && !mem<bool>(b + 0x2D) && mem<int>(0x0098481C) == 0;
    g_calm = is_free ? g_calm + seconds : 0;
    if (g_calm < 0.5f || recent(saves, 0) < 0) {
        return;
    }
    g_calm = -5;  // once more if nothing happens
    mem<int16_t>(menu + 0x104) = 0;
    reinterpret_cast<void(__fastcall *)(uint32_t, uint32_t, int)>(0x006236C0)(menu, 0, 0);
}

void __fastcall step(uint32_t self, uint32_t, float seconds)
{
    reinterpret_cast<void(__fastcall *)(uint32_t, uint32_t, float)>(g_original_step)(self, 0, seconds);
    if (g_wanted) {
        advance(seconds);
    }
}

bool calls(uint32_t address, uint32_t target)
{
    return mem<uint8_t>(address) == 0xE8 && address + 5 + mem<uint32_t>(address + 1) == target;
}

}  // namespace

void start_wish_patch()
{
    char wish[32]{};
    GetEnvironmentVariableA("USM_START", wish, sizeof(wish));
    SetEnvironmentVariableA("USM_START", nullptr);  // not for the process that comes after this one
    const bool load = std::strncmp(wish, "load:", 5) == 0 && wish[5] >= '0' && wish[5] <= '2' && wish[6] == '\0';
    if (!load && std::strcmp(wish, "continue") != 0) {
        return;
    }
    if (mem<uint8_t>(STEP) != 0xE8 || !calls(0x0057F583, RECENT) || !calls(0x0057F5DA, RECENT)) {
        log_line("unexpected code, the menu stays");
        return;
    }
    g_slot = load ? wish[5] - '0' : -1;
    g_wanted = true;
    g_original_step = STEP + 5 + mem<uint32_t>(STEP + 1);
    REDIRECT(STEP, step);
    REDIRECT(0x0057F583, recent);
    REDIRECT(0x0057F5DA, recent);
    log_line(wish);
}
