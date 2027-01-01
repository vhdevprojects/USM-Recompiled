#ifndef USM_MOD_API_H
#define USM_MOD_API_H

/* Interface between the base (binkw32.dll) and code mods. Plain C, __cdecl, 32 bit today. A mod needs only this file.
 *
 * A mod is a folder mods\<name> with a mod.json. Without "dll" it only brings files. With "dll" the DLL exports:
 *
 *     __declspec(dllexport) uint32_t usm_mod_api_version(void) { return USM_API_VERSION; }
 *     __declspec(dllexport) int usm_mod_init(const usm_api *api);     0 = fine, anything else = the mod refuses to run
 *     __declspec(dllexport) void usm_mod_shutdown(void);              optional, when the game ends
 *
 * usm_mod_init() runs in WinMain before the first code of the game's own start: no window, no Direct3D, no level yet. It only
 * registers things. Patches of the game are made in groups (add_patch_group), which the base runs in one common order.
 *
 * Rules of the version: the major number changes when something old breaks, the minor one when something is added at the end of
 * usm_api. A mod runs if the major number is the same and the minor number of the base is not smaller.
 *
 * All calls come from the main thread and have to be made there. Only log() and setting_get() may be called from any thread.
 * No C++ exception may leave a function of a mod. Texts are UTF-8 unless something else is said. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define USM_API_MAJOR 1u
#define USM_API_MINOR 0u
#define USM_API_VERSION ((USM_API_MAJOR << 16) | USM_API_MINOR)

/* ---- events. data points to the struct named here or is null. It is valid during the call only. */
enum usm_event {
    USM_EVENT_STEP = 1,          /* after every step of the simulation: usm_event_step */
    USM_EVENT_PICTURE = 2,       /* the picture is complete, still between BeginScene and EndScene */
    USM_EVENT_LEVEL_LOADED = 3,  /* the city is there and the player can move soon */
    USM_EVENT_LEVEL_UNLOADED = 4,
    USM_EVENT_SAVE_LOADED = 5,   /* usm_event_save, comes with the first step after it */
    USM_EVENT_SAVE_WRITTEN = 6,  /* usm_event_save, the same */
    USM_EVENT_MENU_OPENED = 7,   /* main menu */
    USM_EVENT_MENU_CLOSED = 8,
    USM_EVENT_DEVICE_LOST = 9,   /* release everything in D3DPOOL_DEFAULT, may come more than once */
    USM_EVENT_DEVICE_RESET = 10, /* the device works again */
    USM_EVENT_TEXTS = 11,        /* a text table of the game was read: usm_event_texts, entries may be replaced */
    USM_EVENT_COUNT
};

typedef struct usm_event_step {
    float seconds; /* length of the step, 0 = the world stands still */
} usm_event_step;

typedef struct usm_event_save {
    int32_t slot;     /* 0 to 2 */
    uint32_t mark[4]; /* date and time of saving, play time: as the savegame has them */
    uint32_t playthrough; /* number of the playthrough, the same in all its savegames. Keep what belongs to it under this number */
    int32_t known;        /* 2 = written while the base was watching, 1 = played on without the base, 0 = never seen before */
} usm_event_save;

enum usm_texts_kind {
    USM_TEXTS_FILE = 0, /* data\usm_lt?.usm: "KEY=text" */
    USM_TEXTS_PACK = 1  /* GLOBALTEXT_*: the place is the number of the text */
};

typedef struct usm_event_texts {
    uint32_t kind;
    int32_t count;
    const char **lines; /* Windows-1252. A new pointer has to stay valid forever: api->keep_text() */
} usm_event_texts;

typedef void (*usm_event_fn)(void *user, const void *data);

/* ---- places in the game. A usm_address is the address in the original USM.exe, but only as a NAME of a variable or function. A later
 * base (recompiled, 64 bit) gives the same names to other places. So a mod never makes a pointer out of it by itself:
 *     float *life = api->game_data(0x00123456);        and not (float *)0x00123456
 * and it never keeps a pointer in 32 bits. */
typedef uint32_t usm_address;

/* ---- patches. The old bytes have to be as expected, otherwise nothing is written and the call returns 0. */
enum usm_patch_kind {
    USM_PATCH_CALL = 1,     /* a call instruction leads to another function */
    USM_PATCH_FUNCTION = 2, /* jump at the start of a function: replaced as a whole */
    USM_PATCH_TABLE = 3,    /* an address in a table (vtable, list of functions) */
    USM_PATCH_BYTES = 4,    /* other instructions or numbers inside of a function */
    USM_PATCH_NOP = 5,      /* instructions inside of a function are left out */
    USM_PATCH_IMPORT = 6    /* imported function of Windows or Direct3D */
};

/* ---- rows for the settings pages */
enum usm_row_type { USM_ROW_HEADING = 0, USM_ROW_TOGGLE = 1, USM_ROW_CHOICE = 2, USM_ROW_NUMBER = 3, USM_ROW_ACTION = 4 };
enum usm_page { USM_PAGE_GAME = 0, USM_PAGE_SCREEN, USM_PAGE_PICTURE, USM_PAGE_CAMERA, USM_PAGE_CONTROLLER, USM_PAGE_DISPLAY, USM_PAGE_SOUND, USM_PAGE_CHEATS };

typedef struct usm_text {
    const char *text[5]; /* English, French, German, Spanish, Italian. null = English */
} usm_text;

typedef struct usm_option {
    const char *value; /* as in usm_modern.ini */
    usm_text name;
} usm_option;

typedef struct usm_row {
    uint32_t size; /* sizeof(usm_row) */
    uint32_t type;
    uint32_t page;
    const char *section;
    const char *key;
    const char *standard; /* the value that counts without the key */
    usm_text name;
    usm_text help;
    int32_t needs_restart;
    void (*apply)(void); /* after every change; the action itself for USM_ROW_ACTION. May be null */
    float low, high, step;
    const char *unit;
    const usm_option *options;
    uint32_t option_count;
} usm_row;

typedef struct usm_mod *usm_mod_handle;

typedef struct usm_api {
    uint32_t size;    /* sizeof(usm_api) of the base */
    uint32_t version; /* of the base */
    usm_mod_handle self;
    const char *mod_id;
    const char *mod_folder;  /* with a backslash at the end */
    const char *game_folder; /* the same */
    const char *base_version;

    void (*log)(usm_mod_handle self, const char *text); /* one line for usm_modern.log */

    /* usm_modern.ini, with everything the settings pages have changed. Returns the length of the value. */
    int (*setting_get)(const char *section, const char *key, const char *standard, char *out, int size);
    void (*setting_set)(const char *section, const char *key, const char *value);
    /* Copied, the texts too. During usm_mod_init() or a patch group */
    int (*add_row)(usm_mod_handle self, const usm_row *row);

    /* A smaller order comes first, the same order = order of the mods */
    int (*on_event)(usm_mod_handle self, uint32_t event, int32_t order, usm_event_fn function, void *user);

    /* Runs function() when the turn of this place comes, see patch_order.cpp. after = name of a group of the base such as
     * "language_patch" (the new group comes right behind it), or null = behind everything */
    int (*add_patch_group)(usm_mod_handle self, const char *name, const char *after, void (*function)(void));

    /* Variable or function of the game, 0 = this base does not have it */
    void *(*game_data)(usm_address name);
    void *(*game_function)(usm_address name);

    /* original: function the call or the entry leads to now, 0 = any. Returns what was there before, ready to be called, 0 = not
     * changed. Prefer these two: they also work on a recompiled game. patch_bytes() will never work there. */
    void *(*patch_call)(usm_address place, usm_address original, const void *function);
    void *(*patch_table)(usm_address place, usm_address original, const void *function);
    int (*patch_function)(usm_address place, const void *expected, uint32_t expected_size, const void *function);
    int (*patch_bytes)(usm_address place, const void *expected, const void *bytes, uint32_t size);

    /* "textures\\x.dds" -> full path of the file that counts: loose files in mods\ first, then the mods by priority.
     * Returns 0 if nobody has it. */
    int (*find_file)(const char *name, char *out, int size);
    /* The same for a whole folder: called for each folder that exists, the most important one first */
    void (*each_folder)(const char *name, void (*function)(void *user, const char *folder), void *user);

    const char *(*keep_text)(const char *text); /* copy that stays forever */

    /* on = 1: what is loaded now is a changed copy of a savegame (a fight, a test), no events and no notes about it until on = 0 */
    void (*hold_savegames)(int on);

    /* Mod to mod: functions or tables under a name such as "remastered.tokens". Ask from a patch group or an event on, when
     * all mods have been started. */
    int (*offer)(usm_mod_handle self, const char *name, uint32_t version, const void *what);
    const void *(*ask)(const char *name, uint32_t version);

    /* Number of the playthrough whose savegame stands in the slot (0 to 2), 0 = no savegame. Also in the main menu */
    uint32_t (*playthrough_of)(int32_t slot);
} usm_api;

typedef uint32_t (*usm_mod_api_version_fn)(void);
typedef int (*usm_mod_init_fn)(const usm_api *api);
typedef void (*usm_mod_shutdown_fn)(void);

#ifdef __cplusplus
}
#endif

#endif
