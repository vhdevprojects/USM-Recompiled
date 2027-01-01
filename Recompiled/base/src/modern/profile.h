#pragma once

#include <windows.h>

#include <cstdint>

// Where does the time of a picture go? [Render] Profile=1 writes a table to usm_modern.log every 5 seconds and the
// slowest pictures one by one. Costs one comparison per place while it is off.
namespace profile {

enum section_t {
    P_FRAME,      // from picture to picture
    P_STREAM,     // loading of districts and figures (0x00558D20)
    P_TEXTURE,    // creating textures, part of P_STREAM
    P_GAME,       // game::frame_advance without P_WORLD
    P_WORLD,      // world_dynamics_system::frame_advance: figures, traffic, physics
    P_TERRAIN,    // choice of the districts, part of P_WORLD
    P_RENDER,     // building the lists of a picture (0x0054E1B0)
    P_CITY,       // simplified city, part of P_RENDER
    P_SEND,       // sending the lists to Direct3D (nglListSend)
    P_LOOK,       // picture style, part of P_SEND
    P_SHADOWS,    // shadow maps, part of P_LOOK
    P_PARTS,      // collecting the parts for the shadow maps, part of P_SEND
    P_PRESENT,    // waiting for the graphics card or the screen
    P_LIMIT,      // waiting because of FpsLimit
    P_COUNT
};

enum counter_t { C_DRAWS, C_STATES, C_CONSTANTS, C_TEXTURES, C_COUNT };

extern bool g_active;
extern uint32_t g_counters[C_COUNT];

inline void count(counter_t which)
{
    ++g_counters[which];
}

extern int64_t begin();
extern void end(section_t section, int64_t start);
extern void add_note(const char *text, int64_t start);  // names the longest single step of a slow picture
extern void frame();                                    // after Present

struct scope {
    explicit scope(section_t s) : section(s), start(g_active ? begin() : 0) {}
    ~scope()
    {
        if (start != 0) {
            end(section, start);
        }
    }
    scope(const scope &) = delete;
    scope &operator=(const scope &) = delete;

    section_t section;
    int64_t start;
};

}  // namespace profile

extern void profile_patch();
