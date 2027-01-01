#include "render_choice.h"

#include "render_choice_api.h"

#include "controller_ini.h"
#include "ini_store.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

constexpr const char *LOOK = "Look";

struct level_key {
    const char *name;
    int lowest;
    int highest;
    int standard;  // without a quality preset, as "high"
};

// Order of the levels in render_choice_api.h
constexpr level_key LEVEL_KEYS[USM_RENDER_LEVELS] = {{"Reflections", 1, 2, 2}, {"Shadows", 0, 2, 1}, {"Distance", 0, 2, 2}, {"Smoothing", 0, 2, 1},
                                                     {"Rooms", 0, 1, 1},       {"Rain", 0, 1, 1},    {"People", 0, 3, 3},   {"Cars", 0, 3, 3}};

usm_render_choice_block g_block{USM_RENDER_CHOICE_VERSION, sizeof(usm_render_choice_block), 0, 1, 1, 100, 100, 100, 100, {2, 1, 2, 1, 1, 1, 3, 3}, 0};
static_assert(sizeof(usm_render_choice_block) == (10 + USM_RENDER_LEVELS) * 4);

// A number between 0 and the highest one. No number ("auto" without a preset, or empty): the standard
int number(const char *section, const char *key, int highest, int standard)
{
    const auto text = modern_ini::get_string(section, key, "");
    const bool is_number = !text.empty() && std::isdigit(static_cast<unsigned char>(text[0])) != 0;
    return is_number ? std::clamp(std::atoi(text.c_str()), 0, highest) : standard;
}

// The host may change it while the game runs, so it is asked for every time
std::string variable(const char *name)
{
    char text[256]{};
    const DWORD length = GetEnvironmentVariableA(name, text, sizeof(text));
    return length > 0 && length < sizeof(text) ? text : "";
}

// -1 = the key is not there
int style_in_file() { return number(LOOK, "Style", render_choice::STYLE_LAST, -1); }

}  // namespace

namespace render_choice {

renderer state()
{
    const auto text = variable("USM_RENDERER");
    return text == "ready" ? renderer::ready : text == "original" ? renderer::original : text == "failed" ? renderer::failed : renderer::none;
}

const char *why_failed()
{
    static std::string s_text;
    s_text = variable("USM_RENDERER_WHY");
    return s_text.c_str();
}

bool remastered()
{
    const int graphics = number(LOOK, "Graphics", 1, -1);
    return graphics >= 0 ? graphics != 0 : style_in_file() != 0;
}

void choose_remastered(bool on)
{
    if (on && style_in_file() == 0) {
        ini_store::set(LOOK, "Style", "1");  // 0 was "Original" in older files
    }
    ini_store::set(LOOK, "Graphics", on ? "1" : "0");
}

bool waits_for_restart()
{
    return state() == renderer::original && remastered();
}

int style()
{
    return std::max(style_in_file(), static_cast<int>(STYLE_MODERN));  // without the key it is Modern, the default of the menu
}

void choose_style(int style)
{
    // An older file: Style=0 alone means Original and must not turn into Remastered here
    if (number(LOOK, "Graphics", 1, -1) < 0) {
        ini_store::set(LOOK, "Graphics", remastered() ? "1" : "0");
    }
    ini_store::set(LOOK, "Style", std::to_string(std::clamp(style, static_cast<int>(STYLE_MODERN), static_cast<int>(STYLE_LAST))));
}

int shown_style()
{
    return remastered() && !waits_for_restart() ? style() : 0;
}

void refresh()
{
    g_block.remastered = remastered() ? 1 : 0;
    g_block.style = style();
    g_block.strength = number(LOOK, "Strength", 100, 100);
    g_block.dots = number(LOOK, "Dots", 100, 100);
    g_block.offset = number(LOOK, "Offset", 100, 100);
    g_block.ink = number(LOOK, "Ink", 100, 100);
    for (int i = 0; i < USM_RENDER_LEVELS; ++i) {
        g_block.level[i] = std::max(number("Remastered", LEVEL_KEYS[i].name, LEVEL_KEYS[i].highest, LEVEL_KEYS[i].standard), LEVEL_KEYS[i].lowest);
    }
    InterlockedIncrement(reinterpret_cast<volatile LONG *>(&g_block.changes));
}

void page_shown(bool open)
{
    InterlockedExchange(reinterpret_cast<volatile LONG *>(&g_block.open), open ? 1 : 0);
}

}  // namespace render_choice

extern "C" const usm_render_choice_block *usm_render_choice()
{
    return &g_block;
}

extern "C" usm_city_frame_block *usm_city_frame()
{
    static usm_city_frame_block s_block{1, sizeof(usm_city_frame_block), 0, 0, 0};
    return &s_block;
}

extern "C" usm_look_state_block *usm_look_state()
{
    static usm_look_state_block s_block{1, sizeof(usm_look_state_block), 0, 0, 0, 0, 0, 0, {}, {}, 0, 0, 0, 0, {}, nullptr, 0, 0, 0, 0, 0};
    return &s_block;
}
