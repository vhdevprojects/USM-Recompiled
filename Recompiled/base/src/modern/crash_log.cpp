// Guard for the list of visible figures and cars, and a report of every crash.
//
// wds_render_manager::render_data_entities (0x00547250) picks the visible ones out of up to 750 collected entities, puts
// them in a buffer of 400 entries of 28 bytes and draws them. The original does not look whether the buffer is full. Entry
// 401 lands on the counter behind it, and the loop then draws whatever lies in the memory after that.
// Crash of 27 December during a car chase at 0x0054797D: the dump shows exactly 401 visible of 615 collected.
// Here the visible ones go to a list with room for all of them.

#include "crash_log.h"

#include "controller_ini.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

constexpr uint32_t ORIGINAL_VISIBLE = 400;
constexpr uint32_t MAX_COLLECTED = 750;  // room in the list at 0x0095C7B8
constexpr uint32_t CODE_BEGIN = 0x00401000;
constexpr uint32_t CODE_END = 0x0086F000;
constexpr uint32_t DATA_END = 0x0095B000;

struct range {
    uint32_t begin = 0;
    uint32_t end = 0;
    [[nodiscard]] bool has(uint32_t address) const { return address >= begin && address < end; }
};
range g_dll;

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Crash] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

bool readable(uint32_t address, uint32_t size)
{
    MEMORY_BASIC_INFORMATION info{};
    if (address < 0x10000 || VirtualQuery(reinterpret_cast<const void *>(address), &info, sizeof(info)) == 0 ||
        info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
        return false;
    }
    return address + size <= reinterpret_cast<uint32_t>(info.BaseAddress) + info.RegionSize;
}

void log_memory(const char *name, uint32_t address)
{
    if (!readable(address, 48)) {
        log_line("  %s %08X: not readable", name, address);
        return;
    }
    const auto *m = reinterpret_cast<const uint32_t *>(address);
    log_line("  %s %08X: %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X", name, address, m[0], m[1], m[2], m[3], m[4],
             m[5], m[6], m[7], m[8], m[9], m[10], m[11]);
}

//--------------------------------------------------------------------------------------------- visible entities

struct visible {
    uint32_t *entity;
    float scale;  // for the call
    float rank;   // squared distance / squared distance at which it fades out
};
visible g_visible[MAX_COLLECTED];
uint32_t g_max_visible = MAX_COLLECTED;

// The counter behind the buffer of the game. The game sets it to 0 before it collects.
uint32_t &counter(uint8_t *list)
{
    return *reinterpret_cast<uint32_t *>(list + 0x2BC0);
}

extern "C" [[gnu::used]] void __cdecl crash_log_add_visible(uint8_t *list, uint32_t *entity, float scale, float distance_sq)
{
    auto &count = counter(list);
    if (count < MAX_COLLECTED) {
        const float fade_sq = reinterpret_cast<const float *>(0x00921E88)[entity[2] & 0xF];
        g_visible[count++] = {entity, scale, distance_sq / fade_sq};
    }
}

extern "C" [[gnu::used]] void __cdecl crash_log_draw_visible(uint8_t *list)
{
    uint32_t count = std::min(counter(list), MAX_COLLECTED);

    static uint32_t s_most = ORIGINAL_VISIBLE;
    if (count > s_most) {
        s_most = count + 25;  // not a line for every new record
        log_line("%u visible figures and objects of %u, the original has room for %u", count,
                 *reinterpret_cast<const uint32_t *>(*reinterpret_cast<const uint32_t *>(0x0095C7B8) + 0x1770), ORIGINAL_VISIBLE);
    }
    if (count > g_max_visible) {
        // The ones closest to fading out are left out
        std::nth_element(g_visible, g_visible + g_max_visible, g_visible + count,
                         [](const visible &a, const visible &b) { return a.rank < b.rank; });
        count = g_max_visible;
    }

    static int s_reports = 0;
    for (uint32_t i = 0; i < count; ++i) {
        auto *entity = g_visible[i].entity;
        // The game itself has called functions of this entity when it collected it, in this same picture: it can be
        // read without asking Windows, which would take far too long for hundreds of them.
        const uint32_t table = *entity;
        if ((table >= CODE_END && table < DATA_END) || g_dll.has(table)) {
            const auto render = *reinterpret_cast<void(__fastcall *const *)(void *, void *, float)>(table + 0x1AC);
            render(entity, nullptr, g_visible[i].scale);
        } else if (s_reports < 10) {
            ++s_reports;
            log_line("visible figure %u of %u is not one any more, left out", i, count);
            log_memory("figure", reinterpret_cast<uint32_t>(entity));
        }
    }
}

// Instead of 0x00547966..0x00547996, ebx = buffer
[[gnu::naked]] void draw_visible()
{
    asm("push ebx\n\t"
        "call _crash_log_draw_visible\n\t"
        "add esp, 4\n\t"
        "mov eax, dword ptr ds:[0x0095C7B8]\n\t"
        "push 0x00547996\n\t"
        "ret");
}

// Instead of 0x005478DE..0x00547942: [esp + 0x1C] buffer, + 0x24 scale, + 0x28 squared distance, esi = entity.
// Every push moves the next value to + 0x28. The code behind it loads all registers again.
[[gnu::naked]] void add_visible()
{
    asm("push dword ptr [esp + 0x28]\n\t"
        "push dword ptr [esp + 0x28]\n\t"
        "push esi\n\t"
        "push dword ptr [esp + 0x28]\n\t"
        "call _crash_log_add_visible\n\t"
        "add esp, 16\n\t"
        "push 0x00547942\n\t"
        "ret");
}

//--------------------------------------------------------------------------------------------- report

void describe(char (&text)[48], uint32_t address)
{
    if (address >= CODE_BEGIN && address < CODE_END) {
        std::snprintf(text, sizeof(text), "%08X", address);
    } else if (g_dll.has(address)) {
        std::snprintf(text, sizeof(text), "dll+%X", address - g_dll.begin);
    } else {
        std::snprintf(text, sizeof(text), "(%08X)", address);
    }
}

LONG CALLBACK report(EXCEPTION_POINTERS *info)
{
    static std::atomic<int> s_count{0};
    const auto &e = *info->ExceptionRecord;
    const auto &c = *info->ContextRecord;
    if (e.ExceptionCode != EXCEPTION_ACCESS_VIOLATION && e.ExceptionCode != EXCEPTION_ILLEGAL_INSTRUCTION &&
        e.ExceptionCode != EXCEPTION_INT_DIVIDE_BY_ZERO) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    // Tests for readable memory in Windows itself are no crashes
    const bool ours = (c.Eip >= CODE_BEGIN && c.Eip < CODE_END) || g_dll.has(c.Eip) || c.Eip < 0x10000;
    if (!ours || s_count.fetch_add(1) >= 4) {
        return EXCEPTION_CONTINUE_SEARCH;
    }

    char at[48];
    describe(at, c.Eip);
    log_line("code %08lX at %s, %s %08X", e.ExceptionCode, at,
             e.NumberParameters < 2 ? "-" : e.ExceptionInformation[0] == 1 ? "writes" : e.ExceptionInformation[0] == 8 ? "runs" : "reads",
             e.NumberParameters < 2 ? 0 : static_cast<uint32_t>(e.ExceptionInformation[1]));
    log_line("  eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX ebp %08lX esp %08lX", c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi,
             c.Ebp, c.Esp);
    log_memory("ecx", c.Ecx);
    log_memory("esi", c.Esi);
    log_memory("ebx", c.Ebx);

    // The way there: everything on the stack that looks like the place behind a call
    std::string way;
    int found = 0;
    for (uint32_t p = c.Esp & ~3u; found < 40 && p < c.Esp + 0x4000 && readable(p, 4); p += 4) {
        const uint32_t value = *reinterpret_cast<const uint32_t *>(p);
        if (!((value >= CODE_BEGIN + 8 && value < CODE_END) || (g_dll.has(value) && readable(value - 8, 8)))) {
            continue;
        }
        const auto *b = reinterpret_cast<const uint8_t *>(value);
        const bool call = b[-5] == 0xE8 || (b[-2] == 0xFF && (b[-1] & 0x38) == 0x10) || (b[-3] == 0xFF && (b[-2] & 0x38) == 0x10) ||
                          (b[-6] == 0xFF && (b[-5] & 0x38) == 0x10);
        if (call) {
            describe(at, value);
            way += ' ';
            way += at;
            ++found;
        }
    }
    log_line("  from%s", way.c_str());
    return EXCEPTION_CONTINUE_SEARCH;
}

bool known(uint32_t address, const uint8_t *original, uint32_t size)
{
    if (std::memcmp(reinterpret_cast<const void *>(address), original, size) != 0) {
        log_line("0x%08X: unknown code, not guarded", address);
        return false;
    }
    return true;
}

}  // namespace

void crash_log_patch()
{
    HMODULE module = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<const char *>(&crash_log_patch), &module);
    if (module != nullptr) {
        g_dll.begin = reinterpret_cast<uint32_t>(module);
        const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(module);
        g_dll.end = g_dll.begin + reinterpret_cast<const IMAGE_NT_HEADERS *>(g_dll.begin + dos->e_lfanew)->OptionalHeader.SizeOfImage;
    }
    AddVectoredExceptionHandler(1, report);

    constexpr uint8_t DRAW[] = {0x8B, 0x8B, 0xC0, 0x2B, 0x00, 0x00};
    constexpr uint8_t ADD[] = {0x8B, 0x44, 0x24, 0x28, 0x8B, 0x4C, 0x24, 0x38};
    // Both or none: they share the list
    if (modern_ini::get_int("Guard", "VisibleList", 1) != 0 && known(0x00547966, DRAW, sizeof(DRAW)) && known(0x005478DE, ADD, sizeof(ADD))) {
        g_max_visible = static_cast<uint32_t>(std::clamp(modern_ini::get_int("Guard", "MaxVisible", 750), 50, static_cast<int>(MAX_COLLECTED)));
        SET_JUMP(0x00547966, draw_visible);
        SET_JUMP(0x005478DE, add_visible);
    }

    // Entities that are seen from far away (list of the world at +0x98) are added without a real limit: at 750 the game
    // only calls a function for its developers and writes entry 751 over the counter. Now they are skipped (jmp 0x005474F0).
    constexpr uint8_t FULL[] = {0x75, 0x05, 0xE8, 0xE8, 0x60, 0xFF, 0xFF};
    if (known(0x005474C1, FULL, sizeof(FULL))) {
        // Not SET_JUMP: it writes a sixth byte, and 0x005474C8 is still used
        constexpr uint8_t SKIP[] = {0xE9, 0x28, 0x00, 0x00, 0x00};
        std::memcpy(reinterpret_cast<void *>(0x005474C3), SKIP, sizeof(SKIP));
    }
}
