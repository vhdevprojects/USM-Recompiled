#include "patch_registry.h"

#include "usm_mod_api.h"

#include "modern/controller_ini.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct entry_t {
    uint32_t address = 0;
    uint32_t size = 0;
    int kind = 0;
    uint32_t target = 0;
    const char *owner = "";
    uint8_t before[6]{};
    bool noted = false;
};

struct range_t {  // .text or .rdata of USM.exe
    uint32_t start = 0;
    bool code = false;
    std::vector<uint8_t> first;  // as at the start
    std::vector<uint8_t> last;   // as at the last compare()
};

SRWLOCK g_lock{};
std::vector<entry_t> g_entries;
std::vector<range_t> g_ranges;
size_t g_compared = 0;  // entries up to here have been taken into account
const char *g_owner = "start";

void add(uint32_t address, int kind, uint32_t size, uint32_t target, const uint8_t *before, bool noted)
{
    entry_t e;
    e.address = address;
    e.size = size;
    e.kind = kind;
    e.target = target;
    e.owner = g_owner;
    e.noted = noted;
    std::memcpy(e.before, before, std::min<size_t>(size, sizeof(e.before)));
    g_entries.push_back(e);
}

const char *kind_name(int kind)
{
    constexpr const char *NAMES[] = {"?", "call", "function", "table", "bytes", "nop", "import"};
    return kind >= 0 && kind < 7 ? NAMES[kind] : NAMES[0];
}

// The compiler of the game fills the space in front of a function with 0x90 or 0xCC, or a return ends right before it.
bool is_function_start(const range_t &range, size_t at)
{
    const auto *b = range.first.data() + at;
    return at >= 3 && (b[-1] == 0x90 || b[-1] == 0xCC || b[-1] == 0xC3 || (b[-3] == 0xC2 && b[-1] == 0) || at % 16 == 0);
}

void compare(range_t &range)
{
    const auto count = range.first.size();
    const auto *now = reinterpret_cast<const uint8_t *>(range.start);
    for (size_t i = g_compared; i < g_entries.size(); ++i) {
        const auto &e = g_entries[i];
        for (uint32_t k = 0; k < e.size; ++k) {
            if (const size_t at = e.address + k - range.start; e.address + k >= range.start && at < count) {
                range.last[at] = now[at];
            }
        }
    }

    const auto changed = [&](size_t i) { return i < count && now[i] != range.last[i]; };
    for (size_t i = 0; i < count; ++i) {
        if (!changed(i)) {
            continue;
        }
        size_t end = i + 1;
        for (size_t k = end; k < end + 3 && k < count; ++k) {  // equal bytes in between belong to it
            if (changed(k)) {
                end = k + 1;
            }
        }

        size_t start = i;
        int kind = USM_PATCH_BYTES;
        uint32_t target = 0;
        // A call or jump whose target lies outside of the game
        const auto leads_away = [&](size_t at) {
            if (at + 5 > count) {
                return false;
            }
            std::memcpy(&target, now + at + 1, 4);
            target += range.start + static_cast<uint32_t>(at) + 5;
            return target >= 0x01000000;
        };
        const size_t back = std::min<size_t>(i, 4);
        bool found = false;
        for (size_t at = i - back; range.code && at <= i && !found; ++at) {
            if ((now[at] == 0xE8 || now[at] == 0xE9) && end <= at + 6 && leads_away(at)) {
                kind = now[at] == 0xE9 ? (is_function_start(range, at) ? USM_PATCH_FUNCTION : USM_PATCH_BYTES)
                                       : (range.first[at] == 0xE8 ? USM_PATCH_CALL : USM_PATCH_BYTES);
                start = at;
                end = std::max(end, at + 5);
                found = true;
            }
        }
        if (!found) {
            target = 0;
            if (!range.code) {
                start &= ~size_t{3};
                end = std::max(end, start + 4);
                std::memcpy(&target, now + start, 4);
                kind = target >= 0x01000000 && end == start + 4 ? USM_PATCH_TABLE : USM_PATCH_BYTES;
            } else if (std::all_of(now + start, now + end, [](uint8_t b) { return b == 0x90; })) {
                kind = USM_PATCH_NOP;
            }
        }
        add(range.start + static_cast<uint32_t>(start), kind, static_cast<uint32_t>(end - start), target, range.last.data() + start, false);
        i = end - 1;
    }
    std::memcpy(range.last.data(), now, count);
}

}  // namespace

extern "C" void usm_patch_note(uint32_t address, int kind, uint32_t size, uint32_t target)
{
    AcquireSRWLockExclusive(&g_lock);
    add(address, kind, size, target, reinterpret_cast<const uint8_t *>(address), true);
    ReleaseSRWLockExclusive(&g_lock);
}

namespace patch_registry {

void set_owner(const char *name)
{
    g_owner = name;
}

const char *owner()
{
    return g_owner;
}

bool wanted()
{
    static const bool on = GetEnvironmentVariableA("USM_PATCH_LIST", nullptr, 0) != 0 || modern_ini::get_int("Debug", "PatchList", 0) != 0;
    return on;
}

void remember_original()
{
    const auto base = reinterpret_cast<const uint8_t *>(GetModuleHandleA(nullptr));
    const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + static_cast<uint32_t>(dos->e_lfanew));
    const auto *section = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        char name[9]{};
        std::memcpy(name, section->Name, 8);
        const bool code = std::strcmp(name, ".text") == 0;
        if (code || std::strcmp(name, ".rdata") == 0) {
            const auto *from = base + section->VirtualAddress;
            const std::vector<uint8_t> bytes(from, from + section->Misc.VirtualSize);
            g_ranges.push_back({reinterpret_cast<uint32_t>(from), code, bytes, bytes});
        }
    }
}

void compare()
{
    AcquireSRWLockExclusive(&g_lock);
    const auto noted = g_entries.size();
    for (auto &range : g_ranges) {
        ::compare(range);
    }
    g_compared = std::max(noted, g_entries.size());
    ReleaseSRWLockExclusive(&g_lock);
}

void write_list()
{
    FILE *file = std::fopen((modern_ini::exe_dir() + "usm_patches.txt").c_str(), "w");
    if (file == nullptr) {
        return;
    }
    AcquireSRWLockShared(&g_lock);
    std::fputs("# Changes of USM.exe in memory, in the order of installation. noted 0 = written past the registry, found by comparing\n"
               "# address|size|kind|target|owner|noted|bytes before\n", file);
    for (const auto &e : g_entries) {
        std::fprintf(file, "%08X|%u|%s|%08X|%s|%d|", static_cast<unsigned>(e.address), static_cast<unsigned>(e.size), kind_name(e.kind),
                     static_cast<unsigned>(e.target), e.owner, e.noted ? 1 : 0);
        for (uint32_t i = 0; i < std::min<uint32_t>(e.size, sizeof(e.before)); ++i) {
            std::fprintf(file, "%02X", e.before[i]);
        }
        std::fputc('\n', file);
    }
    ReleaseSRWLockShared(&g_lock);
    std::fclose(file);
}

}  // namespace patch_registry
