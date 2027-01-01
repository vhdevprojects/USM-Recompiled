#pragma once

#include <cstddef>
#include <string>

struct IDirect3D9;

// Quality presets: usm_modern.ini, section [Quality]. One table (quality.cpp) says what Low, Medium, High and Ultra mean
// for the keys of other sections. A key of the table that is "auto" (or empty) in the ini gets the value of the preset,
// a number is the player's own value and always wins. modern_ini::get_string() asks here, so no module has to know.
namespace quality {

enum level_t { LOW, MEDIUM, HIGH, ULTRA, LEVELS };

struct entry {
    const char *section;
    const char *key;
    const char *values[LEVELS];
    bool restart;  // read at the start only
};

// For the start of a mod: more keys that follow the preset. reload is called after another preset was chosen. The table has to live forever.
void add(const entry *entries, size_t count, void (*reload)());

// The key is in the table and presets are in use (an ini without [Quality] Preset stays exactly as it is)
bool knows(const char *section, const char *key);

// Replaces "auto" and an empty value by the one of the preset. For all other keys the value stays.
void fill(const char *section, const char *key, std::string &value);

// ---- settings page
// What to write for a value: "auto" when it is the one of the preset, so that it follows the preset later on
std::string to_store(const char *section, const char *key, const std::string &value);
bool standard(const char *section, const char *key, std::string &value);

std::string chosen();                    // auto, low, medium, high, ultra, deck or custom
void choose(const std::string &preset);  // custom = back to the own values of this session
bool can_be_custom();
const char *automatic_level();           // what "auto" means on this computer: low, medium, high, ultra or deck
bool deck_offered();                     // this is a Steam Deck, or its preset is in use
bool waits_for_restart();

// ---- render.cpp
// Direct3D exists: checks the first guess about the hardware and writes the result to the ini. Before CreateDevice.
void confirm(IDirect3D9 *d3d);

// The frame rate of the city is still to be measured
bool measuring();

// After every picture while measuring() is true. steps = steps of the simulation since the last call
void picture_shown(int steps);

}  // namespace quality
