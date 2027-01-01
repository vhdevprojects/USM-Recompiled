// Selection of the player's figure. It lies above the first page of the pause menu: while it is open, the page gets no
// buttons and no mouse, so nothing of the game itself has to be changed or put back. The change is made by
// carnage::choose_in_menu(), which answers the original question of the menu.

#include "hero_menu.h"

#include "arena.h"
#include "carnage.h"
#include "controller.h"
#include "controller_ini.h"
#include "language.h"
#include "menu_shared.h"
#include "rich_text.h"
#include "suits.h"
#include "ui_canvas.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility>

namespace {

using menu_shared::field;

constexpr int COUNT = carnage::HERO_COUNT;
constexpr int CHANGE_HERO = 8;        // entry of the pause menu
constexpr uint32_t VTABLE = 0x00893F38;  // pause_menu_root
constexpr uint32_t DRAW_SLOT = VTABLE + 0x18;
constexpr uint32_t UPDATE_SLOT = VTABLE + 0x20;
constexpr uint32_t MESSAGE_SLOT = VTABLE + 0xA0;  // mouse and keyboard messages of the window
constexpr uint32_t CROSS_SLOT = VTABLE + 0x4C;

constexpr language::phrase NAMES[COUNT] = {names::SPIDER_MAN, names::VENOM, names::CARNAGE};
constexpr ui::symbol_id SYMBOLS[COUNT] = {ui::SYM_SPIDER, ui::SYM_VENOM, ui::SYM_CARNAGE};
constexpr suits::figure_t FIGURES[COUNT] = {suits::SPIDER, suits::VENOM, suits::CARNAGE};
constexpr uint32_t BACK[COUNT] = {0xFF1D3F8F, 0xFF3A2A6B, 0xFF5A0F1E};
constexpr uint32_t BACK_DOTS[COUNT] = {0xFF2B5BC4, 0xFF5B45A0, 0xFF8E1A30};

enum key_id { KEY_LEFT, KEY_RIGHT, KEY_OK, KEY_BACK, KEY_CLICK, KEY_COUNT };
enum class phase { off, open, letting_go };

struct area_t {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // 0..1 of the picture

    bool contains(ui::vec2 p) const { return p.x >= x0 && p.x < x1 && p.y >= y0 && p.y < y1; }
};

struct {
    phase now = phase::off;
    void *page = nullptr;
    int selected = 0;
    double last = -10;   // last step, seconds
    float shown = 0;     // 0..1
    float released = 0;  // seconds without any key
    float repeat = 0;
    float note = 0;      // seconds: the chosen figure is not possible now
    bool down[KEY_COUNT]{};
    ui::vec2 pointer{-1, -1};
    area_t areas[COUNT]{};
} g;

ui::canvas g_canvas;

// ---------------------------------------------------------------------------------------------
// Input

struct input_t {
    bool pressed[KEY_COUNT]{};
    bool any = false;
    bool pointer_moved = false;
};

input_t read_input(float dt)
{
    input_t in;
    const auto window = var<HWND>(0x00971F98);
    const bool front = window != nullptr && GetForegroundWindow() == window;
    const auto key = [front](int code) { return front && (GetAsyncKeyState(code) & 0x8000) != 0; };
    const auto pad = [](const char *name) { return gamepad_button_down(name); };
    float sticks[4]{};
    float l2 = 0;
    float r2 = 0;
    gamepad_axes(sticks, l2, r2);

    bool down[KEY_COUNT]{};
    down[KEY_LEFT] = key(VK_LEFT) || key('A') || pad("dpad_left") || sticks[0] < -0.6f;
    down[KEY_RIGHT] = key(VK_RIGHT) || key('D') || pad("dpad_right") || sticks[0] > 0.6f;
    down[KEY_OK] = key(VK_RETURN) || key(VK_SPACE) || pad("cross");
    // The triangle is "back" in the original menus
    down[KEY_BACK] = key(VK_ESCAPE) || key(VK_BACK) || key(VK_RBUTTON) || pad("circle") || pad("triangle") || pad("options");
    down[KEY_CLICK] = key(VK_LBUTTON);

    bool repeats = false;
    if (down[KEY_LEFT] != down[KEY_RIGHT]) {
        g.repeat += dt;
        if (g.repeat > 0.5f) {
            g.repeat -= 0.25f;
            repeats = true;
        }
    } else {
        g.repeat = 0;
    }
    for (int i = 0; i < KEY_COUNT; ++i) {
        in.pressed[i] = down[i] && (!g.down[i] || (repeats && i <= KEY_RIGHT));
        in.any |= down[i];
        g.down[i] = down[i];
    }

    POINT point{};
    RECT client{};
    if (front && GetCursorPos(&point) != 0 && ScreenToClient(window, &point) != 0 && GetClientRect(window, &client) != 0 &&
        client.right > 0 && client.bottom > 0) {
        const ui::vec2 at{static_cast<float>(point.x) / static_cast<float>(client.right),
                          static_cast<float>(point.y) / static_cast<float>(client.bottom)};
        in.pointer_moved = g.pointer.x >= 0 && std::abs(at.x - g.pointer.x) + std::abs(at.y - g.pointer.y) > 0.0005f;
        g.pointer = at;
    }
    return in;
}

// ---------------------------------------------------------------------------------------------
// Steps

// The page must be the one the buttons go to. Otherwise the selection would block a menu nobody sees.
bool is_running()
{
    return g.now != phase::off && menu_shared::seconds() - g.last < 0.5;
}

// Free after the end of the story. Until then nothing tells who it is.
bool is_locked(carnage::hero_t hero)
{
    return hero == carnage::CARNAGE && hero != carnage::current_hero() && !carnage::is_available();
}

bool may_open(void *page)
{
    // +0xF8: the question is shown, +0x2C and +0x30: the page is about to be left
    return field<int>(page, 0xB0) == CHANGE_HERO && !field<bool>(page, 0xF8) && !field<bool>(page, 0x2C) &&
           field<int>(page, 0x30) == 0 && !arena::is_session() && carnage::has_selection() && ui::ready(ui::device());
}

void open(void *page)
{
    g.now = phase::open;
    g.page = page;
    g.selected = carnage::current_hero();
    g.last = menu_shared::seconds();
    g.shown = 0;
    g.released = 0;
    g.repeat = 0;
    g.note = 0;
    g.pointer = {-1, -1};
    std::fill(std::begin(g.down), std::end(g.down), true);  // keys that are held already do not count
}

void close()
{
    g.now = phase::letting_go;
    g.released = 0;
}

void choose(int index)
{
    const auto hero = static_cast<carnage::hero_t>(index);
    if (hero == carnage::current_hero()) {
        close();
    } else if (!carnage::can_choose(hero)) {
        g.note = 2.5f;
    } else {
        void *page = g.page;
        g.now = phase::off;
        suits::release_icons();
        carnage::choose_in_menu(page, hero);
    }
}

void step()
{
    const double now = menu_shared::seconds();
    const float dt = std::clamp(static_cast<float>(now - g.last), 0.0001f, 0.1f);
    g.last = now;
    const auto in = read_input(dt);

    if (g.now == phase::letting_go) {
        // The page must not see the button or the click that closed the selection.
        g.shown = std::max(g.shown - dt / 0.12f, 0.0f);
        g.released = in.any ? 0 : g.released + dt;
        if (g.released > 0.12f) {
            g.now = phase::off;
            suits::release_icons();
        }
        return;
    }

    g.shown = menu_shared::g_options.motion ? std::min(g.shown + dt / 0.18f, 1.0f) : 1.0f;
    g.note = std::max(g.note - dt, 0.0f);
    int below = -1;
    for (int i = 0; i < COUNT; ++i) {
        below = g.areas[i].contains(g.pointer) ? i : below;
    }

    if (in.pointer_moved && below >= 0 && below != g.selected) {
        g.selected = below;
        g.note = 0;
    }
    if (in.pressed[KEY_LEFT] != in.pressed[KEY_RIGHT]) {
        g.selected = (g.selected + (in.pressed[KEY_RIGHT] ? 1 : COUNT - 1)) % COUNT;
        g.note = 0;
    }
    if (in.pressed[KEY_BACK]) {
        close();
    } else if (in.pressed[KEY_OK]) {
        choose(g.selected);
    } else if (in.pressed[KEY_CLICK] && below >= 0) {
        g.selected = below;
        choose(below);
    }
}

// ---------------------------------------------------------------------------------------------
// Picture

std::string narrow(const std::wstring &text)
{
    std::string result(text.size(), '\0');
    const int length = WideCharToMultiByte(1252, 0, text.c_str(), static_cast<int>(text.size()), result.data(),
                                           static_cast<int>(result.size()), nullptr, nullptr);
    result.resize(static_cast<size_t>(std::max(length, 0)));
    return result;
}

float text_fit(const char *text, float size, float room, ui::font font = ui::FONT_TEXT)
{
    const float width = g_canvas.text_width(font, text, size);
    return width > room ? size * room / width : size;
}

// Result: left edge
float draw_hint(const menu_view::hint &hint, float right, float middle)
{
    auto &p = g_canvas;
    const float size = 24 * p.u;
    const auto label = narrow(hint.label);
    const float baseline = middle + size * 0.35f;
    p.text(ui::FONT_TEXT, label.c_str(), right, baseline, size, ui::PAPER, 1, {3 * p.u, ui::INK, 0, 0});
    const float x = right - p.text_width(ui::FONT_TEXT, label.c_str(), size) - 10 * p.u;
    if (hint.texture != nullptr) {
        const float half = 18 * p.u;
        const float left = x - half * 2 * hint.aspect;
        p.image(hint.texture, {{left, middle - half}, {x, middle - half}, {left, middle + half}, {x, middle + half}},
                {{hint.u0, hint.v0}, {hint.u1, hint.v0}, {hint.u0, hint.v1}, {hint.u1, hint.v1}});
        return left;
    }
    // The triangle is not part of the font.
    const auto key = hint.key == L"\u25B3" ? std::string{buttons::TRIANGLE.get()} : narrow(hint.key);
    const float left = x - rich_text::key_width(p, key, size * 1.15f);
    rich_text::draw_key(p, key, left, baseline, size * 1.15f);
    return left;
}

void draw_card(int index, float x, float y, float w, float h)
{
    auto &p = g_canvas;
    const float u = p.u;
    const auto hero = static_cast<carnage::hero_t>(index);
    const bool selected = index == g.selected;
    const bool current = hero == carnage::current_hero();
    const bool locked = is_locked(hero);
    const bool possible = current || carnage::can_choose(hero);
    const float strip = 96 * u;
    g.areas[index] = {x / p.width, y / p.height, (x + w) / p.width, (y + h) / p.height};

    if (selected) {
        x -= 8 * u;
        y -= 8 * u;
        w += 16 * u;
        h += 16 * u;
        p.misprint(x, y, w, h, 0, 10 * u);
    }
    p.panel(x, y, w, h, 0, ui::NIGHT);
    const float ph = h - strip;
    p.dots(x, y, w, ph, 0, locked ? ui::NIGHT_LIGHT : BACK[index], locked ? 0xFF4A4460 : BACK_DOTS[index], 18 * u, false);

    // The figure in the suit it will wear. Until the picture is read, or without the suits: the sign
    const uint32_t color = locked ? 0xFF0A0812 : possible ? 0xFFFFFFFF : 0xFF6A6580;
    const auto *suit = locked ? nullptr : suits::equipped(FIGURES[index]);
    bool missing = suits::all().empty();
    auto *picture = missing ? nullptr : suits::preview_of(FIGURES[index], suit, missing);
    if (picture != nullptr) {
        // The picture is square, the card is not: both sides are cut off
        const float room = ph - 16 * u;
        const float part = std::min(w / room, 1.0f);
        const float width = room * part;
        const float left = x + (w - width) * 0.5f;
        const float top = y + 12 * u;
        const float u0 = 0.5f - part * 0.5f;
        const float u1 = 0.5f + part * 0.5f;
        p.image(picture, {{left, top}, {left + width, top}, {left, top + room}, {left + width, top + room}}, {{u0, 0}, {u1, 0}, {u0, 1}, {u1, 1}}, color);
    } else if (missing && locked) {
        p.text(ui::FONT_TEXT, "?", x + w * 0.5f, y + ph * 0.5f + 70 * u, 200 * u, color, 0.5f);
    } else if (missing) {
        p.symbol(SYMBOLS[index], {x + w * 0.5f, y + ph * 0.5f}, w * 0.3f, color);
    }

    p.box(x, y + ph, w, strip, 0, selected ? ui::RED : ui::NIGHT_LIGHT);
    p.box(x, y + ph - 2 * u, w, 5 * u, 0, ui::INK);
    const char *name = locked ? "???" : NAMES[index].get();
    const float indent = (locked ? 24 : 64) * u;
    if (!locked) {
        p.symbol(SYMBOLS[index], {x + 34 * u, y + ph + 38 * u}, 20 * u, possible ? ui::PAPER : ui::INACTIVE);
    }
    p.text(ui::FONT_TEXT, name, x + indent, y + ph + 52 * u, text_fit(name, 40 * u, w - 78 * u), possible ? ui::PAPER : ui::INACTIVE);
    const char *worn = locked ? tr<"After the story", "Après l'histoire", "Nach der Story", "Tras la historia", "Dopo la storia">()
                       : suits::title(suit);
    if (locked || !suits::all().empty()) {
        p.text(ui::FONT_NARROW, worn, x + indent, y + ph + 81 * u, text_fit(worn, 24 * u, w - 78 * u, ui::FONT_NARROW), selected ? ui::PAPER : ui::MUTED);
    }

    if (current) {
        const char *text = tr<"ACTIVE", "ACTIF", "AKTIV", "ACTIVO", "ATTIVO">();
        p.box(x, y, w, 40 * u, 0, ui::CYAN);
        p.text(ui::FONT_TEXT, text, x + w * 0.5f, y + 30 * u, text_fit(text, 28 * u, w - 20 * u), ui::INK, 0.5f);
    } else if (!possible) {
        const char *text = locked ? tr<"UNLOCKED AFTER THE STORY", "DÉBLOQUÉ APRÈS L'HISTOIRE", "FREI NACH DER STORY", "SE DESBLOQUEA TRAS LA HISTORIA", "SBLOCCATO DOPO LA STORIA">()
                           : tr<"NOT DURING A MISSION", "PAS PENDANT UNE MISSION", "NICHT WÄHREND EINER MISSION", "NO DURANTE UNA MISIÓN", "NON DURANTE UNA MISSIONE">();
        p.box(x, y, w, 40 * u, 0, selected && g.note > 0 ? ui::RED : ui::with_alpha(ui::INK, 0.85f));
        p.text(ui::FONT_NARROW, text, x + w * 0.5f, y + 29 * u, text_fit(text, 26 * u, w - 20 * u, ui::FONT_NARROW), ui::PAPER, 0.5f);
    }
}

void draw()
{
    auto &p = g_canvas;
    p.begin();
    const float u = p.u;
    const float rest = 1 - g.shown;
    const float shown = 1 - rest * rest * rest;
    p.alpha = shown;
    p.box(-2, -2, p.width + 4, p.height + 4, 0, ui::with_alpha(ui::INK, 0.72f));

    const float gap = 34 * u;
    const float card = std::min(340 * u, (p.width - 200 * u) / COUNT - gap);
    const float height = 540 * u;
    const float width = card * COUNT + gap * (COUNT - 1);
    const float x = (p.width - width) * 0.5f;
    const float y = (p.height - height) * 0.5f + 30 * u + rest * 26 * u;

    // The words of the menu itself
    std::string title;
    if (auto *text = field<void *>(g.page, 0x78 + CHANGE_HERO * 4); text != nullptr) {
        title = narrow(menu_shared::upper(menu_shared::text_of(text)));
    }
    p.title(title.c_str(), p.width * 0.5f, y - 50 * u, text_fit(title.c_str(), 72 * u, width), 5 * u, 0.5f);

    for (const bool front : {false, true}) {
        for (int i = 0; i < COUNT; ++i) {
            if ((i == g.selected) == front) {
                draw_card(i, x + static_cast<float>(i) * (card + gap), y, card, height);
            }
        }
    }

    using menu_shared::action;
    const auto style = menu_shared::current_style();
    const float line = y + height + 56 * u;
    const float left = draw_hint(menu_shared::make_hint(style, action::back, menu_shared::TEXT_BACK), x + width, line);
    draw_hint(menu_shared::make_hint(style, action::select, menu_shared::TEXT_SELECT), left - 34 * u, line);

    // Above the menu (5000), behind the mouse pointer (1)
    p.add_to_scene(2500);
}

// ---------------------------------------------------------------------------------------------
// The page of the game

using draw_t = void(__fastcall *)(void *, void *);
using update_t = void(__fastcall *)(void *, void *, float);
using button_t = void(__fastcall *)(void *, void *, int);
using message_t = void(__fastcall *)(void *, void *, int, int, int);

draw_t g_draw = nullptr;
update_t g_update = nullptr;
button_t g_cross = nullptr;
message_t g_message = nullptr;

void __fastcall page_draw(void *page, void *)
{
    g_draw(page, nullptr);
    if (is_running() && page == g.page && (g.now == phase::open || g.shown > 0)) {
        draw();
    }
}

void __fastcall page_update(void *page, void *, float dt)
{
    g_update(page, nullptr, dt);
    if (g.now != phase::off && page == g.page) {
        if (is_running()) {
            step();
        } else {
            g.now = phase::off;  // the menu was left in another way
            suits::release_icons();
        }
    }
}

void __fastcall page_cross(void *page, void *, int device)
{
    if (is_running()) {
        return;
    }
    if (may_open(page)) {
        open(page);
        return;
    }
    g_cross(page, nullptr, device);
}

void __fastcall page_message(void *page, void *, int message, int a, int b)
{
    if (!is_running()) {
        g_message(page, nullptr, message, a, b);
    }
}

// start, up, down, left, right, triangle
constexpr uint32_t BUTTON_SLOTS[]{VTABLE + 0x38, VTABLE + 0x3C, VTABLE + 0x40, VTABLE + 0x44, VTABLE + 0x48, VTABLE + 0x50};
button_t g_buttons[std::size(BUTTON_SLOTS)]{};

template <size_t Index>
void __fastcall page_button(void *page, void *, int device)
{
    if (!is_running()) {
        g_buttons[Index](page, nullptr, device);
    }
}

// Keeps what is there, it may already be the function of another module
template <typename Function>
void wrap_slot(uint32_t address, Function replacement, Function &original)
{
    original = *reinterpret_cast<const Function *>(address);
    set_vfunc(address, replacement);
}

template <size_t... Index>
void wrap_buttons(std::index_sequence<Index...>)
{
    (wrap_slot(BUTTON_SLOTS[Index], &page_button<Index>, g_buttons[Index]), ...);
}

// The function of the game or one of ours outside of the exe
bool is_known(uint32_t slot, uint32_t function)
{
    const auto value = *reinterpret_cast<const uint32_t *>(slot);
    return value == function || (value != 0 && (value < 0x00401000 || value >= 0x00A00000));
}

}  // namespace

bool hero_menu_is_open()
{
    return is_running();
}

void hero_menu_patch()
{
    if (modern_ini::get_int("Carnage", "Enabled", 1) == 0 || modern_ini::get_int("Carnage", "HeroMenu", 1) == 0) {
        return;
    }

    constexpr uint32_t EXPECTED[][2]{{DRAW_SLOT, 0x0061BF80},      {UPDATE_SLOT, 0x006490A0},   {CROSS_SLOT, 0x00630460},
                                     {MESSAGE_SLOT, 0x0060E7D0},   {VTABLE + 0x38, 0x0061BF40}, {VTABLE + 0x3C, 0x0061BD00},
                                     {VTABLE + 0x40, 0x0061BE10},  {VTABLE + 0x44, 0x0061BA50}, {VTABLE + 0x48, 0x0061BBA0},
                                     {VTABLE + 0x50, 0x00630390}};
    for (const auto &[slot, function] : EXPECTED) {
        if (!is_known(slot, function)) {
            menu_shared::log_line("hero selection: 0x%08X is not as expected, the question stays", static_cast<unsigned>(slot));
            return;
        }
    }

    ui::prepare();
    wrap_slot(DRAW_SLOT, &page_draw, g_draw);
    wrap_slot(UPDATE_SLOT, &page_update, g_update);
    wrap_slot(CROSS_SLOT, &page_cross, g_cross);
    wrap_slot(MESSAGE_SLOT, &page_message, g_message);
    wrap_buttons(std::make_index_sequence<std::size(BUTTON_SLOTS)>());
    menu_shared::log_line("hero selection: ready");
}
