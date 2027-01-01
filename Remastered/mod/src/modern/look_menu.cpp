#include "look_menu.h"

#include "controller_ini.h"
#include "language.h"
#include "log.h"
#include "render_choice.h"
#include "settings_reload.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <string>

// PROVISIONAL: value lives only in the ini. Replace both functions (or define
// MODERN_LOOK_HAS_STYLE_API) once look.cpp exports the value it renders with.

namespace {

// The options dialog (0x005A6D70) is built anew every time it opens; its destructor deletes all rows.
struct menu_item;

struct item_list {
    int allocator;
    void **begin;
    void **end;
    void **capacity;
};
static_assert(sizeof(item_list) == 0x10);

using item_callback = void(__cdecl *)(menu_item *item, int message, void *user);

// Selector row, 0xB0 bytes, constructor 0x005A3260.
struct menu_item {
    void **vtable;
    char field_4[0x18];
    void *dialog;  // 0x1C
    char field_20[0x28];
    item_callback callback;  // 0x48
    void *user;              // 0x4C
    char field_50;
    bool visible;  // 0x51
    char field_52[0x5A];
    int selected;  // 0xAC
};
static_assert(offsetof(menu_item, dialog) == 0x1C);
static_assert(offsetof(menu_item, callback) == 0x48);
static_assert(offsetof(menu_item, visible) == 0x51);
static_assert(offsetof(menu_item, selected) == 0xAC);
static_assert(sizeof(menu_item) == 0xB0);

constexpr int MESSAGE_CLICK = 2;
constexpr int STYLE_COUNT = render_choice::STYLE_LAST + 1;

// The event handler steps a row with id 0x18 to its next value and plays the click sound, but has no
// setting behind it. No row of the original dialog uses this id.
constexpr int UNUSED_SELECTOR_ID = 0x18;

item_list &video_items = var<item_list>(0x00967680);
item_list &video_selectable = var<item_list>(0x00966D00);

menu_item *g_item = nullptr;

// Member functions of the game: __fastcall with an unused second argument equals __thiscall.
template <typename Ret = void, typename... Args>
Ret call_virtual(menu_item *item, size_t offset, Args... args)
{
    using func = Ret(__fastcall *)(menu_item *, void *, Args...);
    return reinterpret_cast<func>(item->vtable[offset / 4])(item, nullptr, args...);
}

void push_back(item_list &list, menu_item *item)
{
    using func = void(__fastcall *)(item_list *, void *, menu_item **);
    reinterpret_cast<func>(0x005B6330)(&list, nullptr, &item);
}

int chosen_style()
{
    return render_choice::remastered() ? render_choice::style() : 0;
}

void choose_style(int style)
{
    render_choice::choose_remastered(style != 0);
    if (style != 0) {
        render_choice::choose_style(style);
    }
    reload::look();
    render_choice::refresh();
}

void show_style(menu_item *item, int style)
{
    using func = void(__fastcall *)(menu_item *, void *, int);
    reinterpret_cast<func>(0x0059E4C0)(item, nullptr, style);
}

void __cdecl game_callback(menu_item *item, int message, void *user)
{
    reinterpret_cast<item_callback>(0x005A4080)(item, message, user);
}

// Mouse clicks arrive through the row, Enter and the gamepad through the redirected call in 0x005B7170.
void __cdecl on_item_event(menu_item *item, int message, void *user)
{
    const bool ours = item != nullptr && item == g_item && message == MESSAGE_CLICK && item->visible;
    if (ours) {
        show_style(item, chosen_style());  // F8 may have changed it meanwhile
    }

    game_callback(item, message, user);

    if (ours) {
        choose_style(item->selected);
    }
}

// The dialog only plays a sound on left/right for selector rows; ours is stepped as well.
void step_current(int direction)
{
    if (g_item == nullptr || var<menu_item *>(0x0096192C) != g_item || !g_item->visible ||
        var<item_list *>(0x00961928) != &video_selectable) {
        return;
    }

    const int style = (chosen_style() + direction + STYLE_COUNT) % STYLE_COUNT;
    show_style(g_item, style);
    choose_style(style);
}

// 0x0060B960: the second argument is a 4 byte string object owned by the callee, passed on bit by bit.
using play_sound = void *(__cdecl *)(void *result, uint32_t name, uint32_t volume, uint32_t pitch);

void *__cdecl on_left(void *result, uint32_t name, uint32_t volume, uint32_t pitch)
{
    step_current(-1);
    return reinterpret_cast<play_sound>(0x0060B960)(result, name, volume, pitch);
}

void *__cdecl on_right(void *result, uint32_t name, uint32_t volume, uint32_t pitch)
{
    step_current(1);
    return reinterpret_cast<play_sound>(0x0060B960)(result, name, volume, pitch);
}

const char *label()
{
    return tr<"Graphics Style", "Style graphique", "Grafikstil", "Estilo gráfico", "Stile grafico">();
}

menu_item *create_item(void *dialog)
{
    const char *const STYLES[STYLE_COUNT]{"Original", "Modern", "Spider-Verse", "Noir", tr<"Sixties", "Années 60", "Sechziger", "Años 60", "Anni 60">()};

    const auto allocate = reinterpret_cast<void *(__cdecl *)(size_t)>(0x00822046);

    // Passed by value; the constructor frees the buffer with the game's delete.
    item_list values{};
    values.begin = static_cast<void **>(allocate(sizeof(STYLES)));
    auto *memory = static_cast<menu_item *>(allocate(sizeof(menu_item)));
    if (values.begin == nullptr || memory == nullptr) {
        return nullptr;
    }

    std::memcpy(values.begin, STYLES, sizeof(STYLES));
    values.end = values.begin + STYLE_COUNT;
    values.capacity = values.end;

    using constructor = menu_item *(__fastcall *)(menu_item *, void *, void *, int, const char *, item_list, int, int);
    auto *item = reinterpret_cast<constructor>(0x005A3260)(
        memory, nullptr, dialog, UNUSED_SELECTOR_ID, "data\\packs\\select_btn.dat", values, chosen_style(), 0x32);

    // The row below OPT_CHROMEEFFECT, or its place if the game hides that row.
    const int y = var<bool>(0x00972AB0) ? 0x140 : 0x15E;

    call_virtual(item, 0x2C, label());
    call_virtual(item, 0x24, 0x13, y, 0x259, 0x1D);
    item->callback = on_item_event;
    item->user = nullptr;
    call_virtual(item, 0x18, 0);
    call_virtual(item, 0x4C, 0);
    call_virtual(item, 0x34, 0xFFE6823Fu);
    call_virtual(item, 0x38, 0xFFE6D03Fu);
    call_virtual(item, 0x44, 1.25f, 1.25f);
    return item;
}

// Replaces the call that appends OPT_DEFAULT to the selectable rows of the video tab.
void __fastcall add_default_row(item_list *list, void *, menu_item **default_row)
{
    g_item = nullptr;

    const auto *shadow_row = var<menu_item *>(0x00965BE4);
    if (shadow_row != nullptr) {
        g_item = create_item(shadow_row->dialog);
    }

    if (g_item != nullptr) {
        push_back(video_items, g_item);
        push_back(video_selectable, g_item);
    }

    push_back(*list, *default_row);
}

struct call_site {
    unsigned long address;
    unsigned char original[5];
};

}  // namespace

void modern_look_menu_patch()
{
    if (modern_ini::get_int("Look", "MenuEntry", 1) == 0) {
        return;
    }

    static constexpr call_site ADD_DEFAULT{0x005A94B6, {0xE8, 0x75, 0xCE, 0x00, 0x00}};
    static constexpr call_site CONFIRM{0x005B7225, {0xE8, 0x56, 0xCE, 0xFE, 0xFF}};
    static constexpr call_site LEFT{0x005B73AA, {0xE8, 0xB1, 0x45, 0x05, 0x00}};
    static constexpr call_site RIGHT{0x005B74A3, {0xE8, 0xB8, 0x44, 0x05, 0x00}};

    for (const auto *site : {&ADD_DEFAULT, &CONFIRM, &LEFT, &RIGHT}) {
        if (!modern_ini::bytes_match(site->address, site->original, sizeof(site->original))) {
            sp_log("look_menu: unexpected bytes at 0x%08lX, menu entry not installed", site->address);
            return;
        }
    }

    REDIRECT(ADD_DEFAULT.address, add_default_row);
    REDIRECT(CONFIRM.address, on_item_event);
    REDIRECT(LEFT.address, on_left);
    REDIRECT(RIGHT.address, on_right);
}
