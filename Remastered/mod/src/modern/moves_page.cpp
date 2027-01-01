// Page "Moves": all moves of the character that is played right now, with the buttons or keys that are bound right now.
//
// Like the settings pages (settings_menu.cpp) it covers the picture and the step of the game is left out while it is open,
// so it can lie above the pause menu as well as above the settings. It only knows the table in moves_data.cpp.

#include "moves_page.h"

#include "key_names.h"

#include "moves_data.h"

#include "carnage.h"
#include "carnage_moves.h"
#include "code_patch.h"
#include "controller.h"
#include "controller_ini.h"
#include "hero_menu.h"
#include "language.h"
#include "log.h"
#include "main_menu_entry.h"
#include "menu_shared.h"
#include "pad_menu.h"
#include "pad_names.h"
#include "rich_text.h"
#include "settings_menu.h"
#include "string_hash.h"
#include "ui_canvas.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

using moves::entry;

constexpr const char *SECTION = "Moves";

template <typename T>
T &mem(uint32_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename R, typename... Args>
R tcall(uint32_t address, uint32_t object, Args... args)
{
    using func_t = R(__fastcall *)(uint32_t, uint32_t, Args...);
    return reinterpret_cast<func_t>(address)(object, 0, args...);
}

template <typename R, typename... Args>
R ccall(uint32_t address, Args... args)
{
    using func_t = R(__cdecl *)(Args...);
    return reinterpret_cast<func_t>(address)(args...);
}

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

// ---------------------------------------------------------------------------------------------
// The character of the moment

enum hero_type { VENOM = 2, PARKER = 3 };  // controller +0x420

uint32_t hero()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 && mem<int>(world + 0x238) > 0 ? mem<uint32_t>(world + 0x230) : 0;
}

moves::person current_person()
{
    const auto actor = hero();
    const auto controller = actor != 0 ? mem<uint32_t>(actor + 0x8C) : 0;
    if (controller == 0) {
        return moves::SPIDER;  // main menu
    }
    if (carnage::is_active()) {
        return moves::CARNAGE;
    }
    const int type = mem<int>(controller + 0x420);
    return type == VENOM ? moves::VENOM : type == PARKER ? moves::PETER : moves::SPIDER;
}

// gv_combat_level: 0, 2 or 4. The fight of Spider-Man and Peter keeps a pointer to it.
float combat_level()
{
    const auto actor = hero();
    if (actor == 0) {
        return 0;
    }
    const auto core = tcall<uint32_t>(mem<uint32_t>(mem<uint32_t>(actor) + 0x48), actor);
    const auto combat = core != 0 ? tcall<uint32_t>(0x006A3390, core, static_cast<uint32_t>(to_hash("combat_inode")), 0) : 0;
    const auto level = combat != 0 ? mem<uint32_t>(combat + 0x32C) : 0;
    return level != 0 ? mem<float>(level) : 0;
}

struct look_t {
    language::phrase name;
    ui::symbol_id symbol;
    uint32_t color;
};

const look_t &look_of(moves::person who)
{
    static constexpr look_t LOOKS[] = {{same_words<"SPIDER-MAN">, ui::SYM_SPIDER, ui::RED},
                                       {same_words<"PETER PARKER">, ui::SYM_PETER, ui::CYAN},
                                       {same_words<"VENOM">, ui::SYM_VENOM, ui::PAPER},
                                       {same_words<"CARNAGE">, ui::SYM_CARNAGE, ui::RED}};
    return LOOKS[who == moves::PETER ? 1 : who == moves::VENOM ? 2 : who == moves::CARNAGE ? 3 : 0];
}

// ---------------------------------------------------------------------------------------------
// Marks in the texts -> buttons and keys

using rich_text::paragraph;
using rich_text::piece;

void add_word(paragraph &out, const std::string &text, bool space)
{
    piece p;
    p.text = text;
    p.space = space;
    out.push_back(std::move(p));
}

void add_key(paragraph &out, std::string name, bool space)
{
    name.erase(std::remove(name.begin(), name.end(), '"'), name.end());
    piece p;
    p.kind = piece::key;
    for (auto &c : name) {
        c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
    }
    p.text = name;
    p.space = space;
    out.push_back(std::move(p));
}

void add_nothing(paragraph &out, bool space)
{
    add_word(out, tr<"(not assigned)", "(non assignée)", "(nicht belegt)", "(sin asignar)", "(non assegnato)">(), space);
}

struct button_t {
    const char *name;
    char glyph;
};
constexpr button_t BUTTONS[] = {{"cross", '"'}, {"circle", '%'}, {"square", '#'}, {"triangle", '$'}, {"l1", '('}, {"r1", '\''}, {"l2", '&'},
                                {"r2", '!'}, {"l3", '4'}, {"r3", '5'}, {"options", '-'}, {"create", '1'}, {"dpad_up", ')'}, {"dpad_down", ','},
                                {"dpad_left", '+'}, {"dpad_right", '*'}, {"left_stick", '2'}, {"right_stick", '3'}};

// name: "l3", also "l3+r3" for both together
void add_button(paragraph &out, const std::string &name, bool space, pad_style style)
{
    if (const auto plus = name.find('+'); plus != std::string::npos) {
        add_button(out, name.substr(0, plus), space, style);
        add_word(out, "+", false);
        add_button(out, name.substr(plus + 1), false, style);
        return;
    }
    if (name.empty() || name == "none") {
        add_nothing(out, space);
        return;
    }
    for (const auto &b : BUTTONS) {
        if (piece p; name == b.name && rich_text::pad_symbol(p, b.glyph)) {
            p.space = space;
            out.push_back(std::move(p));
            return;
        }
    }
    add_key(out, pad_button_name(name.c_str(), style), space);
}

// Names of the keys of the game, 0x005957CA. They carry quotation marks.
void add_game_key(paragraph &out, uint32_t address, bool space)
{
    const auto *name = var<const char *>(address);
    if (name == nullptr || name[0] == '\0') {
        add_nothing(out, space);
    } else {
        add_key(out, name, space);
    }
}

// Key of our own ini: a letter, F1 or the number of a virtual key
void add_own_key(paragraph &out, const std::string &value, bool space)
{
    if (value.empty() || value == "none" || value == "0") {
        add_nothing(out, space);
        return;
    }
    if (value.size() > 1 && std::isdigit(static_cast<unsigned char>(value[0])) != 0) {
        const auto code = MapVirtualKeyA(static_cast<UINT>(std::strtol(value.c_str(), nullptr, 0)), MAPVK_VK_TO_VSC);
        if (const auto name = key_name_1252(code); !name.empty()) {
            add_key(out, name.c_str(), space);
            return;
        }
    }
    add_key(out, value, space);
}

struct mark_t {
    const char *name;
    const char *action;     // [Controller]
    uint32_t key;           // name of the key of the game, 0 = in our own ini:
    const char *section;
    const char *ini_button;
    const char *button;     // standard
    const char *ini_key;
    const char *standard_key;
};

constexpr mark_t MARKS[] = {
    {"jump", "Jump", 0x00965C24, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"kick", "Kick", 0x00965C28, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"grab", "StickToWalls", 0x00965C34, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"punch", "Punch", 0x00965C38, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"swing", "WebSwing", 0x00965C3C, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"center", "CameraCenter", 0x00965C40, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"web", "WebShoot", 0x00965C44, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"map", "BackButton", 0x00965C4C, nullptr, nullptr, nullptr, nullptr, nullptr},
    {"flip", nullptr, 0, "SpiderMoves", "TrickFlipButton", "dpad_up", "TrickFlipKey", "G"},
    {"back", nullptr, 0, "SpiderMoves", "TrickBackButton", "dpad_down", "TrickBackKey", "K"},
    {"left", nullptr, 0, "SpiderMoves", "TrickLeftButton", "dpad_left", "TrickLeftKey", "J"},
    {"right", nullptr, 0, "SpiderMoves", "TrickRightButton", "dpad_right", "TrickRightKey", "H"},
    {"dive", nullptr, 0, "SpiderMoves", "DiveSprintButton", "l3", "DiveSprintKey", "3"},
    {"dodge", "Dodge", 0, "Dodge", "Button", "auto", "Key", "X"},
    {"greet", nullptr, 0, "People", "GreetButton", "dpad_up", "GreetKey", "G"},
    {"five", nullptr, 0, "People", "HighFiveButton", "dpad_right", "HighFiveKey", "H"},
    {"selfie", nullptr, 0, "People", "SelfieButton", "dpad_left", "SelfieKey", "J"},
    {"photo", nullptr, 0, "Photo", "Pad", "l3+r3", "Key", "F10"},
    {"heal", nullptr, 0, "Focus", "HealButton", "dpad_down", "HealKey", "1"},
    {"finish", nullptr, 0, "Focus", "FinishButton", "dpad_up", "FinishKey", "2"},
    {"hunger", nullptr, 0, "Symbiote", "HungerButton", "dpad_down", nullptr, nullptr},
    {"rampage", nullptr, 0, "Carnage", nullptr, nullptr, "RampageKey", "R"},
};

void add_mark(paragraph &out, const std::string &name, bool space, pad_style style)
{
    const bool keyboard = style == pad_style::keyboard;
    if (name == "move") {
        if (!keyboard) {
            add_button(out, "left_stick", space, style);
            return;
        }
        // The game has no name for backwards. With the usual keys it is S, otherwise the arrows say it.
        const auto *forward = var<const char *>(0x00965C50);
        const auto *left = var<const char *>(0x00965C54);
        const bool usual = forward != nullptr && left != nullptr && std::strcmp(forward, "\"W\"") == 0 && std::strcmp(left, "\"A\"") == 0;
        add_key(out, usual ? "WASD" : tr<"DIRECTION KEYS", "TOUCHES DE DIRECTION", "RICHTUNGSTASTEN", "TECLAS DE DIRECCIÓN", "TASTI DIREZIONALI">(), space);
        return;
    }
    if (name == "look") {
        if (keyboard) {
            add_key(out, tr<"MOUSE", "SOURIS", "MAUS", "RATÓN", "MOUSE">(), space);
        } else {
            add_button(out, "right_stick", space, style);
        }
        return;
    }
    if (name == "zip") {
        if (keyboard) {
            add_game_key(out, 0x00965C44, space);
            add_word(out, "+", false);
            add_game_key(out, 0x00965C3C, false);
        } else {
            const auto *web = gamepad_trigger_binding("WebShoot");
            const auto *swing = gamepad_trigger_binding("WebSwing");
            add_button(out, web != nullptr ? web : "none", space, style);
            add_word(out, "+", false);
            add_button(out, swing != nullptr ? swing : "none", false, style);
        }
        return;
    }
    if (name == "rampage" && !keyboard) {
        // Carnage's own list, it depends on the layout. It comes as names for this pad.
        std::string all;
        for (const auto &shown : carnage_rampage_keys(style)) {
            const auto *button = std::find_if(std::begin(BUTTONS), std::end(BUTTONS), [&](const button_t &b) { return shown == pad_button_name(b.name, style); });
            all += (all.empty() ? "" : "+") + (button != std::end(BUTTONS) ? std::string{button->name} : shown);
        }
        add_button(out, all, space, style);
        return;
    }
    if (name == "hunger" && keyboard) {
        add_mark(out, "rampage", space, style);  // the same key for both symbiotes
        return;
    }
    const auto *mark = std::find_if(std::begin(MARKS), std::end(MARKS), [&name](const mark_t &m) { return name == m.name; });
    if (mark == std::end(MARKS)) {
        add_word(out, name, space);
        return;
    }
    if (keyboard) {
        if (mark->key != 0) {
            add_game_key(out, mark->key, space);
        } else {
            add_own_key(out, modern_ini::get_string(mark->section, mark->ini_key, mark->standard_key), space);
        }
        return;
    }
    std::string button = mark->section != nullptr ? modern_ini::get_string(mark->section, mark->ini_button, mark->button) : "auto";
    if (button == "auto") {
        const auto *bound = mark->action != nullptr ? gamepad_binding(mark->action) : nullptr;
        button = bound != nullptr ? bound : "none";
    }
    add_button(out, button, space, style);
}

paragraph parse(const char *text, pad_style style)
{
    paragraph result;
    bool space = false;
    while (*text != '\0') {
        if (*text == ' ') {
            space = true;
            ++text;
            continue;
        }
        const char *end = text;
        while (*end != '\0' && *end != ' ') {
            ++end;
        }
        if (*text == '~') {
            const char *stop = text + 1;
            while (*stop >= 'a' && *stop <= 'z') {
                ++stop;
            }
            add_mark(result, {text + 1, stop}, space, style);
            if (stop != end) {
                add_word(result, {stop, end}, false);
            }
        } else {
            const bool punctuation = end - text == 1 && std::strchr(",.:;", *text) != nullptr;
            add_word(result, {text, end}, space && !punctuation);
        }
        space = false;
        text = end;
    }
    return result;
}

// ---------------------------------------------------------------------------------------------
// Input

enum key_id { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_BACK, KEY_CLICK, KEY_TAB_LEFT, KEY_TAB_RIGHT, KEY_OPEN, KEY_COUNT };

struct input_t {
    bool down[KEY_COUNT]{};
    bool pressed[KEY_COUNT]{};
    int rows = 0;  // wheel
};

struct {
    float x = -1;  // 0..1
    float y = -1;
    float idle = 100;  // seconds without movement
} g_pointer;
bool g_down[KEY_COUNT]{};
pad_menu_repeat g_repeat;
bool g_let_go = false;  // a direction that is held from before the page does not count
int g_key = VK_F1;
constexpr const char *OPEN_BUTTON = "square";  // does nothing else in the pause menu

bool in_front()
{
    const auto window = var<HWND>(0x00971F98);
    return window != nullptr && GetForegroundWindow() == window;
}

bool key_down(int code)
{
    return code != 0 && in_front() && (GetAsyncKeyState(code) & 0x8000) != 0;
}

input_t read_input(float dt)
{
    input_t in;
    const auto pad = [](const char *name) { return gamepad_button_down(name); };
    in.down[KEY_UP] = key_down(VK_UP) || key_down('W') || pad_menu_down(menu_direction::up);
    in.down[KEY_DOWN] = key_down(VK_DOWN) || key_down('S') || pad_menu_down(menu_direction::down);
    in.down[KEY_LEFT] = key_down(VK_LEFT) || key_down('A') || pad_menu_down(menu_direction::left);
    in.down[KEY_RIGHT] = key_down(VK_RIGHT) || key_down('D') || pad_menu_down(menu_direction::right);
    in.down[KEY_BACK] = key_down(VK_ESCAPE) || pad(gamepad_circle_is_back() ? "circle" : "triangle");
    in.down[KEY_CLICK] = key_down(VK_LBUTTON);
    in.down[KEY_TAB_LEFT] = key_down('Q') || key_down(VK_PRIOR) || pad("l1");
    in.down[KEY_TAB_RIGHT] = key_down('E') || key_down(VK_NEXT) || pad("r1");
    in.down[KEY_OPEN] = key_down(g_key) || pad(OPEN_BUTTON);

    int held = -1;
    for (int i = KEY_UP; i <= KEY_RIGHT; ++i) {
        held = in.down[i] && held < 0 ? i : held;
    }
    g_let_go = g_let_go && held >= 0;
    held = g_let_go ? -1 : held;
    const bool step = g_repeat.step(held, menu_shared::seconds());
    for (int i = 0; i < KEY_COUNT; ++i) {
        in.pressed[i] = i <= KEY_RIGHT ? step && i == held : in.down[i] && !g_down[i];
        g_down[i] = in.down[i];
    }

    g_pointer.idle += dt;
    if (const auto device = var<uint32_t>(0x00987948); in_front() && device != 0) {
        const auto wheel = mem<LONG>(device + 0x4CC);  // as in photo.cpp
        in.rows = wheel > 0 ? -1 : wheel < 0 ? 1 : 0;
    }
    const auto window = var<HWND>(0x00971F98);
    POINT point{};
    RECT client{};
    if (in_front() && GetCursorPos(&point) != 0 && ScreenToClient(window, &point) != 0 && GetClientRect(window, &client) != 0 &&
        client.right > 0 && client.bottom > 0) {
        const float x = static_cast<float>(point.x) / static_cast<float>(client.right);
        const float y = static_cast<float>(point.y) / static_cast<float>(client.bottom);
        if (std::abs(x - g_pointer.x) + std::abs(y - g_pointer.y) > 0.0005f) {
            g_pointer = {x, y, g_pointer.x < 0 ? 100.0f : 0.0f};
        }
    }
    return in;
}

// ---------------------------------------------------------------------------------------------
// Page

enum class phase { off, open, letting_go };

struct {
    phase now = phase::off;
    float waiting = 0;
    int released = 0;   // pictures without any key, before the menu below may go on
    bool asked = false;  // open it with the next step
    moves::person who = moves::SPIDER;
    float level = 0;
    int page = 0;
    int selected[moves::CATEGORY_COUNT]{};
    int first = 0;
    std::vector<const entry *> list;
} g;

bool g_installed = false;

enum { ROW = 0, TAB = 1000 };  // numbers of the places

struct area_t {
    float x0, y0, x1, y1;
    int id;
};
std::vector<area_t> g_areas;

bool is_shown(const entry &e) { return (e.who & g.who) != 0 && (e.when == nullptr || e.when()); }

bool has_rows(int page)
{
    size_t count = 0;
    const auto *all = moves::table(count);
    return std::any_of(all, all + count, [page](const entry &e) { return e.page == page && is_shown(e); });
}

void fill_list()
{
    size_t count = 0;
    const auto *all = moves::table(count);
    g.list.clear();
    for (size_t i = 0; i < count; ++i) {
        if (all[i].page == g.page && is_shown(all[i])) {
            g.list.push_back(&all[i]);
        }
    }
    auto &selected = g.selected[g.page];
    selected = std::clamp(selected, 0, std::max(static_cast<int>(g.list.size()) - 1, 0));
}

// The next category in this direction that is not empty
void show_page(int page, int direction = 1)
{
    for (int i = 0; i < moves::CATEGORY_COUNT; ++i) {
        g.page = (page + direction * i + 2 * moves::CATEGORY_COUNT) % moves::CATEGORY_COUNT;
        if (has_rows(g.page)) {
            break;
        }
    }
    g.first = 0;
    fill_list();
}

void open_page()
{
    const auto who = current_person();
    if (who != g.who) {
        g.who = who;
        g.page = 0;
        std::fill(std::begin(g.selected), std::end(g.selected), 0);
    }
    g.level = combat_level();
    show_page(g.page);
    std::fill(std::begin(g_down), std::end(g_down), true);
    g_let_go = true;
    g_areas.clear();
    g.now = phase::open;
}

void ask_to_open() { g.asked = true; }

int area_under_pointer()
{
    for (auto a = g_areas.rbegin(); a != g_areas.rend(); ++a) {
        if (g_pointer.x >= a->x0 && g_pointer.x < a->x1 && g_pointer.y >= a->y0 && g_pointer.y < a->y1) {
            return a->id;
        }
    }
    return -1;
}

void advance(const input_t &in)
{
    fill_list();  // the device can change, and with it what is possible
    if (in.pressed[KEY_BACK] || in.pressed[KEY_OPEN]) {
        g.waiting = 1.5f;
        g.released = 0;
        g.now = phase::letting_go;
        return;
    }
    auto &selected = g.selected[g.page];
    const int count = static_cast<int>(g.list.size());
    const int below = g_pointer.idle < 0.05f || in.pressed[KEY_CLICK] ? area_under_pointer() : -1;
    if (below >= 0 && below < TAB) {
        selected = std::clamp(below, 0, std::max(count - 1, 0));
    } else if (below >= TAB && in.pressed[KEY_CLICK]) {
        show_page(below - TAB);
        return;
    }
    if (in.pressed[KEY_TAB_RIGHT] || in.pressed[KEY_RIGHT]) {
        show_page(g.page + 1);
    } else if (in.pressed[KEY_TAB_LEFT] || in.pressed[KEY_LEFT]) {
        show_page(g.page - 1, -1);
    } else if (in.rows != 0) {
        selected = std::clamp(selected + in.rows, 0, std::max(count - 1, 0));
    } else if (count > 0 && in.pressed[KEY_UP]) {
        selected = (selected + count - 1) % count;
    } else if (count > 0 && in.pressed[KEY_DOWN]) {
        selected = (selected + 1) % count;
    }
}

// See settings_menu.cpp: the main menu sends its picture inside the step that waits now.
void send_picture_of_main_menu()
{
    const auto front_end = var<uint32_t>(0x00937B20);
    if (front_end == 0 || mem<int>(front_end + 0x30) == 10) {
        return;
    }
    ccall<void>(0x0076E050);     // nglListInit
    ccall<void>(0x00769DB0, 7);  // nglSetClearFlags
    ccall<void>(0x0076EA10, 1);  // nglListSend
}

// The first page of the pause menu, without a question. As in travel.cpp.
bool in_pause_menu()
{
    const auto system = var<uint32_t>(0x00937B1C);
    if (main_menu_entry::is_asking() || hero_menu_is_open() || system == 0 || mem<int>(system + 0x0C) != 2 || mem<uint32_t>(system + 4) == 0) {
        return false;
    }
    const auto page = mem<uint32_t>(mem<uint32_t>(system + 4) + 8);
    return page != 0 && mem<uint32_t>(page) == 0x00893F38 && !mem<bool>(page + 0xF8) && !mem<bool>(page + 0x2C) && mem<int>(page + 0x30) == 0;
}

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_original_step = 0x0055D780;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    const float passed = std::clamp(dt, 0.001f, 0.1f);
    const bool may_open = g.now == phase::off && !settings::is_open() && in_pause_menu();
    if (g.now == phase::off && !may_open && !g.asked) {
        std::fill(std::begin(g_down), std::end(g_down), true);  // what is held when the pause begins does not count
        reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
        g.asked = g.asked && settings::is_open();
        return;
    }
    const auto in = read_input(passed);
    if (g.now == phase::off) {
        if (ui::ready(ui::device()) && (g.asked || in.pressed[KEY_OPEN])) {
            open_page();
        }
        g.asked = false;
        if (g.now == phase::off) {
            reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
            return;
        }
    } else if (g.now == phase::open) {
        advance(in);
    } else {
        // The menu below must not see the keys that closed the page.
        g.waiting -= passed;
        const bool held = std::any_of(std::begin(in.down), std::end(in.down), [](bool b) { return b; });
        g.released = held ? 0 : g.released + 1;
        if (g.waiting <= 0 || g.released > 4) {
            g.now = phase::off;
        }
    }
    if (g.now == phase::open) {
        send_picture_of_main_menu();
    }
    ccall<void>(0x00551C20, dt);  // the sounds fade out and in
}

// ---------------------------------------------------------------------------------------------
// Picture

constexpr language::phrase PAGES[moves::CATEGORY_COUNT] = {
    words<"FIGHT", "COMBAT", "KAMPF", "COMBATE", "COMBATTIMENTO">,
    words<"WEB", "TOILE", "NETZ", "TELARAÑA", "RAGNATELA">,
    words<"MOVEMENT", "DÉPLACEMENT", "BEWEGUNG", "MOVIMIENTO", "MOVIMENTO">,
    words<"WALLS", "MURS", "WÄNDE", "PAREDES", "MURI">,
    words<"SPECIAL", "SPÉCIAL", "BESONDERES", "ESPECIAL", "SPECIALI">,
    words<"TIPS", "ASTUCES", "TIPPS", "CONSEJOS", "CONSIGLI">,
};

const char *page_name(int page)
{
    if (page == moves::WEB && (g.who & moves::SYMBIOTES) != 0) {
        return tr<"TENTACLES", "TENTACULES", "TENTAKEL", "TENTÁCULOS", "TENTACOLI">();
    }
    return PAGES[page].get();
}

float text_fit(const ui::canvas &c, const char *text, float size, float room, ui::font font = ui::FONT_TEXT)
{
    const float width = c.text_width(font, text, size);
    return width > room ? size * room / width : size;
}

void add_area(const ui::canvas &c, float x, float y, float w, float h, int id)
{
    g_areas.push_back({x / c.width, y / c.height, (x + w) / c.width, (y + h) / c.height, id});
}

bool is_missing(const entry &e) { return static_cast<float>(e.level) > g.level + 0.01f; }

void draw_row(ui::canvas &c, int index, float x, float y, float w, float h, pad_style style)
{
    const float u = c.u;
    const auto &e = *g.list[static_cast<size_t>(index)];
    const bool selected = index == g.selected[g.page];
    const bool missing = is_missing(e);
    add_area(c, x, y, w, h, ROW + index);
    if (selected) {
        c.misprint(x, y + 2 * u, w, h - 4 * u, ui::TILT, 5 * u);
        c.box(x, y + 2 * u, w, h - 4 * u, ui::TILT, ui::RED);
    } else {
        c.box(x, y + 2 * u, w, h - 4 * u, ui::TILT, ui::with_alpha(ui::NIGHT_LIGHT, 0.75f));
    }
    const float line = y + h * 0.5f + 11 * u;
    const float right = x + w - 26 * u;

    // Buttons at the right, name at the left. What does not fit gets smaller together, so that neither becomes unreadable
    float size = 28 * u;
    float name_size = 30 * u;
    const char *name = e.name.get();
    const float left = x + 34 * u;
    const float room = right - left - 30 * u - (missing ? 44 * u : 0);
    const auto input = parse(e.input.get(), style);
    auto keys = rich_text::arrange(c, {input}, size, 100000);
    if (const float wanted = keys.width + c.text_width(ui::FONT_TEXT, name, name_size); wanted > room) {
        size *= room / wanted;
        name_size *= room / wanted;
        keys = rich_text::arrange(c, {input}, size, 100000);
    }
    rich_text::draw(c, keys, right - keys.width, line - size * (rich_text::LINE_HEIGHT * 0.5f + 0.35f), selected || !missing ? ui::PAPER : ui::MUTED);

    c.text(ui::FONT_TEXT, name, left, line, name_size, missing && !selected ? ui::MUTED : ui::PAPER);
    if (missing) {
        // A lock out of two boxes
        const float at = left + c.text_width(ui::FONT_TEXT, name, name_size) + 22 * u;
        c.frame(at + 4 * u, y + h * 0.5f - 11 * u, 9 * u, 10 * u, 0, 3 * u, ui::YELLOW);
        c.box(at, y + h * 0.5f - 2 * u, 17 * u, 14 * u, 0, ui::YELLOW);
    }
}

void draw_page(ui::canvas &c)
{
    const float u = c.u;
    const auto style = menu_shared::current_style();
    const float margin = ui::standard_margin(c.width, c.height);
    const float side = 360 * u;
    const float edge = margin + side + c.height * ui::TILT_LONG * 0.5f + 24 * u;  // red line, as in the settings
    g_areas.clear();
    c.box(0, 0, c.width, c.height, 0, ui::NIGHT);
    c.dots(0, c.height * 0.4f, c.width, c.height * 0.6f, 0, ui::NIGHT, ui::NIGHT_DOTS, 20 * u, false);
    c.box(-c.height * ui::TILT_LONG, 0, edge + c.height * ui::TILT_LONG, c.height, ui::TILT_LONG, ui::with_alpha(ui::INK, 0.6f));
    c.box(edge, 0, 9 * u, c.height, ui::TILT_LONG, ui::RED);

    // Categories
    const char *title = tr<"MOVES", "TECHNIQUES", "MOVES", "MOVIMIENTOS", "MOSSE">();
    c.title(title, margin, 104 * u, text_fit(c, title, 76 * u, side), 4 * u);
    const float tab = 62 * u;
    float next = 150 * u;
    for (int i = 0; i < moves::CATEGORY_COUNT; ++i) {
        if (!has_rows(i)) {
            continue;
        }
        const float y = std::exchange(next, next + tab);
        const bool active = i == g.page;
        if (active) {
            c.panel(margin - 6 * u, y + 3 * u, side, tab - 8 * u, ui::TILT, ui::RED, false);
        }
        const char *name = page_name(i);
        c.text(ui::FONT_TEXT, name, margin + 20 * u, y + 41 * u, text_fit(c, name, 32 * u, side - 60 * u), active ? ui::PAPER : ui::MUTED);
        add_area(c, margin - 6 * u, y, side, tab, TAB + i);
    }

    // Who it is about
    const auto &look = look_of(g.who);
    const float sign = 62 * u;
    c.symbol(look.symbol, {margin + side * 0.5f - 24 * u, c.height - 210 * u}, sign, ui::with_alpha(look.color, 0.85f));
    c.text(ui::FONT_TEXT, look.name.get(), margin + side * 0.5f - 24 * u, c.height - 100 * u, text_fit(c, look.name.get(), 36 * u, side - 60 * u), ui::PAPER, 0.5f,
           {.lean = ui::TILT});

    // Moves. On very wide screens they do not grow without end.
    const float left = edge + 50 * u;
    const float width = std::min(c.width - margin - left, 1300 * u);
    const float top = 118 * u;
    const float h = 58 * u;
    const float box_height = 168 * u;
    const float box = c.height - 92 * u - box_height;
    const int count = static_cast<int>(g.list.size());
    const int places = std::max(static_cast<int>((box - 18 * u - top) / h), 3);
    const int selected = g.selected[g.page];
    g.first = std::clamp(g.first, std::max(selected - places + 1, 0), std::max(selected, 0));
    g.first = std::clamp(g.first, 0, std::max(count - places, 0));
    c.text(ui::FONT_TEXT, page_name(g.page), left, 92 * u, 46 * u, ui::PAPER, 0, {.lean = ui::TILT});
    char number[24];
    std::snprintf(number, sizeof(number), "%d / %d", count > 0 ? selected + 1 : 0, count);
    c.text(ui::FONT_NARROW, number, left + width, 90 * u, 28 * u, ui::MUTED, 1);
    for (int i = g.first; i < std::min(g.first + places, count); ++i) {
        draw_row(c, i, left, top + static_cast<float>(i - g.first) * h, width, h, style);
    }
    if (count > places) {
        const float x = left + width + 16 * u;
        const float track = static_cast<float>(places) * h;
        c.box(x, top, 6 * u, track, 0, ui::NIGHT_LIGHT);
        c.box(x, top + track * static_cast<float>(g.first) / static_cast<float>(count), 6 * u, track * static_cast<float>(places) / static_cast<float>(count), 0, ui::CYAN);
    }

    // About the chosen one
    c.panel(left, box, width, box_height, 0, ui::NIGHT_LIGHT, false);
    if (selected < count) {
        const auto &e = *g.list[static_cast<size_t>(selected)];
        const bool missing = is_missing(e);
        const auto text = parse(e.text.get(), style);
        const size_t lines = missing ? 2 : 3;
        const float room = box_height - (missing ? 56 : 26) * u;
        float size = 29 * u;
        auto layout = rich_text::arrange(c, {text}, size, width - 52 * u);
        while (layout.lines.size() > lines && size > 14 * u) {
            size *= 0.96f;
            layout = rich_text::arrange(c, {text}, size, width - 52 * u);
        }
        rich_text::draw(c, layout, left + 26 * u, box + 13 * u + std::max((room - layout.height) * 0.5f, 0.0f), ui::PAPER);
        if (missing) {
            const char *note = e.level > 2 ? tr<"You do not have this yet: second combat upgrade", "Pas encore disponible : deuxième amélioration de combat", "Hast du noch nicht: zweite Kampf-Aufwertung", "Aún no lo tienes: segunda mejora de combate", "Non ancora disponibile: secondo potenziamento di combattimento">()
                                           : tr<"You do not have this yet: first combat upgrade", "Pas encore disponible : première amélioration de combat", "Hast du noch nicht: erste Kampf-Aufwertung", "Aún no lo tienes: primera mejora de combate", "Non ancora disponibile: primo potenziamento di combattimento">();
            c.text(ui::FONT_TEXT, note, left + 26 * u, box + box_height - 18 * u, text_fit(c, note, 26 * u, width - 52 * u), ui::YELLOW);
        }
    }

    const char *hint = style == pad_style::keyboard
                           ? tr<"Up / Down: choose     Q / E: page     Esc: back", "Haut / Bas : choisir     Q / E : page     Échap : retour", "Auf / Ab: wählen     Q / E: Seite     Esc: zurück", "Arriba / Abajo: elegir     Q / E: página     Esc: atrás", "Su / Giù: scegli     Q / E: pagina     Esc: indietro">()
                       : gamepad_circle_is_back()
                           ? tr<"L1 / R1: page     Circle / B: back", "L1 / R1 : page     Rond / B : retour", "L1 / R1: Seite     Kreis / B: zurück", "L1 / R1: página     Círculo / B: atrás", "L1 / R1: pagina     Cerchio / B: indietro">()
                           : tr<"L1 / R1: page     Triangle / Y: back", "L1 / R1 : page     Triangle / Y : retour", "L1 / R1: Seite     Dreieck / Y: zurück", "L1 / R1: página     Triángulo / Y: atrás", "L1 / R1: pagina     Triangolo / Y: indietro">();
    rich_text::draw_hint(c, hint, left, c.height - 36 * u, 28 * u, width, ui::MUTED);
    if (g_pointer.idle < 4) {
        c.symbol(ui::SYM_POINTER, {g_pointer.x * c.width, g_pointer.y * c.height}, 16 * u, ui::YELLOW, -0.6f);
    }
}

uint32_t g_original_picture = 0x00781EA0;

// Called between BeginScene and EndScene, the picture is complete
void __cdecl finish_picture()
{
    ccall<void>(g_original_picture);
    auto *dev = ui::device();
    if (g.now != phase::open || dev == nullptr || !ui::ready(dev)) {
        return;
    }
    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }

    static ui::canvas canvas;
    canvas.begin();
    draw_page(canvas);

    IDirect3DSurface9 *old_target = nullptr;
    IDirect3DSurface9 *old_depth = nullptr;
    IDirect3DDevice9_GetRenderTarget(dev, 0, &old_target);
    IDirect3DDevice9_GetDepthStencilSurface(dev, &old_depth);
    D3DVIEWPORT9 view{};
    IDirect3DDevice9_GetViewport(dev, &view);
    IDirect3DDevice9_SetDepthStencilSurface(dev, nullptr);
    IDirect3DDevice9_SetRenderTarget(dev, 0, back);
    canvas.render(dev);
    IDirect3DDevice9_SetRenderTarget(dev, 0, old_target);
    IDirect3DDevice9_SetDepthStencilSurface(dev, old_depth);
    IDirect3DDevice9_SetViewport(dev, &view);
    release(old_target);
    release(old_depth);
    release(back);
}

int key_from_text(const std::string &text)
{
    if (text.size() == 1) {
        return std::toupper(static_cast<unsigned char>(text[0]));
    }
    if (text.size() > 1 && (text[0] == 'F' || text[0] == 'f')) {
        const int number = std::atoi(text.c_str() + 1);
        return number >= 1 && number <= 24 ? VK_F1 + number - 1 : 0;
    }
    return static_cast<int>(std::strtol(text.c_str(), nullptr, 0)) & 0xFF;
}

}  // namespace

// ---------------------------------------------------------------------------------------------

paragraph moves_page_text(const char *text, pad_style style)
{
    return parse(text, style);
}

bool moves_page_hint(menu_view::hint &out, pad_style style)
{
    if (!g_installed || (style == pad_style::keyboard && g_key == 0)) {
        return false;
    }
    out = {};
    out.label = menu_shared::to_wide(tr<"MOVES", "TECHNIQUES", "MOVES", "MOVIMIENTOS", "MOSSE">());
    if (piece p; style != pad_style::keyboard && rich_text::pad_symbol(p, '#')) {
        out.texture = p.texture;
        out.u0 = p.uv0.x;
        out.v0 = p.uv0.y;
        out.u1 = p.uv1.x;
        out.v1 = p.uv1.y;
        out.aspect = p.aspect;
        return true;
    }
    std::string name = style != pad_style::keyboard        ? pad_button_name(OPEN_BUTTON, style)
                       : g_key >= VK_F1 && g_key <= VK_F24 ? "F" + std::to_string(g_key - VK_F1 + 1)
                                                           : std::string(1, static_cast<char>(g_key));
    out.key = menu_shared::upper(menu_shared::to_wide(name.c_str()));
    return true;
}

void moves_page_patch()
{
    if (modern_ini::get_int(SECTION, "Enabled", 1) == 0) {
        return;
    }
    // As in settings_menu.cpp: other modules may have redirected both calls already, they stay in the chain.
    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    constexpr uint8_t PICTURE[] = {0xA1, 0x94, 0x1F, 0x97, 0x00};
    if (!modern_ini::bytes_match(0x005D70B1, STEP, sizeof(STEP)) || mem<uint8_t>(0x0076E999) != 0xE8 || !modern_ini::bytes_match(0x0076E99E, PICTURE, sizeof(PICTURE))) {
        sp_log("[Moves] unexpected code, no page");
        return;
    }
    g_key = key_from_text(modern_ini::get_string(SECTION, "Key", "F1"));
    g_original_step = 0x005D70B8 + 5 + mem<uint32_t>(0x005D70B9);
    g_original_picture = 0x0076E999 + 5 + mem<uint32_t>(0x0076E99A);
    ui::prepare();
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);

    static constexpr settings::row ROWS[] = {
        settings::action(settings::CONTROLLER, words<"All moves of the character", "Toutes les techniques du personnage", "Alle Moves der Figur", "Todos los movimientos del personaje", "Tutte le mosse del personaggio">,
                         words<"What the character of the moment can do and what to press for it. Also in the pause menu: F1, on the controller square (X).",
                               "Tout ce que le personnage actuel sait faire, avec les touches. Aussi dans le menu pause : F1, sur la manette carré (X).",
                               "Was die aktuelle Figur kann und was du dafür drückst. Auch im Pausenmenü: F1, am Controller Quadrat (X).",
                               "Lo que puede hacer el personaje actual y qué hay que pulsar. También en la pausa: F1, en el mando cuadrado (X).",
                               "Cosa sa fare il personaggio attuale e cosa premere. Anche nel menu di pausa: F1, sul controller quadrato (X).">,
                         &ask_to_open),
    };
    settings::add(ROWS);
    g_installed = true;
    size_t count = 0;
    moves::table(count);
    sp_log("[Moves] page installed, %u moves", static_cast<unsigned>(count));
}
