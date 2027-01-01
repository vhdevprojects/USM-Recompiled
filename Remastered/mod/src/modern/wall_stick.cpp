// The original only holds on to a wall while the button for it (circle, gb_grab) is pressed. In the modern layout circle
// dodges. There the hero clings to a wall when he jumps or falls against it and the stick points at it, and the dodge
// button lets go.
//
// spidey_base_state::get_desired_state_id (0x00488680) asks per state which one comes next. In the air it asks
// hero_inode::crawl_is_eligible(state, need_button) (0x006B0EB0) with need_button = true, while he swings the original
// itself asks with false (0x0047DEA7). On the wall it asks hero_inode::jump_is_eligible (0x006A7110), whose jump type 5
// (jump_wall_release_*) drops him, as after a hit (0x00488FA7). Only these two calls are redirected.

#include "wall_stick.h"

#include "controller.h"
#include "controller_ini.h"

#include "actor.h"
#include "ai_player_controller.h"
#include "ai_std_hero.h"
#include "controller_inode.h"
#include "line_info.h"
#include "local_collision.h"
#include "base_ai_core.h"
#include "enhanced_state.h"
#include "entity_base.h"
#include "oldmath_po.h"
#include "physical_interface.h"
#include "utility.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

constexpr double AIR_TIME = 0.12;       // seconds in the air before he may cling
constexpr double AFTER_WALL = 0.45;     // after leaving a wall
constexpr double AFTER_RELEASE = 0.90;  // after letting go on purpose
constexpr float REACH = 1.5f;           // from the middle of the body to the wall
constexpr float HEAD = 1.0f;            // the wall has to be at least this much higher than the middle

struct state_t {
    double last_air = -10.0;
    double air_start = -10.0;
    double last_wall = -10.0;
    double blocked_until = -10.0;
} g_state;

double seconds()
{
    static const double period = []() {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        return 1.0 / static_cast<double>(frequency.QuadPart);
    }();

    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return static_cast<double>(counter.QuadPart) * period;
}

bool is_player(const ai::hero_inode *self)
{
    return self->field_C != nullptr && self->field_C->get_player_controller() != nullptr;
}

bool wall_in_front(ai::hero_inode *self)
{
    const vector3d stick = self->field_24->get_axis(static_cast<ai::controller_inode::eControllerAxis>(0));
    const float length = std::hypot(stick[0], stick[2]);
    if (length < 0.4f) {
        return false;
    }

    // 0x0069FAF0: nearest surface within 2 m that he can hold on to (no cars, no forbidden surfaces). Only al is valid.
    using find_t = bool(__fastcall *)(ai::hero_inode *, void *, line_info *, bool);
    line_info wall;
    if (!reinterpret_cast<find_t>(0x0069FAF0)(self, nullptr, &wall, false)) {
        return false;
    }

    const vector3d normal = wall.hit_norm;
    const float flat = std::hypot(normal[0], normal[2]);
    if (std::abs(normal[1]) > 0.5f || flat < 0.5f) {
        return false;
    }

    const float distance = std::abs(dot(wall.field_0 - wall.hit_pos, normal));
    const float towards = -(stick[0] * normal[0] + stick[2] * normal[2]) / (length * flat);
    if (distance > REACH || towards < 0.6f) {
        return false;
    }

    // Not on benches, fences and railings
    const vector3d head = wall.field_0 + vector3d{0.0f, HEAD, 0.0f};
    line_info high{head, head - normal * (REACH + 1.0f)};
    return high.check_collision(*local_collision::entfilter_entity_no_capsules, *local_collision::obbfilter_lineseg_test,
                                nullptr);
}

// Climbing round a corner with the short move: the original then puts him 1.7 m back, right at the corner, finds no hold
// there and lets go of the wall. He is put where the move has ended before the climbing begins again.
struct {
    double time = -10.0;
    vector3d at;
    vector3d before;
    int tries = 0;
} g_corner;

// The argument is a string_hash by value.
bool __fastcall hook_wall_from_air(ai::hero_inode *self, void *, uint32_t state, bool need_button)
{
    using function_t = bool(__fastcall *)(ai::hero_inode *, void *, uint32_t, bool);
    const auto original = reinterpret_cast<function_t>(0x006B0EB0);
    if (original(self, nullptr, state, need_button)) {
        return true;
    }

    if (!need_button || !is_player(self)) {
        return false;
    }

    const double now = seconds();
    if (now - g_state.last_air > 0.1) {
        g_state.air_start = now;
    }

    g_state.last_air = now;
    if (now - g_state.air_start < AIR_TIME || now < g_state.blocked_until || !gamepad_auto_wall() || !wall_in_front(self)) {
        return false;
    }

    const bool result = original(self, nullptr, state, false);
    static double s_logged = -10.0;
    if (result || now - s_logged > 1.0) {
        s_logged = now;
        gamepad_log(result ? "clings to the wall by itself" : "wall in front, but the game refuses it");
    }

    return result;
}

bool __fastcall hook_jump_from_wall(ai::hero_inode *self, void *, uint32_t state)
{
    if (is_player(self)) {
        const double now = seconds();
        g_state.last_wall = now;
        g_state.blocked_until = now + AFTER_WALL;
        if (gamepad_auto_wall() && gamepad_dodge_pressed()) {
            gamepad_dodge_consume();
            gamepad_log("lets go of the wall");
            g_state.blocked_until = now + AFTER_RELEASE;
            self->set_jump_type(static_cast<ai::eJumpType>(5), false);
            return true;
        }
    }

    using function_t = bool(__fastcall *)(ai::hero_inode *, void *, uint32_t);
    return reinterpret_cast<function_t>(0x006A7110)(self, nullptr, state);
}

// Climbing over an edge: the original enters RUN without looking for a floor and with "standing" cleared, so RUN only
// accepts a floor within 0.2 m (0x00458859) and lets him drop otherwise. Here he is put on the roof he has climbed.
constexpr double AFTER_EDGE = 0.6;  // a button that is still held must not take him back to the wall
double g_edge_until = -10.0;
bool g_edge_fix = true;
const char *g_why = "";  // for the log: why he was not put on the roof

bool put_on_roof(ai::hero_inode *hero)
{
    auto *body = hero->field_C;
    const auto &edge = hero->field_20C;  // field_5: over an edge onto a floor, field_1C: point on that edge
    const int type = static_cast<int>(edge.field_0);
    g_why = "no edge of a floor";
    if (!edge.field_5 || (type != 2 && type != 3) || !body->has_physical_ifc()) {
        return false;
    }

    vector3d ahead = body->get_abs_po().get_z_facing();
    ahead[1] = 0.0f;
    const float size = std::hypot(ahead[0], ahead[2]);
    g_why = "looks up or down";
    if (size < 0.1f) {
        return false;
    }
    ahead = ahead * (1.0f / size);
    g_why = "no floor";

    const float offset = body->physical_ifc()->get_floor_offset();
    const vector3d start = body->get_abs_position();
    for (float way = 0.0f; way <= 1.51f; way += 0.25f) {
        vector3d top = start + ahead * way;
        top[1] = edge.field_1C[1] + 0.6f;
        vector3d bottom = top;
        bottom[1] -= 2.0f;  // the roof may lie up to 1.1 m below the edge
        line_info floor{top, bottom};
        if (!floor.check_collision(*local_collision::entfilter_entity_no_capsules, *local_collision::obbfilter_lineseg_test,
                                   nullptr) ||
            floor.hit_norm[1] < 0.74f) {
            continue;
        }

        vector3d target = floor.hit_pos;
        target[1] += offset + 0.02f;
        const vector3d up{0.0f, 0.3f, 0.0f};
        line_info path{start + up, target + up};
        if (path.check_collision(*local_collision::entfilter_entity_no_capsules, *local_collision::obbfilter_lineseg_test,
                                 nullptr)) {
            g_why = "something in between";
            return false;
        }
        char text[96];
        std::snprintf(text, sizeof(text), "edge: onto the roof, %.2f m ahead, height %+.2f m", way, target[1] - start[1]);
        gamepad_log(text);
        entity_set_abs_position(body, target);
        return true;
    }
    return false;
}

int __fastcall hook_transition_advance(ai::enhanced_state *self, void *, float dt)
{
    using function_t = int(__fastcall *)(void *, void *, float);
    const int result = reinterpret_cast<function_t>(0x0045AA40)(self, nullptr, dt);
    if (result == 0x47 || result == 0x48 || result == 0x49) {
        auto *hero = static_cast<ai::hero_inode *>(self->get_core()->get_info_node(ai::hero_inode::default_id, true));
        if (is_player(hero)) {
            const auto &edge = hero->field_20C;
            const auto at = hero->field_C->get_abs_position();
            const bool roof = result == 0x47 && g_edge_fix && put_on_roof(hero);
            char text[240];
            const auto *up = reinterpret_cast<const float *>(&hero->field_C->get_abs_po()) + 4, *front = up + 4;
            std::snprintf(text, sizeof(text), "edge: message %x type %d floor %d edge %.2f %.2f %.2f at %.2f %.2f %.2f roof %d %s up %.2f %.2f %.2f front %.2f %.2f %.2f", result,
                          static_cast<int>(edge.field_0), edge.field_5, edge.field_1C[0], edge.field_1C[1], edge.field_1C[2], at[0], at[1], at[2], roof, roof ? "" : g_why, up[0], up[1], up[2], front[0], front[1], front[2]);
            gamepad_log(text);
            if (result == 0x49 && g_edge_fix) {
                g_corner.time = seconds();
                g_corner.at = at;
                g_corner.tries = 0;
            }
            if (roof) {
                g_edge_until = seconds() + AFTER_EDGE;
            }
        }
    }
    return result;
}

ai::hero_inode *after_corner(ai::enhanced_state *self)
{
    if (seconds() - g_corner.time > 0.3) {
        return nullptr;
    }
    auto *hero = static_cast<ai::hero_inode *>(self->get_core()->get_info_node(ai::hero_inode::default_id, true));
    return is_player(hero) ? hero : nullptr;
}

void __fastcall hook_crawl_activate(ai::enhanced_state *self, void *, void *a, void *b, void *c, void *d, int e)
{
    using function_t = void(__fastcall *)(void *, void *, void *, void *, void *, void *, int);
    reinterpret_cast<function_t>(0x0046A080)(self, nullptr, a, b, c, d, e);
    if (auto *hero = after_corner(self); hero != nullptr) {
        const auto at = hero->field_C->get_abs_position();
        char text[128];
        std::snprintf(text, sizeof(text), "edge: climbing again at %.2f %.2f %.2f", at[0], at[1], at[2]);
        gamepad_log(text);
    }
}

// First where the move has ended. If there is no wall (below a ledge, at a slanting corner) the place where the game wanted him, then between the two; only then he lets go
int __fastcall hook_crawl_advance(ai::enhanced_state *self, void *, float dt)
{
    using function_t = int(__fastcall *)(void *, void *, float);
    constexpr int LETS_GO = 0x48, STAYS = 0x4B, MOST = 3;
    auto *hero = g_corner.tries < 0 || g_corner.tries >= MOST ? nullptr : after_corner(self);
    if (hero != nullptr) {
        if (g_corner.tries == 0) {
            g_corner.before = hero->field_C->get_abs_position();
        }
        vector3d place = g_corner.at;
        const float share = g_corner.tries == 0 ? 0.0f : g_corner.tries == 1 ? 1.0f : 0.5f;
        for (int axis = 0; axis < 3; ++axis) {
            place[axis] += (g_corner.before[axis] - g_corner.at[axis]) * share;
        }
        entity_set_abs_position(hero->field_C, place);
    }
    int result = reinterpret_cast<function_t>(0x0047D710)(self, nullptr, dt);
    if (hero != nullptr) {
        const auto at = hero->field_C->get_abs_position();
        char text[160];
        std::snprintf(text, sizeof(text), "edge: step %d after the corner at %.2f %.2f %.2f, result %x", g_corner.tries, at[0], at[1], at[2], result);
        gamepad_log(text);
        g_corner.tries = result == LETS_GO ? g_corner.tries + 1 : -1;
        if (result == LETS_GO && g_corner.tries < MOST) {
            result = STAYS;
        }
    }
    return result;
}

bool __fastcall hook_wall_from_run(ai::hero_inode *self, void *, uint32_t state, bool need_button)
{
    if (is_player(self) && seconds() < g_edge_until) {
        return false;
    }
    using function_t = bool(__fastcall *)(ai::hero_inode *, void *, uint32_t, bool);
    return reinterpret_cast<function_t>(0x006B0EB0)(self, nullptr, state, need_button);
}

}  // namespace

bool wall_stick_on_wall()
{
    return seconds() - g_state.last_wall < 0.1;
}

void wall_stick_patch()
{
    const struct {
        unsigned long address;
        unsigned long original;
        uintptr_t hook;
    } CALLS[]{{0x004888CC, 0x006B0EB0, reinterpret_cast<uintptr_t>(&hook_wall_from_run)},
              {0x00488C51, 0x006B0EB0, reinterpret_cast<uintptr_t>(&hook_wall_from_air)},
              {0x00488F0F, 0x006A7110, reinterpret_cast<uintptr_t>(&hook_jump_from_wall)}};

    // One without the other would leave him on the wall or never get him there.
    for (const auto &call : CALLS) {
        uint8_t expected[5]{0xE8};
        const auto relative = static_cast<uint32_t>(call.original - call.address - 5);
        std::memcpy(expected + 1, &relative, sizeof(relative));
        if (!modern_ini::bytes_match(call.address, expected, sizeof(expected))) {
            return;
        }
    }

    for (const auto &call : CALLS) {
        const auto relative = static_cast<uint32_t>(call.hook - call.address - 5);
        std::memcpy(reinterpret_cast<void *>(call.address + 1), &relative, sizeof(relative));
    }

    g_edge_fix = modern_ini::get_int("Controller", "EdgeFix", 1) != 0;
    auto &advance = *reinterpret_cast<uint32_t *>(0x00875E38);  // table of the state "crawl_transition"
    if (advance == 0x0045AA40) {
        advance = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&hook_transition_advance));
        auto &begin = *reinterpret_cast<uint32_t *>(0x00875DE0), &step = *reinterpret_cast<uint32_t *>(0x00875DE8);  // state "crawl"
        if (g_edge_fix && begin == 0x0046A080 && step == 0x0047D710) {
            begin = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&hook_crawl_activate));
            step = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&hook_crawl_advance));
        }
    }
}
