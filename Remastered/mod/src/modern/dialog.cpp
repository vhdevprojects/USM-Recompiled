// New look of fe_dialog_text, the text box that stops the game: hints ("PRESS Q TO PUNCH"), mission completed or
// failed, rewards and questions. It is the first menu of the pause menu system.
//
// Only Draw is replaced. The original has no effect besides drawing, so it does not run at all while the new look is
// possible. Opening, closing, waiting time, keys, sounds and the answer stay with the game. The places for the mouse
// follow the new buttons.

#include "dialog.h"

#include "language.h"
#include "menu_shared.h"
#include "rich_text.h"
#include "ui_canvas.h"

#include "controller_ini.h"

#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

namespace {

using namespace menu_shared;

constexpr uintptr_t DRAW = 0x0060D5F0;
constexpr uintptr_t HIT_SCROLLBAR = 0x00581F00;

// fe_dialog_text
constexpr size_t TITLE = 0x78;
constexpr size_t BODY = 0x7C;
constexpr size_t LONG_BODY = 0x80;  // used if IS_LONG
constexpr size_t BUTTON_LEFT = 0x84;
constexpr size_t BUTTON_RIGHT = 0x88;
constexpr size_t BUTTON_MIDDLE = 0x8C;
constexpr size_t OPENING = 0x90;  // PanelAnimFile, running at 0x2D
constexpr size_t CLOSING = 0x94;
constexpr size_t ANSWERED = 0x98;
constexpr size_t IS_QUESTION = 0x99;
constexpr size_t LEFT_SELECTED = 0x9A;
constexpr size_t FLAVOR = 0x9C;  // 1 hint, 2 completed, 3 failed, 4 reward
constexpr size_t IS_LONG = 0xA0;
constexpr size_t TIME = 0xFC;    // the buttons work when it reaches WAIT
constexpr size_t WAIT = 0x100;

struct model_t {
    std::string title;
    std::vector<rich_text::paragraph> text;
    int flavor = 0;
    std::string buttons[2];  // one: the first
    int button_count = 1;
    int selected = 0;
    bool ready = false;  // for an answer
    menu_view::hint hint;
};

ui::canvas g_canvas;
model_t g_model;
menu_view::areas g_areas;  // buttons only
float g_shown = 0;
double g_drawn = -10.0;

std::string narrow(const std::wstring &text)
{
    std::string result(text.size(), '\0');
    const int length = WideCharToMultiByte(1252, 0, text.c_str(), static_cast<int>(text.size()), result.data(),
                                           static_cast<int>(result.size()), nullptr, nullptr);
    result.resize(static_cast<size_t>(std::max(length, 0)));
    return result;
}

std::string upper_text(void *element)
{
    auto result = rich_text::plain(element);
    if (!result.empty()) {
        CharUpperBuffA(result.data(), static_cast<DWORD>(result.size()));
    }
    return result;
}

bool is_playing(void *animation)
{
    return animation != nullptr && field<bool>(animation, 0x2D);
}

bool read(void *box)
{
    for (const size_t offset : {TITLE, BODY, LONG_BODY, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_MIDDLE}) {
        if (field<void *>(box, offset) == nullptr) {
            return false;
        }
    }

    auto &m = g_model;
    auto *body = field<void *>(box, field<bool>(box, IS_LONG) ? LONG_BODY : BODY);
    rich_text::refresh(body);
    m.text = rich_text::read(body);
    m.title = upper_text(field<void *>(box, TITLE));
    m.flavor = field<int>(box, FLAVOR);
    if (field<bool>(box, IS_QUESTION)) {
        m.button_count = 2;
        m.buttons[0] = upper_text(field<void *>(box, BUTTON_LEFT));
        m.buttons[1] = upper_text(field<void *>(box, BUTTON_RIGHT));
        m.selected = field<bool>(box, LEFT_SELECTED) ? 0 : 1;
    } else {
        m.button_count = 1;
        m.buttons[0] = upper_text(field<void *>(box, BUTTON_MIDDLE));
        m.selected = 0;
    }

    m.ready = !is_playing(field<void *>(box, OPENING)) && field<float>(box, TIME) >= field<float>(box, WAIT);
    m.hint = make_hint(current_style(), action::select, TEXT_SELECT);
    return true;
}

uint32_t flavor_color(int flavor)
{
    switch (flavor) {
    case 1: return 0xFF2374C9;
    case 2: return 0xFF1B9A58;
    case 3: return ui::RED;
    case 4: return 0xFFD98A00;
    default: return 0xFF6A3FC0;
    }
}

void draw_button(const std::string &text, bool selected, bool ready, float x, float y, float w, float h)
{
    auto &p = g_canvas;
    const float u = p.u;
    if (selected && ready) {
        p.misprint(x - 5 * u, y - 5 * u, w + 10 * u, h + 10 * u, ui::TILT, 6 * u);
        p.dots(x, y, w, h, ui::TILT, ui::RED, ui::RED_DARK, 11 * u, true);
    } else {
        p.box(x, y, w, h, ui::TILT, ui::NIGHT_DOTS);
    }
    p.frame(x, y, w, h, ui::TILT, 5 * u, ui::INK);

    float size = 38 * u;
    if (const float room = w - 40 * u, needed = p.text_width(ui::FONT_TEXT, text.c_str(), size, u); needed > room) {
        size *= room / needed;
    }
    p.text(ui::FONT_TEXT, text.c_str(), x + w * 0.5f, y + h * 0.5f + size * 0.35f, size, (ready ? ui::PAPER : ui::INACTIVE), 0.5f,
           {0, ui::INK, ui::TILT, u});
}

void draw_hint(const menu_view::hint &hint, float right, float middle)
{
    auto &p = g_canvas;
    const float size = 24 * p.u;
    const auto label = narrow(hint.label);
    const float baseline = middle + size * 0.35f;
    const ui::text_style outline{3 * p.u, ui::INK, 0, 0};
    p.text(ui::FONT_TEXT, label.c_str(), right, baseline, size, ui::PAPER, 1, outline);
    const float x = right - p.text_width(ui::FONT_TEXT, label.c_str(), size) - 10 * p.u;
    if (hint.texture != nullptr) {
        const float half = 18 * p.u;
        const float left = x - half * 2 * hint.aspect;
        p.image(hint.texture, {{left, middle - half}, {x, middle - half}, {left, middle + half}, {x, middle + half}},
                {{hint.u0, hint.v0}, {hint.u1, hint.v0}, {hint.u0, hint.v1}, {hint.u1, hint.v1}});
    } else {
        // Triangle and circle are not part of the font.
        const auto key = hint.key == L"\u25B3"   ? std::string{buttons::TRIANGLE.get()}
                         : hint.key == L"\u25CB" ? std::string{buttons::CIRCLE.get()}
                                                 : narrow(hint.key);
        rich_text::draw_key(p, key, x - rich_text::key_width(p, key, size * 1.15f), baseline, size * 1.15f);
    }
}

void build(float shown)
{
    auto &p = g_canvas;
    const auto &m = g_model;
    const float u = p.u;
    g_areas = {};
    g_areas.width = p.width;
    g_areas.height = p.height;

    const float width = std::min(900 * u, p.width - 120 * u);
    const float padding = 56 * u;
    const float button_height = 66 * u;
    const float highest = p.height - 330 * u;
    float size = 34 * u;
    auto text = rich_text::arrange(p, m.text, size, width - padding * 2);
    while (text.height > highest - 250 * u && size > 20 * u) {
        size -= 2 * u;
        text = rich_text::arrange(p, m.text, size, width - padding * 2);
    }

    const bool has_title = !m.title.empty();
    const float above = (has_title ? 66 : 44) * u;
    const float height = std::max(above + text.height + 40 * u + button_height + 44 * u, 280 * u);
    const float x = (p.width - width) * 0.5f;
    const float y = (p.height - height) * 0.5f + (1 - shown) * 26 * u;

    p.alpha = shown;
    p.box(-2, -2, p.width + 4, p.height + 4, 0, ui::with_alpha(ui::INK, 0.6f));
    p.panel(x, y, width, height, 0, ui::NIGHT);
    p.dots(x, y + height * 0.55f, width, height * 0.45f, 0, ui::NIGHT, ui::NIGHT_DOTS, 16 * u, false);
    p.keyline(x, y, width, height, 0);

    if (has_title) {
        float title_size = 50 * u;
        if (const float room = width - 130 * u, needed = p.text_width(ui::FONT_TEXT, m.title.c_str(), title_size, 2 * u); needed > room) {
            title_size *= room / needed;
        }
        const float w = p.text_width(ui::FONT_TEXT, m.title.c_str(), title_size, 2 * u) + 64 * u;
        const float h = 70 * u;
        const float left = (p.width - w) * 0.5f;
        const float top = y - h * 0.62f;
        p.box(left - 13 * u, top + 9 * u, w + 8 * u, h + 8 * u, ui::TILT, ui::CYAN);
        p.box(left, top, w, h, ui::TILT, flavor_color(m.flavor));
        p.frame(left, top, w, h, ui::TILT, 5 * u, ui::INK);
        p.text(ui::FONT_TEXT, m.title.c_str(), p.width * 0.5f, top + h * 0.5f + title_size * 0.35f, title_size, ui::PAPER, 0.5f,
               {3 * u, ui::INK, ui::TILT, 2 * u});
    }

    // Short texts in the middle, long ones are easier to read at the left edge.
    const float room = height - above - 40 * u - button_height - 44 * u;
    const float text_y = y + above + (room - text.height) * 0.5f;
    if (text.lines.size() <= 4) {
        rich_text::draw(p, text, p.width * 0.5f, text_y, ui::PAPER, 0.5f);
    } else {
        rich_text::draw(p, text, x + padding, text_y, ui::PAPER);
    }

    const float gap = 40 * u;
    const auto count = static_cast<size_t>(m.button_count);
    const float button_width = (count == 1 ? 300 * u : (width - padding * 2 - gap) * 0.5f);
    float left = (p.width - button_width * static_cast<float>(count) - gap * static_cast<float>(count - 1)) * 0.5f;
    const float top = y + height - 44 * u - button_height;
    for (size_t i = 0; i < count; ++i, left += button_width + gap) {
        draw_button(m.buttons[i], static_cast<int>(i) == m.selected, m.ready, left, top, button_width, button_height);
        g_areas.buttons[i] = {left, top, left + button_width, top + button_height};
    }

    if (m.ready) {
        draw_hint(m.hint, x + width, y + height + 44 * u);
    }
}

void __fastcall draw(void *box, void *)
{
    // The message log shows an opened message with the same box, see menu_skin_pages.cpp.
    const auto *system = var<const uint8_t *>(0x00937B1C);
    const bool alone = system != nullptr && *reinterpret_cast<const int *>(system + 0x0C) == 0;
    if (!alone || !ui::ready(ui::device()) || !read(box)) {
        reinterpret_cast<draw_t>(DRAW)(box, nullptr);
        return;
    }

    const double now = seconds();
    const double passed = now - g_drawn;
    if (passed > 0.25) {
        g_shown = 0;
    }
    g_drawn = now;

    const bool closing = field<bool>(box, ANSWERED) || is_playing(field<void *>(box, CLOSING));
    const float step = static_cast<float>(std::min(passed, 0.05)) / (closing ? 0.12f : 0.18f);
    g_shown = std::clamp(!g_options.motion ? (closing ? 0.0f : 1.0f) : g_shown + (closing ? -step : step), 0.0f, 1.0f);

    g_canvas.begin();
    const float rest = 1 - g_shown;
    build(1 - rest * rest * rest);
    // Behind the mouse pointer, which has the distance 1
    g_canvas.add_to_scene(5000);
    page_drawn(g_areas);
}

//---------------------------------------------------------------------------------------------- mouse

// texts: left and right button or the only one
int __fastcall hit_button(void *cursor, void *, void **texts, int count, int right, int start, int left)
{
    if (!modern_dialog_visible()) {
        return reinterpret_cast<hit_text_t>(HIT_TEXT)(cursor, nullptr, texts, count, right, start, left);
    }

    float x = 0;
    float y = 0;
    if (cursor_position(cursor, g_areas, x, y)) {
        for (int i = start; i < std::min(count, static_cast<int>(std::size(g_areas.buttons))); ++i) {
            if (g_areas.buttons[i].contains(x, y)) {
                return i;
            }
        }
    }
    return -1;
}

// The new box shows the whole text, there is nothing to scroll.
int __fastcall hit_scrollbar(void *cursor, void *, void *handle, void *up, void *down)
{
    if (modern_dialog_visible()) {
        return -1;
    }

    using hit_t = int(__fastcall *)(void *, void *, void *, void *, void *);
    return reinterpret_cast<hit_t>(HIT_SCROLLBAR)(cursor, nullptr, handle, up, down);
}

}  // namespace

bool modern_dialog_visible()
{
    return recent(g_drawn);
}

void modern_dialog_patch()
{
    if (modern_ini::get_int(SECTION, "DialogSkin", 1) == 0) {
        return;
    }

    if (install("text box", {{0x00893E90, DRAW, draw}},
                {{0x0060DD9F, HIT_TEXT, address_of(hit_button)},
                 {0x0060DE0C, HIT_TEXT, address_of(hit_button)},
                 {0x0060DD09, HIT_SCROLLBAR, address_of(hit_scrollbar)}})) {
        ui::prepare();
        install_cursor();
    }
}
