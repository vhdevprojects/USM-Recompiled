#pragma once

// City streaming beyond the limits of the original, called from patch_draw_distance (render.cpp).
struct district_options {
    int slots;               // districts loaded at once, 8 = original
    float look_ahead_max;    // m, the point of the search is moved no further than this
    float keep;              // m, loaded districts count as this much nearer, against changing back and forth
    float look_ahead;        // seconds of movement the streaming looks ahead, 0 = original
    float box_distance;      // hide the boxes of the simplified city up to here inside loaded districts, 147 = original
    bool log;
};

constexpr int DISTRICT_SLOTS_ORIGINAL = 8;
constexpr int DISTRICT_SLOTS_MAX = 20;

constexpr int DISTRICT_EXTRA_MAX = 16;

// Districts in view beyond the 9 the game has room for, collected since the counter was cleared (popin.cpp)
extern "C" {
extern unsigned char *modern_districts_extra[DISTRICT_EXTRA_MAX];
extern int modern_districts_extra_count;
}

// Returns the number of district slots the memory map may be raised to.
extern int districts_patch(const district_options &options, void (*log)(const char *format, ...));
