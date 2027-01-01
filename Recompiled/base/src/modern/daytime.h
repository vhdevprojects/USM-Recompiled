#pragma once

// Day and night pass slowly into each other. Settings: usm_modern.ini, section [DayTime].
//
// The game knows four fixed looks: 0 day, 1 night, 2 rain, 3 sunset (0x0091E000). Here they are weighted against each
// other; the sum of the weights is always 1. Everything below may be called at any time, also if the section is
// switched off (then the values follow the fixed look of the game). Main thread only.
namespace daytime {

struct state {
    float hour;        // 0-24
    float night;       // 0-1, 1 = deep night
    float rain;        // 0-1, 1 = heavy rain. Moves slowly, puddles may follow with a delay of their own
    float weights[4];  // day, night, rain, sunset
    int level;         // the strongest look, same as 0x0091E000
    bool frozen;       // mission or cut scene: no time passes
};

const state &now();

// Goes up when a level has loaded, and once more when its first weather is chosen (the one of the savegame or of the
// mission): the ground then has nothing to do with the rain before. 0: no level so far
unsigned level_starts();

// Jumps to an hour (0-24) and lets the time run on from there. No effect during a mission. False if switched off.
bool set_hour(float hour);

// Ends the rain at once, for half an hour at least. Shown with the next set_hour().
void clear_rain();

// Next look in the order of the game: day, night, rain, sunset. False during a mission.
bool next_look();

// Light of its own for a fight, only while a mission or scene holds the time of day: shares of the four looks (sum 1) and
// the strength of the falling rain, reached after so many seconds. False if this file is switched off. It ends with
// end_stage(), when the mission is over or as soon as the game sets a time of day itself.
bool stage(const float (&weights)[4], float rain, float seconds);
void end_stage();

// Colour of a material (4 floats at 0x1C for every time of day), weighted. Valid until the next call.
const float *material_color(const void *material);

// Before a reset of the device
void release();

}  // namespace daytime

extern void daytime_patch();
