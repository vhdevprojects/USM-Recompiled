#pragma once

// The functions of the mod "remastered" that modules of the base still call by name. The base has a stand-in for each of them
// (bridge.cpp): it calls the mod if it is there and gives the neutral answer if not. So the mod can move into its own DLL before the
// callers are changed. This file shall get shorter: every call that becomes an event, a registered row or a part of the base is
// taken out here. No new entries.

#include "carnage.h"
#include "carnage_pack.h"
#include "daytime.h"
#include "menu_shared.h"
#include "photo.h"

#include <d3d9.h>

namespace ui {
class canvas;
}

struct mod_bridge {
    // leaving the city, see main_menu_return.cpp
    void (*side_jobs_unload)();
    void (*storm_race_unload)();
    void (*stats_unload)();
    void (*suits_unload)();
    bool (*arena_is_session)();
    void (*arena_left_for_menu)();
    void (*arena_leave_for_menu)();
    bool (*arena_restart_process)();
    bool (*arena_is_loading)();
    bool (*arena_draw_loading)(ui::canvas &);
    carnage::hero_t (*current_hero)();  // for the symbol on the loading screen
    bool (*story_is_running)();  // test of the story

    // picture
    float (*speed_field_of_view)();
    void (*look_attach)(IDirect3DDevice9 *);
    void (*look_more_parts)(int);
    IDirect3DDevice9 *(*hdr_create_device)(HWND, DWORD, D3DPRESENT_PARAMETERS &);
    const float *(*material_color)(const void *);
    const daytime::state &(*time_now)();
    carnage_pack::texture_change (*find_change)(const void *);
    void (*make_red)(uint8_t *, size_t);

    // controllers
    void (*wall_stick)();
    bool (*photo_active)();
    bool (*photo_normal_play)();
    bool (*speed_boost)();
    bool (*speed_release)();
    pad_style (*current_style)();
    pad_style (*current_style_for)(bool);
};

extern mod_bridge g_bridge;  // filled by the mod in usm_mod_init()
