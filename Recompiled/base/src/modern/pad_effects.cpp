#include "pad_effects.h"

#include <algorithm>
#include <cmath>
#include <iterator>

// A motor does not turn below this part of its range. The large one needs more than the small one.
static constexpr float STRONG_START = 0.18f;
static constexpr float WEAK_START = 0.12f;

// A motor needs 30 to 50 ms to reach its speed, with more power at the start it gets there sooner.
static constexpr double KICK_SECONDS = 0.045;
static constexpr float KICK = 1.4f;

static uint8_t to_byte(float value)
{
    return static_cast<uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
}

// level 0 .. 1 -> motor. strength > 1 lifts the weak effects, the strongest ones stay at the limit without being cut.
static uint8_t motor(float level, float strength, float start)
{
    level = std::clamp(level, 0.0f, 1.0f);
    const float value = strength > 1.0f ? 1.0f - std::pow(1.0f - level, strength) : level * strength;
    return value > 0.015f ? to_byte(start + (1.0f - start) * value) : uint8_t{0};
}

void pad_mixer::hold(double now, float strong, float weak)
{
    m_held = {now, HOLD_SECONDS, std::clamp(strong, 0.0f, 1.0f), std::clamp(weak, 0.0f, 1.0f)};
}

void pad_mixer::pulse(double now, float strong, float weak, double seconds)
{
    if (!(seconds > 0.0) || (!(strong > 0.0f) && !(weak > 0.0f))) {
        return;
    }

    m_pulses[m_next] = {now, seconds, std::clamp(strong, 0.0f, 1.0f), std::clamp(weak, 0.0f, 1.0f)};
    m_next = (m_next + 1) % static_cast<int>(std::size(m_pulses));
}

pad_output pad_mixer::render(double now, const pad_effect_settings &settings, float game_rumble, float vibration,
                             bool alive) const
{
    pad_output out{};

    if (alive && vibration > 0.0f) {
        float strong = std::clamp(game_rumble, 0.0f, 1.0f);
        float weak = strong;
        for (const auto &p : m_pulses) {
            const double age = now - p.start;
            if (age >= 0.0 && age < p.seconds) {
                // full strength for the first half, then it fades out
                const auto part = static_cast<float>(age / p.seconds);
                const float level = age < KICK_SECONDS ? KICK : part < 0.5f ? 1.0f : (1.0f - part) / 0.5f;
                strong = std::max(strong, p.strong * level);
                weak = std::max(weak, p.weak * level);
            }
        }

        if (const double age = now - m_held.start; age >= 0.0 && age < m_held.seconds) {
            strong = std::max(strong, m_held.strong);
            weak = std::max(weak, m_held.weak);
        }

        out.strong = motor(strong, vibration, STRONG_START);
        out.weak = motor(weak, vibration, WEAK_START);
    }

    if (alive && settings.trigger_strength > 0 && m_scene.gameplay) {
        const int strength = std::clamp(settings.trigger_strength, 1, 8);
        const auto swing = trigger_effect::resistance(2, strength);
        const auto click = trigger_effect::click(2, 4, strength);
        auto pick = [&](bool swings, bool shoots) {
            if (swings && m_scene.swinging) {
                return swing;
            }

            return shoots ? click : trigger_effect{};
        };

        out.left = pick(settings.swing_left, settings.shoot_left);
        out.right = pick(settings.swing_right, settings.shoot_right);
    }

    if (settings.light_bar) {
        float color[3]{0.0f, 0.1f, 0.3f};  // menu
        switch (m_scene.hero) {
        case pad_hero::spider_man:
            color[0] = 1.0f, color[1] = 0.02f, color[2] = 0.04f;
            break;
        case pad_hero::venom:
            color[0] = 0.45f, color[1] = 0.0f, color[2] = 1.0f;
            break;
        case pad_hero::parker:
            color[0] = 0.0f, color[1] = 0.35f, color[2] = 1.0f;
            break;
        case pad_hero::none:
            break;
        }

        float level = 1.0f;
        if (m_scene.hero != pad_hero::none && m_scene.health >= 0.0f) {
            const float health = std::min(m_scene.health, 1.0f);
            level = 0.4f + 0.6f * health;
            if (health < 0.3f && m_scene.gameplay && alive) {
                // Heartbeat, faster with less health. 20 colours per second are enough.
                const double time = std::floor(now * 20.0) / 20.0;
                const double rate = 1.0 + 1.5 * static_cast<double>(1.0f - health / 0.3f);
                level = 0.15f + 0.85f * static_cast<float>(0.5 + 0.5 * std::cos(time * rate * 6.283185307179586));
            }

            const double age = now - m_hurt;
            if (age >= 0.0 && age < 0.25 && alive) {
                level = 1.0f;
                for (auto &c : color) {
                    c = std::max(c, 0.7f);
                }
            }
        }

        level *= std::clamp(settings.light_brightness, 0.0f, 1.0f);
        out.light = true;
        out.red = to_byte(color[0] * level);
        out.green = to_byte(color[1] * level);
        out.blue = to_byte(color[2] * level);
    }

    out.triggers = settings.trigger_strength > 0;
    out.improved = settings.improved_rumble;
    return out;
}
