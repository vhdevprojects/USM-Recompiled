#pragma once

#include <cstdint>

// Side jobs of the players: text files mods\jobs\<id>\job.ini or mods\<mod>\jobs\<id>\job.ini, see JOBS-FORMAT.md and job_file.h.
// They run like the jobs of side_jobs.cpp and never at the same time as one of them, a mission, a race or a crime. Counters:
// usm_custom_jobs.ini, nothing is written into the savegame. Settings: usm_modern.ini, section [CustomJobs].
// Has to be installed after side_jobs.cpp, gang_boss.cpp and storm_race.cpp, whose hooks it continues.
extern void custom_jobs_patch();

// The world is about to be unloaded
extern void custom_jobs_on_level_unload();

// For side_jobs.cpp, which answers for both: true while no custom job is loaded, offered or runs
extern bool custom_jobs_idle();
extern bool custom_jobs_running();              // accepted and not over yet
extern bool custom_jobs_own(uint32_t entity);   // a person of a custom job, has to be left alone

// Places for the minimap and the map in world coordinates (x, z): the nearest jobs that are open, during a job only what has to be
// done now. Result: number of places
constexpr int CUSTOM_JOB_MARKERS = 12;
extern int custom_jobs_markers(float (&places)[CUSTOM_JOB_MARKERS][2]);
