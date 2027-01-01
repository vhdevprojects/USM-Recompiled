#pragma once

#include "pad_reports.h"

// Turns game events into motor strength, trigger resistance and light bar colour.
// No dependency on the game or Windows, so it can be tested on its own. Not thread safe.

enum class pad_hero { none, spider_man, venom, parker };

struct pad_effect_settings {
    int trigger_strength = 3;  // 0 = off, 1 .. 8
    bool light_bar = true;
    float light_brightness = 1.0f;
    bool improved_rumble = false;  // DualSense, see pad_output
    // Which trigger is bound to what
    bool swing_left = false;
    bool swing_right = true;
    bool shoot_left = true;
    bool shoot_right = false;
};

// What the player is doing at the moment
struct pad_scene {
    bool gameplay = false;  // false in menus, cutscenes and while loading
    bool swinging = false;
    pad_hero hero = pad_hero::none;
    float health = -1.0f;  // 0 .. 1, negative = unknown
};

class pad_mixer
{
public:
    // Both strengths 0 .. 1, fades out over the given time
    void pulse(double now, float strong, float weak, double seconds);

    // Lasting vibration, has to be repeated with every step and ends on its own otherwise
    void hold(double now, float strong, float weak);

    void hurt(double now) { m_hurt = now; }

    void set_scene(const pad_scene &scene) { m_scene = scene; }

    // game_rumble: strength wanted by the game itself, both motors
    // vibration: master strength, 0 = off, 1 = normal, more = stronger. alive: false when the game no longer reports.
    pad_output render(double now, const pad_effect_settings &settings, float game_rumble, float vibration,
                      bool alive) const;

private:
    struct pulse_t {
        double start = -1000.0;
        double seconds = 0.0;
        float strong = 0.0f;
        float weak = 0.0f;
    };

    static constexpr double HOLD_SECONDS = 0.1;

    pulse_t m_held{};
    pulse_t m_pulses[8];
    int m_next = 0;
    double m_hurt = -1000.0;
    pad_scene m_scene{};
};
