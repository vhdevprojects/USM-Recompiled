// New look of the options (audio, video, controls, keys) and of the questions and messages of the same window
// library.
//
// The options are a dialog with a loop of its own (0x005A4F40). It draws in one place only: 0x005A51C0 calls
// 0x00585AD0, which draws every element of the dialog and then the mouse pointer. The hook reads the elements,
// draws them with menu_pages.cpp and lets the original draw only the pointer. Elements check the mouse against
// their own rectangle, so the rectangles are moved to where the elements are drawn now.

#include "menu_pages.h"
#include "menu_shared.h"

#include "controller.h"
#include "controller_ini.h"

#include "ngl.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace menu_shared;

constexpr uintptr_t DRAW_CALL = 0x005A51C0;
constexpr uintptr_t DRAW_DIALOG = 0x00585AD0;

// vtables of the elements
constexpr uint32_t TEXT = 0x0088ED20;
constexpr uint32_t BUTTON = 0x0088F180;
constexpr uint32_t SELECTOR = 0x0088F1E8;
constexpr uint32_t SLIDER = 0x0088E6F8;
constexpr uint32_t TABLE = 0x0088E8E8;
constexpr uint32_t SCROLLBAR = 0x0088E758;
constexpr uint32_t PARENT_DIALOG = 0x0088EE18;

// dialog
constexpr size_t DIALOG_ITEMS = 0x14;
constexpr size_t DIALOG_COUNT = 0x1C;
constexpr size_t DIALOG_POINTER_SHOWN = 0x38;

// element
constexpr size_t ITEM_RECT = 0x04;  // x0 y0 x1 y1, pixels
constexpr size_t ITEM_ENABLED = 0x24;
constexpr size_t ITEM_TEXT = 0x28;
constexpr size_t ITEM_SHOWN = 0x51;
constexpr size_t ITEM_PARENT = 0x74;
constexpr size_t ITEM_CHOSEN = 0x78;
constexpr size_t ITEM_SLIDER = 0x80;
constexpr size_t SELECTOR_BEGIN = 0xA0;
constexpr size_t SELECTOR_END = 0xA4;
constexpr size_t SELECTOR_INDEX = 0xAC;
constexpr size_t SLIDER_VALUE = 0x78;
constexpr size_t SLIDER_RANGE = 0x7C;

struct item_list {
    int allocator;
    void **begin;
    void **end;
    void **capacity;
};

struct rect {
    int x0, y0, x1, y1;
};

constexpr int TABLE_PLACES = 13;  // as in the original, the keys scroll by this number

uint32_t kind(void *item)
{
    return item != nullptr ? field<uint32_t>(item, 0) : 0;
}

bool is_visible(void *item)
{
    return item != nullptr && field<bool>(item, ITEM_SHOWN);
}

std::wstring label_of(void *item)
{
    return upper(to_wide(field<const char *>(item, ITEM_TEXT)));
}

std::wstring option_text(const char *key)
{
    using function_t = const char *(__cdecl *)(void *, const char *);
    return upper(to_wide(reinterpret_cast<function_t>(0x0081C580)(var<void *>(0x0096190C), key)));
}

void place(void *item, const menu_view::area &area)
{
    field<rect>(item, ITEM_RECT) = {static_cast<int>(area.x0), static_cast<int>(area.y0), static_cast<int>(area.x1),
                                    static_cast<int>(area.y1)};
}

// The pad acts as keyboard here and the input object of the game rests, so Windows is asked for the last key.
pad_style hint_style()
{
    static bool s_pad = false;
    gamepad_usage pad;
    LASTINPUTINFO last{sizeof(LASTINPUTINFO), 0};
    if (gamepad_last_used(pad) && GetLastInputInfo(&last) != 0) {
        const double idle = static_cast<double>(GetTickCount() - last.dwTime) * 0.001;
        if (std::abs(idle - pad.idle_seconds) > 0.05) {
            s_pad = pad.idle_seconds < idle;
        }
    }
    return current_style(s_pad);
}

//--------------------------------------------------------------------------------------------- options

menu_view::options_model g_model;
menu_view::animation g_animation;
menu_view::options_areas g_areas;
std::vector<void *> g_rows;     // elements of the rows of g_model
std::vector<void *> g_sliders;  // nullptr = none
void *g_tabs[3]{};
void *g_table = nullptr;
void *g_scrollbar = nullptr;
bool g_known = false;  // g_model is filled

bool read_row(void *item, menu_view::option_row &row)
{
    if (kind(item) != BUTTON && kind(item) != SELECTOR) {
        return false;
    }

    row = {};
    row.label = label_of(item);
    row.disabled = !field<bool>(item, ITEM_ENABLED);
    if (kind(item) == SELECTOR) {
        auto **begin = field<const char **>(item, SELECTOR_BEGIN);
        auto **end = field<const char **>(item, SELECTOR_END);
        const int index = field<int>(item, SELECTOR_INDEX);
        if (begin == nullptr || index < 0 || index >= end - begin) {
            return false;
        }

        row.value = upper(to_wide(begin[index]));
        row.arrows = true;
    }

    auto *slider = field<void *>(item, ITEM_SLIDER);
    if (kind(slider) == SLIDER && is_visible(slider)) {
        row.slider = true;
        row.amount = field<float>(slider, SLIDER_VALUE);
        row.range = field<float>(slider, SLIDER_RANGE);
        if (item == var<void *>(0x009659B0)) {
            row.low = option_text("OPT_NEAR");
            row.high = option_text("OPT_FAR");
        }

        // Resolution: "text (value)"
        const auto open = row.label.rfind(L'(');
        if (row.value.empty() && open != std::wstring::npos && open > 1 && row.label.back() == L')') {
            row.value = row.label.substr(open + 1, row.label.size() - open - 2);
            row.label.resize(row.label.find_last_not_of(L' ', open - 1) + 1);
        }
    }

    return true;
}

menu_view::binding_cell read_cell(void *table, uint8_t *row, int column)
{
    menu_view::binding_cell cell;
    const int player = field<int>(table, 0x40C);
    const auto place_of = static_cast<size_t>(12 * (3 * player + column));
    const int device = field<int>(row, place_of + 0xC4);
    const int key = field<int>(row, place_of + 0xC8);

    using name_t = const char *(__fastcall *)(void *, void *, int, int);
    auto *names = field<void *>(table, 0x418);
    const char *name = names != nullptr ? reinterpret_cast<name_t>(0x00820890)(names, nullptr, device, key) : nullptr;
    if (name == nullptr || *name == '\0') {
        cell.text = L"-";  // nothing assigned
        return cell;
    }

    cell.text = upper(to_wide(name));
    if (device >= 3 && device <= 6) {
        cell.device = L"JOY " + std::to_wstring(device - 2);
    }
    return cell;
}

bool read_table(menu_view::options_model &model)
{
    auto *table = var<void *>(0x0096193C);
    if (kind(table) != TABLE) {
        return false;
    }

    g_table = table;
    g_scrollbar = field<void *>(table, 0x408);
    if (g_scrollbar != nullptr && kind(g_scrollbar) != SCROLLBAR) {
        g_scrollbar = nullptr;
    }

    for (int c = 0; c < 4; ++c) {
        model.columns[c] = upper(to_wide(&field<char>(table, 0xA0 + static_cast<size_t>(c) * 0xC8)));
    }

    const int first = std::max(field<int>(table, 0x94), 0);
    const int capture_row = field<int>(table, 0x8C);
    const int capture_column = field<int>(table, 0x90);
    auto *row = field<uint8_t *>(table, 0x88);
    int index = 0;
    for (; row != nullptr && index < first; ++index) {
        row = field<uint8_t *>(row, 0xF4);
    }

    model.lines.clear();
    for (; row != nullptr && static_cast<int>(model.lines.size()) < TABLE_PLACES; ++index) {
        auto &line = model.lines.emplace_back();
        line[0].text = upper(to_wide(reinterpret_cast<const char *>(row + 8)));
        for (int c = 1; c < 4; ++c) {
            auto &cell = line[static_cast<size_t>(c)];
            if (index == capture_row && c == capture_column + 1) {
                cell.text = L"?????";
            } else {
                cell = read_cell(table, row, c);
            }
        }
        row = field<uint8_t *>(row, 0xF4);
    }

    model.line_count = TABLE_PLACES;
    model.line = -1;
    model.column = -1;
    if (var<bool>(0x00965C20)) {
        model.column = field<int>(table, 0x410);
        model.line = field<int>(table, 0x414);
    } else if (capture_column >= 0) {
        model.column = capture_column + 1;
        model.line = capture_row - first;
    }

    if (g_scrollbar != nullptr) {
        model.scroll = field<float>(g_scrollbar, 0x88);
        model.thumb = field<float>(g_scrollbar, 0x8C);
    }
    return true;
}

bool read_options()
{
    auto *rows = var<item_list *>(0x00961928);
    auto *page = var<item_list *>(0x00965BD4);
    if (rows == nullptr || page == nullptr || rows->begin == nullptr || rows->end - rows->begin > 32) {
        return false;
    }

    auto &model = g_model;
    void *tabs[3]{var<void *>(0x00965BD8), var<void *>(0x00961918), var<void *>(0x009659A4)};
    auto *active = var<void *>(0x00965BE8);
    model.title = upper(game_text(TEXT_OPTIONS));
    model.tab = std::clamp(var<int>(0x0096594C), 0, 2);
    for (int i = 0; i < 3; ++i) {
        if (kind(tabs[i]) != BUTTON) {
            return false;
        }
        g_tabs[i] = tabs[i];
        model.tabs[i] = label_of(tabs[i]);
        if (tabs[i] == active) {
            model.tab = i;
        }
    }

    const bool in_table = var<bool>(0x00965C20);
    auto *current = var<void *>(0x0096192C);
    model.tabs_selected = !in_table && current == tabs[0];
    model.selected = -1;
    model.rows.clear();
    g_rows.clear();
    g_sliders.clear();
    for (auto **item = rows->begin; item != rows->end; ++item) {
        if (*item == tabs[0] || !is_visible(*item)) {
            continue;
        }

        menu_view::option_row row;
        if (!read_row(*item, row)) {
            return false;
        }
        if (!in_table && *item == current) {
            model.selected = static_cast<int>(g_rows.size());
        }
        g_sliders.push_back(row.slider ? field<void *>(*item, ITEM_SLIDER) : nullptr);
        g_rows.push_back(*item);
        model.rows.push_back(std::move(row));
    }

    g_table = nullptr;
    g_scrollbar = nullptr;
    model.table = page == &var<item_list>(0x00966CF0);
    if (model.table && !read_table(model)) {
        return false;
    }

    // Only entries without a value react to the select key, everything else is changed to the left and right.
    const auto style = hint_style();
    model.hints.clear();
    if (in_table || (model.selected >= 0 && !model.rows[static_cast<size_t>(model.selected)].arrows &&
                     !model.rows[static_cast<size_t>(model.selected)].slider)) {
        model.hints.push_back(make_hint(style, action::select, TEXT_SELECT));
    }
    model.hints.push_back(make_hint(style, action::back, TEXT_BACK));
    return true;
}

// The mouse follows the picture.
void place_options()
{
    for (size_t i = 0; i < 3; ++i) {
        place(g_tabs[i], g_areas.tabs[i]);
    }

    for (size_t i = 0; i < g_rows.size() && i < g_areas.rows.size(); ++i) {
        place(g_rows[i], g_areas.rows[i]);
        if (g_sliders[i] != nullptr) {
            place(g_sliders[i], g_areas.sliders[i]);
        }
    }

    if (g_table != nullptr && g_areas.line_height >= 1.0f) {
        auto area = g_areas.table;
        area.y1 += 1.0f;  // so that the number of lines is not rounded down
        place(g_table, area);
        field<int>(g_table, 0x3D0) = static_cast<int>(g_areas.header_height);
        field<int>(g_table, 0x3D4) = static_cast<int>(g_areas.line_height);
        if (g_scrollbar != nullptr) {
            place(g_scrollbar, g_areas.scrollbar);
            field<int>(g_scrollbar, 0x98) = static_cast<int>(g_areas.scrollbar.x1 - g_areas.scrollbar.x0);
        }
    }
}

//-------------------------------------------------------------------------------- questions and messages

menu_view::pause_model g_question;
menu_view::animation g_question_animation;
menu_view::areas g_question_areas;
void *g_buttons[2]{};

bool read_question(void *dialog)
{
    auto **items = field<void **>(dialog, DIALOG_ITEMS);
    const int count = field<int>(dialog, DIALOG_COUNT);
    if (items == nullptr || count < 2 || count > 32) {
        return false;
    }

    auto &model = g_question;
    std::wstring text;
    void *buttons[2]{};
    int button_count = 0;
    for (int i = 0; i < count; ++i) {
        if (!is_visible(items[i])) {
            continue;
        }
        if (kind(items[i]) == TEXT) {
            text += (text.empty() ? L"" : L" ") + to_wide(field<const char *>(items[i], ITEM_TEXT));
        } else if (kind(items[i]) == BUTTON) {
            if (button_count == 2) {
                return false;
            }
            buttons[button_count++] = items[i];
        }
    }

    if (text.empty() || button_count == 0) {
        return false;
    }

    model.dialog = true;
    model.selected_button = 0;
    static std::wstring s_text;
    if (text != s_text) {
        s_text = text;
        model.dialog_text = menu_view::wrap_text(text, 38);
    }

    // The order of the original stays: the first button is on the left.
    if (button_count == 2 && field<rect>(buttons[0], ITEM_RECT).x0 > field<rect>(buttons[1], ITEM_RECT).x0) {
        std::swap(buttons[0], buttons[1]);
    }
    for (int i = 0; i < 2; ++i) {
        g_buttons[i] = buttons[i];
        model.buttons[i] = buttons[i] != nullptr ? label_of(buttons[i]) : std::wstring{};
        if (buttons[i] != nullptr && field<bool>(buttons[i], ITEM_CHOSEN)) {
            model.selected_button = i;
        }
    }

    const auto style = hint_style();
    model.dialog_hints = {make_hint(style, action::select, TEXT_SELECT)};
    if (button_count == 2) {
        model.dialog_hints.push_back(make_hint(style, action::back, TEXT_BACK));
    }
    return true;
}

//--------------------------------------------------------------------------------------------- drawing

// count: number of elements drawn by the original
void draw_original(void *dialog, int count, bool pointer)
{
    const int items = field<int>(dialog, DIALOG_COUNT);
    const auto shown = field<uint8_t>(dialog, DIALOG_POINTER_SHOWN);
    if (count >= 0) {
        field<int>(dialog, DIALOG_COUNT) = count;
    }
    if (!pointer) {
        field<uint8_t>(dialog, DIALOG_POINTER_SHOWN) = 0;
    }
    reinterpret_cast<draw_t>(DRAW_DIALOG)(dialog, nullptr);
    field<int>(dialog, DIALOG_COUNT) = items;
    field<uint8_t>(dialog, DIALOG_POINTER_SHOWN) = shown;
}

bool draw_new(void *dialog)
{
    if (has_failed() || g_Direct3DDevice == nullptr || field<void *>(dialog, 0x08) != g_Direct3DDevice) {
        return false;
    }

    auto *options = var<void *>(0x00965DE0);
    if (dialog == options) {
        g_known = read_options();
        if (!g_known) {
            return false;
        }

        float width = 0.0f;
        float height = 0.0f;
        if (!begin_page(width, height)) {
            return false;
        }
        menu_view::draw_options(g_model, g_options, g_animation, g_areas, width, height, seconds());
        end_page();
        place_options();
        return true;
    }

    if (!read_question(dialog)) {
        return false;
    }

    // Behind it: the options or a copy of the last picture
    auto *background = field<void **>(dialog, DIALOG_ITEMS)[0];
    const bool on_options =
        kind(background) == PARENT_DIALOG && field<void *>(background, ITEM_PARENT) == options && options != nullptr && g_known;
    if (!on_options) {
        draw_original(dialog, 1, false);
    }

    float width = 0.0f;
    float height = 0.0f;
    if (!begin_page(width, height)) {
        return false;
    }
    const double now = seconds();
    if (on_options) {
        g_model.hints.clear();
        menu_view::options_areas unused;
        menu_view::draw_options(g_model, g_options, g_animation, unused, width, height, now);
    }
    menu_view::draw_question(g_question, g_options, g_question_animation, g_question_areas, width, height, now);
    end_page();
    for (int i = 0; i < 2; ++i) {
        if (g_buttons[i] != nullptr) {
            place(g_buttons[i], g_question_areas.buttons[i]);
        }
    }
    return true;
}

void __fastcall draw_dialog(void *dialog, void *)
{
    const bool drawn = draw_new(dialog);
    draw_original(dialog, drawn ? 0 : -1, true);
}

}  // namespace

void menu_skin_options()
{
    if (modern_ini::get_int(SECTION, "OptionsSkin", 1) != 0) {
        install("options", {}, {{DRAW_CALL, DRAW_DIALOG, address_of(draw_dialog)}});
    }
}
