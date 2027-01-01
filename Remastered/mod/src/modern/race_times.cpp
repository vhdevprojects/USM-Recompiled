#include "race_times.h"

#include "controller_ini.h"
#include "script_manager.h"
#include "script_object.h"
#include "string_hash.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>

// A race keeps its times in one object of its script: ultimate, gold, silver, bronze in seconds. Everything reads them from there, the
// list before the start as well as the medals behind it. They are exchanged in memory as soon as the script of a race is loaded, so
// the package on the disk stays as it is. The table comes from work/helper/v092/races/times.js: the ways between the gates of
// each race with the speeds measured in the game, once with the moves of the original and once with the new ones.

namespace {

template <typename T>
T &mem(uint32_t address) { return *reinterpret_cast<T *>(address); }

struct race_t {
    float x, z;  // start
    float before[4], after[4];
};
#include "race_times.inc"

struct {
    bool enabled = true;
    bool log = false;
    uint32_t done = 0;
} g;

void log_line(const char *format, ...)
{
    if (!g.log) {
        return;
    }
    char text[300];
    va_list list;
    va_start(list, format);
    std::vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a"); file != nullptr) {
        std::fprintf(file, "%10lu [Races] %s\n", static_cast<unsigned long>(GetTickCount()), text);
        std::fclose(file);
    }
}

bool same(const float (&a)[4], const float *b)
{
    return std::equal(std::begin(a), std::end(a), b, [](float x, float y) { return std::abs(x - y) < 0.02f; });
}

bool readable(uint32_t address, uint32_t bytes)
{
    if (address < 0x10000 || (address & 3) != 0) {
        return false;
    }
    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQuery(reinterpret_cast<const void *>(address), &info, sizeof(info)) == 0 || info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) {
        return false;
    }
    return address + bytes <= reinterpret_cast<uint32_t>(info.BaseAddress) + info.RegionSize;
}

// A race begins with its number and the start, the times stand 52 bytes behind it
const race_t *fits(uint32_t race)
{
    for (const auto &r : RACES) {
        if (std::abs(mem<float>(race + 4) - r.x) < 1 && std::abs(mem<float>(race + 12) - r.z) < 1 && same(r.before, &mem<float>(race + 52))) {
            return &r;
        }
    }
    return nullptr;
}

bool exchanged(uint32_t race)
{
    return std::any_of(std::begin(RACES), std::end(RACES), [race](const race_t &r) {
        return std::abs(mem<float>(race + 4) - r.x) < 1 && std::abs(mem<float>(race + 12) - r.z) < 1 && same(r.after, &mem<float>(race + 52));
    });
}

void exchange(uint32_t race, uint32_t place)
{
    const auto *r = fits(race);
    std::copy(std::begin(r->after), std::end(r->after), &mem<float>(race + 52));
    g.done = race;
    log_line("race at %.0f %.0f (place %u): %.2f %.2f %.2f %.2f instead of %.2f %.2f %.2f %.2f", static_cast<double>(r->x), static_cast<double>(r->z), static_cast<unsigned>(place),
             static_cast<double>(r->after[0]), static_cast<double>(r->after[1]), static_cast<double>(r->after[2]), static_cast<double>(r->after[3]), static_cast<double>(r->before[0]),
             static_cast<double>(r->before[1]), static_cast<double>(r->before[2]), static_cast<double>(r->before[3]));
}

bool look_at(uint32_t race, uint32_t place)
{
    if (!readable(race, 80)) {
        return false;
    }
    if (exchanged(race)) {
        g.done = race;
        return true;
    }
    if (fits(race) == nullptr) {
        return false;
    }
    exchange(race, place);
    return true;
}

}  // namespace

void race_times::step()
{
    if (!g.enabled) {
        return;
    }
    auto *script = script_manager::find_object(string_hash{"_trick_race"});
    static bool s_there = false;
    if ((script != nullptr) != s_there) {
        s_there = script != nullptr;
        log_line("script %s, %d bytes of variables", s_there ? "there" : "gone", s_there ? script->get_static_data_size() : 0);
    }
    if (script == nullptr || script->get_static_data_buffer() == nullptr) {
        g.done = 0;
        return;
    }
    const auto values = reinterpret_cast<uint32_t>(script->get_static_data_buffer());
    const auto count = static_cast<uint32_t>(script->get_static_data_size()) / 4;
    if (g.done != 0 && readable(g.done, 80) && fits(g.done) != nullptr) {
        exchange(g.done, 0);  // read again from the disk after a new start
        return;
    }
    if (g.done != 0 && readable(g.done, 80) && exchanged(g.done)) {
        return;
    }
    g.done = 0;
    static int s_turn = 0;
    if (++s_turn % 6 != 0) {
        return;  // the search costs about a millisecond
    }
    for (uint32_t i = 0; i < count && g.done == 0; ++i) {
        const auto first = mem<uint32_t>(values + i * 4);
        if (look_at(first, i * 4)) {
            return;
        }
        for (uint32_t k = 0; k < 24 && readable(first + k * 4, 4); ++k) {
            if (look_at(mem<uint32_t>(first + k * 4), i * 4 + k * 1000)) {
                return;
            }
        }
    }
}

void race_times_patch()
{
    const auto on = [](const char *key) { return modern_ini::get_int("SpiderMoves", key, 1) != 0; };
    g.enabled = on("Enabled") && on("RaceTimes") && (on("Dive") || on("Sprint") || on("WebLoop"));
    g.log = modern_ini::get_int("SpiderMoves", "Log", 0) != 0;
}
