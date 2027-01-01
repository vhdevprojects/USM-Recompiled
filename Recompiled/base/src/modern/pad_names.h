#pragma once

#include "prompt_glyphs.h"

#include <string>

// Name of a button ("cross", "l2", "options", ...) on the given pad in the language of the game: "CROSS", "A" or "B",
// "L2", "LT" or "ZL". Unknown names come back in capital letters.
extern const char *pad_button_name(const char *button, pad_style style);

// Hints with the names of two pads, such as "Cross / A: OK     L1 / R1: mode", with those of the pad in use only.
// Parts are separated by at least two spaces.
extern std::string pad_hint(const std::string &text);

// The same for a given pad
extern std::string pad_hint(const std::string &text, pad_style style);
