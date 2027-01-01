/* Example of a code mod: after a savegame was loaded nobody can hurt the hero for some seconds.
 *
 * Shows: a setting of your own in the options, events, a variable of the game, lines in usm_modern.log.
 * Build: double click build.cmd. */

#include "usm_mod_api.h"

#include <stdlib.h>

static const usm_api *g_api;
static float g_seconds; /* setting */
static float g_left;    /* seconds that are left */

static void read_settings(void)
{
    char value[16];
    g_api->setting_get("SafeStart", "Seconds", "5", value, sizeof(value));
    g_seconds = (float)atof(value);
}

/* 1 = blows cost no health. The number is the address in the original USM.exe, it is only the NAME of the variable: always ask
 * game_data() for the real place, never turn the number into a pointer yourself. */
static void set_safe(int on)
{
    unsigned char *safe = g_api->game_data(0x0095A6A8);
    if (safe != 0) {
        *safe = (unsigned char)on;
    }
}

static void on_savegame(void *user, const void *data)
{
    (void)user;
    (void)data;
    g_left = g_seconds;
    if (g_left > 0) {
        g_api->log(g_api->self, "safe for a moment");
    }
}

/* After every step of the game. seconds = 0 while the world stands still (pause) */
static void on_step(void *user, const void *data)
{
    const usm_event_step *step = data;
    (void)user;
    if (g_left <= 0) {
        return;
    }
    g_left -= step->seconds;
    set_safe(g_left > 0);
    if (g_left <= 0) {
        g_api->log(g_api->self, "over");
    }
}

__declspec(dllexport) uint32_t usm_mod_api_version(void)
{
    return USM_API_VERSION;
}

/* Runs before the game starts. Only register things here. 0 = all right */
__declspec(dllexport) int usm_mod_init(const usm_api *api)
{
    usm_row row = {0};
    g_api = api;
    read_settings();

    row.size = sizeof(row);
    row.type = USM_ROW_NUMBER;
    row.page = USM_PAGE_GAME;
    row.section = "SafeStart";
    row.key = "Seconds";
    row.standard = "5";
    row.name.text[0] = "Safe start";
    row.name.text[2] = "Sicherer Start";
    row.help.text[0] = "For so long nobody can hurt you after a savegame was loaded.";
    row.help.text[2] = "So lange kann dich nach dem Laden niemand verletzen.";
    row.low = 0;
    row.high = 30;
    row.step = 1;
    row.unit = "s";
    row.apply = read_settings;
    api->add_row(api->self, &row);

    api->on_event(api->self, USM_EVENT_SAVE_LOADED, 0, on_savegame, 0);
    api->on_event(api->self, USM_EVENT_STEP, 0, on_step, 0);
    return 0;
}
