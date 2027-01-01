// See bridge.h.

#include "bridge.h"

#include "arena.h"
#include "controller.h"
#include "look.h"
#include "look_hdr.h"
#include "side_jobs.h"
#include "speed_feel.h"
#include "stats.h"
#include "storm_race.h"
#include "story_tour.h"
#include "suits.h"
#include "wall_stick.h"

#include <cstdint>
#include <cstring>

mod_bridge g_bridge{};

namespace {

template <typename... A>
void call(void (*function)(A...), A... args)
{
    if (function != nullptr) {
        function(args...);
    }
}

template <typename R, typename... A>
R ask(R (*function)(A...), R otherwise, A... args)
{
    return function != nullptr ? function(args...) : otherwise;
}

// Without the mod there are only the two figures of the game
carnage::hero_t hero_of_the_game()
{
    constexpr uint32_t WORLD = 0x0095C770;
    const auto world = *reinterpret_cast<const uint32_t *>(WORLD);
    const char *const name = world != 0 ? *reinterpret_cast<const char *const *>(world + 0x3E8) : nullptr;
    return name != nullptr && _strnicmp(name, "venom", 5) == 0 ? carnage::VENOM : carnage::SPIDER_MAN;
}

}  // namespace

void side_jobs_on_level_unload() { call(g_bridge.side_jobs_unload); }
void storm_race_on_level_unload() { call(g_bridge.storm_race_unload); }
void stats::on_level_unload() { call(g_bridge.stats_unload); }
void suits::on_level_unload() { call(g_bridge.suits_unload); }
bool arena::is_session() { return ask(g_bridge.arena_is_session, false); }
void arena::left_for_menu() { call(g_bridge.arena_left_for_menu); }
void arena::leave_for_menu() { call(g_bridge.arena_leave_for_menu); }
bool arena::restart_process() { return ask(g_bridge.arena_restart_process, false); }
bool arena::is_loading() { return ask(g_bridge.arena_is_loading, false); }
bool arena::draw_loading(ui::canvas &c) { return g_bridge.arena_draw_loading != nullptr && g_bridge.arena_draw_loading(c); }
carnage::hero_t carnage::current_hero() { return ask(g_bridge.current_hero, hero_of_the_game()); }
bool story_tour::is_running() { return ask(g_bridge.story_is_running, false); }

float speed_feel::field_of_view() { return ask(g_bridge.speed_field_of_view, 0.0f); }
bool speed_feel::take_boost() { return ask(g_bridge.speed_boost, false); }
bool speed_feel::take_release() { return ask(g_bridge.speed_release, false); }
void modern_look_attach(IDirect3DDevice9 *dev) { call(g_bridge.look_attach, dev); }
void modern_look_more_parts(int parts) { call(g_bridge.look_more_parts, parts); }
IDirect3DDevice9 *look_hdr::create_device(HWND window, DWORD flags, D3DPRESENT_PARAMETERS &params)
{
    return g_bridge.hdr_create_device != nullptr ? g_bridge.hdr_create_device(window, flags, params) : nullptr;
}

// Without the mod: the look the story has set, as the game reads it itself
const float *daytime::material_color(const void *material)
{
    if (g_bridge.material_color != nullptr) {
        return g_bridge.material_color(material);
    }
    const auto look = *reinterpret_cast<const uint32_t *>(0x0091E000) & 3;
    return reinterpret_cast<const float *>(static_cast<const uint8_t *>(material) + 0x1C) + look * 4;
}

const daytime::state &daytime::now()
{
    if (g_bridge.time_now != nullptr) {
        return g_bridge.time_now();
    }
    static state s_fixed{};
    s_fixed = {};
    s_fixed.level = static_cast<int>(*reinterpret_cast<const uint32_t *>(0x0091E000) & 3);
    s_fixed.weights[s_fixed.level] = 1;
    return s_fixed;
}

carnage_pack::texture_change carnage_pack::find_change(const void *data)
{
    return g_bridge.find_change != nullptr ? g_bridge.find_change(data) : texture_change{false, 0};
}
void carnage_pack::make_red(uint8_t *dds, size_t size) { call(g_bridge.make_red, dds, size); }

void wall_stick_patch() { call(g_bridge.wall_stick); }
bool photo_is_active() { return ask(g_bridge.photo_active, false); }
bool photo_in_normal_play() { return ask(g_bridge.photo_normal_play, false); }

pad_style menu_shared::current_style()
{
    gamepad_usage pad;
    return g_bridge.current_style != nullptr ? g_bridge.current_style() : current_style(gamepad_last_used(pad));
}

pad_style menu_shared::current_style(bool pad_used)
{
    if (g_bridge.current_style_for != nullptr) {
        return g_bridge.current_style_for(pad_used);
    }
    gamepad_usage pad;
    return !gamepad_last_used(pad) || !pad_used ? pad_style::keyboard
           : pad.sony              ? (pad.dualshock4 ? pad_style::dualshock4 : pad_style::dualsense)
           : pad.nintendo          ? pad_style::nintendo
                                   : pad_style::xbox;
}
