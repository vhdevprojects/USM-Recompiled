#pragma once

// Free races against Johnny Storm on the four courses of PK_LM_FREE_STORM_RACES, which the original game never offers.
// They open after the five races of the story, can be repeated and have a best time per savegame slot (usm_storm.ini).
// The savegame is only read. Settings: usm_modern.ini, section [StormRace].
extern void storm_race_patch();

// The world is about to be unloaded (game.cpp). Takes Johnny and the packs away before that.
extern void storm_race_on_level_unload();

// Places for the map and the minimap in world coordinates (x, z): the starts, during a race only the next mark.
// Result: number of places, 0 = nothing to show
extern int storm_race_markers(float (&places)[4][2]);

// Johnny during a race, for the minimap
extern bool storm_race_rival(float &x, float &z);

// True while a race is loaded, runs or shows its result
extern bool storm_race_is_active();

// For rewards.cpp (costumes). Kept in usm_storm.ini, per savegame slot, also for the slot of suits::look_at_slot().
namespace storm_race {

int wins();            // all free races won against Johnny, never goes down
int wins(int course);  // one course, 0..3 in the order of PK_LM_FREE_STORM_RACES
bool is_available();   // false: switched off or not installed, nothing can be won and wins() is 0

}  // namespace storm_race
