// Settings pages, opened by "Options" in the main menu and in the pause menu instead of the dialog of the game.
//
// As with the costumes (wardrobe.cpp) the page covers the picture and the step of the game is left out while it is open.
// It only knows the table (settings_menu.h, settings_rows.cpp). The dialog of the game stays for the table of keys and as
// a fallback when the page cannot be drawn.

#include "settings_menu.h"

#include "cheats.h"
#include "rich_text.h"

#include "code_patch.h"
#include "controller.h"
#if __has_include("pad_bindings.h")
#include "pad_bindings.h"
#include "pad_names.h"
#define HAS_PAD_BINDINGS 1
#endif
#include "controller_ini.h"
#include "ini_store.h"
#include "ini_text.h"
#include "log.h"
#include "pad_menu.h"
#include "quality.h"
#include "render_choice.h"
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

using settings::kind;
using settings::row;

constexpr const char *SECTION = "Menu";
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

double now_seconds()
{
    static const double s_scale = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return 1.0 / static_cast<double>(f.QuadPart);
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) * s_scale;
}

// ---------------------------------------------------------------------------------------------
// Table

std::vector<const row *> g_rows;

struct added {
    const row *rows;
    size_t count;
};
std::vector<added> g_waiting;  // added before the pages are there
bool g_ready = false;

struct listener {
    const char *section;
    const char *key;
    void (*function)();
};
std::vector<listener> g_listeners;

// See behind() in settings_menu.h
void put_in(const added &a)
{
    const row *before = nullptr;
    for (size_t i = 0; i < a.count; ++i) {
        const auto *r = &a.rows[i];
        auto at = g_rows.end();
        if (r->behind != nullptr) {
            const bool first = *r->behind == '\0';
            at = std::find_if(g_rows.begin(), g_rows.end(), [&](const row *other) {
                return other->page == r->page && (first || std::strcmp(other->name.in_english(), r->behind) == 0);
            });
            at += !first && at != g_rows.end() ? 1 : 0;
        } else if (before != nullptr && before->page == r->page) {
            at = std::find(g_rows.begin(), g_rows.end(), before);
            at += at != g_rows.end() ? 1 : 0;
        }
        g_rows.insert(at, r);
        before = r;
    }
}

constexpr language::phrase PAGES[settings::PAGE_COUNT] = {
    words<"GAME", "JEU", "SPIEL", "JUEGO", "GIOCO">,
    words<"SCREEN", "ÉCRAN", "BILDSCHIRM", "PANTALLA", "SCHERMO">,
    words<"GRAPHICS", "GRAPHISMES", "GRAFIK", "GRÁFICOS", "GRAFICA">,
    words<"CAMERA", "CAMÉRA", "KAMERA", "CÁMARA", "TELECAMERA">,
    words<"CONTROLS", "COMMANDES", "STEUERUNG", "CONTROLES", "COMANDI">,
    words<"HUD", "ATH", "ANZEIGE", "INTERFAZ", "HUD">,
    words<"SOUND", "SON", "TON", "SONIDO", "AUDIO">,
    words<"CHEATS", "TRICHE", "CHEATS", "TRUCOS", "TRUCCHI">,
};

bool close_to(float a, float b, float step)
{
    return std::abs(a - b) < step * 0.02f + 0.00001f;
}

float to_number(const std::string &text)
{
    const float value = static_cast<float>(std::atof(text.c_str()));
    return std::isfinite(value) ? value : 0.0f;
}

// Same value, also when it is written in another way: 1 and 1.0
bool same_value(const row &r, const std::string &a, const std::string &b)
{
    if (ini_text::same(a, b)) {
        return true;
    }
    if (r.type == kind::toggle) {
        return (std::atoi(a.c_str()) != 0) == (std::atoi(b.c_str()) != 0);
    }
    const auto numeric = [](const std::string &t) { return !t.empty() && t.find_first_not_of("0123456789.-") == std::string::npos; };
    return (r.type == kind::number || r.type == kind::choice) && numeric(a) && numeric(b) && close_to(to_number(a), to_number(b), r.step);
}

std::string standard_of(const row &r)
{
    if (std::string preset; r.get == nullptr && quality::standard(r.section, r.key, preset)) {
        return preset;
    }
    return r.standard_now != nullptr ? r.standard_now() : r.standard;
}

std::string format_number(const row &r, float value)
{
    int decimals = 0;
    for (float s = r.step; decimals < 3 && std::abs(s - std::round(s)) > 0.001f; s *= 10) {
        ++decimals;
    }
    char text[32];
    std::snprintf(text, sizeof(text), "%.*f", decimals, static_cast<double>(value));
    return std::strcmp(text, "-0") == 0 ? "0" : text;
}

const settings::option *option_of(const row &r, const std::string &value)
{
    for (size_t i = 0; i < r.option_count; ++i) {
        if (same_value(r, r.options[i].value, value)) {
            return &r.options[i];
        }
    }
    return nullptr;
}

std::vector<settings::item> items_of(const row &r)
{
    if (r.list != nullptr) {
        return r.list();
    }
    std::vector<settings::item> result;
    for (size_t i = 0; i < r.option_count; ++i) {
        const auto *name = r.options[i].name.get();
        result.push_back({r.options[i].value, name != nullptr ? name : r.options[i].value});
    }
    return result;
}

struct button_name {
    const char *id;
    const char *xbox;
    language::phrase name;
};

constexpr button_name BUTTON_NAMES[] = {
    {"cross", "A", words<"Cross", "Croix", "Kreuz", "Equis", "Croce">},
    {"circle", "B", words<"Circle", "Rond", "Kreis", "Círculo", "Cerchio">},
    {"square", "X", words<"Square", "Carré", "Quadrat", "Cuadrado", "Quadrato">},
    {"triangle", "Y", words<"Triangle", "Triangle", "Dreieck", "Triángulo", "Triangolo">},
    {"l1", "LB", same_words<"L1">},
    {"r1", "RB", same_words<"R1">},
    {"l2", "LT", same_words<"L2">},
    {"r2", "RT", same_words<"R2">},
    {"l3", "LS", same_words<"L3">},
    {"r3", "RS", same_words<"R3">},
    {"options", "Menu", same_words<"Options">},
    {"touchpad", nullptr, words<"Touchpad", "Pavé tactile", "Touchpad", "Panel táctil", "Touchpad">},
    {"create", "View", words<"Create / Share", "Create / Share", "Create / Share", "Create / Share", "Create / Share">},
    {"dpad_up", nullptr, words<"D-pad up", "Croix haut", "Steuerkreuz oben", "Cruceta arriba", "D-pad su">},
    {"dpad_down", nullptr, words<"D-pad down", "Croix bas", "Steuerkreuz unten", "Cruceta abajo", "D-pad giù">},
    {"dpad_left", nullptr, words<"D-pad left", "Croix gauche", "Steuerkreuz links", "Cruceta izquierda", "D-pad sinistra">},
    {"dpad_right", nullptr, words<"D-pad right", "Croix droite", "Steuerkreuz rechts", "Cruceta derecha", "D-pad destra">},
};

const char *off_text()
{
    return tr<"Off", "Non", "Aus", "No", "No">();
}

const char *none_text()
{
    return tr<"none", "aucune", "keine", "ninguno", "nessuno">();
}

// "cross, l1" -> names for the pad that is used
std::string button_text(const std::string &value)
{
    gamepad_usage usage{};
    const bool xbox = gamepad_last_used(usage) && !usage.sony;
    std::string result;
    std::string part;
    for (const char c : value + ",") {
        if (c != ',') {
            if (c != ' ' && c != '\t') {
                part += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            continue;
        }
        if (!part.empty() && part != "none") {
            const char *name = part.c_str();
            for (const auto &b : BUTTON_NAMES) {
                if (part == b.id) {
                    name = xbox && b.xbox != nullptr ? b.xbox : b.name.get();
                }
            }
#ifdef HAS_PAD_BINDINGS
            if (usage.nintendo) {
                name = pad_button_name(part.c_str(), pad_style::nintendo);
            }
#endif
            result += (result.empty() ? "" : ", ") + std::string{name};
        }
        part.clear();
    }
    return result.empty() ? none_text() : result;
}

std::string value_text(const row &r, const std::string &value)
{
    switch (r.type) {
    case kind::toggle: return std::atoi(value.c_str()) != 0 ? tr<"On", "Oui", "An", "Sí", "Sì">() : off_text();
    case kind::choice:
        for (const auto &entry : items_of(r)) {
            if (same_value(r, entry.value, value)) {
                return entry.name;
            }
        }
        return value.empty() ? none_text() : value;
    case kind::number:
        if (const auto *special = option_of(r, value); special != nullptr && special->name.get() != nullptr) {
            return special->name.get();
        }
        return format_number(r, to_number(value)) + r.unit;
    case kind::button: return button_text(value);
    case kind::key: return value.empty() || option_of(r, value) != nullptr ? none_text() : value;
    default: return {};
    }
}

// The next value in a direction, the same one at the end
std::string step_value(const row &r, const std::string &value, int direction)
{
    if (r.type == kind::toggle) {
        return std::atoi(value.c_str()) != 0 ? "0" : "1";
    }
    if (r.type == kind::choice) {
        const auto items = items_of(r);
        const int count = static_cast<int>(items.size());
        for (int i = 0; i < count; ++i) {
            if (same_value(r, items[static_cast<size_t>(i)].value, value)) {
                return items[static_cast<size_t>((i + direction + count) % count)].value;
            }
        }
        return count > 0 ? items.front().value : value;
    }
    if (r.type == kind::number) {
        const float number = to_number(value);
        // Special values beside the range are stops of their own: 0 = unlimited below 30
        float below = r.low;
        float above = r.high;
        for (size_t i = 0; i < r.option_count; ++i) {
            below = std::min(below, to_number(r.options[i].value));
            above = std::max(above, to_number(r.options[i].value));
        }
        if (direction > 0) {
            if (number < r.low - 0.0001f) {
                return format_number(r, r.low);
            }
            const float next = r.low + (std::floor((number - r.low) / r.step + 0.02f) + 1) * r.step;
            return format_number(r, next > r.high + r.step * 0.01f ? above : next);
        }
        if (number > r.high + 0.0001f) {
            return format_number(r, r.high);
        }
        const float next = r.low + (std::ceil((number - r.low) / r.step - 0.02f) - 1) * r.step;
        return format_number(r, next < r.low - r.step * 0.01f ? below : next);
    }
    return value;
}

// What was set when the game was started, to know what is waiting for a restart
struct start_value {
    const row *of;
    std::string value;
};
std::vector<start_value> g_start;

bool waits_for_restart(const row &r)
{
    if (r.waits != nullptr) {
        return r.waits();
    }
    if (r.when != settings::RESTART) {
        return false;
    }
    for (const auto &s : g_start) {
        if (s.of == &r) {
            return !same_value(r, s.value, settings::value_of(r));
        }
    }
    return false;
}

// ---------------------------------------------------------------------------------------------
// Input

enum key_id { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_OK, KEY_BACK, KEY_CLICK, KEY_TAB_LEFT, KEY_TAB_RIGHT, KEY_RESET, KEY_COUNT };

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

bool in_front()
{
    const auto window = var<HWND>(0x00971F98);
    return window != nullptr && GetForegroundWindow() == window;
}

bool key_down(int code)
{
    return in_front() && (GetAsyncKeyState(code) & 0x8000) != 0;
}

input_t read_input(float dt)
{
    input_t in;
    const auto pad = [](const char *name) { return gamepad_button_down(name); };
    in.down[KEY_UP] = key_down(VK_UP) || key_down('W') || pad_menu_down(menu_direction::up);
    in.down[KEY_DOWN] = key_down(VK_DOWN) || key_down('S') || pad_menu_down(menu_direction::down);
    in.down[KEY_LEFT] = key_down(VK_LEFT) || key_down('A') || pad_menu_down(menu_direction::left);
    in.down[KEY_RIGHT] = key_down(VK_RIGHT) || key_down('D') || pad_menu_down(menu_direction::right);
    in.down[KEY_OK] = key_down(VK_RETURN) || key_down(VK_SPACE) || pad("cross");
    in.down[KEY_BACK] = key_down(VK_ESCAPE) || pad(gamepad_circle_is_back() ? "circle" : "triangle");
    in.down[KEY_CLICK] = key_down(VK_LBUTTON);
    in.down[KEY_TAB_LEFT] = key_down('Q') || key_down(VK_PRIOR) || pad("l1");
    in.down[KEY_TAB_RIGHT] = key_down('E') || key_down(VK_NEXT) || pad("r1");
    in.down[KEY_RESET] = key_down(VK_DELETE) || key_down('R') || pad("square");

    int held = -1;
    for (int i = KEY_UP; i <= KEY_RIGHT; ++i) {
        held = in.down[i] && held < 0 ? i : held;
    }
    g_let_go = g_let_go && held >= 0;
    held = g_let_go ? -1 : held;
    const bool step = g_repeat.step(held, now_seconds());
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

struct page_t {
    phase now = phase::off;
    bool in_dialog = false;  // the dialog of the game runs inside
    float waiting = 0;
    float time = 0;
    int page = 0;
    int selected[settings::PAGE_COUNT]{};
    int first = 0;
    std::vector<const row *> list;  // nullptr at the end = restore the page
    bool asks = false;
    bool yes = false;
    const row *dragged = nullptr;
    float changed = 0;  // seconds until the file is written, 0 = nothing to do

    // Waiting for a button or key
    const row *asked = nullptr;
    bool released = false;
    double until = 0;

    std::string note;
    float note_time = 0;
};
page_t g;

struct {
    bool on = false;
    double next = 0;
    int page = 0;
    bool keys = false;
} g_test;

bool g_installed = false;

enum { ROW = 0, LESS = 1000, MORE = 2000, BAR = 3000, TAB = 4000, ANSWER = 5000, KINDS = 1000 };  // numbers of the places

struct area_t {
    float x0, y0, x1, y1;
    int id;
};
std::vector<area_t> g_areas;

void note(const char *text)
{
    g.note = text;
    g.note_time = 3;
}

bool can_be_chosen(int index)
{
    return index >= 0 && index < static_cast<int>(g.list.size()) &&
           (g.list[static_cast<size_t>(index)] == nullptr || g.list[static_cast<size_t>(index)]->type != kind::heading);
}

void fill_list()
{
    g.list.clear();
    bool values = false;
    for (const auto *r : g_rows) {
        if (r->page == g.page && (r->visible == nullptr || r->visible())) {
            g.list.push_back(r);
            values = values || (r->type != kind::heading && r->type != kind::action);
        }
    }
    if (values) {
        g.list.push_back(nullptr);
    }
    auto &selected = g.selected[g.page];
    selected = std::clamp(selected, 0, std::max(static_cast<int>(g.list.size()) - 1, 0));
    while (selected < static_cast<int>(g.list.size()) && !can_be_chosen(selected)) {
        ++selected;
    }
}

const row *chosen()
{
    const auto index = static_cast<size_t>(g.selected[g.page]);
    return index < g.list.size() ? g.list[index] : nullptr;
}

bool has_rows(int page)
{
    return std::any_of(g_rows.begin(), g_rows.end(), [page](const row *r) { return r->page == page && (r->visible == nullptr || r->visible()); });
}

// The next page in this direction that is not empty
void show_page(int page, int direction = 1)
{
    for (int i = 0; i < settings::PAGE_COUNT; ++i) {
        g.page = (page + direction * i + 2 * settings::PAGE_COUNT) % settings::PAGE_COUNT;
        if (has_rows(g.page)) {
            break;
        }
    }
    g.first = 0;
    g.dragged = nullptr;
    fill_list();
}

void forget_keys()
{
    std::fill(std::begin(g_down), std::end(g_down), true);
    g_let_go = true;
}

void open_page()
{
    if (g_start.empty()) {
        for (const auto *r : g_rows) {
            if (r->when == settings::RESTART && r->type != kind::heading && r->type != kind::action) {
                g_start.push_back({r, settings::value_of(*r)});
            }
        }
    }
    g.time = 0;
    g.asks = false;
    g.asked = nullptr;
    g.note_time = 0;
    show_page(g.page);
    forget_keys();
    g_areas.clear();
    ini_store::hold(true);
    render_choice::page_shown(true);
    g.now = phase::open;
}

void close_page()
{
    ini_store::hold(false);
    render_choice::page_shown(false);
    g.changed = 0;
    g.waiting = 1.5f;
    g.now = phase::letting_go;
}

void set_value(const row &r, const std::string &value)
{
    if (same_value(r, value, settings::value_of(r))) {
        return;
    }
    settings::change(r, value);
    g.changed = 0.6f;
    fill_list();
}

void swapped_with(const char *key)
{
    static std::string s_text;
    s_text = std::string{tr<"Swapped with:", "Échangé avec :", "Getauscht mit:", "Cambiado con:", "Scambiato con:">()} + " ";
    for (const auto *r : g_rows) {
        if (r->type == kind::button && ini_text::same(r->key, key)) {
            s_text += r->name.get();
        }
    }
    note(s_text.c_str());
}

// A button has one meaning: the row that had it before gets the old one of this row.
void bind_button(const row &r, const std::string &name)
{
#ifdef HAS_PAD_BINDINGS
    if (const int action = pad_bindings::find_action(r.key); action >= 0) {
        const auto source = pad_bindings::find_source(name);
        const auto taken = pad_bindings::conflicts(gamepad_table(), action, source);
        if (!gamepad_assign(action, 0, source, pad_bindings::on_conflict::swap)) {
            note(tr<"This button is needed for the pause menu", "Cette touche sert au menu pause", "Diese Taste wird für das Pausenmenü gebraucht", "Este botón hace falta para la pausa", "Questo tasto serve per la pausa">());
        } else if (!taken.empty()) {
            swapped_with(pad_bindings::action_key(taken.front()));
        }
        g.changed = 0.6f;
        fill_list();
        return;
    }
#endif
    const auto old = settings::value_of(r);
    if (ini_text::same(old, name)) {
        return;
    }
    for (const auto *other : g_rows) {
        if (other == &r || other->type != kind::button || !ini_text::same(other->section, r.section)) {
            continue;
        }
        const auto value = settings::value_of(*other);
        std::string part;
        bool has = false;
        for (const char c : value + ",") {
            if (c == ',') {
                has = has || ini_text::same(part, name);
                part.clear();
            } else if (c != ' ' && c != '\t') {
                part += c;
            }
        }
        if (has && (old.empty() || ini_text::same(old, "none")) && ini_text::same(other->key, "Pause")) {
            note(tr<"This button is needed for the pause menu", "Cette touche sert au menu pause", "Diese Taste wird für das Pausenmenü gebraucht", "Este botón hace falta para la pausa", "Questo tasto serve per la pausa">());
            return;
        }
        if (has) {
            settings::change(*other, old);
            swapped_with(other->key);
        }
    }
    set_value(r, name);
}

void restore(const row &r)
{
    if (r.type == kind::heading || r.type == kind::action) {
        return;
    }
    const auto standard = standard_of(r);
    if (r.type == kind::button && standard != "none" && standard.find(',') == std::string::npos) {
        bind_button(r, standard);
    } else {
        set_value(r, standard_of(r));
    }
}

void restore_page()
{
    const auto list = g.list;
    for (const auto *r : list) {
        // Buttons all at once, so that nothing is swapped
        if (r != nullptr && r->type != kind::heading && r->type != kind::action) {
            set_value(*r, standard_of(*r));
        }
    }
    note(tr<"Standard values restored", "Valeurs par défaut rétablies", "Standardwerte wiederhergestellt", "Valores predeterminados restaurados", "Valori predefiniti ripristinati">());
}

// Why the row is grey, nullptr = it can be changed
const char *blocked(const row &r)
{
    return r.blocked != nullptr ? r.blocked() : nullptr;
}

void use_row(const row *r, int direction)
{
    if (r == nullptr) {
        if (direction == 0) {
            g.asks = true;
            g.yes = false;
        }
        return;
    }
    if (const char *why = blocked(*r); why != nullptr) {
        note(why);
        return;
    }
    switch (r->type) {
    case kind::heading: return;
    case kind::action:
        if (direction == 0 && r->run != nullptr) {
            ini_store::flush();
            r->run();
            forget_keys();
            fill_list();
        }
        return;
    case kind::button:
    case kind::key:
        if (direction == 0) {
            g.asked = r;
            g.released = false;
            g.until = now_seconds() + 6;
        }
        return;
    case kind::number:
        if (direction == 0) {
            return;
        }
        [[fallthrough]];
    default: set_value(*r, step_value(*r, settings::value_of(*r), direction == 0 ? 1 : direction));
    }
}

int area_under_pointer(bool only_bars)
{
    if (g_pointer.idle > 4 && !only_bars) {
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
    if (can_be_chosen(index)) {
        g.selected[g.page] = index;
    }
}

void move(int direction)
{
    const int count = static_cast<int>(g.list.size());
    int next = g.selected[g.page];
    for (int i = 0; i < count; ++i) {
        next = (next + direction + count) % count;
        if (can_be_chosen(next)) {
            g.selected[g.page] = next;
            return;
        }
    }
}

// True while a button or key is asked for
bool ask_for_key()
{
    if (g.asked == nullptr) {
        return false;
    }
    const auto &r = *g.asked;
    const auto end = [] {
        g.asked = nullptr;
        forget_keys();
        return true;
    };
    if (key_down(VK_ESCAPE) || now_seconds() > g.until) {
        return end();
    }

    if (r.type == kind::button) {
        const char *pressed = nullptr;
        for (const auto &b : BUTTON_NAMES) {
            pressed = pressed == nullptr && gamepad_button_down(b.id) ? b.id : pressed;
        }
        if (pressed == nullptr) {
            g.released = g.released || !key_down(VK_RETURN);
        } else if (g.released) {
            bind_button(r, pressed);
            return end();
        }
        return true;
    }

    char name[8]{};
    for (int i = 1; i <= 12; ++i) {
        if (key_down(VK_F1 + i - 1)) {
            std::snprintf(name, sizeof(name), "F%d", i);
        }
    }
    for (char letter = 'A'; r.high > 0 && letter <= 'Z'; ++letter) {
        if (key_down(letter)) {
            name[0] = letter;
            name[1] = '\0';
        }
    }
    const bool none = key_down(VK_DELETE) || key_down(VK_BACK);
    if (name[0] == '\0' && !none) {
        g.released = true;
    } else if (g.released) {
        if (std::strcmp(name, "F8") == 0) {
            note(tr<"F8 changes the style already", "F8 change déjà le style", "F8 wechselt schon den Stil", "F8 ya cambia el estilo gráfico", "F8 cambia già lo stile grafico">());
        } else {
            set_value(r, none ? (r.option_count > 0 ? r.options[0].value : "") : name);
        }
        return end();
    }
    return true;
}

void drag(const row &r)
{
    for (const auto &a : g_areas) {
        if (a.id >= BAR && a.id < BAR + KINDS && static_cast<size_t>(a.id - BAR) < g.list.size() && g.list[static_cast<size_t>(a.id - BAR)] == &r) {
            const float part = std::clamp((g_pointer.x - a.x0) / std::max(a.x1 - a.x0, 0.001f), 0.0f, 1.0f);
            set_value(r, format_number(r, r.low + std::round(part * (r.high - r.low) / r.step) * r.step));
            return;
        }
    }
}

void advance(const input_t &in, float dt)
{
    g.note_time = std::max(g.note_time - dt, 0.0f);
    if (g.changed > 0) {
        g.changed -= dt;
        if (g.changed <= 0) {
            g.changed = 0;
            ini_store::flush();
        }
    }
    if (ask_for_key()) {
        return;
    }

    const int below = area_under_pointer(false);
    const bool moved = g_pointer.idle < 0.05f;
    if (g.asks) {
        if (moved && below >= ANSWER) {
            g.yes = below == ANSWER;
        }
        if (in.pressed[KEY_LEFT] || in.pressed[KEY_RIGHT] || in.pressed[KEY_UP] || in.pressed[KEY_DOWN]) {
            g.yes = !g.yes;
        }
        const bool answered = in.pressed[KEY_OK] || (in.pressed[KEY_CLICK] && below >= ANSWER);
        if (answered && g.yes) {
            restore_page();
        }
        g.asks = !answered && !in.pressed[KEY_BACK];
        return;
    }

    if (g.dragged != nullptr) {
        if (in.down[KEY_CLICK]) {
            drag(*g.dragged);
            return;
        }
        g.dragged = nullptr;
    }
    if (in.pressed[KEY_BACK]) {
        close_page();
        return;
    }
    if (in.pressed[KEY_TAB_LEFT] || in.pressed[KEY_TAB_RIGHT]) {
        const int direction = in.pressed[KEY_TAB_RIGHT] ? 1 : -1;
        show_page(g.page + direction, direction);
        return;
    }

    if (moved && below >= 0 && below < TAB) {
        choose(below % KINDS);
    }
    if (in.pressed[KEY_CLICK] && area_under_pointer(true) >= 0) {
        g_pointer.idle = 0;
        const int id = area_under_pointer(true);
        const int index = id % KINDS;
        if (id >= TAB) {
            show_page(index);
            return;
        }
        choose(index);
        if (!can_be_chosen(index)) {
            return;
        }
        const auto *r = g.list[static_cast<size_t>(index)];
        if (id >= BAR && r != nullptr && blocked(*r) == nullptr) {
            g.dragged = r;
            drag(*r);
        } else {
            use_row(r, id >= MORE ? 1 : id >= LESS ? -1 : 0);
        }
        return;
    }

    if (in.rows != 0) {
        move(in.rows);
    }
    if (in.pressed[KEY_UP]) {
        move(-1);
    } else if (in.pressed[KEY_DOWN]) {
        move(1);
    } else if (in.pressed[KEY_LEFT]) {
        use_row(chosen(), -1);
    } else if (in.pressed[KEY_RIGHT]) {
        use_row(chosen(), 1);
    } else if (in.pressed[KEY_OK]) {
        use_row(chosen(), 0);
    } else if (in.pressed[KEY_RESET] && chosen() != nullptr) {
        if (const char *why = blocked(*chosen()); why != nullptr) {
            note(why);
        } else {
            restore(*chosen());
        }
    }
}

// The main menu sends the picture inside the step that waits while the page is open. In the running game somebody else
// does (0x00510780). Without this the first picture of the page would stay on the screen. An empty one is enough, the page
// covers everything.
void send_picture_of_main_menu()
{
    const auto front_end = var<uint32_t>(0x00937B20);
    if (front_end == 0 || mem<int>(front_end + 0x30) == 10 || g.in_dialog) {
        return;
    }
    ccall<void>(0x0076E050);     // nglListInit
    ccall<void>(0x00769DB0, 7);  // nglSetClearFlags
    ccall<void>(0x0076EA10, 1);  // nglListSend
}

using step_t = void(__fastcall *)(uint32_t, uint32_t, float);
uint32_t g_original_step = 0x0055D780;

void __fastcall game_step(uint32_t self, uint32_t, float dt)
{
    cheats::step();
    const float passed = std::clamp(dt, 0.001f, 0.1f);
    g.time += passed;

    if (g_test.on && g.now == phase::off && g.time > 12 && ui::ready(ui::device())) {
        open_page();
        g.page = 0;
        show_page(0);
        g_test.next = now_seconds() + 3;
    }

    if (g.now == phase::off) {
        reinterpret_cast<step_t>(g_original_step)(self, 0, dt);
        return;
    }
    const auto in = read_input(passed);
    if (g.now == phase::open) {
        if (g_test.on && g_test.keys && now_seconds() > g_test.next) {
            g_test.on = false;
            settings_open_key_table();
        }
        if (g_test.on && now_seconds() > g_test.next) {
            g_test.next = now_seconds() + 3;
            show_page(g.page + 1);
            g_test.on = g.page != 0;  // back at the first one
        }
        advance(in, passed);
        if (g.now == phase::open) {
            send_picture_of_main_menu();
        }
    } else {
        // The menu below must not see the keys that closed the page.
        g.waiting -= passed;
        if (g.waiting <= 0 || !std::any_of(std::begin(in.down), std::end(in.down), [](bool b) { return b; })) {
            g.now = phase::off;
        }
    }
    ccall<void>(0x00551C20, dt);  // the sounds fade out and in
}

// ---------------------------------------------------------------------------------------------
// Picture

float text_fit(const ui::canvas &c, const char *text, float size, float room, ui::font font = ui::FONT_TEXT)
{
    const float width = c.text_width(font, text, size);
    return width > room ? size * room / width : size;
}

void add_area(const ui::canvas &c, float x, float y, float w, float h, int id)
{
    g_areas.push_back({x / c.width, y / c.height, (x + w) / c.width, (y + h) / c.height, id});
}

// Lines of at most this width. If there are too many, everything gets smaller.
void draw_paragraph(ui::canvas &c, const char *text, float x, float y, float width, float size, int lines, uint32_t color)
{
    std::vector<std::string> result;
    for (float s = size;; s *= 0.93f) {
        result.assign(1, {});
        std::string word;
        for (const char *p = text;; ++p) {
            if (*p != ' ' && *p != '\0') {
                word += *p;
                continue;
            }
            auto &line = result.back();
            const auto longer = line.empty() ? word : line + " " + word;
            if (line.empty() || c.text_width(ui::FONT_TEXT, longer.c_str(), s) <= width) {
                line = longer;
            } else {
                result.push_back(word);
            }
            word.clear();
            if (*p == '\0') {
                break;
            }
        }
        size = s;
        if (static_cast<int>(result.size()) <= lines || s < 12) {
            break;
        }
    }
    for (size_t i = 0; i < result.size(); ++i) {
        c.text(ui::FONT_TEXT, result[i].c_str(), x, y + static_cast<float>(i) * size * 1.22f, size, color);
    }
}

bool uses_pad()
{
    gamepad_usage usage{};
    float sticks[4]{};
    float l2 = 0;
    float r2 = 0;
    return gamepad_axes(sticks, l2, r2) && gamepad_last_used(usage) && usage.idle_seconds < 20 && g_pointer.idle > 1;
}

std::string upper(const char *text)
{
    std::string result{text};
    for (auto &letter : result) {
        const auto code = static_cast<unsigned char>(letter);
        if ((code >= 'a' && code <= 'z') || (code >= 0xE0 && code != 0xF7 && code != 0xFF)) {
            letter = static_cast<char>(code - 0x20);
        }
    }
    return result;
}

void draw_value(ui::canvas &c, const row &r, int index, float right, float y, float h, bool selected)
{
    const float u = c.u;
    const auto value = settings::value_of(r);
    const auto text = value_text(r, value);
    const uint32_t color = selected ? ui::PAPER : ui::MUTED;
    const float line = y + h * 0.5f + 11 * u;
    const float w = 430 * u;
    const float x = right - w;

    if (blocked(r) != nullptr) {  // only the value, nothing to press
        c.text(ui::FONT_TEXT, text.c_str(), right - 58 * u, line, text_fit(c, text.c_str(), 28 * u, w - 100 * u), ui::with_alpha(ui::MUTED, 0.6f), 1);
        return;
    }

    if (r.type == kind::toggle) {
        const bool on = std::atoi(value.c_str()) != 0;
        c.box(right - 86 * u, y + 13 * u, 66 * u, h - 26 * u, ui::TILT, on ? ui::CYAN : ui::NIGHT_DOTS);
        c.box(right - (on ? 48 : 83) * u, y + 16 * u, 25 * u, h - 32 * u, ui::TILT, on ? ui::INK : ui::INACTIVE);
        c.text(ui::FONT_TEXT, text.c_str(), right - 110 * u, line, 30 * u, on ? ui::PAPER : color, 1);
        return;
    }
    if (r.type == kind::action) {
        c.symbol(ui::SYM_TRIANGLE, {right - 34 * u, y + h * 0.5f}, 11 * u, selected ? ui::YELLOW : ui::MUTED, PI * 0.5f);
        return;
    }
    if (r.type == kind::button || r.type == kind::key) {
        const bool waits = g.asked == &r;
        const auto *shown = !waits ? text.c_str()
                            : r.type == kind::button ? tr<"Press a button ...", "Appuie sur une touche...", "Taste am Controller drücken ...", "Pulsa un botón...", "Premi un tasto...">()
                                                     : tr<"Press a key ...", "Appuie sur une touche...", "Taste drücken ...", "Pulsa una tecla...", "Premi un tasto...">();
        const float size = text_fit(c, shown, 28 * u, w - 60 * u);
        const float width = std::max(c.text_width(ui::FONT_TEXT, shown, size) + 50 * u, 130 * u);
        c.box(right - 20 * u - width, y + 8 * u, width, h - 16 * u, ui::TILT, waits ? ui::YELLOW : selected ? ui::NIGHT_LIGHT : ui::NIGHT_DOTS);
        c.text(ui::FONT_TEXT, shown, right - 20 * u - width * 0.5f + h * 0.05f, line, size, waits ? ui::INK : ui::PAPER, 0.5f);
        return;
    }

    // Arrows at both sides, for numbers a bar between them
    for (const bool more : {false, true}) {
        const float at = more ? right - 30 * u : x + 10 * u;
        c.symbol(ui::SYM_TRIANGLE, {at, y + h * 0.5f}, 10 * u, selected ? ui::YELLOW : ui::with_alpha(ui::MUTED, 0.5f), more ? PI * 0.5f : -PI * 0.5f);
        add_area(c, at - 22 * u, y, 44 * u, h, (more ? MORE : LESS) + index);
    }
    if (r.type == kind::number) {
        const float bar = 230 * u;
        const float from = x + 40 * u;
        const float part = std::clamp((to_number(value) - r.low) / std::max(r.high - r.low, 0.0001f), 0.0f, 1.0f);
        c.box(from, y + h * 0.5f - 7 * u, bar, 14 * u, ui::TILT, ui::INK);
        c.bar(from, y + h * 0.5f - 7 * u, bar, 14 * u, ui::TILT, part, selected ? ui::YELLOW : ui::CYAN);
        c.box(from + part * bar - 4 * u, y + h * 0.5f - 14 * u, 9 * u, 28 * u, ui::TILT, ui::PAPER);
        c.text(ui::FONT_TEXT, text.c_str(), right - 58 * u, line, text_fit(c, text.c_str(), 28 * u, 96 * u), color, 1);
        add_area(c, from, y, bar, h, BAR + index);
    } else {
        c.text(ui::FONT_TEXT, text.c_str(), (x + 10 * u + right - 30 * u) * 0.5f, line, text_fit(c, text.c_str(), 30 * u, w - 100 * u), color, 0.5f);
    }
}

void draw_row(ui::canvas &c, int index, float x, float y, float w, float h)
{
    const float u = c.u;
    const auto *r = g.list[static_cast<size_t>(index)];
    if (r != nullptr && r->type == kind::heading) {
        const auto name = upper(r->name.get());
        c.text(ui::FONT_NARROW, name.c_str(), x + 6 * u, y + h - 12 * u, 28 * u, ui::CYAN, 0, {.spacing = 1.5f * u});
        c.box(x + 6 * u, y + h - 6 * u, w - 12 * u, 2 * u, 0, ui::with_alpha(ui::CYAN, 0.35f));
        return;
    }
    const bool selected = index == g.selected[g.page];
    add_area(c, x, y, w, h, ROW + index);
    if (selected) {
        const bool grey = r != nullptr && blocked(*r) != nullptr;
        if (!grey) {
            c.misprint(x, y + 2 * u, w, h - 4 * u, ui::TILT, 5 * u);
        }
        c.box(x, y + 2 * u, w, h - 4 * u, ui::TILT, grey ? ui::NIGHT_LIGHT : ui::RED);
    } else {
        c.box(x, y + 2 * u, w, h - 4 * u, ui::TILT, ui::with_alpha(ui::NIGHT_LIGHT, 0.75f));
    }
    const float line = y + h * 0.5f + 11 * u;
    if (r == nullptr) {
        const char *name = tr<"Restore the standard values of this page", "Rétablir les valeurs par défaut de cette page", "Standardwerte dieser Seite wiederherstellen", "Restaurar los valores de esta página", "Ripristina i valori predefiniti di questa pagina">();
        c.text(ui::FONT_TEXT, name, x + 44 * u, line, text_fit(c, name, 30 * u, w - 80 * u), selected ? ui::PAPER : ui::MUTED);
        return;
    }
    if (r->type != kind::action && !same_value(*r, settings::value_of(*r), standard_of(*r))) {
        c.symbol(ui::SYM_DOT, {x + 24 * u, y + h * 0.5f}, 6 * u, ui::YELLOW);  // changed
    }
    const bool waits = waits_for_restart(*r);
    const float room = w - (r->type == kind::action ? 110 : 500) * u;
    const char *name = r->name.get();
    const float size = text_fit(c, name, 30 * u, room);
    c.text(ui::FONT_TEXT, name, x + 44 * u, line, size, blocked(*r) == nullptr ? ui::PAPER : ui::with_alpha(ui::MUTED, selected ? 1.0f : 0.6f));
    if (waits) {
        const float at = x + 58 * u + c.text_width(ui::FONT_TEXT, name, size);
        const char *text = tr<"RESTART", "REDÉMARRER", "NEUSTART", "REINICIAR", "RIAVVIO">();
        if (at + 90 * u < x + 44 * u + room) {
            c.text(ui::FONT_NARROW, text, at, line - 2 * u, 20 * u, ui::YELLOW);
        }
    }
    draw_value(c, *r, index, x + w, y, h, selected);
}

void draw_question(ui::canvas &c)
{
    const float u = c.u;
    g_areas.clear();
    c.box(0, 0, c.width, c.height, 0, ui::with_alpha(ui::INK, 0.55f));
    const float w = 820 * u;
    const float h = 270 * u;
    const float x = (c.width - w) * 0.5f;
    const float y = (c.height - h) * 0.5f;
    c.panel(x, y, w, h, 0, ui::NIGHT);
    c.dots(x, y, w, 80 * u, 0, ui::NIGHT_LIGHT, ui::NIGHT_DOTS, 12 * u, true);
    const char *title = tr<"RESTORE STANDARD VALUES?", "RÉTABLIR LES VALEURS ?", "STANDARDWERTE HERSTELLEN?", "¿RESTAURAR LOS VALORES?", "RIPRISTINARE I VALORI?">();
    c.title(title, c.width * 0.5f, y + 60 * u, text_fit(c, title, 50 * u, w - 60 * u), 3 * u, 0.5f);
    char text[160];
    std::snprintf(text, sizeof(text), "%s %s", tr<"Page:", "Page :", "Seite:", "Página:", "Pagina:">(), PAGES[g.page].get());
    c.text(ui::FONT_TEXT, text, c.width * 0.5f, y + 136 * u, 32 * u, ui::PAPER, 0.5f);
    const char *const answers[2] = {tr<"YES", "OUI", "JA", "SÍ", "SÌ">(), tr<"NO", "NON", "NEIN", "NO", "NO">()};
    for (int i = 0; i < 2; ++i) {
        const float bw = (w - 110 * u) * 0.5f;
        const float bx = x + 40 * u + static_cast<float>(i) * (bw + 30 * u);
        const float by = y + 180 * u;
        c.panel(bx, by, bw, 60 * u, ui::TILT, g.yes == (i == 0) ? ui::RED : ui::NIGHT_LIGHT, false);
        c.text(ui::FONT_TEXT, answers[i], bx + bw * 0.5f, by + 44 * u, 38 * u, ui::PAPER, 0.5f);
        add_area(c, bx, by, bw, 60 * u, ANSWER + i);
    }
}

void draw_page(ui::canvas &c)
{
    const float u = c.u;
    const float margin = ui::standard_margin(c.width, c.height);
    const float side = 360 * u;                                 // width of the list of pages
    const float edge = margin + side + c.height * ui::TILT_LONG * 0.5f + 24 * u;  // red line
    g_areas.clear();
    c.box(0, 0, c.width, c.height, 0, ui::NIGHT);
    c.dots(0, c.height * 0.4f, c.width, c.height * 0.6f, 0, ui::NIGHT, ui::NIGHT_DOTS, 20 * u, false);
    c.box(-c.height * ui::TILT_LONG, 0, edge + c.height * ui::TILT_LONG, c.height, ui::TILT_LONG, ui::with_alpha(ui::INK, 0.6f));
    c.box(edge, 0, 9 * u, c.height, ui::TILT_LONG, ui::RED);

    // Pages
    const char *title = tr<"OPTIONS", "OPTIONS", "OPTIONEN", "OPCIONES", "OPZIONI">();
    c.title(title, margin, 104 * u, text_fit(c, title, 76 * u, side), 4 * u);
    const float tab = 58 * u;
    float next = 150 * u;
    for (int i = 0; i < settings::PAGE_COUNT; ++i) {
        if (!has_rows(i)) {
            continue;
        }
        const float y = std::exchange(next, next + tab);
        const bool active = i == g.page;
        if (active) {
            c.panel(margin - 6 * u, y + 3 * u, side, tab - 8 * u, ui::TILT, ui::RED, false);
        }
        const char *name = PAGES[i].get();
        c.text(ui::FONT_TEXT, name, margin + 20 * u, y + 39 * u, text_fit(c, name, 30 * u, side - 60 * u), active ? ui::PAPER : ui::MUTED);
        add_area(c, margin - 6 * u, y, side, tab, TAB + i);
    }

    // Rows. On very wide screens they do not grow without end.
    const float left = edge + 50 * u;
    const float width = std::min(c.width - margin - left, 1260 * u);
    const float top = 118 * u;
    const float h = 56 * u;
    const float bottom = c.height - 230 * u;
    const int count = static_cast<int>(g.list.size());
    const int places = std::max(static_cast<int>((bottom - top) / h), 3);
    const int selected = g.selected[g.page];
    // The heading above the chosen row should be seen too.
    int upper_row = selected;
    while (upper_row > 0 && !can_be_chosen(upper_row - 1)) {
        --upper_row;
    }
    g.first = std::clamp(g.first, std::max(selected - places + 1, 0), std::max(upper_row, 0));
    g.first = std::clamp(g.first, 0, std::max(count - places, 0));
    const auto page_name = PAGES[g.page].get();
    c.text(ui::FONT_TEXT, page_name, left, 92 * u, 46 * u, ui::PAPER, 0, {.lean = ui::TILT});
    for (int i = g.first; i < std::min(g.first + places, count); ++i) {
        draw_row(c, i, left, top + static_cast<float>(i - g.first) * h, width, h);
    }
    if (count > places) {
        const float x = left + width + 16 * u;
        const float track = static_cast<float>(places) * h;
        c.box(x, top, 6 * u, track, 0, ui::NIGHT_LIGHT);
        c.box(x, top + track * static_cast<float>(g.first) / static_cast<float>(count), 6 * u, track * static_cast<float>(places) / static_cast<float>(count), 0, ui::CYAN);
    }

    // About the chosen row
    const float box = c.height - 204 * u;
    c.panel(left, box, width, 112 * u, 0, ui::NIGHT_LIGHT, false);
    if (const auto *r = chosen(); r != nullptr) {
        const char *why = blocked(*r);
        const char *help = why != nullptr ? why : r->help.get();
        if (help != nullptr) {
            draw_paragraph(c, help, left + 24 * u, box + 38 * u, width - 48 * u, 27 * u, 2, why != nullptr ? ui::YELLOW : ui::PAPER);
        }
        if (r->type != kind::action) {
            const auto standard = value_text(*r, standard_of(*r));
            char text[200];
            std::snprintf(text, sizeof(text), "%s %s", tr<"Standard:", "Par défaut :", "Standard:", "Predeterminado:", "Predefinito:">(), standard.c_str());
            c.text(ui::FONT_NARROW, text, left + 24 * u, box + 100 * u, 24 * u, ui::MUTED);
            const bool restart = r->when == settings::RESTART || waits_for_restart(*r);
            const char *when = restart
                                   ? tr<"Takes effect after a restart of the game", "Effectif après un redémarrage du jeu", "Wirkt nach einem Neustart des Spiels", "Se aplica al reiniciar el juego", "Attivo dopo il riavvio del gioco">()
                                   : tr<"Takes effect at once", "Effet immédiat", "Wirkt sofort", "Efecto inmediato", "Effetto immediato">();
            if (why == nullptr) {  // a grey row takes no effect at all
                c.text(ui::FONT_NARROW, when, left + width - 24 * u, box + 100 * u, 24 * u, restart ? ui::YELLOW : ui::CYAN, 1);
            }
        }
    } else {
        draw_paragraph(c, tr<"Every line of this page gets the value it has in a new usm_modern.ini. Other pages stay as they are.", "Chaque ligne de cette page reprend sa valeur d'origine. Les autres pages ne changent pas.", "Jede Zeile dieser Seite bekommt wieder ihren Standardwert. Die anderen Seiten bleiben, wie sie sind.", "Cada línea de esta página recupera su valor predeterminado. Las demás páginas no cambian.", "Ogni riga di questa pagina riprende il suo valore predefinito. Le altre pagine non cambiano.">(),
                       left + 24 * u, box + 38 * u, width - 48 * u, 27 * u, 2, ui::PAPER);
    }

    // Keys, or that nothing can be stored
    const float foot = c.height - 44 * u;
    if (ini_store::write_failed()) {
        const char *text = tr<"usm_modern.ini cannot be written (write-protected?). Changes only last until you quit.", "usm_modern.ini est protégé en écriture. Les changements ne durent que jusqu'à la fermeture du jeu.", "usm_modern.ini ist schreibgeschützt. Änderungen gelten nur, bis du das Spiel beendest.", "usm_modern.ini está protegido contra escritura. Los cambios solo duran hasta salir del juego.", "usm_modern.ini è protetto da scrittura. Le modifiche valgono solo fino alla chiusura del gioco.">();
        c.text(ui::FONT_TEXT, text, left, foot, text_fit(c, text, 26 * u, width), ui::YELLOW);
    } else {
        const bool circle = gamepad_circle_is_back();
        const char *hint = !uses_pad() ? tr<"Arrows: choose and change     Enter: OK     Del: standard     Q / E: page     Esc: back", "Flèches : choisir, régler     Entrée : OK     Suppr : défaut     Q / E : page     Échap : retour", "Pfeile: wählen und ändern     Eingabe: OK     Entf: Standard     Q / E: Seite     Esc: zurück", "Flechas: elegir y cambiar     Intro: OK     Supr: predet.     Q / E: página     Esc: atrás", "Frecce: scegli e modifica     Invio: OK     Canc: predef.     Q / E: pagina     Esc: indietro">()
                           : circle    ? tr<"Cross / A: OK     Square / X: standard     L1 / R1: page     Circle / B: back", "Croix / A : OK     Carré / X : défaut     L1 / R1 : page     Rond / B : retour", "Kreuz / A: OK     Quadrat / X: Standard     L1 / R1: Seite     Kreis / B: zurück", "Equis / A: OK     Cuadrado / X: predet.     L1 / R1: página     Círculo / B: atrás", "Croce / A: OK     Quadrato / X: predef.     L1 / R1: pagina     Cerchio / B: indietro">()
                                       : tr<"Cross / A: OK     Square / X: standard     L1 / R1: page     Triangle / Y: back", "Croix / A : OK     Carré / X : défaut     L1 / R1 : page     Triangle / Y : retour", "Kreuz / A: OK     Quadrat / X: Standard     L1 / R1: Seite     Dreieck / Y: zurück", "Equis / A: OK     Cuadrado / X: predet.     L1 / R1: página     Triángulo / Y: atrás", "Croce / A: OK     Quadrato / X: predef.     L1 / R1: pagina     Triangolo / Y: indietro">();
        rich_text::draw_hint(c, hint, left, foot, 28 * u, width, ui::MUTED);
    }

    if (g.note_time > 0) {
        c.alpha = std::min(g.note_time * 3, 1.0f);
        const float size = text_fit(c, g.note.c_str(), 32 * u, width - 100 * u);
        const float w = c.text_width(ui::FONT_TEXT, g.note.c_str(), size) + 80 * u;
        c.panel(left + (width - w) * 0.5f, 34 * u, w, 60 * u, ui::TILT, ui::RED_DARK);
        c.text(ui::FONT_TEXT, g.note.c_str(), left + width * 0.5f + 4 * u, 75 * u, size, ui::PAPER, 0.5f);
        c.alpha = 1;
    }
    if (g.asks) {
        draw_question(c);
    }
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
    if (g.now != phase::open || g.in_dialog || dev == nullptr || !ui::ready(dev)) {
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

// ---------------------------------------------------------------------------------------------
// Dialog of the game

constexpr uint32_t DIALOG = 0x005A6D70;
constexpr uint32_t CONTROLS = 0x00966FD4;   // lists of the items of a page: {?, begin, end}
constexpr uint32_t KEY_TABLE = 0x00966CF0;
constexpr uint32_t DIALOG_PASS = 0x005A992E;
constexpr int ITEM_CONTROLS = 9;            // numbers of the items (item + 0x2C), see the switch at 0x005A40CB
constexpr int ITEM_KEY_TABLE = 10;
constexpr uint32_t TAB_CONTROLS = 0x009659A4;  // the tabs are in none of the lists, each has a variable of its own

int g_jump = 0;  // 1 = go to the table of keys, 2 = there
int g_jump_tries = 0;

uint32_t current_list() { return var<uint32_t>(0x00965BD4); }

bool press_item(uint32_t list, int id)
{
    if (list == 0) {
        return false;
    }
    for (auto at = mem<uint32_t>(list + 4); at != 0 && at < mem<uint32_t>(list + 8); at += 4) {
        const auto thing = mem<uint32_t>(at);
        if (thing != 0 && mem<int>(thing + 0x2C) == id && mem<bool>(thing + 0x51)) {
            ccall<void>(0x005A4080, thing, 2, 0);
            return true;
        }
    }
    return false;
}

bool press_tab(uint32_t variable, int id)
{
    const auto tab = var<uint32_t>(variable);
    if (tab == 0 || mem<int>(tab + 0x2C) != id || !mem<bool>(tab + 0x51)) {
        return false;
    }
    ccall<void>(0x005A4080, tab, 2, 0);
    return true;
}

// Only in tests ([Menu] TestSettings=2): what the pages of the dialog offer, into usm_modern.log
void tell_pass(const char *where)
{
    if (!g_test.keys) {
        return;
    }
    if (FILE *file = std::fopen((modern_ini::exe_dir() + "usm_modern.log").c_str(), "a")) {
        const auto list = current_list();
        std::fprintf(file, "[Keys] %s: jump %d, try %d, list %08X, call %d:", where, g_jump, g_jump_tries, static_cast<unsigned>(list), mem<uint8_t>(DIALOG_PASS));
        for (auto at = list != 0 ? mem<uint32_t>(list + 4) : 0; at != 0 && at < mem<uint32_t>(list + 8); at += 4) {
            const auto thing = mem<uint32_t>(at);
            if (thing != 0) {
                std::fprintf(file, " %d/%d", mem<int>(thing + 0x2C), mem<uint8_t>(thing + 0x51));
            }
        }
        std::fputc('\n', file);
        std::fclose(file);
    }
}

// One pass of the loop of the dialog
bool __fastcall dialog_pass(uint32_t dialog)
{
    if (g_jump == 1) {
        // the rows may take a few passes until they answer
        tell_pass("before");
        const uint32_t from = current_list();
        const bool first = from == CONTROLS || (press_tab(TAB_CONTROLS, ITEM_CONTROLS) && current_list() == CONTROLS);
        if (first && press_item(CONTROLS, ITEM_KEY_TABLE) && current_list() == KEY_TABLE) {
            g_jump = 2;
        } else if (++g_jump_tries >= 60) {
            g_jump = 0;
        }
        tell_pass("after");
        if (g_jump != 1 || g_jump_tries == 1) {
            sp_log("[Settings] table of keys: pass %d, page %08X, controls %d, now %08X", g_jump_tries, static_cast<unsigned>(from), first, static_cast<unsigned>(current_list()));
        }
    } else if (g_jump == 2 && current_list() != KEY_TABLE) {
        g_jump = 0;
        var<int>(0x00922988) = 0;  // as the entry "close" of the dialog
    }
    return tcall<bool>(0x005A4F40, dialog);
}

void __cdecl open_options()
{
    if (g_installed && g.now == phase::off && ui::ready(ui::device())) {
        open_page();
    } else {
        ccall<void>(DIALOG);
    }
}

bool is_call_to(uint32_t address, uint32_t target)
{
    return mem<uint8_t>(address) == 0xE8 && address + 5 + mem<uint32_t>(address + 1) == target;
}

}  // namespace

// ---------------------------------------------------------------------------------------------

namespace settings {

void add(const row *rows, size_t count)
{
    if (g_ready) {
        put_in({rows, count});
    } else {
        g_waiting.push_back({rows, count});
    }
}

std::string value_of(const row &r)
{
    if (r.get != nullptr) {
        return r.get();
    }
    return r.section != nullptr && r.key != nullptr ? modern_ini::get_string(r.section, r.key, r.standard) : std::string{};
}

void change(const row &r, const std::string &value)
{
    if (r.set != nullptr) {
        r.set(value);
    } else if (r.section != nullptr && r.key != nullptr) {
        ini_store::set(r.section, r.key, quality::to_store(r.section, r.key, value));
    }
    if (r.apply != nullptr) {
        r.apply();
    }
    for (const auto &l : g_listeners) {
        if (r.section != nullptr && r.key != nullptr && std::strcmp(l.section, r.section) == 0 && std::strcmp(l.key, r.key) == 0) {
            l.function();
        }
    }
}

void on_change(const char *section, const char *key, void (*function)())
{
    g_listeners.push_back({section, key, function});
}

bool is_open()
{
    return g.now == phase::open;
}

void notify(const char *text)
{
    note(text);
}

}  // namespace settings

void settings_open_key_table()
{
    g_jump = is_call_to(DIALOG_PASS, reinterpret_cast<uint32_t>(&dialog_pass)) ? 1 : 0;
    g_jump_tries = 0;
    sp_log("[Settings] table of keys asked for, way there %s", g_jump != 0 ? "open" : "closed");
    tell_pass("asked");
    g.in_dialog = true;
    ccall<void>(DIALOG);
    g.in_dialog = false;
    g_jump = 0;
    pad_menu_after_dialog();

    // As the pause menu does it behind the dialog
    const uint32_t fog = var<bool>(0x0095C718) ? 1 : 0;
    tcall<void>(0x00401D40, 0x009739A0, fog);
    if (auto *dev = ui::device(); dev != nullptr) {
        IDirect3DDevice9_SetRenderState(dev, D3DRS_FOGENABLE, fog);
    }
}

void settings_menu_patch()
{
    using namespace modern_ini;
    if (get_int(SECTION, "SettingsPages", 1) == 0) {
        return;
    }

    // Other modules may have redirected step and picture already, they stay in the chain.
    constexpr uint8_t STEP[] = {0x8B, 0x4F, 0x30, 0x83, 0xC4, 0x08, 0x56, 0xE8};
    constexpr uint8_t PICTURE[] = {0xA1, 0x94, 0x1F, 0x97, 0x00};
    constexpr uint8_t HANDLER[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF};
    const bool known = bytes_match(0x005D70B1, STEP, sizeof(STEP)) && mem<uint8_t>(0x0076E999) == 0xE8 &&
                       bytes_match(0x0076E99E, PICTURE, sizeof(PICTURE)) && is_call_to(0x00630B61, DIALOG) && is_call_to(0x00635CA0, DIALOG);
    if (!known) {
        sp_log("[Settings] unexpected code, the options of the game stay");
        return;
    }

    // The lines of other modules follow behind our own.
    g_ready = true;
    settings_rows();
    cheats_patch();
    for (const auto &a : std::exchange(g_waiting, {})) {
        put_in(a);
    }
    g_test.on = get_int(SECTION, "TestSettings", 0) != 0;
    g_test.keys = get_int(SECTION, "TestSettings", 0) == 2;  // straight to the table of keys
    g_original_step = 0x005D70B8 + 5 + mem<uint32_t>(0x005D70B9);
    g_original_picture = 0x0076E999 + 5 + mem<uint32_t>(0x0076E99A);
    ui::prepare();
    REDIRECT(0x005D70B8, game_step);
    REDIRECT(0x0076E999, finish_picture);
    REDIRECT(0x00630B61, open_options);
    REDIRECT(0x00635CA0, open_options);
    if (is_call_to(DIALOG_PASS, 0x005A4F40) && bytes_match(0x005A4080, HANDLER, sizeof(HANDLER))) {
        REDIRECT(DIALOG_PASS, dialog_pass);
    }
    g_installed = true;
    sp_log("[Settings] pages installed, %u lines", static_cast<unsigned>(g_rows.size()));
}
