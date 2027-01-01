// Vibration and light bar follow what happens to the player. Everything is found by comparing the state
// of two simulation steps, so it works with the original code as well as with the rebuilt one.

#include "feedback.h"

#include "speed_feel.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <vector>

namespace {

template<typename T>
const T &mem(uint32_t address)
{
    return *reinterpret_cast<const T *>(address);
}

// eHeroLocoMode
enum loco_mode { LOCO_RUNNING = 1, LOCO_CRAWLING = 2, LOCO_SWINGING = 3, LOCO_FALLING = 5, LOCO_JUMP = 6, LOCO_ZIP = 9 };

struct health_t {
    uint32_t damage_interface;
    float value;
};

struct {
    uint32_t hero = 0;
    uint32_t hero_damage = 0;
    int mode = 0;
    float place[3]{};
    float velocity[3]{};  // smoothed
    float rise = 0.0f;    // change of the vertical velocity, smoothed
    float fall_speed = 0.0f;
    float hero_health = -1.0f;
    bool web_shoot = false;
    double last_attack = -1000.0;
    double last_hit = -1000.0;
    std::vector<health_t> health;
    std::vector<health_t> previous;
} g_state;

void forget()
{
    g_state.hero = 0;
    g_state.hero_damage = 0;
    g_state.mode = 0;
    g_state.fall_speed = 0.0f;
    g_state.rise = 0.0f;
    std::fill(std::begin(g_state.velocity), std::end(g_state.velocity), 0.0f);
    g_state.hero_health = -1.0f;
    g_state.health.clear();
}

float ramp(float value, float low, float high)
{
    return std::clamp((value - low) / (high - low), 0.0f, 1.0f);
}

// 0 .. 1
float relative_health(uint32_t damage)
{
    const auto *f = &mem<float>(damage + 0x1FC);  // now, lowest, highest
    const float range = f[2] - f[1];
    return range > 0.001f ? std::clamp((f[0] - f[1]) / range, 0.0f, 1.0f) : -1.0f;
}

const float *position(uint32_t entity)
{
    const auto matrix = mem<uint32_t>(entity + 0x14);
    return matrix != 0 ? &mem<float>(matrix + 0x30) : nullptr;
}

float previous_health(size_t index, uint32_t damage)
{
    const auto &list = g_state.previous;
    if (index < list.size() && list[index].damage_interface == damage) {
        return list[index].value;
    }

    const auto it = std::find_if(
        list.begin(), list.end(), [damage](const health_t &h) { return h.damage_interface == damage; });
    return it != list.end() ? it->value : -1.0f;
}

// Compares the health of everybody. Returns the largest loss near the player, the player excluded.
float scan_health(uint32_t hero, const float *hero_position)
{
    std::swap(g_state.health, g_state.previous);
    g_state.health.clear();
    g_state.hero_damage = 0;

    const auto list = mem<uint32_t>(0x0095A660);  // damage_interface::all_damage_interfaces
    if (list == 0) {
        return 0.0f;
    }

    const auto begin = mem<uint32_t>(list + 4);
    const auto end = mem<uint32_t>(list + 8);
    if (begin == 0 || end < begin || end - begin > 4 * 4096) {
        return 0.0f;
    }

    float loss = 0.0f;
    for (uint32_t p = begin; p != end; p += 4) {
        const auto damage = mem<uint32_t>(p);
        const auto owner = damage != 0 ? mem<uint32_t>(damage + 4) : 0;
        if (owner == 0) {
            continue;
        }

        if (owner == hero) {
            g_state.hero_damage = damage;
            continue;
        }

        const float now = relative_health(damage);
        const float before = previous_health(g_state.health.size(), damage);
        g_state.health.push_back({damage, now});
        if (now < 0.0f || before - now < 0.002f) {
            continue;
        }

        const auto *other = position(owner);
        if (other != nullptr && hero_position != nullptr &&
            std::hypot(other[0] - hero_position[0], other[1] - hero_position[1], other[2] - hero_position[2]) < 15.0f) {
            loss = std::max(loss, before - now);
        }
    }

    return loss;
}

pad_hero hero_kind(uint32_t controller)
{
    switch (mem<int>(controller + 0x420)) {
    case 1:
        return pad_hero::spider_man;
    case 2:
        return pad_hero::venom;
    case 3:
        return pad_hero::parker;
    default:
        return pad_hero::none;
    }
}

}  // namespace

void feedback_step(const feedback_settings &settings, const feedback_input &input, pad_mixer &mixer)
{
    const auto world = mem<uint32_t>(0x0095C770);
    const auto hero = world != 0 ? mem<uint32_t>(world + 0x230) : 0;
    const auto controller = hero != 0 ? mem<uint32_t>(hero + 0x8C) : 0;
    if (controller == 0) {
        forget();
        mixer.set_scene({});
        return;
    }

    const float dt = mem<float>(0x009682D0);
    const int mode = mem<int>(controller + 0x0C);
    const auto *pos = position(hero);

    const float loss = scan_health(hero, pos);
    const float health = g_state.hero_damage != 0 ? relative_health(g_state.hero_damage) : -1.0f;

    pad_scene scene{};
    scene.gameplay = !input.menu;
    scene.swinging = mode == LOCO_SWINGING;
    scene.hero = hero_kind(controller);
    scene.health = health;
    mixer.set_scene(scene);

    const bool same_hero = g_state.hero == hero;
    if (same_hero && pos != nullptr && dt > 0.0001f) {
        float now[3];
        float square = 0.0f;
        for (int i = 0; i < 3; ++i) {
            now[i] = (pos[i] - g_state.place[i]) / dt;
            square += now[i] * now[i];
        }
        if (square < 120.0f * 120.0f) {  // otherwise he was put somewhere else
            const float part = 1.0f - std::exp(-dt / 0.05f);
            const float before = g_state.velocity[1];
            for (int i = 0; i < 3; ++i) {
                g_state.velocity[i] += (now[i] - g_state.velocity[i]) * part;
            }
            g_state.rise += ((g_state.velocity[1] - before) / dt - g_state.rise) * part;
        }
    }

    if (same_hero && !input.menu) {
        const double now = input.now;
        const auto *v = g_state.velocity;
        const float speed = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        auto pulse = [&](float setting, float strong, float weak, double seconds) {
            if (input.vibration && setting > 0.0f) {
                mixer.pulse(now, strong * setting, weak * setting, seconds);
            }
        };

        if (g_state.hero_health >= 0.0f && health >= 0.0f && g_state.hero_health - health > 0.002f) {
            const float part = g_state.hero_health - health;
            mixer.hurt(now);
            pulse(settings.hit, std::min(0.65f + 2.0f * part, 1.0f), 0.7f, 0.32);
        }

        if (input.attack || input.web_shoot) {
            g_state.last_attack = now;
        }

        if (loss > 0.0f && now - g_state.last_attack < 1.0 && now - g_state.last_hit > 0.08) {
            g_state.last_hit = now;
            pulse(settings.hit, std::min(0.45f + 1.5f * loss, 1.0f), 0.6f, 0.17);
        }

        const int before = g_state.mode;
        const bool was_airborne =
            before == LOCO_SWINGING || before == LOCO_FALLING || before == LOCO_JUMP || before == LOCO_ZIP;
        if (mode == LOCO_SWINGING && before != LOCO_SWINGING) {
            pulse(settings.swing, 0.4f, 0.8f, 0.16);  // the web gets tight
        } else if (before == LOCO_SWINGING && (mode == LOCO_FALLING || mode == LOCO_JUMP || mode == LOCO_ZIP)) {
            pulse(settings.swing, 0.1f + 0.25f * ramp(speed, 8.0f, 40.0f), 0.65f, 0.11);  // let go
        } else if (mode == LOCO_ZIP && before != LOCO_ZIP) {
            pulse(settings.swing, 0.3f, 0.7f, 0.14);
        } else if (mode == LOCO_RUNNING && was_airborne && g_state.fall_speed > 3.0f) {
            // 3 m/s: from a kerb, 35 m/s: 60 m
            const float impact = ramp(g_state.fall_speed, 3.0f, 35.0f);
            pulse(settings.landing, 0.25f + 0.75f * impact, 0.2f + 0.6f * impact, 0.13 + 0.32 * static_cast<double>(impact));
        } else if (mode == LOCO_CRAWLING && was_airborne) {
            pulse(settings.landing, 0.35f, 0.45f, 0.13);  // on a wall
        }

        if (speed_feel::take_boost()) {
            pulse(settings.swing, 0.85f, 0.9f, 0.24);
        }
        if (speed_feel::take_release()) {
            pulse(settings.swing, 0.35f, 1.0f, 0.18);
        }

        // The pull in the arm: strongest where the arc is lowest, there he is fast, moves level and is turned upwards.
        if (mode == LOCO_SWINGING && input.vibration && settings.swing > 0.0f && speed > 0.1f) {
            const float level = std::hypot(v[0], v[2]) / speed;
            const float fast = ramp(speed, 6.0f, 38.0f);
            const float pull = fast * ramp(level, 0.6f, 0.95f) * ramp(g_state.rise, 0.0f, 8.0f) * settings.swing;
            if (pull > 0.02f) {
                mixer.hold(now, 0.75f * pull, 0.35f * pull);
            }
        }

        if (input.web_shoot && !g_state.web_shoot) {
            pulse(settings.web, 0.2f, 0.8f, 0.11);
        }

        if (dt > 0.0001f) {
            // The physics may stop the fall one step before the mode changes, so the peak fades slowly.
            const float fall = pos != nullptr ? (g_state.place[1] - pos[1]) / dt : 0.0f;
            g_state.fall_speed = std::max(fall < 120.0f ? fall : 0.0f, g_state.fall_speed - 100.0f * dt);
            if (mode == LOCO_RUNNING || mode == LOCO_CRAWLING) {
                g_state.fall_speed = 0.0f;
            }
        }
    }

    if (!same_hero) {
        g_state.fall_speed = 0.0f;
        g_state.rise = 0.0f;
        std::fill(std::begin(g_state.velocity), std::end(g_state.velocity), 0.0f);
    }

    g_state.hero = hero;
    g_state.mode = mode;
    if (pos != nullptr) {
        std::copy(pos, pos + 3, g_state.place);
    }
    g_state.hero_health = health;
    g_state.web_shoot = input.web_shoot;
}
