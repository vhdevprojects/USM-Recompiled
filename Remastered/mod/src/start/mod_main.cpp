// Start of the mod "remastered". Its modules stay as they are, this file puts their patch functions into the order of the base.

#include "modapi/usm_mod_api.h"
#include "groups.h"
#include "modern/controller_ini.h"

#include <windows.h>

#include <cstdint>

void fill_bridge();
void add_rows();

namespace {

void texts(void *, const void *data)
{
    const auto &t = *static_cast<const usm_event_texts *>(data);
    if (t.kind == USM_TEXTS_FILE) {
        game_name::add_to_file(t.lines, t.count);
    } else {
        game_name::add_to(t.lines, t.count);
    }
}

// Before the first start with numbers for playthroughs: the files of the player as they were, once, into usm_before_mods
void keep_old_files()
{
    const auto dir = modern_ini::exe_dir();
    if (CreateDirectoryA((dir + "usm_before_mods").c_str(), nullptr) == 0) {
        return;
    }
    for (const char *name : {"usm_suits.ini", "usm_awards.ini", "usm_crimes.ini", "usm_side_jobs.ini", "usm_custom_jobs.ini", "usm_storm.ini", "usm_arena.txt", "usm_difficulty.txt",
                             "usm_liberty.txt"}) {
        CopyFileA((dir + name).c_str(), (dir + "usm_before_mods\\" + name).c_str(), TRUE);
    }
}

}  // namespace

extern "C" __declspec(dllexport) uint32_t usm_mod_api_version(void)
{
    return USM_API_VERSION;
}

extern "C" __declspec(dllexport) int usm_mod_init(const usm_api *api)
{
    keep_old_files();
    fill_bridge();
    add_rows();
#define GROUP(function, after) api->add_patch_group(api->self, #function, after, function);
#include "groups.inc"
#undef GROUP
    api->on_event(api->self, USM_EVENT_TEXTS, 0, texts, nullptr);
    return 0;
}
