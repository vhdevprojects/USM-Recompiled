// New look of the pause menu (pause_menu_root) and the main menu (main_menu_start, main_menu_options).
//
// Only the Draw entries of the three vtables are replaced. The new Draw reads the state of the menu, lets the
// original Draw run (it also sets texts and colours) and takes the shapes it has added out of the list of the
// current scene again. Instead a node of its own is added, which draws with menu_view.cpp when the scene is
// rendered. If anything is missing or not as expected, the original shapes simply stay.
//
// Input, sounds, saving and changes between menus are not touched. The mouse areas follow the new places.

#include "menu_skin.h"

#include "key_names.h"

#include "arena.h"
#include "controller.h"
#include "controller_ini.h"
#include "pad_names.h"
#include "heroes.h"
#include "language.h"
#include "main_menu_entry.h"
#include "menu_canvas.h"
#include "menu_shared.h"
#include "menu_view.h"
#include "moves_page.h"
#include "prompt_glyphs.h"
#include "travel.h"

#include "func_wrapper.h"
#include "ngl.h"
#include "ngl_font.h"
#include "nglsortinfo.h"
#include "utility.h"
#include "variable.h"
#include "settings_reload.h"
#include "menu_speed.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace menu_shared {

void log_line(const char *format, ...)
{
    static const std::string path = modern_ini::exe_dir() + "usm_modern.log";
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Menu] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

double seconds()
{
    static const double period = []() {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        return 1.0 / static_cast<double>(frequency.QuadPart);
    }();

    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return static_cast<double>(counter.QuadPart) * period;
}

//------------------------------------------------------------------------------------ what the game shows

namespace {

constexpr uint32_t MULTI_LINE_TEXT = 0x0087AE58;  // vtable
constexpr size_t TEXT_STRING = 0x24;  // characters of FEText::field_1C
constexpr size_t TEXT_LINE_COUNT = 0x80;  // FEMultiLineText
constexpr size_t TEXT_LINES = 0x88;
constexpr size_t LINE_SIZE = 0x28;
constexpr size_t LINE_STRING = 0x18;

}  // namespace

std::wstring to_wide(const char *text)
{
    std::string clean;
    text = language::renew(text);
    for (; text != nullptr && *text != '\0'; ++text) {
        // Control characters are places of button symbols.
        clean += static_cast<unsigned char>(*text) < 0x20 ? ' ' : *text;
    }

    const auto first = clean.find_first_not_of(' ');
    if (first == std::string::npos) {
        return {};
    }

    clean = clean.substr(first, clean.find_last_not_of(' ') - first + 1);
    std::wstring result(clean.size(), L'\0');
    const int length = MultiByteToWideChar(1252, 0, clean.c_str(), static_cast<int>(clean.size()), result.data(),
                                           static_cast<int>(result.size()));
    result.resize(static_cast<size_t>(std::max(length, 0)));
    return result;
}

std::wstring upper(std::wstring text)
{
    if (!text.empty()) {
        CharUpperBuffW(text.data(), static_cast<DWORD>(text.size()));
    }

    return text;
}

std::wstring game_text(int index)
{
    auto *game = var<uint8_t *>(0x009682E0);
    auto *table = game != nullptr ? field<uint8_t *>(game, 0x7C) : nullptr;
    auto **texts = table != nullptr ? field<const char **>(table, 0) : nullptr;
    return texts != nullptr ? to_wide(texts[index]) : std::wstring{};
}

bool is_shown(void *element)
{
    using function_t = bool(__fastcall *)(void *, void *);
    return reinterpret_cast<function_t>(get_vfunc(field<uint32_t>(element, 0), 0x44))(element, nullptr);
}

// FEText or FEMultiLineText, the second one keeps its text in lines.
std::vector<std::wstring> lines_of(void *element)
{
    std::vector<std::wstring> result;
    if (field<uint32_t>(element, 0) != MULTI_LINE_TEXT) {
        result.push_back(to_wide(field<const char *>(element, TEXT_STRING)));
    } else if (auto *lines = field<uint8_t *>(element, TEXT_LINES); lines != nullptr) {
        const int count = std::clamp(field<int>(element, TEXT_LINE_COUNT), 0, 30);
        for (int i = 0; i < count; ++i) {
            result.push_back(to_wide(field<const char *>(lines, static_cast<size_t>(i) * LINE_SIZE + LINE_STRING)));
        }
    }

    while (!result.empty() && result.back().empty()) {
        result.pop_back();
    }

    return result;
}

std::wstring text_of(void *element)
{
    std::wstring result;
    for (const auto &line : lines_of(element)) {
        result += (result.empty() || line.empty() ? L"" : L" ") + line;
    }

    return result;
}

bool read_image(void *quad, menu_view::image &result)
{
    result = {};
    // PanelQuad::pqs: size at +4, pointers at +8
    auto *sections = quad != nullptr ? static_cast<uint8_t *>(quad) + 0x1C : nullptr;
    if (sections == nullptr || field<int>(sections, 4) < 1 || field<void **>(sections, 8) == nullptr ||
        field<void **>(sections, 8)[0] == nullptr) {
        return false;
    }

    const auto &shape = field<mNglQuad>(field<void **>(sections, 8)[0], 0x14);
    if (shape.m_tex == nullptr || shape.m_tex->DXTexture == nullptr) {
        return false;
    }

    const auto &first = shape.field_0[0];
    float x0 = first.pos.field_0;
    float x1 = x0;
    float y0 = first.pos.field_4;
    float y1 = y0;
    result.texture = shape.m_tex->DXTexture;
    // "0x%08x" is the name if the game does not know the hash, see textures.cpp.
    const char *name = shape.m_tex->FileName.to_string();
    result.name = name[0] == '0' && name[1] == 'x' ? static_cast<uint32_t>(std::strtoul(name, nullptr, 16)) : shape.m_tex->FileName.GetHash();
    result.u0 = result.u1 = first.uv.field_0;
    result.v0 = result.v1 = first.uv.field_4;
    for (const auto &corner : shape.field_0) {
        x0 = std::min(x0, corner.pos.field_0);
        x1 = std::max(x1, corner.pos.field_0);
        y0 = std::min(y0, corner.pos.field_4);
        y1 = std::max(y1, corner.pos.field_4);
        result.u0 = std::min(result.u0, corner.uv.field_0);
        result.u1 = std::max(result.u1, corner.uv.field_0);
        result.v0 = std::min(result.v0, corner.uv.field_4);
        result.v1 = std::max(result.v1, corner.uv.field_4);
    }
    // Turned: across the screen mainly v changes, not u. By sums over the corners, the quads can be a bit askew.
    float xu = 0.0f, xv = 0.0f;
    for (const auto &corner : shape.field_0) {
        const float x = corner.pos.field_0 - (x0 + x1) * 0.5f;
        xu += x * (corner.uv.field_0 - (result.u0 + result.u1) * 0.5f);
        xv += x * (corner.uv.field_4 - (result.v0 + result.v1) * 0.5f);
    }
    result.turned = std::abs(xv) > std::abs(xu);
    if (x1 > x0 && y1 > y0) {
        result.aspect = (x1 - x0) / (y1 - y0);
    }
    if (result.turned) {
        // The covers lie askew on their page: length of the edges instead of the box around them. Corner 0 to 2 is the
        // upper edge (only v changes), 0 to 1 the left one.
        const auto &q = shape.field_0;
        const float across = std::hypot(q[2].pos.field_0 - q[0].pos.field_0, q[2].pos.field_4 - q[0].pos.field_4);
        const float down = std::hypot(q[1].pos.field_0 - q[0].pos.field_0, q[1].pos.field_4 - q[0].pos.field_4);
        if (across > 1.0f && down > 1.0f) {
            result.aspect = across / down;
        }
    }
    return true;
}

//---------------------------------------------------------------------------------------- button hints

namespace {

enum class prompts { automatic, keyboard, playstation, xbox, nintendo } g_prompts = prompts::automatic;

// The input object of the game reads keyboard and mouse once per frame, see prompts.cpp.
bool keyboard_or_mouse_used()
{
    auto *input = var<uint8_t *>(0x00987948);
    if (input == nullptr) {
        return false;
    }

    static uint8_t s_keys[256];
    static uint8_t s_buttons[8];
    const uint8_t *keys = input + 0x25EC;
    const uint8_t *buttons = input + 0x4D0;
    bool used = false;
    for (size_t i = 0; i < sizeof(s_keys); ++i) {
        used |= keys[i] != 0 && s_keys[i] == 0;
    }
    for (size_t i = 0; i < sizeof(s_buttons); ++i) {
        used |= buttons[i] != 0 && s_buttons[i] == 0;
    }

    std::memcpy(s_keys, keys, sizeof(s_keys));
    std::memcpy(s_buttons, buttons, sizeof(s_buttons));
    return used || field<int>(input, 0x4C4) != 0 || field<int>(input, 0x4C8) != 0;
}

}  // namespace

pad_style current_style()
{
    static double s_keyboard = 0.0;
    const double now = seconds();
    if (keyboard_or_mouse_used()) {
        s_keyboard = now;
    }

    gamepad_usage pad;
    return current_style(gamepad_last_used(pad) && now - pad.idle_seconds >= s_keyboard);
}

pad_style current_style(bool pad_used)
{
    gamepad_usage pad;
    const bool known = gamepad_last_used(pad);
    const auto sony = pad.dualshock4 ? pad_style::dualshock4 : pad_style::dualsense;
    switch (g_prompts) {
    case prompts::keyboard:
        return pad_style::keyboard;
    case prompts::playstation:
        return sony;
    case prompts::xbox:
        return pad_style::xbox;
    case prompts::nintendo:
        return pad_style::nintendo;
    default:
        return !known || !pad_used ? pad_style::keyboard
               : pad.sony          ? sony
               : pad.nintendo      ? pad_style::nintendo
                                   : pad_style::xbox;
    }
}

std::wstring key_name(unsigned scan_code)
{
    return upper(key_name_of(scan_code));
}

// Characters of the button font: " cross, % circle, $ triangle, - start (prompt_glyphs.cpp)
menu_view::hint make_hint(pad_style style, action what, int label)
{
    menu_view::hint result;
    result.label = upper(game_text(label));

    const char glyph = what == action::select ? '"' : what == action::resume ? '-' : gamepad_circle_is_back() ? '%' : '$';
    auto *font = style != pad_style::keyboard ? prompt_font(style, var<nglFont *>(0x00937B10)) : nullptr;
    if (font != nullptr && font->field_24 != nullptr && font->field_24->DXTexture != nullptr) {
        const auto &uv = font->field_4C[glyph - font->Header.FirstGlyph];
        const float width = (uv.field_8 - uv.field_0) * static_cast<float>(font->field_24->m_width);
        const float height = (uv.field_C - uv.field_4) * static_cast<float>(font->field_24->m_height);
        if (width > 0.0f && height > 0.0f) {
            result.texture = font->field_24->DXTexture;
            result.u0 = uv.field_0;
            result.v0 = uv.field_4;
            result.u1 = uv.field_8;
            result.v1 = uv.field_C;
            result.aspect = width / height;
            return result;
        }
    }

    // Keys of the menus, fixed in 0x005957CA: return, escape, space
    const std::wstring KEYS[3]{key_name(0x1C), key_name(0x01), key_name(0x39)};
    static constexpr const wchar_t *PAD_NAMES[2][3]{{L"X", L"\u25B3", L"OPTIONS"}, {L"A", L"Y", L"MENU"}};
    const auto index = static_cast<size_t>(what);
    result.key = style == pad_style::keyboard ? KEYS[index] : PAD_NAMES[style == pad_style::xbox ? 1 : 0][index];
    if (style != pad_style::keyboard && what == action::back && gamepad_circle_is_back()) {
        result.key = style == pad_style::xbox ? L"B" : L"\u25CB";
    }
    if (style == pad_style::nintendo) {
        static constexpr const char *BUTTONS[]{"cross", "triangle", "options"};
        const bool back = what == action::back && gamepad_circle_is_back();
        const std::string name = pad_button_name(back ? "circle" : BUTTONS[index], style);
        result.key.assign(name.begin(), name.end());
    }
    return result;
}

//-------------------------------------------------------------------------------------------- drawing

menu_view::settings g_options;

namespace {

menu_view::pause_model g_pause;
menu_view::main_model g_main;
menu_view::animation g_pause_animation;
menu_view::animation g_main_animation;
menu_view::areas g_pause_areas;
menu_view::areas g_main_areas;
double g_pause_drawn = -10.0;  // time of the last picture, seconds
double g_main_drawn = -10.0;

bool g_pause_waiting = false;  // node added, not drawn yet
bool g_main_waiting = false;
bool g_failed = false;

// Page drawn last, for the pointer
const menu_view::areas *g_last_areas = nullptr;
double g_last_drawn = -10.0;

}  // namespace

namespace {

void failed()
{
    // A device that was just lost does not count.
    auto *device = g_Direct3DDevice;
    if (device == nullptr || IDirect3DDevice9_TestCooperativeLevel(device) != D3D_OK) {
        return;
    }

    static int s_count = 0;
    if (++s_count >= 3) {
        g_failed = true;
        log_line("drawing is not possible, original menus stay");
    }
}

}  // namespace

bool begin_page(float &width, float &height)
{
    if (menu_canvas::begin(g_Direct3DDevice, width, height)) {
        return true;
    }

    failed();
    return false;
}

void end_page()
{
    menu_canvas::end();
}

// Place of the pointer the menu has looked at last. While the mark moves from one entry to the next (up to a second) the
// game drops all messages of the mouse, so the entry it marks would then not be the one under the pointer. A movement
// that got lost is reported again until the menu has seen it.
POINT g_seen_pointer{};

void report_pointer(bool page_is_new)
{
    const auto window = var<HWND>(0x00971F98);
    POINT position{};
    if (window == nullptr || GetForegroundWindow() != window || GetCursorPos(&position) == 0) {
        return;
    }
    if (page_is_new) {
        g_seen_pointer = position;  // the entry marked at first stays until the mouse is moved
    } else if ((position.x != g_seen_pointer.x || position.y != g_seen_pointer.y) && ScreenToClient(window, &position) != 0) {
        PostMessageA(window, WM_MOUSEMOVE, 0, MAKELPARAM(position.x, position.y));
    }
}

void page_drawn(const menu_view::areas &areas)
{
    g_last_areas = &areas;
    g_last_drawn = seconds();
}

bool has_failed()
{
    return g_failed;
}

namespace {

void render_pause(unsigned int *&, void *)
{
    if (!g_pause_waiting) {
        return;
    }

    g_pause_waiting = false;
    render([](float width, float height) {
        const double now = seconds();
        menu_view::draw_pause(g_pause, g_options, g_pause_animation, g_pause_areas, width, height, now);
        g_pause_drawn = now;
        report_pointer(now - g_last_drawn > 0.5);
        page_drawn(g_pause_areas);
    });
}

void render_main(unsigned int *&, void *)
{
    if (!g_main_waiting) {
        return;
    }

    g_main_waiting = false;
    render([](float width, float height) {
        const double now = seconds();
        menu_view::draw_main(g_main, g_options, g_main_animation, g_main_areas, width, height, now);
        g_main_drawn = now;
        report_pointer(now - g_last_drawn > 0.5);
        page_drawn(g_main_areas);
    });
}

// Lists of shapes in the current scene of ngl
struct scene_lists {
    uint32_t values[4];
};

scene_lists &current_lists()
{
    return *reinterpret_cast<scene_lists *>(var<uint32_t>(0x00971F00) + 0x340);
}

bool can_draw()
{
    return !g_failed && g_Direct3DDevice != nullptr && var<uint32_t>(0x00971F00) != 0;
}

}  // namespace

// Runs the original Draw, which also sets texts and colours. If the state of the menu can be read, its shapes are
// replaced by the new picture.
void draw_menu(void *menu, uintptr_t original, bool (*read)(void *), void (*render_function)(unsigned int *&, void *),
               bool &waiting)
{
    const auto draw = reinterpret_cast<draw_t>(original);
    if (!can_draw()) {
        draw(menu, nullptr);
        return;
    }

    const scene_lists saved = current_lists();
    draw(menu, nullptr);
    if (!read(menu)) {
        return;
    }

    current_lists() = saved;

    waiting = true;
    // Far away shapes are drawn first, so the mouse pointer (distance 1) stays in front.
    nglSortInfo sort{};
    sort.Type = NGLSORT_TRANSLUCENT;
    sort.Dist = 5000.0f;
    nglListAddCustomNode(render_function, nullptr, &sort);
}

//----------------------------------------------------------------------------------------- pause menu

namespace {

constexpr uintptr_t PAUSE_DRAW = 0x0061BF80;
constexpr uintptr_t PAUSE_CURSOR = 0x0060C102;
constexpr int PAUSE_ENTRIES = 9;  // plus the text of the bar at the bottom, number 9

bool read_pause(void *root)
{
    auto *system = field<uint8_t *>(root, 0xAC);
    if (system == nullptr || field<void *>(system, 0x04) == nullptr) {
        return false;
    }

    auto *title = field<void *>(root, 0x9C);
    const int selected = field<int>(root, 0xB0);
    if (title == nullptr || selected < 0 || selected > PAUSE_ENTRIES) {
        return false;
    }

    auto &model = g_pause;
    model.title = upper(text_of(title));

    auto &list = model.list;
    list.count = PAUSE_ENTRIES + 1;
    list.selected = selected;
    const bool no_hero = heroes::is_entry_hidden();
    for (int i = 0; i < PAUSE_ENTRIES; ++i) {
        auto *text = field<void *>(root, 0x78 + static_cast<size_t>(i) * 4);
        if (text == nullptr) {
            return false;
        }

        auto &entry = list.entries[i];
        entry.text = upper(text_of(text));
        entry.disabled = (field<uint32_t>(text, TEXT_COLOR) & 0xFFFFFF) == DISABLED_COLOR;
        entry.visible = !(i == 8 && no_hero) && !entry.text.empty() && is_shown(text);
    }

    list.entries[PAUSE_ENTRIES] = {upper(game_text(TEXT_RESUME)), true, false};

    static transition s_transition;
    model.open = s_transition.is_open(system);

    model.dialog_title.clear();
    model.dialog = field<bool>(root, 0xF8);
    if (model.dialog) {
        auto *body = field<void *>(root, 0xA0);
        auto *no = field<void *>(root, 0xA4);
        auto *ok = field<void *>(root, 0xA8);
        if (body == nullptr || no == nullptr || ok == nullptr) {
            return false;
        }

        model.dialog_text = lines_of(body);
        model.buttons[0].clear();
        model.buttons[1].clear();
        if (!field<bool>(root, 0x2D)) {
            const int ok_place = field<float>(ok, TEXT_X) < field<float>(no, TEXT_X) ? 0 : 1;
            model.buttons[ok_place] = upper(text_of(ok));
            model.buttons[1 - ok_place] = upper(text_of(no));
            model.selected_button = field<bool>(root, 0xF9) ? ok_place : 1 - ok_place;
        }
    }

    main_menu_entry::fill(root, model);

    const auto style = current_style();
    list.hints = {make_hint(style, action::select, TEXT_SELECT), make_hint(style, action::resume, TEXT_RESUME)};
    if (travel_available()) {
        menu_view::hint map;
        map.key = travel_hint_key(style);
        map.label = to_wide(tr<"MAP", "CARTE", "KARTE", "MAPA", "MAPPA">());
        list.hints.push_back(map);
    }
    if (menu_view::hint moves; moves_page_hint(moves, style)) {
        list.hints.push_back(moves);
    }
    model.dialog_hints = {make_hint(style, action::select, TEXT_SELECT), make_hint(style, action::back, TEXT_BACK)};
    if (model.dialog) {
        list.hints.clear();
    }

    return true;
}

void __fastcall pause_draw(void *root, void *)
{
    // The original reads the hero, who is missing while a level is loaded
    const auto world = *reinterpret_cast<const uintptr_t *>(0x0095C770);
    if (world == 0 || *reinterpret_cast<const uintptr_t *>(world + 0x230) == 0) {
        return;
    }
    draw_menu(root, PAUSE_DRAW, read_pause, render_pause, g_pause_waiting);
}

//------------------------------------------------------------------------------------------ main menu

constexpr uintptr_t LIST_DRAW = 0x006139C0;
constexpr uintptr_t START_DRAW = 0x00622CD0;
constexpr int LIST_ENTRIES = 6;

void read_logo(void *quad)
{
    menu_view::image image;
    read_image(quad, image);
    g_main.logo = image.texture;
    g_main.u0 = image.u0;
    g_main.v0 = image.v0;
    g_main.u1 = image.u1;
    g_main.v1 = image.v1;
}

void *find_logo(void *system)
{
    auto *panel = system != nullptr ? field<void *>(system, 0x7C) : nullptr;
    using get_quad_t = void *(__fastcall *)(void *, void *, const char *);
    return panel != nullptr ? reinterpret_cast<get_quad_t>(0x00639E40)(panel, nullptr, "mm_logo_main") : nullptr;
}

bool g_main_installed = false;

bool read_list(void *menu)
{
    auto &model = g_main;
    auto &list = model.list;
    const int selected = field<int16_t>(menu, 0x104);
    if (selected < 0 || selected >= LIST_ENTRIES) {
        return false;
    }

    const bool with_arena = arena::menu_entry();
    list.count = LIST_ENTRIES + (with_arena ? 1 : 0);
    list.selected = !with_arena ? selected : arena::menu_selected() ? arena::MENU_PLACE : selected + (selected >= arena::MENU_PLACE ? 1 : 0);
    for (int i = 0; i < LIST_ENTRIES; ++i) {
        auto *text = field<void *>(menu, 0xEC + static_cast<size_t>(i) * 4);
        if (text == nullptr) {
            return false;
        }

        auto &entry = list.entries[i + (with_arena && i >= arena::MENU_PLACE ? 1 : 0)];
        entry.text = upper(text_of(text));
        entry.visible = !entry.text.empty() && is_shown(text);
        entry.disabled = i == 0 && field<bool>(menu, 0x10A);
    }
    if (with_arena) {
        list.entries[arena::MENU_PLACE] = {to_wide(tr<"ARENA", "ARÈNE", "ARENA", "ARENA", "ARENA">()), list.entries[arena::MENU_PLACE - 1].visible, false};
    }

    model.start = false;
    read_logo(find_logo(field<void *>(menu, 0x10C)));
    const auto style = current_style();
    list.hints = {make_hint(style, action::select, TEXT_SELECT)};
    return true;
}

bool read_start(void *menu)
{
    auto *prompt = field<void *>(menu, 0x118);
    auto *status = field<void *>(menu, 0x11C);
    auto *gauge = field<void *>(menu, 0xC4);
    if (prompt == nullptr || status == nullptr || gauge == nullptr) {
        return false;
    }

    auto &model = g_main;
    model.start = true;
    model.prompt = is_shown(prompt) ? upper(text_of(prompt)) : std::wstring{};
    model.status.clear();
    if (is_shown(status)) {
        model.status = lines_of(status);
    }

    const float progress = field<float>(menu, 0x120);
    model.progress = is_shown(gauge) && progress >= 0.0f ? std::min(progress, 1.0f) : -1.0f;
    read_logo(find_logo(field<void *>(menu, 0x12C)));
    return true;
}

// The notice of the start
constexpr uintptr_t LEGAL_DRAW = 0x00649370;
std::vector<std::wstring> g_legal;
bool g_legal_waiting = false;

bool read_legal(void *menu)
{
    auto *text = field<void *>(menu, 0x2C);
    if (text == nullptr) {
        return false;
    }
    std::wstring all;
    for (const auto &line : lines_of(text)) {
        all += (all.empty() ? L"" : L" ") + line;
    }
    g_legal = menu_view::wrap_text(all, 80);
    return !g_legal.empty();
}

void render_legal(unsigned int *&, void *)
{
    if (!g_legal_waiting) {
        return;
    }
    g_legal_waiting = false;
    render([](float width, float height) { menu_view::draw_notice(g_legal, width, height); });
}

void __fastcall legal_draw(void *menu, void *)
{
    draw_menu(menu, LEGAL_DRAW, read_legal, render_legal, g_legal_waiting);
}

void __fastcall list_draw(void *menu, void *)
{
    draw_menu(menu, LIST_DRAW, read_list, render_main, g_main_waiting);
}

void __fastcall start_draw(void *menu, void *)
{
    draw_menu(menu, START_DRAW, read_start, render_main, g_main_waiting);
}

}  // namespace

// Between the start page, the list and the questions the picture stays as it is, only the list and its hints go
bool draw_main_backdrop(float width, float height, double now)
{
    if (!g_main_installed) {
        return false;
    }
    read_logo(find_logo(var<void *>(0x00937B20)));
    menu_view::main_model model;
    model.list.selected = -1;
    model.logo = g_main.logo;
    model.u0 = g_main.u0;
    model.v0 = g_main.v0;
    model.u1 = g_main.u1;
    model.v1 = g_main.v1;
    menu_view::areas unused;
    menu_view::draw_main(model, g_options, g_main_animation, unused, width, height, now);
    return true;
}

//---------------------------------------------------------------------------------------------- mouse

bool recent(double time)
{
    return seconds() - time < 0.25;
}

// Pointer in pixels of the picture
bool cursor_position(void *cursor, const menu_view::areas &areas, float &x, float &y)
{
    POINT position = field<POINT>(cursor, 0xFC);  // from GetCursorPos
    RECT client{};
    const auto window = var<HWND>(0x00971F98);
    if (window == nullptr || ScreenToClient(window, &position) == 0 || GetClientRect(window, &client) == 0 ||
        client.right <= 0 || client.bottom <= 0) {
        return false;
    }

    x = static_cast<float>(position.x) * areas.width / static_cast<float>(client.right);
    y = static_cast<float>(position.y) * areas.height / static_cast<float>(client.bottom);
    return true;
}

int find_entry(void *cursor, const menu_view::areas &areas, int first, int last)
{
    float x = 0.0f;
    float y = 0.0f;
    g_seen_pointer = field<POINT>(cursor, 0xFC);
    if (cursor_position(cursor, areas, x, y)) {
        for (int i = first; i < last; ++i) {
            if (areas.entries[i].contains(x, y)) {
                return i;
            }
        }
    }

    return -1;
}

namespace {

// Button of a question under the pointer, -1 = none
int find_button(void *cursor, const menu_view::areas &areas)
{
    float x = 0.0f;
    float y = 0.0f;
    g_seen_pointer = field<POINT>(cursor, 0xFC);
    if (cursor_position(cursor, areas, x, y)) {
        for (int i = 0; i < 2; ++i) {
            if (areas.buttons[i].contains(x, y)) {
                return i;
            }
        }
    }

    return -1;
}

int __fastcall hit_pause_entry(void *cursor, void *, void **texts, int count, int right, int start, int left)
{
    if (!recent(g_pause_drawn)) {
        return reinterpret_cast<hit_text_t>(HIT_TEXT)(cursor, nullptr, texts, count, right, start, left);
    }
    if (main_menu_entry::is_asking()) {
        return main_menu_entry::pointer_button(find_button(cursor, g_pause_areas));
    }

    const int last = std::min(count, PAUSE_ENTRIES) + (main_menu_entry::is_installed() ? 1 : 0);
    return main_menu_entry::pointer(find_entry(cursor, g_pause_areas, start, last));
}

// 0 = text at the bottom ("resume")
int __fastcall hit_pause_resume(void *cursor, void *)
{
    if (!recent(g_pause_drawn)) {
        return reinterpret_cast<hit_area_t>(HIT_AREA)(cursor, nullptr);
    }
    if (main_menu_entry::is_asking()) {
        return -1;
    }

    const int place = PAUSE_ENTRIES + (main_menu_entry::is_installed() ? 1 : 0);
    return find_entry(cursor, g_pause_areas, place, place + 1) < 0 ? -1 : 0;
}

// texts: 0 = OK, 1 = no
int __fastcall hit_pause_button(void *cursor, void *, void **texts, int count, int right, int start, int left)
{
    if (!recent(g_pause_drawn)) {
        return reinterpret_cast<hit_text_t>(HIT_TEXT)(cursor, nullptr, texts, count, right, start, left);
    }

    const int first_place = field<float>(texts[0], TEXT_X) < field<float>(texts[1], TEXT_X) ? 0 : 1;
    const int button = find_button(cursor, g_pause_areas);
    return button < 0 ? -1 : button == first_place ? 0 : 1;
}

int __fastcall hit_main_entry(void *cursor, void *, void **texts, int count, int right, int start, int left)
{
    return recent(g_main_drawn) ? arena::menu_pointer(find_entry(cursor, g_main_areas, start, std::min(count, LIST_ENTRIES) + 1))
                                : reinterpret_cast<hit_text_t>(HIT_TEXT)(cursor, nullptr, texts, count, right, start, left);
}

// Click: the game opens the marked entry, whatever is under the pointer.
int __fastcall click_main_entry(void *cursor, void *edx, void **texts, int count, int right, int start, int left)
{
    const int entry = hit_main_entry(cursor, edx, texts, count, right, start, left);
    if (entry >= 0 && entry < LIST_ENTRIES && recent(g_main_drawn)) {
        field<int16_t>(reinterpret_cast<uint8_t *>(texts) - 0xEC, 0x104) = static_cast<int16_t>(entry);  // the texts are part of the menu
    }
    return entry;
}

// With HudCentered (render.cpp) quads are drawn narrower than the picture, so the pointer would not be where the
// mouse is and could not reach the edges. Same as 0x00594DF0 with the opposite correction.
struct cursor_t {
    uint8_t field_0[0x18];
    nglQuad quad;  // 0x18
};

void __fastcall draw_cursor(void *cursor, void *)
{
    const bool narrow = var<int32_t>(0x00783675) + 0x00783679 != 0x00783300;
    if (!narrow || g_last_areas == nullptr || !recent(g_last_drawn) || g_last_areas->height <= 0.0f) {
        reinterpret_cast<draw_t>(0x00594DF0)(cursor, nullptr);
        return;
    }

    if (!field<bool>(cursor, 0x114)) {
        return;
    }

    reinterpret_cast<draw_t>(0x00581C60)(cursor, nullptr);
    const auto &areas = *g_last_areas;
    const float factor = areas.width * 3.0f / (areas.height * 4.0f);
    float x = 0.0f;
    float y = 0.0f;
    if (!cursor_position(cursor, areas, x, y)) {
        return;
    }

    x = 320.0f + (x / areas.width * 640.0f - 320.0f) * factor;
    y = y / areas.height * 480.0f;
    auto *quad = &static_cast<cursor_t *>(cursor)->quad;
    CDECL_CALL(0x0077AD30, quad, x, y, x + 48.0f, y + 48.0f);
    CDECL_CALL(0x0077AFE0, quad);
}

//-------------------------------------------------------------------------------------------- patches

bool is_call_to(uintptr_t address, uintptr_t target)
{
    uint8_t expected[5]{0xE8};
    const auto relative = static_cast<uint32_t>(target - address - 5);
    std::memcpy(expected + 1, &relative, sizeof(relative));
    return modern_ini::bytes_match(address, expected, sizeof(expected));
}

}  // namespace

// All or nothing
bool install(const char *name, std::initializer_list<table_patch> tables, std::initializer_list<call_patch> calls)
{
    for (const auto &entry : tables) {
        if (var<uint32_t>(entry.address) != entry.original) {
            log_line("%s: 0x%08X is not as expected, original stays", name, static_cast<unsigned>(entry.address));
            return false;
        }
    }

    for (const auto &entry : calls) {
        if (!is_call_to(entry.address, entry.original)) {
            log_line("%s: 0x%08X is not as expected, original stays", name, static_cast<unsigned>(entry.address));
            return false;
        }
    }

    for (const auto &entry : tables) {
        set_vfunc(entry.address, entry.hook);
    }

    for (const auto &entry : calls) {
        REDIRECT(static_cast<std::ptrdiff_t>(entry.address), entry.hook);
    }

    log_line("%s: new look", name);
    return true;
}

void install_cursor()
{
    static bool s_done = false;
    if (!s_done) {
        s_done = true;
        install("pointer of the pause menu", {}, {{PAUSE_CURSOR, 0x00594DF0, address_of(draw_cursor)}});
        install("pointer of the main menu", {}, {{0x006191EE, 0x00594DF0, address_of(draw_cursor)}});
    }
}

}  // namespace menu_shared

void reload::menus()
{
    using namespace menu_shared;

    g_options.motion = modern_ini::get_int(SECTION, "Motion", 1) != 0;
    g_options.safe_width = std::clamp(modern_ini::get_float(SECTION, "SafeWidth", 0.0f), 0.0f, 8.0f);

    auto mode = modern_ini::get_string("Controller", "Prompts", "auto");
    std::transform(mode.begin(), mode.end(), mode.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    g_prompts = mode == "keyboard"      ? prompts::keyboard
                : mode == "playstation" ? prompts::playstation
                : mode == "xbox"        ? prompts::xbox
                : mode == "switch"      ? prompts::nintendo
                                        : prompts::automatic;
    menu_speed::read_times();
}

void modern_menu_skin_patch()
{
    using namespace menu_shared;

    reload::menus();

    if (modern_ini::get_int(SECTION, "PauseSkin", 1) != 0) {
        const bool done = install("pause menu", {{0x00893F50, PAUSE_DRAW, pause_draw}},
                {{0x0060E83E, HIT_TEXT, address_of(hit_pause_entry)},
                 {0x0060E941, HIT_TEXT, address_of(hit_pause_entry)},
                 {0x0060E86E, HIT_AREA, address_of(hit_pause_resume)},
                 {0x0060E951, HIT_AREA, address_of(hit_pause_resume)},
                 {0x0060E8C7, HIT_TEXT, address_of(hit_pause_button)},
                 {0x0060E990, HIT_TEXT, address_of(hit_pause_button)}});
        if (done) {
            main_menu_entry::install();
        }
        install_cursor();
    }

    if (modern_ini::get_int(SECTION, "MainSkin", 1) != 0) {
        install("notice at the start", {{0x008945B0, LEGAL_DRAW, legal_draw}}, {});
        g_main_installed = install("main menu", {{0x00894710, LIST_DRAW, list_draw}, {0x00894660, START_DRAW, start_draw}},
                {{0x006238BB, HIT_TEXT, address_of(click_main_entry)},
                 {0x00623914, HIT_TEXT, address_of(hit_main_entry)}});
        install_cursor();
    }

    menu_skin_pages();
    menu_skin_options();
    menu_skin_status();
    menu_skin_unlock();
}
