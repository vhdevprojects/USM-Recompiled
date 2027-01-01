#pragma once

#include "prompt_glyphs.h"

#include <string>

// Large city map with fast travel and a waypoint. Settings: usm_modern.ini, section [Travel].
extern void travel_patch();

// Waypoint in world coordinates, false = none set. For the minimap.
extern bool travel_waypoint(float &x, float &z);

// True while the map can be opened with its key, for a hint in the pause menu.
extern bool travel_available();
// Name of the key or button for it
extern std::wstring travel_hint_key(pad_style style);

// True while the fast travel has covered the whole picture. Figures may appear anywhere then.
extern bool travel_covered();

// English name of the destination that is nearest to a place
extern const char *travel_area_near(float x, float z);
