// Page COSTUMES: Pause > Unlockables > Costumes leads here instead of to the page of the game.
//
// The page covers the whole picture of the paused game, and as long as it is open the step of the game is left out. So
// nothing in the world or in the menu below changes, and closing it leads back to where the player came from. The
// figures are pictures in poses of the game (mods\suits\*\preview.dds), the same way for all of them, no matter who is
// being played.

#include "wardrobe.h"

#include "arena.h"
#include "controller.h"
#include "controller_ini.h"
#include "pad_names.h"
#include "hero_menu.h"
#include "language.h"
#include "rich_text.h"
#include "main_menu_entry.h"
#include "rewards.h"
#include "suits.h"
#include "ui_canvas.h"
#include "utility.h"
#include "variable.h"
#include "web_style.h"
#include "webshooters.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace {

using suits::figure_t;
using suits::suit_t;
using ui::vec2;

constexpr const char *SECTION = "Suits";
constexpr float PI = 3.14159265f;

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

bool g_test_page = false;
bool g_installed = false;

// ---------------------------------------------------------------------------------------------
// Input

enum key_id { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_OK, KEY_BACK, KEY_CLICK, KEY_TAB_LEFT, KEY_TAB_RIGHT, KEY_MASK, KEY_WEBS, KEY_WEB_SHAPE, KEY_ARMS, KEY_COUNT };

struct input_t {
    bool down[KEY_COUNT]{};
    bool pressed[KEY_COUNT]{};
    int rows = 0;    // wheel
};

struct pointer_t {
    float x = -1;  // 0..1
    float y = -1;
    float idle = 100;  // seconds without movement
};
pointer_t g_pointer;
bool g_down[KEY_COUNT]{};
double g_repeat = 0;  // seconds a direction has been held

input_t read_input(float dt)
{
    input_t in;
    const auto window = var<HWND>(0x00971F98);
    const bool front = window != nullptr && GetForegroundWindow() == window;
    const auto key = [front](int code) { return front && code != 0 && (GetAsyncKeyState(code) & 0x8000) != 0; };
    const auto pad = [](const char *name) { return gamepad_button_down(name); };
    float sticks[4]{};
    float l2 = 0;
    float r2 = 0;
    gamepad_axes(sticks, l2, r2);

    in.down[KEY_UP] = key(VK_UP) || key('W') || pad("dpad_up") || sticks[1] > 0.6f;
    in.down[KEY_DOWN] = key(VK_DOWN) || key('S') || pad("dpad_down") || sticks[1] < -0.6f;
    in.down[KEY_LEFT] = key(VK_LEFT) || key('A') || pad("dpad_left") || sticks[0] < -0.6f;
    in.down[KEY_RIGHT] = key(VK_RIGHT) || key('D') || pad("dpad_right") || sticks[0] > 0.6f;
    in.down[KEY_OK] = key(VK_RETURN) || key(VK_SPACE) || pad("cross");
    in.down[KEY_BACK] = key(VK_ESCAPE) || key(VK_BACK) || pad("circle");
    in.down[KEY_CLICK] = key(VK_LBUTTON);
    in.down[KEY_TAB_LEFT] = key('Q') || pad("l1");
    in.down[KEY_TAB_RIGHT] = key('E') || pad("r1");
    in.down[KEY_MASK] = key('M') || pad("square");
    in.down[KEY_WEBS] = key('N') || pad("triangle");
    in.down[KEY_WEB_SHAPE] = key('V') || pad("l2");
    in.down[KEY_ARMS] = key('B') || pad("r2");

    bool repeats = false;
    if (in.down[KEY_UP] || in.down[KEY_DOWN] || in.down[KEY_LEFT] || in.down[KEY_RIGHT]) {
        g_repeat += dt;
        if (g_repeat > 0.45) {
            g_repeat -= 0.11;
            repeats = true;
        }
    } else {
        g_repeat = 0;
    }
    for (int i = 0; i < KEY_COUNT; ++i) {
        in.pressed[i] = in.down[i] && (!g_down[i] || (repeats && i <= KEY_RIGHT));
        g_down[i] = in.down[i];
    }

    g_pointer.idle += dt;
    if (const auto device = var<uint32_t>(0x00987948); front && device != 0) {
        const auto wheel = mem<LONG>(device + 0x4CC);  // as in photo.cpp
        in.rows = wheel > 0 ? -1 : wheel < 0 ? 1 : 0;
    }
    POINT point{};
    RECT client{};
    if (front && GetCursorPos(&point) != 0 && ScreenToClient(window, &point) != 0 && GetClientRect(window, &client) != 0 &&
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
// State of the game

uint32_t game() { return var<uint32_t>(0x009682E0); }

uint32_t hero()
{
    const auto world = var<uint32_t>(0x0095C770);
    return world != 0 && mem<int>(world + 0x238) > 0 ? mem<uint32_t>(world + 0x230) : 0;
}

// The player controls the hero and sees him with the normal camera, see photo.cpp
bool in_normal_play()
{
    const auto g = game();
    if (g == 0 || !mem<bool>(g + 0x168) || mem<bool>(g + 0x16C) || mem<bool>(g + 0x16D) || mem<bool>(g + 0x172)) {
        return false;
    }
    for (const uint32_t flag : {0x161u, 0x162u, 0x164u, 0x165u, 0x167u}) {
        if (mem<bool>(g + flag)) {
            return false;
        }
    }
    const auto last = mem<uint32_t>(g + 0x74);  // end of the list of processes
    if (last == 0 || last == mem<uint32_t>(g + 0x70)) {
        return false;
    }
    const auto table = mem<uint32_t>(last - 0x14);
    const auto index = mem<int>(last - 0x10);
    if (table == 0 || index < 0 || index >= mem<int>(last - 0x0C) || mem<int>(table + static_cast<uint32_t>(index) * 4) != 6) {
        return false;
    }
    const auto scene = ccall<uint32_t>(0x007411C0);
    if (scene == 0 || mem<bool>(scene + 0xE1) || mem<bool>(scene + 0xE2) || ccall<uint32_t>(0x00731150, 0) != 0) {
        return false;
    }
    if (hero() == 0 || mem<uint32_t>(hero() + 0x14) == 0) {
        return false;
    }
    if (const auto menu = var<uint32_t>(0x00937B1C); menu != 0 && tcall<bool>(0x0060C160, menu)) {
        return false;
    }
    if (const auto menu = var<uint32_t>(0x00937B20); menu != 0 && tcall<bool>(0x0060C230, menu)) {
        return false;
    }
    if (const auto front = var<uint32_t>(0x00937B18); front != 0) {
        const auto map = mem<uint32_t>(front + 0x44);
        if (map != 0 && (mem<bool>(map + 0x5C3) || mem<bool>(map + 0x5C4))) {
            return false;
        }
    }
    if (const auto missions = var<uint32_t>(0x00968518); missions != 0 && mem<float>(missions + 0xF4) > 0.01f) {
        return false;
    }
    const auto camera = var<uint32_t>(0x00959A70);
    return camera != 0 && tcall<uint32_t>(0x00514A50, g, 0) == camera && mem<uint32_t>(camera + 0x14) != 0;
}

uint32_t pause_system() { return var<uint32_t>(0x00937B1C); }

constexpr int UNLOCKABLES = 8;  // page of the pause menu
constexpr int COSTUMES = 3;     // its entry

int open_menu()
{
    return pause_system() != 0 && mem<uint32_t>(pause_system() + 4) != 0 ? mem<int>(pause_system() + 0x0C) : -1;
}

// The first page of the pause menu without a question, see travel.cpp
uint32_t pause_page()
{
    const auto system = var<uint32_t>(0x00937B1C);
    if (main_menu_entry::is_asking() || hero_menu_is_open() || system == 0 || mem<int>(system + 0x0C) != 2 || mem<uint32_t>(system + 4) == 0) {
        return 0;
    }
    const auto page = mem<uint32_t>(mem<uint32_t>(system + 4) + 8);
    return page != 0 && mem<uint32_t>(page) == 0x00893F38 && !mem<bool>(page + 0xF8) && !mem<bool>(page + 0x2C) &&
                   mem<int>(page + 0x30) == 0
               ? page
               : 0;
}

bool is_possible()
{
    return g_installed && !suits::all().empty() && !arena::is_session();
}

// ---------------------------------------------------------------------------------------------
// Page

enum class phase { off, open, letting_go };
enum class change { none, wanted, running };

constexpr int COLUMNS = 5;
constexpr int SHOOTER_TAB = suits::FIGURE_COUNT;  // follows after the figures
enum { TAB = 1000, ANSWER = 2000, WEB_SIGN = 3000, MASK_SIGN = 3001, ARMS_SIGN = 3002, SHAPE_SIGN = 3003 };  // numbers of the places on the page; below: cards, 0 = original

struct page_t {
    phase now = phase::off;
    float time = 0;
    float waiting = 0;

    // A costume that is a model of its own, put on as soon as the game goes on
    change model = change::none;
    const suit_t *next_suit = nullptr;
    float patience = 0;

    figure_t tab = suits::SPIDER;
    bool shooters = false;  // tab WEB SHOOTERS: "tab" is Spider-Man then and chosen() what he wears
    std::vector<const webshooters::model_t *> models;  // [0] = null = none
    std::string arm;      // pictures on show: the last ones stay until the next ones are loaded
    std::string shooter;  // empty = bare arm
    std::vector<const suit_t *> list;  // [0] = null = original
    int selected = 0;
    int first_row = 0;
    bool asks = false;  // question before paying
    bool yes = true;
    float still = 0;  // seconds without another choice
    float shown = 0;  // seconds since the picture of the figure is there
    std::string note;
    float note_time = 0;
    float bought = 0;  // flash after unlocking
    float spun = 0;    // the web swings after another colour was chosen
};
page_t g;

struct area_t {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int id = -1;
};
std::vector<area_t> g_areas;

// The figure has the rest of the picture. On wide screens the list does not grow without end.
float list_width(float width, float height)
{
    return std::min(width * 0.54f, ui::standard_margin(width, height) + height / 1080 * 1000);
}

void show_tab(figure_t figure)
{
    g.tab = figure;
    g.shooters = false;
    g.list.assign(1, nullptr);
    for (const auto &suit : suits::all()) {
        if (suit.figure == figure) {
            g.list.push_back(&suit);
        }
    }
    const auto it = std::find(g.list.begin(), g.list.end(), suits::equipped(figure));
    g.selected = it != g.list.end() ? static_cast<int>(it - g.list.begin()) : 0;
    g.first_row = 0;
    g.asks = false;
    g.still = 0;
    g.shown = 0;
}

void show_shooters()
{
    show_tab(suits::SPIDER);
    g.shooters = true;
    g.models.assign(1, nullptr);
    for (const auto &model : webshooters::all()) {
        g.models.push_back(&model);
    }
    const auto it = std::find(g.models.begin(), g.models.end(), webshooters::equipped());
    g.selected = it != g.models.end() ? static_cast<int>(it - g.models.begin()) : 0;
}

int card_count()
{
    return static_cast<int>(g.shooters ? g.models.size() : g.list.size());
}

bool has_suits(figure_t figure)
{
    return std::any_of(suits::all().begin(), suits::all().end(), [&](const suit_t &s) { return s.figure == figure; });
}

void step_tab(int step)
{
    constexpr int TABS = SHOOTER_TAB + 1;
    int next = g.shooters ? SHOOTER_TAB : g.tab;
    for (int i = 0; i < TABS; ++i) {
        next = (next + step + TABS) % TABS;
        if (next == SHOOTER_TAB) {
            if (webshooters::is_on()) {
                show_shooters();
                return;
            }
        } else if (has_suits(static_cast<figure_t>(next)) || next == suits::playing()) {
            show_tab(static_cast<figure_t>(next));
            return;
        }
    }
}

void open_page()
{
    g.note_time = 0;
    g.bought = 0;
    g.time = 0;
    g.arm.clear();
    g.shooter.clear();
    show_tab(suits::playing());
    std::fill(std::begin(g_down), std::end(g_down), true);  // keys that are held already do not count
    g_areas.clear();
    g.now = phase::open;
}

void close_page()
{
    suits::release_icons();
    g.waiting = 1.5f;
    g.now = phase::letting_go;
}

const suit_t *chosen()
{
    return g.shooters ? suits::equipped(suits::SPIDER) : g.list[static_cast<size_t>(g.selected)];
}

const webshooters::model_t *chosen_model()
{
    return g.shooters ? g.models[static_cast<size_t>(g.selected)] : nullptr;
}

void show_note(const char *text)
{
    g.note = text;
    g.note_time = 2.6f;
}

// Costumes with a model of their own need the running game: the menu is left for it.
void wear(const suit_t *suit)
{
    const bool other_model = suits::needs_other_model(g.tab, suit);
    if (other_model && !suits::can_change_model()) {
        show_note(tr<"NOT DURING A MISSION", "PAS PENDANT UNE MISSION", "NICHT WÄHREND EINER MISSION", "NO DURANTE UNA MISIÓN", "NON DURANTE UNA MISSIONE">());
        return;
    }
    if (suits::equip(g.tab, suit) && other_model) {
        g.model = change::wanted;
        g.next_suit = suit;
        g.patience = 6;
        close_page();
    }
}

void confirm_shooter()
{
    const auto *model = chosen_model();
    if (model == nullptr || webshooters::is_unlocked(*model)) {
        if (const char *reason = model != nullptr ? webshooters::why_not(*model, chosen()) : nullptr; reason != nullptr) {
            show_note(reason);
            return;
        }
        webshooters::equip(model);
    } else if (suits::tokens() < model->price) {
        show_note(tr<"NOT ENOUGH TOKENS", "PAS ASSEZ DE JETONS", "NICHT GENUG MARKEN", "NO HAY FICHAS SUFICIENTES", "GETTONI INSUFFICIENTI">());
    } else {
        g.asks = true;
        g.yes = true;
    }
}

void confirm()
{
    if (g.shooters) {
        confirm_shooter();
        return;
    }
    const auto *suit = chosen();
    if (suits::is_spider_symbol(suit) && !suits::is_unlocked(*suit)) {
        show_note(tr<"FREE AFTER THE STORY", "LIBRE APRÈS L'HISTOIRE", "FREI NACH DER STORY", "LIBRE TRAS LA HISTORIA", "LIBERO DOPO LA STORIA">());
        return;
    }
    if (suit != nullptr && suit->costume >= 0 && suits::original_unlocks() && !suits::is_unlocked(*suit)) {
        show_note(tr<"EARNED BY PLAYING", "À GAGNER EN JOUANT", "WIRD IM SPIEL VERDIENT", "SE GANA JUGANDO", "SI OTTIENE GIOCANDO">());
        return;
    }
    if (suit != nullptr && !suits::is_unlocked(*suit)) {
        if (!rewards::feats_done(*suit)) {
            show_note(tr<"NOT EARNED YET", "PAS ENCORE MÉRITÉ", "NOCH NICHT VERDIENT", "AÚN NO GANADO", "NON ANCORA GUADAGNATO">());
        } else if (suits::tokens() < suit->price) {
            show_note(tr<"NOT ENOUGH TOKENS", "PAS ASSEZ DE JETONS", "NICHT GENUG MARKEN", "NO HAY FICHAS SUFICIENTES", "GETTONI INSUFFICIENTI">());
        } else {
            g.asks = true;
            g.yes = true;
        }
        return;
    }
    wear(suit);
}

void answer(bool yes)
{
    g.asks = false;
    if (g.shooters) {
        const auto *model = chosen_model();
        if (yes && model != nullptr && webshooters::unlock(*model)) {
            g.bought = 1;
            webshooters::equip(model);
        }
        return;
    }
    const auto *suit = chosen();
    if (yes && suit != nullptr && suits::unlock(*suit)) {
        g.bought = 1;
        wear(suit);
    }
}

// The colour of the webs belongs to Spider-Man, whatever he wears.
bool has_webs()
{
    return g.tab == suits::SPIDER && !g.shooters && web_style::is_installed();
}

void change_webs()
{
    web_style::step(1);
    g.spun = 1;
}

void change_web_shape()
{
    web_style::step_shape(1);
    g.spun = 1;
}

std::string shape_text(const suit_t *suit)
{
    std::string text = tr<"SHAPE: ", "FORME : ", "FORM: ", "FORMA: ", "FORMA: ">();
    const auto sample = web_style::sample(suit);
    return web_style::is_shape_automatic() ? text + web_style::chosen_shape_name() + " (" + sample.shape_name + ")" : text + sample.shape_name;
}

// "AUTOMATIC (VIOLET)" or only the colour
std::string webs_text(const suit_t *suit)
{
    std::string text = tr<"WEBS: ", "TOILE : ", "NETZE: ", "TELARAÑA: ", "RAGNATELA: ">();
    const auto sample = web_style::sample(suit);
    return web_style::is_automatic() ? text + web_style::chosen_name() + " (" + sample.name + ")" : text + sample.name;
}

int area_under_pointer()
{
    if (g_pointer.idle > 4) {
        return -1;
    }
    for (auto a = g_areas.rbegin(); a != g_areas.rend(); ++a) {
        if (g_pointer.x >= a->x0 && g_pointer.x < a->x1 && g_pointer.y >= a->y0 && g_pointer.y < a->y1) {
            return a->id;
        }
    }
    return -1;
}

void choose(int index)
{
    if (index != g.selected && index >= 0 && index < card_count()) {
        g.selected = index;
        g.still = 0;
        g.shown = 0;
    }
}

bool hidden(const suit_t *suit);

// Mask of the chosen costume, kept for each one
bool can_unmask()
{
    return !g.shooters && !hidden(chosen()) && suits::has_mask(g.tab, chosen());
}

constexpr language::phrase NO_MASK = words<"NO REMOVABLE MASK", "PAS DE MASQUE AMOVIBLE", "KEINE ABNEHMBARE MASKE", "SIN MÁSCARA EXTRAÍBLE", "NESSUNA MASCHERA REMOVIBILE">;

void change_mask()
{
    if (!can_unmask()) {
        if (!hidden(chosen())) {
            show_note(NO_MASK.get());
        }
        return;
    }
    const bool off = !suits::is_unmasked(g.tab, chosen());
    suits::set_unmasked(g.tab, chosen(), off);
}

// Extra arms on the back, only a few costumes have them
bool can_disarm()
{
    return !g.shooters && !hidden(chosen()) && suits::has_arms(g.tab, chosen());
}

void advance(const input_t &in, float dt)
{
    g.note_time = std::max(g.note_time - dt, 0.0f);
    g.bought = std::max(g.bought - dt * 1.5f, 0.0f);
    g.spun = std::max(g.spun - dt * 2.5f, 0.0f);
    g.still += dt;
    g.shown += dt;

    const int below = area_under_pointer();
    if (g.asks) {
        if (g_pointer.idle < 0.05f && below >= ANSWER) {
            g.yes = below == ANSWER;
        }
        if (in.pressed[KEY_LEFT] || in.pressed[KEY_RIGHT] || in.pressed[KEY_UP] || in.pressed[KEY_DOWN]) {
            g.yes = !g.yes;
        }
        if (in.pressed[KEY_BACK]) {
            answer(false);
        } else if (in.pressed[KEY_OK] || (in.pressed[KEY_CLICK] && below >= ANSWER)) {
            answer(g.yes);
        }
        return;
    }

    if (in.pressed[KEY_BACK]) {
        close_page();
        return;
    }
    if (in.pressed[KEY_TAB_LEFT] || in.pressed[KEY_TAB_RIGHT]) {
        step_tab(in.pressed[KEY_TAB_RIGHT] ? 1 : -1);
        return;
    }
    if ((in.pressed[KEY_MASK] || (in.pressed[KEY_CLICK] && below == MASK_SIGN)) && g.tab == suits::SPIDER && !g.shooters) {
        change_mask();
        return;
    }
    if ((in.pressed[KEY_ARMS] || (in.pressed[KEY_CLICK] && below == ARMS_SIGN)) && can_disarm()) {
        suits::set_armless(g.tab, chosen(), !suits::is_armless(g.tab, chosen()));
        return;
    }
    if ((in.pressed[KEY_WEBS] || (in.pressed[KEY_CLICK] && below == WEB_SIGN)) && has_webs()) {
        change_webs();
        return;
    }
    if ((in.pressed[KEY_WEB_SHAPE] || (in.pressed[KEY_CLICK] && below == SHAPE_SIGN)) && has_webs()) {
        change_web_shape();
        return;
    }
    if (g_pointer.idle < 0.05f && below >= 0 && below < TAB) {
        choose(below);
    }
    if (in.pressed[KEY_CLICK] && below >= 0) {
        if (below == TAB + SHOOTER_TAB) {
            show_shooters();
        } else if (below >= TAB) {
            show_tab(static_cast<figure_t>(below - TAB));
        } else {
            choose(below);
            confirm();
        }
        return;
    }

    const int count = card_count();
    if (in.rows != 0) {
        choose(std::clamp(g.selected + in.rows * COLUMNS, 0, count - 1));
    }
    if (in.pressed[KEY_LEFT]) {
        choose(g.selected - 1);
    }
    if (in.pressed[KEY_RIGHT]) {
        choose(g.selected + 1);
    }
    if (in.pressed[KEY_UP]) {
        choose(g.selected - COLUMNS);
    }
    if (in.pressed[KEY_DOWN]) {
        // From the last full row into a shorter one
        choose(g.selected / COLUMNS < (count - 1) / COLUMNS ? std::min(g.selected + COLUMNS, count - 1) : g.selected);
    }
    if (in.pressed[KEY_OK]) {
        confirm();
    }
}

void advance_notice(float dt);

// Leaves the pause menu page by page like the player would, then the script of the city changes the figure.
void change_model(bool playing, float dt)
{
    g.patience -= dt;
    if (g.patience <= 0) {
        g.model = change::none;
    } else if (open_menu() == UNLOCKABLES) {
        if (g.model == change::wanted) {
            const auto page = mem<uint32_t>(mem<uint32_t>(pause_system() + 4) + UNLOCKABLES * 4);
            tcall<void>(mem<uint32_t>(mem<uint32_t>(page) + 0x50), page, 0);
            g.model = change::running;
        }
    } else if (const auto page = pause_page(); page != 0) {
        tcall<void>(0x00630390, page, 0);
    } else if (playing) {
        suits::change_model(g.next_suit);
        g.model = change::none;
    }
}

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_original_step = 0x0055D780;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    const float passed = std::clamp(dt, 0.0f, 0.1f);
    const auto in = read_input(std::max(passed, 0.001f));
    const auto run = [&] { reinterpret_cast<step_t>(g_original_step)(self, 0, dt); };
    g.time += passed;
    advance_notice(passed);

    switch (g.now) {
    case phase::off: {
        const bool playing = in_normal_play();
        static float s_playing = 0;
        static bool s_tested = false;
        s_playing = playing ? s_playing + passed : 0;
        if (g_test_page && !s_tested && s_playing > 10 && is_possible() && ui::ready(ui::device())) {
            s_tested = true;
            open_page();
            return;
        }
        if (g.model != change::none) {
            change_model(playing, passed);
        }
        run();
        return;
    }

    case phase::open:
        if (hero() == 0 || (open_menu() >= 0 ? open_menu() != UNLOCKABLES : !in_normal_play())) {
            close_page();
            g.now = phase::off;
            run();
            return;
        }
        advance(in, std::max(passed, 0.001f));
        break;

    case phase::letting_go:
        // The menu below must not see the keys that closed the page
        g.waiting -= passed;
        if (g.waiting <= 0 || !std::any_of(std::begin(in.down), std::end(in.down), [](bool b) { return b; })) {
            g.now = phase::off;
        }
        break;
    }
    ccall<void>(0x00551C20, dt);  // the sounds fade out and in
}

// ---------------------------------------------------------------------------------------------
// Picture

constexpr ui::symbol_id SYMBOLS[suits::FIGURE_COUNT] = {ui::SYM_SPIDER, ui::SYM_VENOM, ui::SYM_CARNAGE};
constexpr const char *NAMES[suits::FIGURE_COUNT] = {"SPIDER-MAN", "VENOM", "CARNAGE"};

float text_fit(const ui::canvas &c, const char *text, float size, float room, ui::font font = ui::FONT_TEXT)
{
    const float width = c.text_width(font, text, size);
    return width > room ? size * room / width : size;
}

void add_area(const ui::canvas &c, float x, float y, float w, float h, int id)
{
    g_areas.push_back({x / c.width, y / c.height, (x + w) / c.width, (y + h) / c.height, id});
}

std::string upper(std::string text)
{
    for (auto &c : text) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return text;
}

bool hidden(const suit_t *suit)
{
    return suit != nullptr && rewards::is_hidden(*suit);
}

const char *name_of(const suit_t *suit)
{
    if (hidden(suit)) {
        return "???";
    }
    return suits::title(suit);
}

void draw_picture(ui::canvas &c, const suit_t *suit, float x, float y, float size, uint32_t color)
{
    if (hidden(suit)) {
        c.dots(x, y, size, size, 0, 0xFF6E659E, 0xFF857CB6, 12 * c.u, false);
        if (auto *shape = suits::shape_of(*suit); shape != nullptr) {
            const float edge = size * 0.03f;
            c.image(shape, {{x + edge, y + edge}, {x + size - edge, y + edge}, {x + edge, y + size - edge}, {x + size - edge, y + size - edge}},
                    {{0, 0}, {1, 0}, {0, 1}, {1, 1}}, ui::INK);
        }
        return;
    }
    auto *icon = suits::icon_of(g.tab, suit);
    if (icon != nullptr) {
        c.image(icon, {{x, y}, {x + size, y}, {x, y + size}, {x + size, y + size}}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}}, color);
    } else {
        c.dots(x, y, size, size, 0, ui::NIGHT_LIGHT, ui::NIGHT_DOTS, 12 * c.u, false);
        c.symbol(SYMBOLS[g.tab], {x + size * 0.5f, y + size * 0.5f}, size * 0.3f, color);
    }
}

void draw_price(ui::canvas &c, int price, float right, float line, float size, uint32_t color)
{
    const auto text = std::to_string(price);
    c.text(ui::FONT_TEXT, text.c_str(), right, line, size, color, 1);
    c.symbol(ui::SYM_GEM, {right - c.text_width(ui::FONT_TEXT, text.c_str(), size) - size * 0.55f, line - size * 0.34f}, size * 0.38f);
}

void draw_lock(ui::canvas &c, float x, float y)
{
    const float u = c.u;
    c.box(x, y, 32 * u, 36 * u, 0, ui::with_alpha(ui::INK, 0.85f));
    c.frame(x + 12 * u, y + 9 * u, 8 * u, 12 * u, 0, 3 * u, ui::PAPER);
    c.box(x + 7 * u, y + 17 * u, 18 * u, 13 * u, 0, ui::PAPER);
    c.box(x + 14.5f * u, y + 21 * u, 3 * u, 5 * u, 0, ui::INK);
}

const char *shooter_name(const webshooters::model_t *model)
{
    return model != nullptr ? model->name.c_str() : tr<"None", "Aucun", "Keine", "Ninguno", "Nessuno">();
}

void draw_shooter_card(ui::canvas &c, int index, float x, float y, float size, float strip)
{
    const float u = c.u;
    const auto *model = g.models[static_cast<size_t>(index)];
    const bool selected = index == g.selected;
    const bool open = model == nullptr || webshooters::is_unlocked(*model);
    const bool worn = webshooters::equipped() == model;
    const bool fits = model == nullptr || webshooters::why_not(*model, chosen()) == nullptr;
    add_area(c, x, y, size, size + strip, index);
    if (selected) {
        x -= 5 * u;
        y -= 5 * u;
        size += 10 * u;
        c.misprint(x, y, size, size + strip, 0, 8 * u);
    }
    c.panel(x, y, size, size + strip, 0, selected ? ui::RED : ui::NIGHT);
    bool missing = false;
    auto *icon = model != nullptr ? suits::picture_at(model->folder + "icon.dds", missing) : nullptr;
    if (icon != nullptr) {
        c.image(icon, {{x, y}, {x + size, y}, {x, y + size}, {x + size, y + size}}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}}, !fits ? 0xFF6C6880 : open ? 0xFFFFFFFF : 0xFFDAD6E6);
    } else {
        c.dots(x, y, size, size, 0, ui::NIGHT_LIGHT, ui::NIGHT_DOTS, 12 * u, false);
        if (model == nullptr) {
            c.symbol(ui::SYM_CROSS, {x + size * 0.5f, y + size * 0.5f}, size * 0.2f, ui::MUTED);
        }
    }
    c.box(x, y + size - 4 * u, size, 4 * u, 0, ui::INK);
    const auto name = upper(shooter_name(model));
    c.text(ui::FONT_NARROW, name.c_str(), x + size * 0.5f, y + size + strip * 0.68f, text_fit(c, name.c_str(), 26 * u, size - 16 * u, ui::FONT_NARROW),
           fits ? ui::PAPER : ui::MUTED, 0.5f);
    if (worn) {
        c.box(x, y, size, 32 * u, 0, fits ? ui::CYAN : ui::MUTED);
        const char *text = tr<"EQUIPPED", "PORTÉ", "ANGELEGT", "EQUIPADO", "INDOSSATO">();
        c.text(ui::FONT_NARROW, text, x + size * 0.5f, y + 24 * u, text_fit(c, text, 24 * u, size - 12 * u, ui::FONT_NARROW), ui::INK, 0.5f);
    } else if (!open) {
        const bool enough = suits::tokens() >= model->price;
        c.box(x + size - 72 * u, y + size - 38 * u, 72 * u, 34 * u, 0, ui::with_alpha(ui::INK, 0.85f));
        draw_price(c, model->price, x + size - 9 * u, y + size - 12 * u, 26 * u, enough ? ui::YELLOW : ui::MUTED);
        draw_lock(c, x + 8 * u, y + 8 * u);
    }
}

void draw_card(ui::canvas &c, int index, float x, float y, float size, float strip)
{
    if (g.shooters) {
        draw_shooter_card(c, index, x, y, size, strip);
        return;
    }
    const float u = c.u;
    const auto *suit = g.list[static_cast<size_t>(index)];
    const bool selected = index == g.selected;
    const bool open = suit == nullptr || suits::is_unlocked(*suit);
    const bool worn = suits::equipped(g.tab) == suit;
    add_area(c, x, y, size, size + strip, index);
    if (selected) {
        x -= 5 * u;
        y -= 5 * u;
        size += 10 * u;
        c.misprint(x, y, size, size + strip, 0, 8 * u);
    }
    c.panel(x, y, size, size + strip, 0, selected ? ui::RED : ui::NIGHT);
    draw_picture(c, suit, x, y, size, open ? 0xFFFFFFFF : 0xFFDAD6E6);
    c.box(x, y + size - 4 * u, size, 4 * u, 0, ui::INK);
    const auto name = upper(name_of(suit));
    c.text(ui::FONT_NARROW, name.c_str(), x + size * 0.5f, y + size + strip * 0.68f, text_fit(c, name.c_str(), 26 * u, size - 16 * u, ui::FONT_NARROW),
           ui::PAPER, 0.5f);
    if (worn) {
        c.box(x, y, size, 32 * u, 0, ui::CYAN);
        const char *text = tr<"EQUIPPED", "PORTÉ", "ANGELEGT", "EQUIPADO", "INDOSSATO">();
        c.text(ui::FONT_NARROW, text, x + size * 0.5f, y + 24 * u, text_fit(c, text, 24 * u, size - 12 * u, ui::FONT_NARROW), ui::INK, 0.5f);
    } else if (!open) {
        if (suit->price > 0) {
            const bool enough = suits::tokens() >= suit->price;
            c.box(x + size - 72 * u, y + size - 38 * u, 72 * u, 34 * u, 0, ui::with_alpha(ui::INK, 0.85f));
            draw_price(c, suit->price, x + size - 9 * u, y + size - 12 * u, 26 * u, enough ? ui::YELLOW : ui::MUTED);
        }
        draw_lock(c, x + 8 * u, y + 8 * u);
    }
}

bool uses_pad()
{
    gamepad_usage usage{};
    float sticks[4]{};
    float l2 = 0;
    float r2 = 0;
    return gamepad_axes(sticks, l2, r2) && gamepad_last_used(usage) && g_pointer.idle > 1;
}

void draw_question(ui::canvas &c)
{
    const float u = c.u;
    const auto *suit = chosen();
    const auto *model = chosen_model();
    if (g.shooters ? model == nullptr : suit == nullptr) {
        return;
    }
    const int price = model != nullptr ? model->price : suit->price;
    g_areas.clear();
    c.box(0, 0, c.width, c.height, 0, ui::with_alpha(ui::INK, 0.55f));
    const float w = 760 * u;
    const float h = 300 * u;
    const float x = (c.width - w) * 0.5f;
    const float y = (c.height - h) * 0.5f;
    c.panel(x, y, w, h, 0, ui::NIGHT);
    c.dots(x, y, w, 80 * u, 0, ui::NIGHT_LIGHT, ui::NIGHT_DOTS, 12 * u, true);
    const char *title = model != nullptr ? tr<"UNLOCK WEB SHOOTERS?", "DÉBLOQUER CES LANCE-TOILES ?", "NETZSCHIESSER FREISCHALTEN?", "¿DESBLOQUEAR LANZATELARAÑAS?", "SBLOCCARE I LANCIARAGNATELE?">()
                                         : tr<"UNLOCK COSTUME?", "DÉBLOQUER CE COSTUME ?", "KOSTÜM FREISCHALTEN?", "¿DESBLOQUEAR EL TRAJE?", "SBLOCCARE IL COSTUME?">();
    c.title(title, c.width * 0.5f, y + 60 * u, text_fit(c, title, 52 * u, w - 60 * u), 3 * u, 0.5f);
    const auto name = upper(model != nullptr ? model->name : suit->name);
    c.text(ui::FONT_TEXT, name.c_str(), x + 40 * u, y + 142 * u, text_fit(c, name.c_str(), 40 * u, w - 240 * u), ui::PAPER);
    draw_price(c, price, x + w - 40 * u, y + 142 * u, 44 * u, ui::YELLOW);
    char line[96];
    std::snprintf(line, sizeof(line), "%s %d", tr<"Tokens left afterwards:", "Jetons restants :", "Marken danach:", "Fichas restantes:", "Gettoni rimanenti:">(), suits::tokens() - price);
    c.text(ui::FONT_TEXT, line, x + 40 * u, y + 184 * u, 28 * u, ui::MUTED);
    const char *const answers[2] = {tr<"YES", "OUI", "JA", "SÍ", "SÌ">(), tr<"NO", "NON", "NEIN", "NO", "NO">()};
    for (int i = 0; i < 2; ++i) {
        const float bw = (w - 110 * u) * 0.5f;
        const float bx = x + 40 * u + static_cast<float>(i) * (bw + 30 * u);
        const float by = y + 212 * u;
        c.panel(bx, by, bw, 60 * u, ui::TILT, g.yes == (i == 0) ? ui::RED : ui::NIGHT_LIGHT, false);
        c.text(ui::FONT_TEXT, answers[i], bx + bw * 0.5f, by + 44 * u, 38 * u, ui::PAPER, 0.5f);
        add_area(c, bx, by, bw, 60 * u, ANSWER + i);
    }
}

constexpr uint32_t BACKDROP = 0xFF625B96;  // black suits have to stand out as well

// One piece of web in the hand of the figure, in the same strokes as the large web behind it
void draw_web_piece(ui::canvas &c, const web_style::sample_t &sample, vec2 a, vec2 b, float width, float fade, float alpha)
{
    const float length = std::hypot(b.x - a.x, b.y - a.y);
    if (length < 1) {
        return;
    }
    const vec2 along{(b.x - a.x) / length, (b.y - a.y) / length};
    const vec2 across{-along.y, along.x};
    const bool living = sample.shape == web_style::shape_t::symbiote, silk = sample.shape == web_style::shape_t::organic;
    const auto part = [&](int shift) { return static_cast<float>(sample.body >> shift & 255) / 255; };
    const bool dark = 0.3f * part(16) + 0.55f * part(8) + 0.15f * part(0) < 0.25f;
    const float step = std::max(width * 0.6f, 2.0f);
    const int parts = living || fade > 0 ? std::clamp(static_cast<int>(length / step), 1, 400) : 1;
    const auto draw = [&](float thickness, float move, uint32_t color) {
        const auto strand = [&](float off, float size) {
            for (int i = 0; i < parts; ++i) {
                const float t0 = length * static_cast<float>(i) / static_cast<float>(parts);
                const float t1 = length * static_cast<float>(i + 1) / static_cast<float>(parts);
                const float seen = fade > 0 ? std::clamp((length - (t0 + t1) * 0.5f) / (length * fade), 0.0f, 1.0f) : 1.0f;
                const float swell = living ? 1.15f + 0.4f * std::sin(t0 / width * 0.55f) + 0.15f * std::sin(t0 / width * 1.7f) : 1.0f;
                const auto at = [&](float t) { return vec2{a.x + along.x * t + across.x * off - move, a.y + along.y * t + across.y * off - move}; };
                c.line(at(t0), at(t1), size * swell, ui::with_alpha(color, alpha * seen));
            }
        };
        if (silk) {
            for (const float side : {-0.5f, 0.05f, 0.5f}) {
                strand(side * width, thickness * 0.42f);
            }
        } else {
            strand(0, thickness);
        }
    };
    draw(width * 1.6f, 0, dark ? sample.light : ui::INK);
    draw(width * 0.85f, 0, sample.body);
    if (!dark) {
        draw(width * 0.32f, width * 0.16f, sample.light);
    }
}

void draw_figure(ui::canvas &c, const suit_t *suit, float panel)
{
    const float u = c.u;
    const float middle = (panel + c.width) * 0.5f;
    const float still = g.still - 0.08f;  // not while the choice is still moving, the pictures are large
    bool missing = false;
    auto *picture = still > 0 ? suits::preview_of(g.tab, suit, missing) : nullptr;
    if (picture == nullptr) {
        g.shown = 0;
        if (missing) {
            const float side = std::min(c.width - panel - 120 * u, 560 * u);
            const float x = middle - side * 0.5f;
            const float y = (c.height - side) * 0.5f;
            c.panel(x, y, side, side, 0, ui::NIGHT);
            draw_picture(c, suit, x, y, side, 0xFFFFFFFF);
            c.keyline(x, y, side, side, 0);
        }
        return;
    }
    // Slides in, then breathes a little
    const float in = std::clamp(g.shown * 6, 0.0f, 1.0f);
    const float side = std::min(c.width - panel - 30 * u, 960 * u);
    const float grown = side * (1 + 0.006f * std::sin(g.time * 1.9f));
    float x = middle + 12 * u - side * 0.5f;
    float bottom = (c.height - 60 * u + side) * 0.5f;
    if (g.tab == suits::SPIDER && c.width - panel < 1300 * u) {
        // 16:9 and narrower: the signs at the right edge would lie over the face, so the figure stands below them
        bottom = std::max(bottom, std::min(c.height - 14 * u, 220 * u + side));
    } else if (g.tab == suits::SPIDER) {
        // Wider: there is room, so it stands left of the signs, as far as the list allows, and a little lower
        x = std::min(x, std::max(panel + 10 * u, c.width - ui::standard_margin(c.width, c.height) - 500 * u - side));
        bottom = std::max(bottom, std::min(c.height - 14 * u, 220 * u + side));
    }
    x += (1 - in) * (1 - in) * 70 * u;
    // Without the mask a small picture takes the place of the head, the large one is drawn around it
    float a[4]{};
    auto *face = hidden(suit) ? nullptr : suits::preview_face_of(g.tab, suit, a);  // loaded with the mask on as well
    if (!suits::is_unmasked(g.tab, suit)) {
        face = nullptr;
    }
    const auto put = [&](float dx, float dy, uint32_t color) {
        const float x0 = x + dx - (grown - side) * 0.5f;
        const float y0 = bottom + dy - grown;
        const auto piece = [&](IDirect3DTexture9 *from, float l, float t, float r, float b, const std::array<ui::vec2, 4> &uv) {
            if (r > l && b > t) {
                c.image(from, {{x0 + l * grown, y0 + t * grown}, {x0 + r * grown, y0 + t * grown}, {x0 + l * grown, y0 + b * grown}, {x0 + r * grown, y0 + b * grown}}, {uv[0], uv[1], uv[2], uv[3]}, color);
            }
        };
        const auto part = [&](float l, float t, float r, float b) { piece(picture, l, t, r, b, {{{l, t}, {r, t}, {l, b}, {r, b}}}); };
        if (face == nullptr) {
            part(0, 0, 1, 1);
            return;
        }
        const float right = a[0] + a[2];
        const float low = a[1] + a[3];
        part(0, 0, 1, a[1]);
        part(0, a[1], a[0], low);
        part(right, a[1], 1, low);
        part(0, low, 1, 1);
        piece(face, a[0], a[1], right, low, {{{0, 0}, {1, 0}, {0, 1}, {1, 1}}});
    };
    // The web in his hands has the colour and shape the player chose. A hidden costume does not tell its webs.
    const auto webs = [&](bool front) {
        if (g.tab != suits::SPIDER || hidden(suit) || !web_style::is_installed()) {
            return;
        }
        const auto sample = web_style::sample(suit);
        for (const auto &p : suits::preview_web_of(g.tab, suit)) {
            if ((p.front != 0) != front) {
                continue;
            }
            const float x0 = x - (grown - side) * 0.5f;
            const float y0 = bottom - grown;
            const vec2 from{x0 + p.ax * grown, y0 + p.ay * grown};
            vec2 to{x0 + p.bx * grown, y0 + p.by * grown};
            if (p.fade <= 0 && p.by < 0 && from.y > to.y) {  // leaves the picture at the top: on to the edge of the screen
                const float t = (from.y + 20 * u) / (from.y - to.y);
                to = {from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t};
            }
            draw_web_piece(c, sample, from, to, std::max(p.width * grown, 3 * u), p.fade, in);
        }
    };
    put(16 * u, 14 * u, ui::with_alpha(0xFF17122E, in * 0.55f));  // hard shadow of a comic
    webs(false);
    put(0, 0, ui::with_alpha(hidden(suit) ? ui::INK : 0xFFFFFFFF, in));
    webs(true);
}

// The right arm in the costume that is worn comes in from the lower right corner, with the chosen web shooter over it.
// Both pictures are cut out of the same square, which lies in that corner. The hard shadow is part of them.
void draw_arms(ui::canvas &c, float panel)
{
    const float u = c.u;
    const auto *suit = chosen();
    const auto *model = chosen_model();
    const char *reason = model != nullptr ? webshooters::why_not(*model, suit) : nullptr;
    const auto arm = webshooters::arm_picture(suit);
    const auto shooter = model != nullptr && reason == nullptr ? webshooters::shooter_picture(*model, suit) : std::string{};
    const auto ready = [](const std::string &path) {
        bool missing = false;
        return path.empty() || suits::picture_at(path, missing) != nullptr || missing;
    };
    const bool arm_ready = ready(arm);
    if (ready(shooter) && arm_ready) {
        g.arm = arm;
        g.shooter = shooter;
    }
    // The picture ends at the edge of the screen on every kind of screen, so the arm is only cut there
    const float side = std::min(c.height, (c.width - panel) * 1.24f);
    const float in = std::clamp(g.time * 5, 0.0f, 1.0f);
    const float away = (1 - in) * (1 - in) * 70 * u;
    for (const auto *path : {&g.arm, &g.shooter}) {
        bool missing = false;
        float cut[4];
        auto *picture = path->empty() ? nullptr : suits::picture_at(*path, missing, &cut);
        if (picture == nullptr) {
            if (path == &g.arm) {
                break;
            }
            continue;
        }
        const float x = c.width - side * (1 - cut[0]) + away;
        const float y = c.height - side * (1 - cut[1]) + away;
        const float w = side * cut[2];
        const float h = side * cut[3];
        c.image(picture, {{x, y}, {x + w, y}, {x, y + h}, {x + w, y + h}}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}}, ui::with_alpha(0xFFFFFFFF, in));
    }
    // The costume at the lower left, where the arm never is. The line about the figure being played has its place below
    const auto with = std::string{tr<"With: ", "Avec : ", "Mit: ", "Con: ", "Con: ">()} + suits::title(suit);
    const float at = c.height - (g.tab != suits::playing() ? 180 : 96) * u;
    const float left = panel - at * ui::TILT_LONG + 54 * u;
    const float w = std::min(c.text_width(ui::FONT_TEXT, with.c_str(), 30 * u) + 60 * u, c.width - side * 0.34f - left);
    c.panel(left, at, w, 52 * u, 0, ui::NIGHT);
    c.text(ui::FONT_TEXT, with.c_str(), left + w * 0.5f, at + 36 * u, text_fit(c, with.c_str(), 30 * u, w - 30 * u), ui::PAPER, 0.5f);
    if (reason != nullptr) {
        const float wide = std::min(c.text_width(ui::FONT_TEXT, reason, 32 * u) + 60 * u, c.width - panel - 60 * u);
        const float middle = (panel + c.width) * 0.5f;
        c.panel(middle - wide * 0.5f, c.height - 260 * u, wide, 54 * u, 0, ui::RED_DARK);
        c.text(ui::FONT_TEXT, reason, middle, c.height - 222 * u, text_fit(c, reason, 32 * u, wide - 30 * u), ui::PAPER, 0.5f);
    }
}

// A web in the upper right corner, in the colour the webs have with this costume. The figure stands in front of it.
void draw_web(ui::canvas &c, const suit_t *suit, float panel)
{
    constexpr int SPOKES = 8;
    constexpr int STEPS = 6;
    constexpr float RINGS[] = {0.13f, 0.25f, 0.39f, 0.55f, 0.73f, 0.93f};
    constexpr float REACH[SPOKES] = {1.05f, 0.97f, 1.08f, 1.0f, 1.1f, 0.98f, 1.06f, 1.0f};  // drawn by hand, not with a ruler
    const float u = c.u;
    const auto sample = web_style::sample(suit);
    const float size = std::min(640 * u, (c.width - panel) * 0.82f) * (1 + 0.05f * g.spun * std::sin(g.spun * 9));
    const vec2 corner{c.width + 14 * u, -14 * u};
    const auto at = [&](float spoke, float reach) {
        const float angle = PI * 0.5f * (0.03f + 0.94f * spoke / (SPOKES - 1));
        return vec2{corner.x - std::cos(angle) * reach * size, corner.y + std::sin(angle) * reach * size};
    };
    // Ink around bright webs, their own shine around dark ones, otherwise nobody would see them on the dark page
    const auto part = [&](int shift) { return static_cast<float>(sample.body >> shift & 255) / 255; };
    const bool living = sample.shape == web_style::shape_t::symbiote, silk = sample.shape == web_style::shape_t::organic;
    const bool dark = 0.3f * part(16) + 0.55f * part(8) + 0.15f * part(0) < 0.25f;
    const auto draw = [&](float thickness, float move, uint32_t color) {
        const auto stroke = [&](vec2 a, vec2 b, float width) { c.line({a.x - move, a.y - move}, {b.x - move, b.y - move}, width, color); };
        // Living mass swells and has drops, silk is a few thin lines side by side
        const auto line = [&](vec2 a, vec2 b, float width) {
            if (living) {
                const int parts = std::max(1, static_cast<int>(std::hypot(b.x - a.x, b.y - a.y) / (5 * u)));
                const auto point = [&](int i) {
                    const float t = static_cast<float>(i) / static_cast<float>(parts);
                    return vec2{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
                };
                for (int i = 0; i < parts; ++i) {  // short, so that its thickness changes softly
                    const vec2 from = point(i), to = point(i + 1);
                    stroke(from, to, width * (1.15f + 0.5f * std::sin((from.x + to.x) * 0.016f / u + (from.y + to.y) * 0.021f / u)));
                }
            } else if (silk) {
                for (const float side : {-1.0f, 0.1f, 1.0f}) {
                    const vec2 off{side * 3.2f * u, side * -2.4f * u};
                    stroke({a.x + off.x, a.y + off.y}, {b.x + off.x * 0.4f, b.y + off.y * 0.4f}, width * 0.42f);
                }
            } else {
                stroke(a, b, width);
            }
        };
        const int pieces = living ? 9 : 1;
        for (int s = 0; s < SPOKES; ++s) {
            const auto reach = [&](int k) { return REACH[s] * static_cast<float>(k) / static_cast<float>(pieces); };
            for (int i = 0; i < pieces; ++i) {
                line(at(static_cast<float>(s), reach(i)), at(static_cast<float>(s), reach(i + 1)), thickness * 1.25f);
            }
            if (living && s > 0 && s + 1 < SPOKES) {
                const vec2 root = at(static_cast<float>(s), 0.45f + 0.11f * static_cast<float>(s % 4));
                const float hang = (34 + 17 * static_cast<float>(s * 5 % 3)) * u;
                stroke(root, {root.x, root.y + hang}, thickness * 0.6f);
                c.disc({root.x - move, root.y + hang - move}, thickness * 0.85f, color);
            }
        }
        for (int s = 0; s + 1 < SPOKES; ++s) {
            for (const float ring : RINGS) {
                vec2 before = at(static_cast<float>(s), ring * REACH[s]);
                for (int i = 1; i <= STEPS; ++i) {
                    const float t = static_cast<float>(i) / STEPS;
                    const float reach = ring * (REACH[s] + (REACH[s + 1] - REACH[s]) * t) * (1 - 0.56f * t * (1 - t));  // hangs towards the corner
                    const vec2 next = at(static_cast<float>(s) + t, reach);
                    line(before, next, thickness);
                    before = next;
                }
            }
        }
    };
    draw(dark ? 10 * u : 12 * u, 0, dark ? sample.light : ui::INK);
    draw(5.5f * u, 0, sample.body);
    if (!dark) {
        draw(2.2f * u, 1.1f * u, sample.light);
    }
}

// Signs at the right edge: colour of the webs, whether the mask is on, and the extra arms if there are any. They can be clicked.
void draw_signs(ui::canvas &c, const suit_t *suit, float panel)
{
    if (g.tab != suits::SPIDER || g.shooters) {
        return;
    }
    const float u = c.u;
    const float right = c.width - ui::standard_margin(c.width, c.height);
    const float room = right - panel - 60 * u;
    float y = 34 * u;
    const auto sign = [&](const std::string &text, uint32_t color, uint32_t text_color, int id, uint32_t dot, uint32_t rim) {
        const float left = dot != 0 ? 58 * u : 28 * u;
        const float size = text_fit(c, text.c_str(), 30 * u, room - left - 26 * u);
        const float w = c.text_width(ui::FONT_TEXT, text.c_str(), size) + left + 26 * u;
        c.panel(right - w, y, w, 46 * u, ui::TILT, color);
        if (dot != 0) {
            c.disc({right - w + 34 * u, y + 23 * u}, 14 * u, rim);
            c.disc({right - w + 34 * u, y + 23 * u}, 11 * u, dot);
        }
        c.text(ui::FONT_TEXT, text.c_str(), right - w + left, y + 34 * u, size, text_color);
        add_area(c, right - w, y, w, 46 * u, id);
        y += 62 * u;
    };
    const auto *shown = hidden(suit) ? nullptr : suit;
    if (has_webs()) {
        const auto sample = web_style::sample(shown);
        sign(webs_text(shown), ui::NIGHT, ui::PAPER, WEB_SIGN, sample.body, ui::PAPER);
        sign(shape_text(shown), ui::NIGHT, ui::PAPER, SHAPE_SIGN, 0, 0);
    }
    if (hidden(suit)) {
        return;
    }
    if (!can_unmask()) {
        sign(NO_MASK.get(), ui::NIGHT_LIGHT, ui::MUTED, MASK_SIGN, 0, 0);
    } else if (suits::is_unmasked(g.tab, suit)) {
        sign(tr<"WITHOUT MASK", "SANS MASQUE", "OHNE MASKE", "SIN MÁSCARA", "SENZA MASCHERA">(), ui::RED_DARK, ui::PAPER, MASK_SIGN, 0, 0);
    } else {
        sign(tr<"WITH MASK", "AVEC MASQUE", "MIT MASKE", "CON MÁSCARA", "CON MASCHERA">(), ui::NIGHT, ui::PAPER, MASK_SIGN, 0, 0);
    }
    if (can_disarm()) {
        const bool off = suits::is_armless(g.tab, suit);
        sign(off ? tr<"ARMS OFF", "SANS BRAS", "ARME AB", "SIN BRAZOS", "SENZA BRACCIA">() : tr<"ARMS ON", "AVEC BRAS", "ARME AN", "CON BRAZOS", "CON BRACCIA">(),
             off ? ui::RED_DARK : ui::NIGHT, ui::PAPER, ARMS_SIGN, 0, 0);
    }
}

// What the chosen costume needs besides tokens, over the lower part of the figure
void draw_needs(ui::canvas &c, const suit_t &suit, float middle, float room)
{
    const auto list = rewards::needs(suit);
    if (list.empty() || suits::is_unlocked(suit)) {
        return;
    }
    const float u = c.u;
    const float row = 46 * u;
    const float w = std::min(760 * u, room);
    const float h = 74 * u + row * static_cast<float>(list.size());
    const float x = middle - w * 0.5f;
    const float y = c.height - 130 * u - h;
    c.panel(x, y, w, h, 0, ui::with_alpha(ui::NIGHT, 0.95f));
    c.keyline(x, y, w, h, 0);
    c.text(ui::FONT_TEXT, tr<"TO EARN IT", "POUR LE MÉRITER", "DAS MUSST DU SCHAFFEN", "PARA GANARLO", "PER OTTENERLO">(), x + 26 * u, y + 46 * u, 36 * u, ui::YELLOW);
    if (suit.price > 0) {
        draw_price(c, suit.price, x + w - 26 * u, y + 46 * u, 36 * u, suits::tokens() >= suit.price ? ui::YELLOW : ui::MUTED);
    }
    for (size_t i = 0; i < list.size(); ++i) {
        const auto &need = list[i];
        const float line = y + 66 * u + row * static_cast<float>(i);
        const auto count = std::to_string(need.now) + " / " + std::to_string(need.goal);
        const uint32_t color = need.done() ? ui::CYAN : ui::PAPER;
        const float number = c.text_width(ui::FONT_TEXT, count.c_str(), 28 * u);
        c.text(ui::FONT_TEXT, need.text.c_str(), x + 26 * u, line + 24 * u, text_fit(c, need.text.c_str(), 28 * u, w - number - 80 * u), color);
        c.text(ui::FONT_TEXT, count.c_str(), x + w - 26 * u, line + 24 * u, 28 * u, color, 1);
        c.box(x + 26 * u, line + 31 * u, w - 52 * u, 5 * u, 0, ui::NIGHT_LIGHT);
        c.box(x + 26 * u, line + 31 * u, (w - 52 * u) * static_cast<float>(need.now) / static_cast<float>(std::max(need.goal, 1)), 5 * u, 0, need.done() ? ui::CYAN : ui::RED);
    }
}

void draw_page(ui::canvas &c)
{
    const float u = c.u;
    const float margin = ui::standard_margin(c.width, c.height);
    const float panel = list_width(c.width, c.height);
    g_areas.clear();
    c.box(0, 0, c.width, c.height, 0, BACKDROP);
    c.dots(0, c.height * 0.45f, c.width, c.height * 0.55f, 0, BACKDROP, 0xFF7C74AE, 22 * u, false);
    c.box(-c.height * ui::TILT_LONG, 0, panel + c.height * ui::TILT_LONG, c.height, ui::TILT_LONG, ui::with_alpha(ui::NIGHT, 0.94f));
    c.box(panel, 0, 10 * u, c.height, ui::TILT_LONG, ui::RED);
    const float left = margin;
    const float right = panel - c.height * ui::TILT_LONG - 14 * u;
    const float width = right - left;

    c.title(tr<"COSTUMES", "COSTUMES", "KOSTÜME", "TRAJES", "COSTUMI">(), left, 104 * u, 84 * u, 5 * u);
    draw_price(c, suits::tokens(), right, 96 * u, 60 * u, ui::YELLOW);
    c.text(ui::FONT_NARROW, tr<"TOKENS", "JETONS", "MARKEN", "FICHAS", "GETTONI">(), right, 124 * u, 24 * u, ui::MUTED, 1);

    // Tabs
    float x = left;
    int tabs = 0;
    for (int f = 0; f < suits::FIGURE_COUNT; ++f) {
        tabs += has_suits(static_cast<figure_t>(f)) || f == suits::playing();
    }
    tabs += webshooters::is_on();
    const float tab_width = std::min((width - 20 * u * static_cast<float>(tabs - 1)) / static_cast<float>(std::max(tabs, 1)), 300 * u);
    for (int f = 0; f < suits::FIGURE_COUNT; ++f) {
        if (!has_suits(static_cast<figure_t>(f)) && f != suits::playing()) {
            continue;
        }
        const bool active = f == g.tab && !g.shooters;
        c.panel(x, 146 * u, tab_width, 54 * u, ui::TILT, active ? ui::RED : ui::NIGHT_LIGHT, false);
        c.symbol(SYMBOLS[f], {x + 38 * u, 173 * u}, 18 * u, active ? ui::PAPER : ui::MUTED);
        c.text(ui::FONT_TEXT, NAMES[f], x + 66 * u, 185 * u, text_fit(c, NAMES[f], 32 * u, tab_width - 92 * u), active ? ui::PAPER : ui::MUTED);
        add_area(c, x, 146 * u, tab_width, 54 * u, TAB + f);
        x += tab_width + 20 * u;
    }
    if (webshooters::is_on()) {
        const char *text = tr<"WEB SHOOTERS", "LANCE-TOILES", "NETZSCHIESSER", "LANZATELARAÑAS", "LANCIARAGNATELE">();
        c.panel(x, 146 * u, tab_width, 54 * u, ui::TILT, g.shooters ? ui::RED : ui::NIGHT_LIGHT, false);
        c.symbol(ui::SYM_WEB, {x + 38 * u, 173 * u}, 18 * u, g.shooters ? ui::PAPER : ui::MUTED);
        c.text(ui::FONT_TEXT, text, x + 66 * u, 185 * u, text_fit(c, text, 32 * u, tab_width - 92 * u), g.shooters ? ui::PAPER : ui::MUTED);
        add_area(c, x, 146 * u, tab_width, 54 * u, TAB + SHOOTER_TAB);
    }

    // Cards
    const float top = 226 * u;
    const float gap = 16 * u;
    const float strip = 36 * u;
    const float bottom = c.height - 208 * u;
    // At least three rows, unless the cards would get smaller than the names need
    const float third = (bottom - top - 2 * gap) / 3 - strip;
    const float size = std::min({(width - gap * (COLUMNS - 1)) / COLUMNS, 206 * u, std::max(third, 150 * u)});
    const float column = size + std::min((width - size * COLUMNS) / (COLUMNS - 1), 44 * u);
    const float row_height = size + strip + gap;
    const int rows = std::max(static_cast<int>((bottom - top + gap) / row_height + 0.01f), 1);
    const int all_rows = (card_count() + COLUMNS - 1) / COLUMNS;
    const int row = g.selected / COLUMNS;
    g.first_row = std::clamp(g.first_row, std::max(row - rows + 1, 0), row);
    for (const bool front : {false, true}) {  // the selected card lies above its neighbours
        for (int i = g.first_row * COLUMNS; i < std::min((g.first_row + rows) * COLUMNS, card_count()); ++i) {
            if ((i == g.selected) == front) {
                draw_card(c, i, left + static_cast<float>(i % COLUMNS) * column,
                          top + static_cast<float>(i / COLUMNS - g.first_row) * row_height, size, strip);
            }
        }
    }
    if (g.first_row > 0) {
        c.symbol(ui::SYM_TRIANGLE, {left + width * 0.5f, top - 14 * u}, 10 * u, ui::YELLOW);
    }
    if (g.first_row + rows < all_rows) {
        c.symbol(ui::SYM_TRIANGLE, {left + width * 0.5f, top + static_cast<float>(rows) * row_height - gap + 13 * u}, 9 * u, ui::YELLOW, PI);
    }

    // About the selected one
    const auto *suit = chosen();
    const float line = c.height - 146 * u;
    const auto *model = chosen_model();
    const auto name = upper(g.shooters ? shooter_name(model) : name_of(suit));
    c.text(ui::FONT_TEXT, name.c_str(), left, line, text_fit(c, name.c_str(), 46 * u, width * 0.62f), ui::PAPER);
    const char *origin = g.shooters ? model != nullptr ? model->origin.c_str() : tr<"Only the costume", "Le costume seul", "Nur das Kostüm", "Solo el traje", "Solo il costume">()
                         : suits::is_spider_symbol(suit) && hidden(suit) ? tr<"Free after the story", "Libre après l'histoire", "Frei nach der Story", "Libre tras la historia", "Libero dopo la storia">()
                         : hidden(suit) ? tr<"A secret until you have earned it", "Secret tant que tu ne l'as pas mérité", "Geheim, bis du es verdient hast", "Un secreto hasta que lo ganes", "Segreto finché non lo ottieni">()
                         : suit != nullptr ? suit->origin.c_str() : tr<"The suit of this game", "Le costume du jeu", "Der Anzug des Spiels", "El traje del juego", "Il costume del gioco">();
    c.text(ui::FONT_TEXT, origin, left, line + 40 * u, text_fit(c, origin, 28 * u, width * 0.62f), ui::MUTED);
    const bool open = g.shooters ? model == nullptr || webshooters::is_unlocked(*model) : suit == nullptr || suits::is_unlocked(*suit);
    const bool worn = g.shooters ? webshooters::equipped() == model : suits::equipped(g.tab) == suit;
    const char *action = worn ? tr<"EQUIPPED", "PORTÉ", "ANGELEGT", "EQUIPADO", "INDOSSATO">()
                         : open ? tr<"EQUIP", "PORTER", "ANLEGEN", "EQUIPAR", "INDOSSA">()
                         : !g.shooters && !rewards::feats_done(*suit) ? tr<"LOCKED", "VERROUILLÉ", "GESPERRT", "BLOQUEADO", "BLOCCATO">()
                                : tr<"UNLOCK", "DÉBLOQUER", "FREISCHALTEN", "DESBLOQUEAR", "SBLOCCA">();
    const float bw = width * 0.34f;
    c.panel(right - bw, line - 38 * u, bw, 64 * u, ui::TILT, worn ? ui::NIGHT_LIGHT : ui::RED, false);
    c.text(ui::FONT_TEXT, action, right - bw * 0.5f, line + 8 * u, text_fit(c, action, 36 * u, bw - 60 * u), worn ? ui::CYAN : ui::PAPER, 0.5f);
    if (!worn) {
        add_area(c, right - bw, line - 38 * u, bw, 64 * u, g.selected);
    }

    const bool pad = uses_pad();
    const char *hint = pad ? tr<"Cross / A: OK     Circle / B: back     L1 / R1: figure", "Croix / A : OK     Rond / B : retour     L1 / R1 : perso", "Kreuz / A: OK     Kreis / B: zurück     L1 / R1: Figur", "Equis / A: OK     Círculo / B: atrás     L1 / R1: figura", "Croce / A: OK     Cerchio / B: indietro     L1 / R1: figura">()
                           : tr<"Enter: OK     Esc: back     Q / E: figure", "Entrée : OK     Échap : retour     Q / E : perso", "Eingabe: OK     Esc: zurück     Q / E: Figur", "Intro: OK     Esc: atrás     Q / E: figura", "Invio: OK     Esc: indietro     Q / E: figura">();
    std::string hints = hint;
    if (can_unmask()) {
        const bool bare = suits::is_unmasked(g.tab, suit);
        hints += pad ? "     " + std::string{tr<"Square / X: ", "Carré / X : ", "Quadrat / X: ", "Cuadrado / X: ", "Quadrato / X: ">()} : std::string{"     M: "};
        hints += bare ? tr<"mask on", "avec masque", "Maske auf", "con máscara", "con maschera">() : tr<"mask off", "sans masque", "Maske ab", "sin máscara", "senza maschera">();
    }
    if (can_disarm()) {
        hints += pad ? "     R2 / RT: " : "     B: ";
        hints += suits::is_armless(g.tab, suit) ? tr<"arms on", "avec bras", "Arme an", "con brazos", "con braccia">() : tr<"arms off", "sans bras", "Arme ab", "sin brazos", "senza braccia">();
    }
    if (has_webs()) {
        hints += pad ? tr<"     Triangle / Y: webs     L2 / LT: shape", "     Triangle / Y : toile     L2 / LT : forme", "     Dreieck / Y: Netze     L2 / LT: Form", "     Triángulo / Y: telaraña     L2 / LT: forma", "     Triangolo / Y: ragnatela     L2 / LT: forma">()
                     : tr<"     N: webs     V: shape", "     N : toile     V : forme", "     N: Netze     V: Form", "     N: telaraña     V: forma", "     N: ragnatela     V: forma">();
    }
    rich_text::draw_hint(c, hints, left, c.height - 44 * u, 28 * u, width, ui::MUTED);

    // Right half: the figure
    if (has_webs()) {
        draw_web(c, hidden(suit) ? nullptr : suit, panel);
    }
    if (g.shooters) {
        draw_arms(c, panel);
    } else {
        draw_figure(c, suit, panel);
    }
    draw_signs(c, suit, panel);
    const float middle = (panel + c.width) * 0.5f;
    if (suit != nullptr && !g.shooters) {
        draw_needs(c, *suit, middle, c.width - panel - 60 * u);
    }
    const char *remark = nullptr;
    if (g.tab != suits::playing()) {
        remark = tr<"Seen as soon as you play this figure", "Visible dès que tu joues ce personnage", "Zu sehen, sobald du diese Figur spielst", "Se verá cuando juegues con esta figura", "Visibile quando giochi con questa figura">();
    } else if (!g.shooters && !suits::is_visible() && suits::equipped(g.tab) == nullptr) {
        remark = tr<"This costume of the game keeps its look", "Ce costume du jeu garde son apparence", "Dieses Kostüm des Spiels behält sein Aussehen", "Este traje del juego conserva su aspecto", "Questo costume del gioco mantiene il suo aspetto">();
    }
    if (remark != nullptr) {
        const float w = std::min(c.text_width(ui::FONT_TEXT, remark, 28 * u) + 60 * u, c.width - panel - 60 * u);
        c.panel(middle - w * 0.5f, c.height - 110 * u, w, 50 * u, 0, ui::NIGHT);
        c.text(ui::FONT_TEXT, remark, middle, c.height - 76 * u, text_fit(c, remark, 28 * u, w - 30 * u), ui::PAPER, 0.5f);
    }
    if (g.note_time > 0) {
        c.alpha = std::min(g.note_time * 3, 1.0f);
        const float w = c.text_width(ui::FONT_TEXT, g.note.c_str(), 40 * u) + 90 * u;
        c.panel(middle - w * 0.5f, 180 * u, w, 70 * u, ui::TILT, ui::RED_DARK);
        c.text(ui::FONT_TEXT, g.note.c_str(), middle, 229 * u, 40 * u, ui::PAPER, 0.5f);
        c.alpha = 1;
    }
    if (g.bought > 0) {
        c.box(0, 0, c.width, c.height, 0, ui::with_alpha(0xFFFFFFFF, g.bought * g.bought * 0.6f));
    }
    if (g.asks) {
        draw_question(c);
    }
    if (g_pointer.idle < 4) {
        c.symbol(ui::SYM_POINTER, {g_pointer.x * c.width, g_pointer.y * c.height}, 16 * u, ui::YELLOW, -0.6f);
    }
}

// ---------------------------------------------------------------------------------------------
// Notice about earned tokens

struct {
    int amount = 0;
    bool first = false;
    std::string title;  // a message instead of tokens
    std::string text;
    float left = 0;  // seconds
    float age = 0;
} g_notice;

void advance_notice(float dt)
{
    if (var<bool>(0x0095C879) || !in_normal_play()) {
        return;  // waits until the HUD is there
    }
    g_notice.age += dt;
    g_notice.left -= dt;
    if (g_notice.left > 0) {
        return;
    }
    if (suits::take_reward(g_notice.amount, g_notice.first)) {
        g_notice.title.clear();
        g_notice.left = g_notice.first ? 6.0f : 3.2f;
        g_notice.age = 0;
    } else if (suits::take_message(g_notice.title, g_notice.text)) {
        g_notice.left = 5;
        g_notice.age = 0;
    }
}

bool notice_is_shown()
{
    return g.now == phase::off && g_notice.left > 0 && !var<bool>(0x0095C879) && in_normal_play();
}

// At the right edge, away from the notices of the crimes in the middle
void draw_notice(ui::canvas &c)
{
    const float u = c.u;
    char title[64];
    std::snprintf(title, sizeof(title), "+%d %s", g_notice.amount, g_notice.amount == 1 ? tr<"TOKEN", "JETON", "MARKE", "FICHA", "GETTONE">() : tr<"TOKENS", "JETONS", "MARKEN", "FICHAS", "GETTONI">());
    char text[96];
    if (!g_notice.title.empty()) {
        std::snprintf(title, sizeof(title), "%s", g_notice.title.c_str());
        std::snprintf(text, sizeof(text), "%s", g_notice.text.c_str());
    } else if (g_notice.first) {
        std::snprintf(text, sizeof(text), "%s", tr<"For your progress so far: pause menu, COSTUMES", "Pour ta progression : menu pause, COSTUMES", "Für deinen bisherigen Fortschritt: Pausenmenü, KOSTÜME", "Por tu progreso: menú de pausa, TRAJES", "Per i tuoi progressi: menu di pausa, COSTUMI">());
    } else {
        std::snprintf(text, sizeof(text), "%s %d", tr<"Costumes, balance:", "Costumes, solde :", "Kostüme, Guthaben:", "Trajes, saldo:", "Costumi, saldo:">(), suits::tokens());
    }
    const float in = std::clamp(g_notice.age * 5, 0.0f, 1.0f);
    const float w = std::max(c.text_width(ui::FONT_TEXT, title, 36 * u) + 50 * u, c.text_width(ui::FONT_TEXT, text, 22 * u)) + 60 * u;
    const float x = c.width - ui::standard_margin(c.width, c.height) - w + (1 - in) * (1 - in) * 90 * u;
    const float y = c.height * 0.36f;
    c.alpha = std::min(in, std::clamp(g_notice.left * 3, 0.0f, 1.0f));
    c.panel(x, y, w, 90 * u, ui::TILT, ui::with_alpha(ui::NIGHT, 0.85f));
    c.keyline(x, y, w, 90 * u, ui::TILT);
    c.symbol(ui::SYM_GEM, {x + 46 * u, y + 33 * u}, 14 * u);
    c.text(ui::FONT_TEXT, title, x + 72 * u, y + 46 * u, 36 * u, ui::PAPER);
    c.text(ui::FONT_TEXT, text, x + 28 * u, y + 76 * u, 22 * u, ui::YELLOW);
    c.alpha = 1;
}

uint32_t g_original_picture = 0x00781EA0;

// Called between BeginScene and EndScene, the picture is complete
void __cdecl finish_picture()
{
    ccall<void>(g_original_picture);
    auto *dev = ui::device();
    const bool notice = notice_is_shown();
    if ((g.now != phase::open && !notice) || dev == nullptr || !ui::ready(dev) || hero() == 0 || (!notice && g.list.empty())) {
        return;
    }
    IDirect3DSurface9 *back = nullptr;
    if (FAILED(IDirect3DDevice9_GetBackBuffer(dev, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) || back == nullptr) {
        return;
    }

    static ui::canvas canvas;
    canvas.begin();
    if (notice) {
        draw_notice(canvas);
    } else {
        draw_page(canvas);
    }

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

uint32_t g_select = 0;

void __fastcall select_unlockable(uint32_t page, uint32_t, int device)
{
    if (mem<int>(page + 0xF4) != COSTUMES) {
        tcall<void>(g_select, page, device);
    } else if (is_possible() && g.now == phase::off && g.model == change::none && ui::ready(ui::device())) {
        open_page();
    }
}

uint32_t call_target(uint32_t address)
{
    int32_t rel = 0;
    std::memcpy(&rel, reinterpret_cast<const void *>(address + 1), 4);
    return address + 5 + static_cast<uint32_t>(rel);
}

}  // namespace

// ---------------------------------------------------------------------------------------------

bool wardrobe_in_normal_play()
{
    return in_normal_play();
}

bool wardrobe_is_open()
{
    return g.now == phase::open;
}

void wardrobe_patch()
{
    using namespace modern_ini;
    if (suits::all().empty()) {
        return;
    }
    g_test_page = get_int(SECTION, "TestPage", 0) != 0;

    // Other modules may have redirected both calls already, they stay in the chain.
    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    constexpr uint8_t PICTURE[] = {0xA1, 0x94, 0x1F, 0x97, 0x00};
    if (!bytes_match(0x005D70B1, STEP, sizeof(STEP)) || mem<uint8_t>(0x0076E999) != 0xE8 || !bytes_match(0x0076E99E, PICTURE, sizeof(PICTURE))) {
        return;
    }
    g_original_step = call_target(0x005D70B8);
    g_original_picture = call_target(0x0076E999);
    ui::prepare();
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);
    g_installed = true;

    // List of the unlockables, "select". The page of the game stays unreachable.
    constexpr uint32_t SELECT_SLOT = 0x00894954;
    if (mem<uint32_t>(0x0062DC38 + COSTUMES * 4) == 0x0062DBDC) {
        g_select = mem<uint32_t>(SELECT_SLOT);
        set_vfunc(SELECT_SLOT, reinterpret_cast<uint32_t>(&select_unlockable));
    }
}
