// Controller buttons instead of key names in menus and hints.
//
// Texts of the game contain marks such as "~cross". The console versions turned them into symbols of the button
// font (MultiLineString::ParseForButtons 0x00628ED0, still complete), the PC version replaces them by key names
// beforehand (0x0060A4A0, called by both text setters of FEMultiLineText). While a pad is in use that
// replacement is skipped, so the original symbol code works again, with a font from prompt_glyphs.cpp.
// The button marks the PC version dropped from the bar at the bottom of the menus (0x006121C0) return as well.
//
// Every FEMultiLineText with such a text is remembered. When the device changes, the text is set again as
// soon as it is drawn. The object is only touched while the game itself is drawing it.

#include "prompts.h"

#include "controller.h"
#include "controller_ini.h"
#include "language.h"
#include "pad_names.h"
#include "prompt_glyphs.h"
#include "settings_reload.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>

namespace {

constexpr auto *SECTION = "Controller";

template <typename T>
T &memory(uintptr_t address)
{
    return *reinterpret_cast<T *>(address);
}

template <typename T>
T &field(void *object, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<void *>(static_cast<uint8_t *>(object) + offset));
}

// mString as it lies on the stack. The callee destroys it.
struct raw_string {
    uint32_t container;
    int size;
    char *text;
    void *slab;
};
static_assert(sizeof(raw_string) == 0x10);

void string_construct(raw_string &string, const char *text)
{
    using function_t = void *(__fastcall *)(raw_string *, void *, const char *);
    reinterpret_cast<function_t>(0x00421100)(&string, nullptr, text);
}

void string_destroy(raw_string &string)
{
    using function_t = void(__fastcall *)(raw_string *);
    reinterpret_cast<function_t>(0x004015C0)(&string);
}

//----------------------------------------------------------------------------------------- device

struct settings_t {
    bool automatic = true;
    pad_style forced = pad_style::xbox;
    bool symbols = true;
    bool menu_bar = true;
} g_settings;

nglFont *&g_button_font = memory<nglFont *>(0x00937B10);

pad_style g_style = pad_style::keyboard;
nglFont *g_font = nullptr;  // font with symbols of g_style, nullptr = names in plain text
bool g_nested = false;      // g_button_font is replaced at the moment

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

// The input object of the game (0x00987948) reads keyboard and mouse once per frame. Only changes
// count, a key that is held down does not.
bool keyboard_or_mouse_used(bool pad_is_idle)
{
    auto *input = memory<uint8_t *>(0x00987948);
    if (input == nullptr) {
        return false;
    }

    static uint8_t s_keys[256];
    static uint8_t s_buttons[8];
    static bool s_valid = false;

    const uint8_t *keys = input + 0x25EC;
    const uint8_t *buttons = input + 0x4D0;
    bool used = false;
    if (s_valid) {
        for (size_t i = 0; i < sizeof(s_keys); ++i) {
            used |= keys[i] != 0 && s_keys[i] == 0;
        }

        for (size_t i = 0; i < sizeof(s_buttons); ++i) {
            used |= buttons[i] != 0 && s_buttons[i] == 0;
        }
    }

    std::memcpy(s_keys, keys, sizeof(s_keys));
    std::memcpy(s_buttons, buttons, sizeof(s_buttons));
    s_valid = true;

    // A knock against the table is not enough.
    const int x = field<int>(input, 0x4C4);
    const int y = field<int>(input, 0x4C8);
    const int wheel = field<int>(input, 0x4CC);
    return used || (pad_is_idle && (wheel != 0 || std::abs(x) + std::abs(y) > 30));
}

pad_style wanted_style()
{
    if (!g_settings.automatic) {
        return g_settings.forced;
    }

    static constexpr double MINIMUM_TIME = 0.4;
    static double s_keyboard_time = 0.0;
    static double s_last_switch = -10.0;

    const double now = seconds();
    gamepad_usage pad;
    const bool pad_known = gamepad_last_used(pad);
    if (keyboard_or_mouse_used(!pad_known || pad.idle_seconds > 1.0)) {
        s_keyboard_time = now;
    }

    pad_style result = pad_style::keyboard;
    if (pad_known && now - pad.idle_seconds > s_keyboard_time) {
        result = pad.nintendo ? pad_style::nintendo
                 : !pad.sony  ? pad_style::xbox
                 : pad.dualshock4 ? pad_style::dualshock4 : pad_style::dualsense;
    }

    if (result != g_style) {
        if (now - s_last_switch < MINIMUM_TIME) {
            return g_style;
        }

        s_last_switch = now;
    }

    return result;
}

void update_style()
{
    // Asked for every text, but the devices change once per frame at most.
    static double s_next = -1.0;
    const double now = seconds();
    if (g_nested || now < s_next) {
        return;
    }

    s_next = now + 0.008;
    g_style = wanted_style();
    g_font = g_settings.symbols ? prompt_font(g_style, g_button_font) : nullptr;
}

bool pad_active()
{
    return g_style != pad_style::keyboard;
}

// Changes whenever the texts have to look different.
uint32_t current_look()
{
    // The bindings can change in the options.
    static pad_bindings::table_t s_table;
    static uint32_t s_version = 0;
    if (s_table != gamepad_table()) {
        s_table = gamepad_table();
        ++s_version;
    }

    return static_cast<uint32_t>(g_style) | (pad_active() && g_font != nullptr ? 0x100u : 0u) |
           (gamepad_nintendo_labels() ? 0x200u : 0u) | s_version << 10;
}

// Original code looks up font 3 while measuring and drawing.
struct font_scope {
    nglFont *saved = nullptr;
    bool active = false;

    font_scope()
    {
        if (pad_active() && g_font != nullptr && !g_nested) {
            saved = g_button_font;
            g_button_font = g_font;
            active = true;
            g_nested = true;
        }
    }

    ~font_scope()
    {
        if (active) {
            g_button_font = saved;
            g_nested = false;
        }
    }

    font_scope(const font_scope &) = delete;
    font_scope &operator=(const font_scope &) = delete;
};

//------------------------------------------------------------------------------------------ texts

// Buttons of menu_nav_bar::AddButtons (0x006122E0), stored as one control character each: they vanish with the
// keyboard. 0x0E..0x1E are neither used by texts nor by the font code (1..10).
constexpr char MENU_MARK = 0x0E;
constexpr int MENU_BUTTON_COUNT = 17;
constexpr const char *MENU_BUTTONS[MENU_BUTTON_COUNT]{
    "~cross", "~circle", "~triangle", "~square", "~forward", "~back", "~left", "~right", "~updown",
    "~both_lr", "~navig_all", "~r1", "~l1", "~r2", "~l2", "~start", "~select"};

bool is_menu_mark(char c)
{
    return c >= MENU_MARK && c < MENU_MARK + MENU_BUTTON_COUNT;
}

struct button_info {
    const char *name;    // see gamepad_binding
    const char *symbol;  // mark known by 0x00609BF0
};

// All others are written as a word, see pad_names.cpp.
constexpr button_info BUTTONS[]{
    {"cross", "~cross"},         {"circle", "~circle"},          {"square", "~square"},
    {"triangle", "~triangle"},   {"l1", "~l1"},                  {"r1", "~r1"},
    {"l2", "~l2"},               {"r2", "~r2"},                  {"l3", "~click_left_stick"},
    {"r3", "~click_right_stick"}, {"options", "~start"},         {"create", "~select"},
    {"dpad_up", "~forward"},     {"dpad_down", "~back"},         {"dpad_left", "~left"},
    {"dpad_right", "~right"},
};

struct mark_info {
    const char *mark;
    const char *action;  // key in [Controller], nullptr = always the button given in "button"
    const char *button;
};

// Marks that stand for a button. Everything else (~registered, sticks, ...) already is a symbol.
constexpr mark_info MARKS[]{
    {"~cross", "Jump", "cross"},
    {"~circle", "StickToWalls", "circle"},
    {"~square", "Punch", "square"},
    {"~triangle", "Kick", "triangle"},
    {"~l1", "CameraLockL", "l1"},
    {"~r1", "CameraLockR", "r1"},
    {"~l2", "WebShoot", "l2"},
    {"~r2", "WebSwing", "r2"},
    {"~r3", "CameraCenter", "r3"},
    {"~start", "Pause", "options"},
    {"~select", "BackButton", "create"},
    {"~forward", nullptr, "dpad_up"},
    {"~back", nullptr, "dpad_down"},
    {"~left", nullptr, "dpad_left"},
    {"~right", nullptr, "dpad_right"},
};

void append_button(std::string &out, const char *name)
{
    const auto *button = std::find_if(std::begin(BUTTONS), std::end(BUTTONS),
                                      [&](const button_info &b) { return std::strcmp(b.name, name) == 0; });
    if (g_font != nullptr && button != std::end(BUTTONS)) {
        out += button->symbol;
    } else {
        out += '"';
        out += pad_button_name(name, g_style);
        out += '"';
    }
}

// Appends the button for the mark at the start of text and returns the length of the mark, 0 = unknown
// zip: the text names both buttons of the web zip, so the web shot is shown with its trigger.
size_t append_mark(std::string &out, const char *text, bool in_menu, bool zip)
{
    for (const auto &mark : MARKS) {
        const size_t length = std::strlen(mark.mark);
        if (std::strncmp(text, mark.mark, length) != 0) {
            continue;
        }

        if (in_menu) {
            // Fixed buttons there, circle and triangle may have changed places (controller.cpp).
            const bool swapped = gamepad_circle_is_back();
            const bool circle = swapped && std::strcmp(mark.button, "circle") == 0;
            const bool triangle = swapped && std::strcmp(mark.button, "triangle") == 0;
            append_button(out, circle ? "triangle" : triangle ? "circle" : mark.button);
            return length;
        }

        const char *name = mark.action == nullptr ? nullptr
                           : zip                  ? gamepad_trigger_binding(mark.action)
                                                  : gamepad_binding(mark.action);
        append_button(out, name != nullptr ? name : mark.button);
        return length;
    }

    if (g_font == nullptr) {
        static constexpr struct {
            const char *mark;
            language::phrase name;
        } PAIRS[]{{"~updown", buttons::UP_DOWN}, {"~both_lr", buttons::LEFT_RIGHT}, {"~navig_all", buttons::D_PAD}};
        for (const auto &pair : PAIRS) {
            const size_t length = std::strlen(pair.mark);
            if (std::strncmp(text, pair.mark, length) == 0) {
                out += '"';
                out += pair.name.get();
                out += '"';
                return length;
            }
        }
    }

    return 0;
}

// "RESUME" in usm_lt?.usm: PRESS "SPACE" TO RESUME. The space key is fixed there, it stands for the pause button
// of the menus (0x005957FB).
const char *resume_text()
{
    static const char *s_text = nullptr;
    static void *s_file = nullptr;  // changes with the language
    if (void *file = memory<void *>(0x0096190C); file != s_file || s_text == nullptr) {
        s_file = file;
        if (file != nullptr) {
            using function_t = const char *(__cdecl *)(void *, const char *);
            s_text = reinterpret_cast<function_t>(0x0081C580)(file, "RESUME");
            if (s_text == nullptr) {
                s_text = "";
            }
        }
    }

    return s_text;
}

bool is_resume_text(const char *text)
{
    const char *resume = resume_text();
    return resume != nullptr && *resume != '\0' && std::strcmp(text, resume) == 0;
}

// Texts that name buttons of a menu, all others mean the buttons of the game: 301 to 306 (page for the name),
// 420 and 472 ("press ~cross to continue")
bool is_menu_text(const char *text)
{
    auto *game = memory<void *>(0x009682E0);
    auto *table = game != nullptr ? field<uint8_t *>(game, 0x7C) : nullptr;
    const char **texts = table != nullptr ? field<const char **>(table, 0) : nullptr;
    if (texts == nullptr) {
        return false;
    }

    static constexpr int IDS[]{301, 302, 303, 304, 305, 306, 420, 472};
    return std::any_of(std::begin(IDS), std::end(IDS),
                       [&](int id) { return texts[id] != nullptr && std::strcmp(texts[id], text) == 0; });
}

bool has_prompts(const char *text)
{
    for (const char *p = text; *p != '\0'; ++p) {
        if (*p == '~' || is_menu_mark(*p)) {
            return true;
        }
    }

    return is_resume_text(text);
}

std::string without_menu_marks(const char *text)
{
    std::string result{text};
    std::erase_if(result, is_menu_mark);
    return result;
}

std::string for_pad(const char *text)
{
    std::string source{text};
    if (is_resume_text(text)) {
        const auto first = source.find('"');
        const auto last = source.rfind('"');
        if (first != std::string::npos && last > first) {
            source.replace(first, last - first + 1, "~start");
        }
    }

    const bool in_menu = is_menu_text(text);
    const bool zip = source.find("~l2") != std::string::npos && source.find("~r2") != std::string::npos;
    std::string result;
    for (const char *p = source.c_str(); *p != '\0';) {
        if (is_menu_mark(*p)) {
            const char *mark = MENU_BUTTONS[*p - MENU_MARK];
            if (append_mark(result, mark, true, false) == 0) {
                result += mark;
            }

            result += ' ';
            ++p;
            continue;
        }

        const size_t length = *p == '~' ? append_mark(result, p, in_menu, zip) : 0;
        if (length != 0) {
            p += length;
        } else {
            result += *p++;
        }
    }

    // The text setters of the game copy every line into 256 bytes.
    size_t line = 0;
    for (const char c : result) {
        line = c == '\n' ? 0 : line + 1;
        if (line > 250) {
            return without_menu_marks(text);
        }
    }

    return result;
}

//---------------------------------------------------------------------------------- FEMultiLineText

constexpr size_t TEXT_ALPHA = 0x04;
constexpr size_t TEXT_SCALE = 0x3C;
constexpr size_t TEXT_COLOR = 0x4C;
constexpr size_t TEXT_FLAGS = 0x64;
constexpr size_t TEXT_BUTTON_COLOR = 0x68;
constexpr size_t TEXT_BUTTON_SCALE = 0x6C;
constexpr size_t TEXT_LINE_COUNT = 0x80;
constexpr size_t TEXT_LINES = 0x88;
constexpr size_t LINE_TEXT = 0x18;

enum class setter { plain, box, plain_alloc, box_alloc };

struct record_t {
    setter kind = setter::plain;
    std::string text;  // as given by the game
    int number = 0;    // width of the box or second argument
    float scale = 0.0f;
    uint32_t look = 0;

    // to recognise that the object still shows this text
    const void *lines = nullptr;
    int line_count = 0;
    std::string first_line;
};

std::unordered_map<const void *, record_t> &records()
{
    static auto *instance = new std::unordered_map<const void *, record_t>{};
    return *instance;
}

const char *first_line(void *object)
{
    auto *lines = field<uint8_t *>(object, TEXT_LINES);
    const char *text = lines != nullptr && field<int>(object, TEXT_LINE_COUNT) > 0 ? field<const char *>(lines, LINE_TEXT)
                                                                                    : nullptr;
    return text != nullptr ? text : "";
}

using set_text_t = void(__fastcall *)(void *, void *, raw_string);
using set_box_t = void(__fastcall *)(void *, void *, raw_string, int, float);
using set_text_alloc_t = void(__fastcall *)(void *, void *, const char *, int);
using draw_t = void(__fastcall *)(void *, void *, int, int);

constexpr uintptr_t ORIGINAL_SET_TEXT = 0x0062E720;
constexpr uintptr_t ORIGINAL_SET_BOX = 0x00633AB0;
constexpr uintptr_t ORIGINAL_SET_TEXT_ALLOC = 0x0062E8D0;
constexpr uintptr_t ORIGINAL_SET_BOX_ALLOC = 0x00633C00;
constexpr uintptr_t ORIGINAL_DRAW = 0x00617D20;
constexpr uintptr_t ORIGINAL_REPLACE = 0x0060A4A0;

void call_setter(void *object, setter kind, const char *text, int number, float scale)
{
    if (kind == setter::plain_alloc) {
        reinterpret_cast<set_text_alloc_t>(ORIGINAL_SET_TEXT_ALLOC)(object, nullptr, text, number);
        return;
    }

    raw_string string;
    string_construct(string, text);
    switch (kind) {
    case setter::plain:
        reinterpret_cast<set_text_t>(ORIGINAL_SET_TEXT)(object, nullptr, string);
        break;
    case setter::box:
        reinterpret_cast<set_box_t>(ORIGINAL_SET_BOX)(object, nullptr, string, number, scale);
        break;
    default:
        reinterpret_cast<set_box_t>(ORIGINAL_SET_BOX_ALLOC)(object, nullptr, string, number, scale);
        break;
    }
}

// Sets a text with prompts for the current device and remembers it.
void set_prompt_text(void *object, setter kind, const std::string &text, int number, float scale)
{
    {
        const bool pad = pad_active();
        // Texts of the PC version never set these for some elements.
        if (auto &size = field<float>(object, TEXT_BUTTON_SCALE); pad && !(size > 0.01f)) {
            size = field<float>(object, TEXT_SCALE);
        }

        const font_scope scope;
        const auto shown = pad ? for_pad(text.c_str()) : without_menu_marks(text.c_str());
        call_setter(object, kind, shown.c_str(), number, scale);
    }

    auto &all = records();
    // Texts that no longer exist are not reported, so do not collect them for ever.
    if (all.size() > 500) {
        all.clear();
    }

    auto &record = all[object];
    record.kind = kind;
    record.text = text;
    record.number = number;
    record.scale = scale;
    record.look = current_look();
    record.lines = field<const void *>(object, TEXT_LINES);
    record.line_count = field<int>(object, TEXT_LINE_COUNT);
    record.first_line = first_line(object);
}

void __fastcall hook_set_text(void *self, void *, raw_string string)
{
    update_style();
    if (string.text == nullptr || !has_prompts(string.text)) {
        records().erase(self);
        reinterpret_cast<set_text_t>(ORIGINAL_SET_TEXT)(self, nullptr, string);
        return;
    }

    const std::string text{string.text};
    set_prompt_text(self, setter::plain, text, 0, 0.0f);
    string_destroy(string);
}

void set_box(void *self, setter kind, uintptr_t original, raw_string string, int width, float scale)
{
    update_style();
    if (string.text == nullptr || !has_prompts(string.text)) {
        records().erase(self);
        reinterpret_cast<set_box_t>(original)(self, nullptr, string, width, scale);
        return;
    }

    const std::string text{string.text};
    set_prompt_text(self, kind, text, width, scale);
    string_destroy(string);
}

void __fastcall hook_set_box(void *self, void *, raw_string string, int width, float scale)
{
    set_box(self, setter::box, ORIGINAL_SET_BOX, string, width, scale);
}

void __fastcall hook_set_box_alloc(void *self, void *, raw_string string, int width, float scale)
{
    set_box(self, setter::box_alloc, ORIGINAL_SET_BOX_ALLOC, string, width, scale);
}

void __fastcall hook_set_text_alloc(void *self, void *, const char *text, int number)
{
    update_style();
    if (text == nullptr || !has_prompts(text)) {
        records().erase(self);
        reinterpret_cast<set_text_alloc_t>(ORIGINAL_SET_TEXT_ALLOC)(self, nullptr, text, number);
        return;
    }

    set_prompt_text(self, setter::plain_alloc, std::string{text}, number, 0.0f);
}

// Replaces the two calls of 0x0060A4A0 (marks -> key names).
void __fastcall hook_replace_marks(void *self, void *, raw_string *string)
{
    if (!pad_active()) {
        reinterpret_cast<void(__fastcall *)(void *, void *, raw_string *)>(ORIGINAL_REPLACE)(self, nullptr, string);
    }
}

void __fastcall hook_draw(void *self, void *, int first, int last)
{
    update_style();

    auto &all = records();
    const auto it = all.find(self);
    if (it != all.end() && it->second.look != current_look()) {
        const auto &record = it->second;
        if (record.lines == field<const void *>(self, TEXT_LINES) &&
            record.line_count == field<int>(self, TEXT_LINE_COUNT) && record.first_line == first_line(self)) {
            const record_t copy = record;
            set_prompt_text(self, copy.kind, copy.text, copy.number, copy.scale);
        } else {
            all.erase(it);
        }
    }

    const auto draw = reinterpret_cast<draw_t>(ORIGINAL_DRAW);
    if (!pad_active() || all.find(self) == all.end()) {
        draw(self, nullptr, first, last);
        return;
    }

    // The symbols fade together with their text.
    auto &button_color = field<uint32_t>(self, TEXT_BUTTON_COLOR);
    const uint32_t saved = button_color;
    float alpha = std::clamp(field<float>(self, TEXT_ALPHA), 0.0f, 1.0f);
    if ((field<uint8_t>(self, TEXT_FLAGS) & 1) == 0) {
        alpha = 1.0f;
    } else {
        alpha *= static_cast<float>(field<uint32_t>(self, TEXT_COLOR) >> 24) / 255.0f;
    }

    button_color = (saved == 0 ? 0x00FFFFFFu : saved & 0x00FFFFFFu) | static_cast<uint32_t>(alpha * 255.0f + 0.5f) << 24;
    {
        const font_scope scope;
        draw(self, nullptr, first, last);
    }
    button_color = saved;
}

//-------------------------------------------------------------------------------------------- menus

// menu_nav_bar::AddButtons(button, button, text), same as the original plus the marks of the buttons
void __fastcall hook_add_buttons(void *self, void *, int first, int second, int text)
{
    std::string label;
    for (const int button : {first, second}) {
        if (g_settings.menu_bar && button >= 0 && button < MENU_BUTTON_COUNT) {
            label += static_cast<char>(MENU_MARK + button);
        }
    }

    // game::field_7C, localized_string_table::field_0
    auto *table = field<uint8_t *>(memory<void *>(0x009682E0), 0x7C);
    label += field<const char **>(table, 0)[text];
    label += field<uint8_t>(self, 0x28) != 0 ? "  " : "    ";

    using append_t = void *(__fastcall *)(void *, void *, const char *);
    reinterpret_cast<append_t>(0x0041FC00)(static_cast<uint8_t *>(self) + 4, nullptr, label.c_str());
}

//------------------------------------------------------------------------------------------ patches

struct table_patch {
    uintptr_t address;
    uintptr_t original;
    uintptr_t hook;
};

void write_relative(uintptr_t address, uint8_t opcode, uintptr_t target)
{
    *reinterpret_cast<uint8_t *>(address) = opcode;
    const auto relative = static_cast<uint32_t>(target - address - 5);
    std::memcpy(reinterpret_cast<void *>(address + 1), &relative, sizeof(relative));
}

bool is_call_to(uintptr_t address, uintptr_t target)
{
    uint8_t expected[5]{0xE8};
    const auto relative = static_cast<uint32_t>(target - address - 5);
    std::memcpy(expected + 1, &relative, sizeof(relative));
    return modern_ini::bytes_match(address, expected, sizeof(expected));
}

}  // namespace

static void choose_style()
{
    auto mode = modern_ini::get_string(SECTION, "Prompts", "auto");
    for (auto &c : mode) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }

    g_settings.automatic = mode != "playstation" && mode != "xbox" && mode != "switch" && mode != "keyboard";
    g_settings.forced = mode == "playstation" ? pad_style::dualsense : mode == "xbox" ? pad_style::xbox :
                       mode == "switch" ? pad_style::nintendo : pad_style::keyboard;
}

void reload::prompts()
{
    choose_style();
}

void prompts_patch()
{
    choose_style();
    g_settings.symbols = modern_ini::get_int(SECTION, "PromptSymbols", 1) != 0;
    g_settings.menu_bar = modern_ini::get_int(SECTION, "PromptMenuBar", 1) != 0;

    // vtable of FEMultiLineText (0x0087AE58)
    const table_patch entries[]{
        {0x0087AEE4, ORIGINAL_SET_TEXT, reinterpret_cast<uintptr_t>(&hook_set_text)},
        {0x0087AF64, ORIGINAL_DRAW, reinterpret_cast<uintptr_t>(&hook_draw)},
        {0x0087AFA4, ORIGINAL_SET_BOX, reinterpret_cast<uintptr_t>(&hook_set_box)},
        {0x0087AFAC, ORIGINAL_SET_TEXT_ALLOC, reinterpret_cast<uintptr_t>(&hook_set_text_alloc)},
        {0x0087AFB4, ORIGINAL_SET_BOX_ALLOC, reinterpret_cast<uintptr_t>(&hook_set_box_alloc)},
    };
    static constexpr uintptr_t REPLACE_CALLS[]{0x0062E752, 0x00633AD8};

    // The parts depend on each other: all or nothing.
    for (const auto &entry : entries) {
        if (memory<uint32_t>(entry.address) != entry.original) {
            return;
        }
    }

    for (const auto address : REPLACE_CALLS) {
        if (!is_call_to(address, ORIGINAL_REPLACE)) {
            return;
        }
    }

    for (const auto &entry : entries) {
        memory<uint32_t>(entry.address) = static_cast<uint32_t>(entry.hook);
    }

    for (const auto address : REPLACE_CALLS) {
        write_relative(address, 0xE8, reinterpret_cast<uintptr_t>(&hook_replace_marks));
    }

    static constexpr uintptr_t ADD_BUTTONS = 0x006121C0;
    static constexpr uint8_t EXPECTED[]{0x64, 0xA1, 0x00, 0x00, 0x00, 0x00};
    if (g_settings.menu_bar && modern_ini::bytes_match(ADD_BUTTONS, EXPECTED, sizeof(EXPECTED))) {
        write_relative(ADD_BUTTONS, 0xE9, reinterpret_cast<uintptr_t>(&hook_add_buttons));
        *reinterpret_cast<uint8_t *>(ADD_BUTTONS + 5) = 0xC3;
    }
}
