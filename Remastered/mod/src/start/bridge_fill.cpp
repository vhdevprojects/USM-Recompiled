// Hands the functions the base still calls by name to it, see src/modern/bridge.h.

#include "modern/bridge.h"

#include "modern/arena.h"
#include "modern/carnage.h"
#include "modern/custom_jobs.h"
#include "modern/look.h"
#include "modern/look_hdr.h"
#include "modern/side_jobs.h"
#include "modern/speed_feel.h"
#include "modern/stats.h"
#include "modern/storm_race.h"
#include "modern/story_tour.h"
#include "modern/suits.h"
#include "modern/wall_stick.h"

void fill_bridge()
{
    auto &b = g_bridge;
    b.side_jobs_unload = [] {
        custom_jobs_on_level_unload();
        side_jobs_on_level_unload();
    };
    b.storm_race_unload = storm_race_on_level_unload;
    b.stats_unload = stats::on_level_unload;
    b.suits_unload = suits::on_level_unload;
    b.arena_is_session = arena::is_session;
    b.arena_left_for_menu = arena::left_for_menu;
    b.arena_leave_for_menu = arena::leave_for_menu;
    b.arena_restart_process = arena::restart_process;
    b.arena_is_loading = arena::is_loading;
    b.arena_draw_loading = arena::draw_loading;
    b.current_hero = carnage::current_hero;
    b.story_is_running = story_tour::is_running;
    b.speed_field_of_view = speed_feel::field_of_view;
    b.look_attach = modern_look_attach;
    b.look_more_parts = modern_look_more_parts;
    b.hdr_create_device = look_hdr::create_device;
    b.material_color = daytime::material_color;
    b.time_now = daytime::now;
    b.find_change = carnage_pack::find_change;
    b.make_red = carnage_pack::make_red;
    b.wall_stick = wall_stick_patch;
    b.photo_active = photo_is_active;
    b.photo_normal_play = photo_in_normal_play;
    b.speed_boost = speed_feel::take_boost;
    b.speed_release = speed_feel::take_release;
    b.current_style = menu_shared::current_style;
    b.current_style_for = menu_shared::current_style;
}
