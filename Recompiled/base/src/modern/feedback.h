#pragma once

#include "pad_effects.h"

// Watches the player for events worth a vibration. Only reads game data, installs no hooks.

struct feedback_settings {
    // Strengths, 0 = off, 1 = normal
    float hit = 1.0f;
    float landing = 1.0f;
    float web = 1.0f;
    float swing = 1.0f;
};

struct feedback_input {
    double now = 0.0;
    bool menu = false;
    bool vibration = false;  // false: disabled in the savegame or in the ini file
    bool web_shoot = false;  // buttons held
    bool attack = false;
};

// To be called once per simulation step on the game thread.
extern void feedback_step(const feedback_settings &settings, const feedback_input &input, pad_mixer &mixer);
