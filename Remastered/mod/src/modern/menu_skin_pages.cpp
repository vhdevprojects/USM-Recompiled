// New look of the pages for saving and loading: pause menu (pause_menu_save_load_display), main menu
// (main_menu_load), the questions of the main menu (main_menu_memcard_check) and the name of a new profile
// (main_menu_keyboard).
//
// Same technique as menu_skin.cpp: only Draw is replaced, the original keeps its states, animations and texts.

#include "menu_pages.h"
#include "menu_shared.h"

#include "controller_ini.h"

#include "vtbl.h"
#include "utility.h"
#include "variable.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace menu_shared;

constexpr int SLOTS = 3;

// One page at a time
menu_view::save_model g_model;
menu_view::animation g_animation;
menu_view::areas g_areas;
double g_drawn = -10.0;
void *g_page = nullptr;  // the menu drawn last
bool g_waiting = false;

void *g_answers[2]{};  // texts behind the buttons of the pause menu

void render_page(unsigned int *&, void *)
{
    if (!g_waiting) {
        return;
    }

    g_waiting = false;
    render([](float width, float height) {
        const double now = seconds();
        g_model.on_picture = g_model.main_menu && g_model.slots.empty() && draw_main_backdrop(width, height, now);
        menu_view::draw_save(g_model, g_options, g_animation, g_areas, width, height, now);
        g_drawn = now;
        page_drawn(g_areas);
    });
}

void begin_model(void *page)
{
    if (g_page != page) {
        g_page = page;
        g_animation = {};
    }

    g_model.open = true;
    g_model.slots.clear();
    g_model.question.dialog = false;
    g_model.question.dialog_text.clear();
    g_model.question.buttons[0].clear();
    g_model.question.buttons[1].clear();
    g_model.question.choices.clear();
    g_model.question.dialog_progress = -1.0f;

    const auto style = current_style();
    g_model.hints = {make_hint(style, action::select, TEXT_SELECT), make_hint(style, action::back, TEXT_BACK)};
    g_model.question.dialog_hints = g_model.hints;
}

std::vector<std::wstring> message(void *text)
{
    std::wstring all;
    for (const auto &line : lines_of(text)) {
        all += (all.empty() ? L"" : L" ") + line;
    }
    return menu_view::wrap_text(all, 38);
}

bool is_current(void *page)
{
    return recent(g_drawn) && g_page == page;
}

//----------------------------------------------------------------------------------------- pause menu

constexpr uintptr_t PAUSE_DRAW = 0x0061ED50;

// Texts of the page, an array at 0xA0: title, names (3), details (3), answers right, left and middle, message
constexpr size_t PAUSE_TEXTS = 0xA0;
constexpr int ANSWER_RIGHT = 7;
constexpr int ANSWER_LEFT = 8;
constexpr int ANSWER_MIDDLE = 9;
constexpr int MESSAGE = 10;

void *pause_text(void *page, int index)
{
    return field<void *>(page, PAUSE_TEXTS + static_cast<size_t>(index) * 4);
}

bool read_pause_page(void *page)
{
    auto *files = field<void *>(page, 0x2C);
    auto *system = field<void *>(page, 0xCC);
    const int selected = field<int>(page, 0xE4);
    if (files == nullptr || system == nullptr || selected < 1 || selected > SLOTS) {
        return false;
    }
    for (int i = 0; i <= MESSAGE; ++i) {
        if (pause_text(page, i) == nullptr) {
            return false;
        }
    }

    static transition s_transition;
    begin_model(page);
    auto &model = g_model;
    model.main_menu = false;
    model.open = s_transition.is_open(system);
    model.title = upper(text_of(pause_text(page, 0)));
    model.selected = selected - 1;
    const bool loading = field<int>(files, 0x14) != 0;
    for (int i = 0; i < SLOTS; ++i) {
        const bool unusable = field<bool>(files, 0x4C + static_cast<size_t>(i) * 0x24);
        model.slots.push_back({upper(text_of(pause_text(page, 1 + i))), upper(text_of(pause_text(page, 1 + SLOTS + i))),
                               loading && unusable});
    }

    // Same condition as in the original
    const int state = field<int>(files, 0x08);
    using get_t = int(__fastcall *)(void *, void *);
    const auto get_active = field<get_t>(field<void *>(system, 0), 0x10);
    const bool active = get_active(system, nullptr) == 6;
    g_answers[0] = g_answers[1] = nullptr;
    if (state < 4 || !active || var<bool>(0x0096B434)) {
        return true;
    }

    auto &question = model.question;
    question.dialog_text = message(pause_text(page, MESSAGE));

    struct answer {
        void *text;
        int index;  // value of the selection
        std::wstring string;
    };
    std::vector<answer> answers;
    for (const auto &[text, index] : {std::pair{ANSWER_LEFT, 1}, {ANSWER_MIDDLE, 2}, {ANSWER_RIGHT, 0}}) {
        auto *element = pause_text(page, text);
        if (auto string = upper(text_of(element)); !string.empty() && is_shown(element)) {
            answers.push_back({element, index, std::move(string)});
        }
    }

    // Yes, no and one answer of its own never appear together.
    if (answers.size() > 2) {
        return false;
    }

    std::stable_sort(answers.begin(), answers.end(),
                     [](const answer &a, const answer &b) { return field<float>(a.text, TEXT_X) < field<float>(b.text, TEXT_X); });
    question.selected_button = -1;
    for (size_t i = 0; i < answers.size(); ++i) {
        g_answers[i] = answers[i].text;
        question.buttons[i] = answers[i].string;
        if (answers[i].index == field<int>(page, 0xEC)) {
            question.selected_button = static_cast<int>(i);
        }
    }

    const float progress = field<float>(files, 0x1C);
    if (progress > 0.0f && progress < 1.0f) {
        question.dialog_progress = progress;
    }

    question.dialog = !question.dialog_text.empty() || !answers.empty();
    if (answers.empty()) {
        question.dialog_hints.clear();
    }
    return true;
}

void __fastcall pause_draw(void *page, void *)
{
    draw_menu(page, PAUSE_DRAW, read_pause_page, render_page, g_waiting);
}

int __fastcall hit_slot(void *cursor, void *, void **texts, int count, int right, int start, int left)
{
    // texts: the names of the slots, part of the page
    return is_current(reinterpret_cast<uint8_t *>(texts) - PAUSE_TEXTS - 4)
               ? find_entry(cursor, g_areas, start, std::min(count, SLOTS))
               : reinterpret_cast<hit_text_t>(HIT_TEXT)(cursor, nullptr, texts, count, right, start, left);
}

int __fastcall hit_answer(void *cursor, void *, void **texts, int count, int right, int start, int left)
{
    if (!recent(g_drawn) || !g_model.question.dialog) {
        return reinterpret_cast<hit_text_t>(HIT_TEXT)(cursor, nullptr, texts, count, right, start, left);
    }

    float x = 0.0f;
    float y = 0.0f;
    if (cursor_position(cursor, g_areas, x, y)) {
        for (int i = start; i < count; ++i) {
            for (int k = 0; k < 2; ++k) {
                if (texts[i] == g_answers[k] && texts[i] != nullptr && g_areas.buttons[k].contains(x, y)) {
                    return i;
                }
            }
        }
    }
    return -1;
}

//--------------------------------------------------------------------------------------- message log

constexpr uintptr_t MESSAGES_DRAW = 0x00620110;
constexpr size_t MESSAGES_TEXTS = 0x9C;  // title and rows
constexpr int SCROLLED_NOTHING = -1;

menu_view::message_model g_messages;
menu_view::animation g_messages_animation;
menu_view::areas g_messages_areas;
double g_messages_drawn = -10.0;
bool g_messages_waiting = false;

void render_messages(unsigned int *&, void *)
{
    if (!g_messages_waiting) {
        return;
    }

    g_messages_waiting = false;
    render([](float width, float height) {
        const double now = seconds();
        menu_view::draw_messages(g_messages, g_options, g_messages_animation, g_messages_areas, width, height, now);
        g_messages_drawn = now;
        page_drawn(g_messages_areas);
    });
}

bool read_messages(void *page)
{
    auto *system = field<void *>(page, 0xC0);
    if (system == nullptr || field<void **>(system, 0x04) == nullptr) {
        return false;
    }

    static transition s_transition;
    auto &model = g_messages;
    model.open = s_transition.is_open(system);
    model.rows.clear();
    for (int i = 0; i <= menu_view::MESSAGE_ROWS; ++i) {
        auto *text = field<void *>(page, MESSAGES_TEXTS + static_cast<size_t>(i) * 4);
        if (text == nullptr) {
            return false;
        }
        if (i == 0) {
            model.title = upper(text_of(text));
        } else {
            model.rows.push_back(text_of(text));
        }
    }
    while (!model.rows.empty() && model.rows.back().empty()) {
        model.rows.pop_back();
    }

    // Row (from 1) and number of the selected message in the whole log
    const int row = field<int>(page, 0xCC);
    using count_t = int(__fastcall *)(void *, void *);
    model.count = reinterpret_cast<count_t>(0x00611F90)(page, nullptr);
    model.first = std::max(field<int>(page, 0xD4) - (row - 1), 0);
    model.back_selected = field<bool>(page, 0xE0);
    model.selected = model.back_selected || row > static_cast<int>(model.rows.size()) ? -1 : row - 1;

    const auto style = current_style();
    model.hints.clear();
    if (!model.rows.empty()) {
        model.hints.push_back(make_hint(style, action::select, TEXT_SELECT));
    }
    model.hints.push_back(make_hint(style, action::back, TEXT_BACK));

    // An opened message is shown by the text box of the pause menu, which is the first menu of the system.
    auto &question = model.question;
    question.dialog = field<bool>(page, 0xF4);
    if (question.dialog) {
        auto *box = field<void **>(system, 0x04)[0];
        auto *title = box != nullptr ? field<void *>(box, 0x78) : nullptr;
        auto *body = box != nullptr ? field<void *>(box, 0x80) : nullptr;
        auto *button = box != nullptr ? field<void *>(box, 0x8C) : nullptr;
        if (title == nullptr || body == nullptr || button == nullptr) {
            return false;
        }

        question.dialog_title = text_of(title);
        question.dialog_text = message(body);
        question.buttons[0] = upper(text_of(button));
        question.selected_button = 0;
        question.dialog_hints = {make_hint(style, action::select, TEXT_SELECT)};
    }
    return true;
}

void __fastcall messages_draw(void *page, void *)
{
    draw_menu(page, MESSAGES_DRAW, read_messages, render_messages, g_messages_waiting);
}

int __fastcall hit_message(void *cursor, void *, void **texts, int count, int right, int start, int left)
{
    return recent(g_messages_drawn) ? find_entry(cursor, g_messages_areas, start, std::min(count, menu_view::MESSAGE_ROWS))
                                    : reinterpret_cast<hit_text_t>(HIT_TEXT)(cursor, nullptr, texts, count, right, start, left);
}

// 0 = "back"
int __fastcall hit_messages_back(void *cursor, void *)
{
    if (!recent(g_messages_drawn)) {
        return reinterpret_cast<hit_area_t>(HIT_AREA)(cursor, nullptr);
    }
    return find_entry(cursor, g_messages_areas, menu_view::MESSAGE_ROWS, menu_view::MESSAGE_ROWS + 1) < 0 ? -1 : 0;
}

// Scroll bar: 0 = handle (is not dragged in the new look), 1 = up, 2 = down
int __fastcall hit_scrollbar(void *cursor, void *, void *handle, void *up, void *down)
{
    if (!recent(g_messages_drawn)) {
        using hit_t = int(__fastcall *)(void *, void *, void *, void *, void *);
        return reinterpret_cast<hit_t>(0x00581F00)(cursor, nullptr, handle, up, down);
    }

    float x = 0.0f;
    float y = 0.0f;
    if (cursor_position(cursor, g_messages_areas, x, y)) {
        for (int i = 0; i < 2; ++i) {
            if (g_messages_areas.choices[i].contains(x, y)) {
                return i + 1;
            }
        }
    }
    return SCROLLED_NOTHING;
}

// OK button of the text box, only called by the message log
int __fastcall hit_message_button(void *cursor, void *, void **texts, int count, int right, int start, int left)
{
    if (!recent(g_messages_drawn)) {
        return reinterpret_cast<hit_text_t>(HIT_TEXT)(cursor, nullptr, texts, count, right, start, left);
    }

    float x = 0.0f;
    float y = 0.0f;
    return cursor_position(cursor, g_messages_areas, x, y) && g_messages_areas.buttons[0].contains(x, y) ? 0 : -1;
}

//------------------------------------------------------------------------------------------ main menu

constexpr uintptr_t LOAD_DRAW = 0x00613C10;
constexpr uintptr_t QUESTION_DRAW = 0x00613280;

bool read_load_page(void *page)
{
    const int selected = field<int16_t>(page, 0xDC);
    auto *title = field<void *>(page, 0xC0);
    if (title == nullptr || selected < 0 || selected >= 2 * SLOTS) {
        return false;
    }
    for (size_t i = 0; i < 2 * SLOTS; ++i) {
        if (field<void *>(page, 0xC4 + i * 4) == nullptr) {
            return false;
        }
    }

    begin_model(page);
    auto &model = g_model;
    model.main_menu = true;
    model.title = upper(text_of(title));
    model.selected = selected / 2;
    for (size_t i = 0; i < SLOTS; ++i) {
        model.slots.push_back({upper(text_of(field<void *>(page, 0xC4 + i * 8))),
                               upper(text_of(field<void *>(page, 0xC8 + i * 8))), field<bool>(page, 0x124 + i * 0x24)});
    }
    return true;
}

void __fastcall load_draw(void *page, void *)
{
    draw_menu(page, LOAD_DRAW, read_load_page, render_page, g_waiting);
}

// Six texts, name and details of each slot. The caller takes both.
int __fastcall hit_load_slot(void *cursor, void *, void **texts, int count, int right, int start, int left)
{
    if (!is_current(reinterpret_cast<uint8_t *>(texts) - 0xC4)) {
        return reinterpret_cast<hit_text_t>(HIT_TEXT)(cursor, nullptr, texts, count, right, start, left);
    }

    const int slot = find_entry(cursor, g_areas, 0, SLOTS);
    return slot < 0 ? -1 : slot * 2;
}

constexpr size_t QUESTION_SELECTED = 0x100;
std::vector<int> g_choices;  // numbers of the answers in the picture

bool read_question_page(void *page)
{
    auto *body = field<void *>(page, 0xEC);
    auto *opening = field<void *>(page, 0xB8);
    if (body == nullptr || opening == nullptr) {
        return false;
    }

    begin_model(page);
    auto &model = g_model;
    model.main_menu = true;

    // Same condition as in the original
    const int state = field<int>(page, 0x108);
    const int phase = field<int>(page, 0x11C);
    if (state < 6 || field<bool>(opening, 0x2D) || phase < 4 || phase > 7) {
        return true;
    }

    auto &question = model.question;
    question.dialog_text = message(body);
    question.selected_choice = -1;
    g_choices.clear();
    const int selected = field<int>(page, QUESTION_SELECTED);
    for (int i = 0; i < 3; ++i) {
        auto *answer = field<void *>(page, 0xD4 + static_cast<size_t>(i) * 4);
        if (answer == nullptr) {
            return false;
        }
        if (auto string = upper(text_of(answer)); !string.empty() && is_shown(answer)) {
            if (i == selected) {
                question.selected_choice = static_cast<int>(question.choices.size());
            }
            question.choices.push_back(std::move(string));
            g_choices.push_back(i);
        }
    }

    question.dialog = !question.dialog_text.empty() || !question.choices.empty();
    // This page has no way back (0x00613270 does nothing), only its answers.
    question.dialog_hints.clear();
    if (!question.choices.empty()) {
        question.dialog_hints.push_back(make_hint(current_style(), action::select, TEXT_SELECT));
    }
    return true;
}

// The original only knows one place, which confirms the selected answer (0). Here the first click selects an answer,
// a click on the selected one confirms it.
int __fastcall hit_choice(void *cursor, void *)
{
    if (!recent(g_drawn) || !g_model.question.dialog || g_model.question.choices.empty()) {
        return reinterpret_cast<hit_area_t>(HIT_AREA)(cursor, nullptr);
    }

    float x = 0.0f;
    float y = 0.0f;
    if (cursor_position(cursor, g_areas, x, y)) {
        for (size_t i = 0; i < g_choices.size() && i < std::size(g_areas.choices); ++i) {
            if (g_areas.choices[i].contains(x, y)) {
                if (static_cast<int>(i) == g_model.question.selected_choice) {
                    return 0;
                }
                field<int>(g_page, QUESTION_SELECTED + 4) = field<int>(g_page, QUESTION_SELECTED);
                field<int>(g_page, QUESTION_SELECTED) = g_choices[i];
                return -1;
            }
        }
    }
    return -1;
}

void __fastcall question_draw(void *page, void *)
{
    draw_menu(page, QUESTION_DRAW, read_question_page, render_page, g_waiting);
}

//----------------------------------------------------------------------------------- name of a new profile

// The page "Create new profile" (texts and pictures mm_newname_...). Its pictures are made for 4:3 and leave a part of
// a wide screen black.
constexpr uintptr_t NAME_DRAW = 0x00613D60;
constexpr size_t NAME_STRING = 0xEC;      // characters
constexpr size_t NAME_LENGTH = 0xE8;
constexpr size_t NAME_SELECTED = 0x138;
constexpr size_t NAME_ACCEPTED = 0x13A;   // moves out
constexpr size_t NAME_LEFT = 0x13B;
constexpr size_t NAME_ON_UP = 0x3C;       // vtable
constexpr size_t NAME_ON_DOWN = 0x40;

menu_view::name_model g_name;
menu_view::animation g_name_animation;
menu_view::areas g_name_areas;
double g_name_drawn = -10.0;
bool g_name_waiting = false;
void *g_name_page = nullptr;

void render_name(unsigned int *&, void *)
{
    if (!g_name_waiting) {
        return;
    }

    g_name_waiting = false;
    render([](float width, float height) {
        const double now = seconds();
        menu_view::draw_name(g_name, g_options, g_name_animation, g_name_areas, width, height, now);
        g_name_drawn = now;
        page_drawn(g_name_areas);
    });
}

// Same condition as in the original (0x006248C0): only there the way back leads somewhere
bool name_has_way_back(void *page)
{
    auto *system = field<void *>(page, 0x140);
    auto **menus = system != nullptr ? field<void **>(system, 0x04) : nullptr;
    return menus != nullptr && menus[2] != nullptr && field<int>(menus[2], 0x108) == 2;
}

bool read_name(void *page)
{
    auto *title = field<void *>(page, 0x124);
    auto *accept = field<void *>(page, 0x144);
    const auto *name = field<const char *>(page, NAME_STRING);
    const int length = field<int>(page, NAME_LENGTH);
    const int selected = field<int16_t>(page, NAME_SELECTED);
    if (title == nullptr || accept == nullptr || name == nullptr || selected < 0 || selected >= menu_view::NAME_LETTERS) {
        return false;
    }

    auto &model = g_name;
    g_name_page = page;
    model.title = upper(text_of(title));
    model.accept = upper(text_of(accept));
    model.selected = selected;
    model.open = !field<bool>(page, NAME_ACCEPTED) && !field<bool>(page, NAME_LEFT);
    for (int i = 0; i < menu_view::NAME_LETTERS; ++i) {
        const char letter[2]{i < length ? name[i] : '\0', '\0'};
        model.letters[i] = to_wide(letter);
    }

    const auto style = current_style();
    model.hints = {make_hint(style, action::select, TEXT_SELECT)};
    if (name_has_way_back(page)) {
        model.hints.push_back(make_hint(style, action::back, TEXT_BACK));
    }
    return true;
}

void __fastcall name_draw(void *page, void *)
{
    draw_menu(page, NAME_DRAW, read_name, render_name, g_name_waiting);
}

bool name_pointer(void *cursor, float &x, float &y)
{
    return cursor_position(cursor, g_name_areas, x, y);
}

// Movement: only the button is marked by the original
int __fastcall hit_name_accept(void *cursor, void *)
{
    if (!recent(g_name_drawn)) {
        return reinterpret_cast<hit_area_t>(HIT_AREA)(cursor, nullptr);
    }

    float x = 0.0f;
    float y = 0.0f;
    return name_pointer(cursor, x, y) && g_name_areas.buttons[0].contains(x, y) ? 0 : -1;
}

// Click: 0 accepts the name. Letters and arrows are new, the original has them on the keys only.
int __fastcall click_name(void *cursor, void *edx)
{
    if (!recent(g_name_drawn) || g_name_page == nullptr) {
        return hit_name_accept(cursor, edx);
    }

    float x = 0.0f;
    float y = 0.0f;
    if (!g_name.open || !name_pointer(cursor, x, y)) {
        return -1;
    }
    if (g_name_areas.buttons[0].contains(x, y)) {
        return 0;
    }
    for (int i = 0; i < 2; ++i) {
        if (g_name_areas.choices[i].contains(x, y)) {
            using event_t = void(__fastcall *)(void *, void *, int);
            const auto table = field<uint32_t>(g_name_page, 0);
            reinterpret_cast<event_t>(get_vfunc(table, i == 0 ? NAME_ON_UP : NAME_ON_DOWN))(g_name_page, nullptr, 0);
            return -1;
        }
    }
    for (int i = 0; i < menu_view::NAME_LETTERS; ++i) {
        if (g_name_areas.entries[i].contains(x, y)) {
            field<int16_t>(g_name_page, NAME_SELECTED) = static_cast<int16_t>(i);
            break;
        }
    }
    return -1;
}

void install_messages()
{
    if (modern_ini::get_int(SECTION, "MessageSkin", 1) != 0 &&
        install("message log", {{0x008943F0, MESSAGES_DRAW, messages_draw}},
                {{0x0062046A, HIT_TEXT, address_of(hit_message)},
                 {0x00620506, HIT_TEXT, address_of(hit_message)},
                 {0x0062047E, HIT_AREA, address_of(hit_messages_back)},
                 {0x00620576, HIT_AREA, address_of(hit_messages_back)},
                 {0x00620442, 0x00581F00, address_of(hit_scrollbar)},
                 {0x0060DC8B, HIT_TEXT, address_of(hit_message_button)}})) {
        install_cursor();
    }
}

}  // namespace

void menu_skin_pages()
{
    install_messages();
    if (modern_ini::get_int(SECTION, "SaveSkin", 1) == 0) {
        return;
    }

    bool any = install("saving and loading, pause menu", {{0x008942C8, PAUSE_DRAW, pause_draw}},
                       {{0x0062BDE2, HIT_TEXT, address_of(hit_slot)},
                        {0x0062BEC3, HIT_TEXT, address_of(hit_slot)},
                        {0x0062BE43, HIT_TEXT, address_of(hit_answer)},
                        {0x0062BF49, HIT_TEXT, address_of(hit_answer)}});
    any |= install("loading, main menu", {{0x008947C0, LOAD_DRAW, load_draw}, {0x00895928, QUESTION_DRAW, question_draw}},
                   {{0x00624120, HIT_TEXT, address_of(hit_load_slot)},
                    {0x0062417D, HIT_TEXT, address_of(hit_load_slot)},
                    {0x006138C9, HIT_AREA, address_of(hit_choice)}});
    any |= install("new profile, main menu", {{0x008957A8, NAME_DRAW, name_draw}},
                   {{0x00613E9B, HIT_AREA, address_of(hit_name_accept)}, {0x00613F7D, HIT_AREA, address_of(click_name)}});
    if (any) {
        install_cursor();
    }
}
