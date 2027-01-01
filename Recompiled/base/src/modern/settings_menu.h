#pragma once

#include "language.h"

#include <cstddef>
#include <string>
#include <vector>

// Settings pages: the settings of usm_modern.ini and of the game that players want to choose in one place, opened by "Options" in the main menu
// and in the pause menu. See SettingsPages in [Menu] of usm_modern.ini.
//
// Everything comes from ONE table. Another module adds its lines like this, in its patch function:
//
//     static constexpr settings::row ROWS[] = {
//         settings::toggle(settings::GAME, "SideJobs", "Enabled", true,
//                          words<"Side jobs", ...>, words<"Pedestrians ask for help.", ...>, settings::RESTART),
//         settings::number(settings::GAME, "SideJobs", "WaitMinutes", "5", 1, 30, 1, " min",
//                          words<...>, words<...>, settings::NOW, &reload_side_jobs),
//     };
//     settings::add(ROWS);
//
// The value is written to usm_modern.ini (only the value, comments stay) and modern_ini::get_...() returns it at once, so
// the function for reloading only has to read its section again. All rows have to live forever (static constexpr).
namespace settings {

enum page_id {
    GAME, SCREEN, PICTURE, CAMERA, CONTROLLER, DISPLAY, SOUND, CHEATS, PAGE_COUNT  // about 5 to 8 lines each
};

enum class kind {
    heading,  // only the name
    toggle,   // 0 and 1
    choice,   // one of options or of list()
    number,   // low to high in steps, options = names for special values such as "0" = "off"
    button,   // button of the controller, asked for by pressing it
    key,      // key of the keyboard, the same. options[0].value = value for "none"
    action    // calls run()
};

enum effect { NOW, RESTART };

struct option {
    const char *value = nullptr;  // as in the ini
    language::phrase name{};      // empty = value itself
};

struct item {  // of a list that only exists while the game runs
    std::string value;
    std::string name;
};

struct row {
    page_id page = GAME;
    kind type = kind::toggle;
    const char *section = nullptr;
    const char *key = nullptr;
    const char *standard = "0";  // the value that counts without the key
    language::phrase name{};
    language::phrase help{};
    effect when = NOW;
    void (*apply)() = nullptr;  // after every change

    float low = 0;
    float high = 1;
    float step = 1;
    const char *unit = "";
    const option *options = nullptr;
    size_t option_count = 0;

    // Values that are not in usm_modern.ini
    std::string (*get)() = nullptr;
    void (*set)(const std::string &) = nullptr;
    std::string (*standard_now)() = nullptr;  // instead of standard
    std::vector<item> (*list)() = nullptr;
    void (*run)() = nullptr;
    bool (*visible)() = nullptr;
    const char *behind = nullptr;  // see behind()
    bool (*waits)() = nullptr;  // a restart is needed, for rows that stand for several values
    const char *(*blocked)() = nullptr;  // why the row cannot be changed now (it is grey then), nullptr = it can
};

void add(const row *rows, size_t count);

template <size_t N>
void add(const row (&rows)[N])
{
    add(rows, N);
}

// Value of a row as in the ini
std::string value_of(const row &r);
void change(const row &r, const std::string &value);

// Calls the function after every change of this key, for a module that is not the owner of the line
void on_change(const char *section, const char *key, void (*function)());

// True while the pages are shown
bool is_open();

// Short message above the rows for a few seconds
void notify(const char *text);

// ---------------------------------------------------------------------------------------------
// Short forms for the table

constexpr row heading(page_id page, language::phrase name, bool (*visible)() = nullptr)
{
    row r;
    r.page = page;
    r.type = kind::heading;
    r.name = name;
    r.visible = visible;
    return r;
}

constexpr row toggle(page_id page, const char *section, const char *key, bool standard, language::phrase name, language::phrase help,
                     effect when = NOW, void (*apply)() = nullptr)
{
    row r;
    r.page = page;
    r.type = kind::toggle;
    r.section = section;
    r.key = key;
    r.standard = standard ? "1" : "0";
    r.name = name;
    r.help = help;
    r.when = when;
    r.apply = apply;
    return r;
}

constexpr row number(page_id page, const char *section, const char *key, const char *standard, float low, float high, float step, const char *unit,
                     language::phrase name, language::phrase help, effect when = NOW, void (*apply)() = nullptr)
{
    row r = toggle(page, section, key, false, name, help, when, apply);
    r.type = kind::number;
    r.standard = standard;
    r.low = low;
    r.high = high;
    r.step = step;
    r.unit = unit;
    return r;
}

template <size_t N>
constexpr row number(page_id page, const char *section, const char *key, const char *standard, float low, float high, float step, const char *unit,
                     const option (&special)[N], language::phrase name, language::phrase help, effect when = NOW, void (*apply)() = nullptr)
{
    row r = number(page, section, key, standard, low, high, step, unit, name, help, when, apply);
    r.options = special;
    r.option_count = N;
    return r;
}

template <size_t N>
constexpr row choice(page_id page, const char *section, const char *key, const char *standard, const option (&options)[N], language::phrase name,
                     language::phrase help, effect when = NOW, void (*apply)() = nullptr)
{
    row r = toggle(page, section, key, false, name, help, when, apply);
    r.type = kind::choice;
    r.standard = standard;
    r.options = options;
    r.option_count = N;
    return r;
}

constexpr row button(page_id page, const char *section, const char *key, const char *standard, language::phrase name, language::phrase help,
                     void (*apply)())
{
    row r = toggle(page, section, key, false, name, help, NOW, apply);
    r.type = kind::button;
    r.standard = standard;
    return r;
}

// letters: also letters and digits, otherwise only F1 to F12
template <size_t N>
constexpr row key(page_id page, const char *section, const char *name_in_ini, const char *standard, bool letters, const option (&none)[N],
                  language::phrase name, language::phrase help, effect when = NOW, void (*apply)() = nullptr)
{
    row r = choice(page, section, name_in_ini, standard, none, name, help, when, apply);
    r.type = kind::key;
    r.high = letters ? 1.0f : 0.0f;
    return r;
}

constexpr row action(page_id page, language::phrase name, language::phrase help, void (*run)())
{
    row r;
    r.page = page;
    r.type = kind::action;
    r.name = name;
    r.help = help;
    r.run = run;
    return r;
}

// Value from functions instead of the ini
constexpr row with_values(row r, std::string (*get)(), void (*set)(const std::string &), bool (*visible)() = nullptr)
{
    r.get = get;
    r.set = set;
    r.visible = visible;
    return r;
}

constexpr row only_if(row r, bool (*visible)())
{
    r.visible = visible;
    return r;
}

constexpr row with_list(row r, std::vector<item> (*list)())
{
    r.list = list;
    return r;
}

constexpr row with_waits(row r, bool (*waits)())
{
    r.waits = waits;
    return r;
}

constexpr row blocked_if(row r, const char *(*why)())
{
    r.blocked = why;
    return r;
}

constexpr row with_standard(row r, std::string (*standard)())
{
    r.standard_now = standard;
    return r;
}

// For the lines of a mod: place behind the line with this English name on the same page, "" = first of the page. The next lines of the same table
// follow it. Without that name the line comes to the end of the page.
constexpr row behind(const char *name, row r)
{
    r.behind = name;
    return r;
}

}  // namespace settings

// The lines of all existing sections (settings_rows.cpp)
extern void settings_rows();

// Runs the original options of the game on the table of keys for keyboard and mouse. From inside the step of the game.
extern void settings_open_key_table();

extern void settings_menu_patch();
