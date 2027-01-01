#pragma once

#include <cstdint>

// Small jobs in the open city: a passer-by waves, the player talks to him and helps. Settings: usm_modern.ini, section
// [SideJobs]. Figures, props and movements are the ones of the game; nothing is written into the savegame.
extern void side_jobs_patch();

// The world is about to be unloaded (game.cpp). Takes the figures and packs of a job away before that.
extern void side_jobs_on_level_unload();

// For other modules that move passers-by (city_people.*): true if this entity belongs to a job and has to be left alone.
extern bool side_jobs_owns(const void *entity);

// True from the moment the player has accepted a job until it is over
extern bool side_jobs_running();

// True while no job is loaded, offered or runs (storm_race.cpp)
extern bool side_jobs_idle();

// Test help ([People] TestProps): a man with a pizza box in his hands at this point of the ground, until it is called with
// false. Call it in every step. Returns the entity as soon as he stands there, 0 = not yet or not possible now.
extern uint32_t side_jobs_show_pizza(bool wanted, const float (&ground)[3], float yaw);
