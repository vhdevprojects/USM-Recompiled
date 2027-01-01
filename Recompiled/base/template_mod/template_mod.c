/* Smallest useful code mod: writes a line when a savegame is loaded and adds a row to the settings. C only, needs nothing but
 * usm_mod_api.h. Build it for 32 bit Windows:
 *     i686-w64-mingw32-gcc -shared -static -O2 -I<folder of usm_mod_api.h> -o template_mod.dll template_mod.c */

#include "usm_mod_api.h"

#include <stdio.h>
#include <stdlib.h>

static const usm_api *g_api;
static int g_enabled;

static void read_settings(void)
{
    char value[16];
    g_api->setting_get("TemplateMod", "Enabled", "1", value, sizeof(value));
    g_enabled = atoi(value) != 0;
}

static void on_savegame(void *user, const void *data)
{
    const usm_event_save *save = data;
    char line[160];
    (void)user;
    if (g_enabled) {
        snprintf(line, sizeof(line), "savegame %d loaded, playthrough %u, known %d, mark %x-%x-%x-%x", (int)save->slot, (unsigned)save->playthrough, (int)save->known, (unsigned)save->mark[0], (unsigned)save->mark[1],
                 (unsigned)save->mark[2], (unsigned)save->mark[3]);
        g_api->log(g_api->self, line);
    }
}

static void on_event(void *user, const void *data)
{
    (void)data;
    g_api->log(g_api->self, (const char *)user);
}

__declspec(dllexport) uint32_t usm_mod_api_version(void)
{
    return USM_API_VERSION;
}

__declspec(dllexport) int usm_mod_init(const usm_api *api)
{
    usm_row row = {0};
    g_api = api;
    read_settings();

    row.size = sizeof(row);
    row.type = USM_ROW_TOGGLE;
    row.page = USM_PAGE_GAME;
    row.section = "TemplateMod";
    row.key = "Enabled";
    row.standard = "1";
    row.name.text[0] = "Template mod";
    row.name.text[2] = "Vorlage für Mods";
    row.help.text[0] = "Writes a line when a savegame is loaded.";
    row.apply = read_settings;
    api->add_row(api->self, &row);

    api->on_event(api->self, USM_EVENT_SAVE_LOADED, 0, on_savegame, NULL);
    api->on_event(api->self, USM_EVENT_LEVEL_LOADED, 0, on_event, (void *)"level loaded");
    api->on_event(api->self, USM_EVENT_MENU_OPENED, 0, on_event, (void *)"main menu opened");
    api->on_event(api->self, USM_EVENT_MENU_CLOSED, 0, on_event, (void *)"main menu closed");
    return 0;
}

__declspec(dllexport) void usm_mod_shutdown(void)
{
    g_api->log(g_api->self, "bye");
}
