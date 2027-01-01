#pragma once

// Random crimes and chases in the open city. The scripts, places and enemies are the ones of the game ("shenanigans"
// of CITY_ARENA); this part chooses them, announces them in the HUD and counts. Only shared script variables are
// written, they are not part of a savegame. Settings: usm_modern.ini, section [Crimes]. Plan: work\crimes\PLAN.md.
extern void crimes_patch();

// For side_jobs.cpp: no new crime starts while it is held. idle = no crime runs, loads or is looked for right now.
extern void crimes_set_hold(bool hold);
extern bool crimes_idle();
