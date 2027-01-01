#pragma once

#include <windows.h>

#include <cstdint>

// Quick reaction of the pause menu and a measurement of it in usm_modern.log, [Menu] FastPause and Timing.
namespace menu_speed {

extern bool g_timing;
void read_times();

int64_t begin();                             // ticks of the performance counter
void part(const char *name, int64_t start);  // a step that may take long, name = literal
void frame();                                // after Present

struct scope {
    explicit scope(const char *n) : name(n), start(g_timing ? begin() : 0) {}
    ~scope()
    {
        if (start != 0) {
            part(name, start);
        }
    }
    scope(const scope &) = delete;
    scope &operator=(const scope &) = delete;

    const char *name;
    int64_t start;
};

}  // namespace menu_speed

extern void menu_speed_patch();
