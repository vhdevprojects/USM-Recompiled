#pragma once

#include <cstdint>

// Unused material of the original game: street vendors with their stands (script ca05_venders, 351 places), recorded
// voices of passers-by and vendors, thoughts of Spider-Man about landmarks. Part of city_people.*, settings in the
// section [People] of usm_modern.ini.
namespace city_voices {

struct settings {
    float vendors = 0.4f;   // share of the small street scenes of the game that become a vendor, 0 = never
    bool voices = true;
    float pause = 15;       // seconds between two voices of passers-by
    bool landmarks = true;
    bool log = false;
};

struct moment {
    uint32_t hero;
    float at[3];
    bool spider;            // Spider-Man in his suit
    bool standing;          // on the ground, not moving
    bool mission;
};

bool install(const settings &wanted);
void step(const moment &now, float dt);

// Voice of a passer-by that sees Spider-Man. False: nothing was said.
bool sees_hero(uint32_t actor, bool woman, float distance);
// Talks to somebody else or into the phone
bool chats(uint32_t actor, bool woman, float distance);

// The script of a small street scene (moving passers-by, vehicles, vendors) runs. It is no mission.
bool is_street_scene(const char *script);

}  // namespace city_voices
