/* Example of a code mod: other words in the texts of the game. Every text with a word of the left column gets the right one.
 *
 * Shows: changing texts while the game reads them. Build: double click build.cmd. */

#include "usm_mod_api.h"

#include <stdlib.h>
#include <string.h>

static const usm_api *g_api;

static const char *const WORDS[][2] = {
    {"New York", "the Big Apple"},
    {"Queens", "good old Queens"},
};

static void on_texts(void *user, const void *data)
{
    const usm_event_texts *texts = data;
    int i;
    size_t w;
    (void)user;
    for (i = 0; i < texts->count; ++i) {
        for (w = 0; w < sizeof(WORDS) / sizeof(WORDS[0]); ++w) {
            const char *line = texts->lines[i];
            const char *found = line != 0 ? strstr(line, WORDS[w][0]) : 0;
            char *fresh;
            size_t before;
            if (found == 0) {
                continue;
            }
            before = (size_t)(found - line);
            fresh = malloc(strlen(line) + strlen(WORDS[w][1]) + 1);
            if (fresh == 0) {
                continue;
            }
            memcpy(fresh, line, before);
            strcpy(fresh + before, WORDS[w][1]);
            strcat(fresh, found + strlen(WORDS[w][0]));
            texts->lines[i] = g_api->keep_text(fresh); /* the game keeps the pointer forever */
            free(fresh);
        }
    }
}

__declspec(dllexport) uint32_t usm_mod_api_version(void)
{
    return USM_API_VERSION;
}

__declspec(dllexport) int usm_mod_init(const usm_api *api)
{
    g_api = api;
    api->on_event(api->self, USM_EVENT_TEXTS, 0, on_texts, 0);
    return 0;
}
