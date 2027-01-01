// New look of the pages for awards, game status and city goals of the pause menu. All three are the same menu
// (pause_menu_status), which only fills in other texts.
//
// Same technique as menu_skin.cpp: only Draw is replaced, the original keeps its states and texts.

#include "awards.h"
#include "menu_pages.h"
#include "menu_shared.h"

#include "controller_ini.h"

#include "variable.h"

#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <string>

namespace {

using namespace menu_shared;

constexpr uintptr_t STATUS_DRAW = 0x0061D510;
constexpr uintptr_t HIT_SCROLLBAR = 0x00581F00;

// Texts of the page: title, explanation, then names and values of the visible rows
constexpr size_t STATUS_TEXTS = 0xA4;
constexpr int FIRST_ROW = 2;
constexpr int VALUES = 6;  // from a name to its value
constexpr int CITY_GOALS = 2;
constexpr int GOALS = 4;
constexpr int TEXT_NEW_MISSION = 292;

menu_view::status_model g_model;
menu_view::animation g_animation;
menu_view::areas g_areas;
double g_drawn = -10.0;
bool g_waiting = false;

void render_page(unsigned int *&, void *)
{
    if (!g_waiting) {
        return;
    }

    g_waiting = false;
    render([](float width, float height) {
        const double now = seconds();
        menu_view::draw_status(g_model, g_options, g_animation, g_areas, width, height, now);
        g_drawn = now;
        page_drawn(g_areas);
    });
}

void *status_text(void *page, int index)
{
    return field<void *>(page, STATUS_TEXTS + static_cast<size_t>(index) * 4);
}

// "3/8", negative = something else
float share_of(const std::wstring &value)
{
    int done = 0;
    int all = 0;
    if (std::swscanf(value.c_str(), L"%d/%d", &done, &all) != 2 || all <= 0) {
        return -1.0f;
    }
    return std::clamp(static_cast<float>(done) / static_cast<float>(all), 0.0f, 1.0f);
}

// The game greys these goals out. Knows only the four city goals.
bool is_reached(void *page, int goal)
{
    using function_t = bool(__fastcall *)(void *, void *, int);
    return reinterpret_cast<function_t>(0x0060FE80)(field<void *>(page, 0xF8), nullptr, goal);
}

bool read_status(void *page)
{
    auto *system = field<void *>(page, 0xE8);
    const int mode = field<int>(page, 0xEC);
    if (system == nullptr || mode < 0 || mode > CITY_GOALS || field<int>(page, 0x104) != VALUES) {
        return false;
    }
    for (int i = 0; i < FIRST_ROW + 2 * VALUES; ++i) {
        if (status_text(page, i) == nullptr) {
            return false;
        }
    }

    static transition s_transition;
    static int s_mode = -1;
    if (s_mode != mode) {
        s_mode = mode;
        g_animation = {};
    }

    auto &model = g_model;
    model.open = s_transition.is_open(system);
    model.title = upper(text_of(status_text(page, 0)));
    model.explanation.clear();
    for (const auto &line : lines_of(status_text(page, 1))) {
        model.explanation += (model.explanation.empty() ? L"" : L" ") + line;
    }

    using count_t = int(__fastcall *)(void *, void *);
    model.count = reinterpret_cast<count_t>(0x00610180)(page, nullptr);
    model.first = std::max(field<int>(page, 0x128), 0);
    model.rows.clear();
    bool all_reached = mode == CITY_GOALS;
    for (int i = 0; i < std::min(model.count, menu_view::STATUS_ROWS); ++i) {
        menu_view::status_model::row row;
        row.label = text_of(status_text(page, FIRST_ROW + i));
        row.value = text_of(status_text(page, FIRST_ROW + VALUES + i));
        if (mode == CITY_GOALS && i < GOALS) {
            row.progress = share_of(row.value);
            row.reached = is_reached(page, i);
            all_reached &= row.reached;
        }
        model.rows.push_back(std::move(row));
    }

    // is_reached() is only true while a story mission waits for the goals, so this is the condition of the original.
    model.banner = all_reached && field<int>(system, 0x0C) == 3 ? game_text(TEXT_NEW_MISSION) : std::wstring{};

    model.back_selected = field<bool>(page, 0x12C);
    const int selected = field<int>(page, 0x108) - FIRST_ROW;
    model.selected = model.back_selected || selected < 0 || selected >= static_cast<int>(model.rows.size()) ? -1 : selected;
    model.hints = {make_hint(current_style(), action::back, TEXT_BACK)};
    if (awards::is_available()) {
        auto hint = make_hint(current_style(), action::select, TEXT_SELECT);
        hint.label = to_wide(awards::title());
        model.hints.insert(model.hints.begin(), hint);
    }
    return true;
}

void __fastcall status_draw(void *page, void *)
{
    draw_menu(page, STATUS_DRAW, read_status, render_page, g_waiting);
}

// Returns the number of the text.
int __fastcall hit_row(void *cursor, void *, void **texts, int count, int right, int start, int left)
{
    if (!recent(g_drawn)) {
        return reinterpret_cast<hit_text_t>(HIT_TEXT)(cursor, nullptr, texts, count, right, start, left);
    }

    const int row = find_entry(cursor, g_areas, 0, std::min(count - FIRST_ROW, menu_view::STATUS_ROWS));
    return row < 0 ? -1 : row + FIRST_ROW;
}

// 0 = "back"
int __fastcall hit_back(void *cursor, void *)
{
    if (!recent(g_drawn)) {
        return reinterpret_cast<hit_area_t>(HIT_AREA)(cursor, nullptr);
    }
    return find_entry(cursor, g_areas, menu_view::STATUS_ROWS, menu_view::STATUS_ROWS + 1) < 0 ? -1 : 0;
}

// 1 = up, 2 = down
int __fastcall hit_scrollbar(void *cursor, void *, void *handle, void *up, void *down)
{
    if (!recent(g_drawn)) {
        using hit_t = int(__fastcall *)(void *, void *, void *, void *, void *);
        return reinterpret_cast<hit_t>(HIT_SCROLLBAR)(cursor, nullptr, handle, up, down);
    }

    float x = 0.0f;
    float y = 0.0f;
    if (cursor_position(cursor, g_areas, x, y)) {
        for (int i = 0; i < 2; ++i) {
            if (g_areas.choices[i].contains(x, y)) {
                return i + 1;
            }
        }
    }
    return -1;
}

}  // namespace

void menu_skin_status()
{
    if (modern_ini::get_int(SECTION, "StatusSkin", 1) != 0 &&
        install("awards, status and city goals", {{0x008940B8, STATUS_DRAW, status_draw}},
                {{0x0062ACFD, HIT_TEXT, address_of(hit_row)},
                 {0x0062ADED, HIT_TEXT, address_of(hit_row)},
                 {0x0062AD1A, HIT_AREA, address_of(hit_back)},
                 {0x0062AE41, HIT_AREA, address_of(hit_back)},
                 {0x0062AD5A, HIT_SCROLLBAR, address_of(hit_scrollbar)}})) {
        install_cursor();
    }
}
