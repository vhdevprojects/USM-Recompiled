#pragma once

#include "singleton.h"

#include "mstring.h"

#include <optional>

struct os_developer_options : singleton {
    enum strings_t {
        SOUND_LIST = 0,
        SCENE_NAME = 1,
        HERO_NAME = 2,
        GAME_TITLE = 3,
        GAME_LONG_TITLE = 4,
        SAVE_GAME_DESC = 5,
        VIDEO_MODE = 6,
        GFX_DEVICE = 7,
        FORCE_DEBUG_MISSION = 8,
        FORCE_LANGUAGE = 9,
        SKU = 10,
        CONSOLE_EXEC = 11,
        HERO_START_DISTRICT = 12,
        DEBUG_ENTITY_NAME = 13,

    };

    enum flags_t {};

    enum ints_t {};

    bool m_flags[150];
    mString m_strings[14];
    int m_ints[76];
    mString field_2AC;

    os_developer_options();

    //virtual
    ~os_developer_options();

    void toggle_flag(flags_t a2);

    char get_flag(flags_t a2) const;

    char get_flag(const mString &a2) const;

    int get_flag_from_name(const mString &a1) const;

    int get_int(ints_t a2) const;

    int get_int(const mString &a2) const;

    int get_int_from_name(const mString &a1) const;

    void set_int(int idx, int a3);

    void set_int(const mString &a2, int a3);

    void set_flag(int a2, bool a3);

    mString *get_hero_name() const;

    void set_flag(const mString &a2, bool a3);

    std::optional<mString> get_string(strings_t a2) const;

    std::optional<mString> get_string(const mString &a1) const;

    strings_t get_string_from_name(const mString &a1) const;

    void set_string(const mString &a2, const mString &a3);

    void set_string(strings_t a2, const mString &a3);

    static void os_developer_init();

    static os_developer_options *&instance;
};

using int_names_t = const char *[76];
extern int_names_t &int_names;

using flag_names_t = const char *[150];
extern flag_names_t &flag_names;

using string_names_t = const char *[14];
extern string_names_t &string_names;

using flag_defaults_t = BOOL[150];
extern flag_defaults_t &flag_defaults;

extern void os_developer_options_patch();
