#include "controller_menu.h"

#include "controller.h"
#include "controller_ini.h"
#include "language.h"
#include "log.h"
#include "utility.h"
#include "variable.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>

// Same technique as look_menu.cpp and difficulty.cpp: the dialog is built anew every time it opens and deletes its rows.
// All changed calls keep what other modules have put there.

namespace {

struct item_list {
    int allocator;
    void **begin;
    void **end;
    void **capacity;
};
static_assert(sizeof(item_list) == 0x10);

using callback_t = void(__cdecl *)(void *item, int message, void *user);
using add_t = void(__fastcall *)(item_list *list, void *, void **row);
using sound_t = void *(__cdecl *)(void *result, uint32_t name, uint32_t volume, uint32_t pitch);

constexpr size_t ITEM_SIZE = 0xB0;
constexpr size_t ITEM_DIALOG = 0x1C;
constexpr size_t ITEM_CALLBACK = 0x48;
constexpr size_t ITEM_USER = 0x4C;
constexpr size_t ITEM_VISIBLE = 0x51;
constexpr size_t ITEM_SELECTED = 0xAC;
constexpr int MESSAGE_CLICK = 2;
constexpr int UNUSED_SELECTOR_ID = 0x18;  // steps to the next value with a sound, has no setting of the game

constexpr uint32_t ADD_CALL = 0x005A94CE;  // adds the last row of the tab
constexpr uint32_t LEFT_CALL = 0x005B73AA;
constexpr uint32_t RIGHT_CALL = 0x005B74A3;

item_list &control_items = var<item_list>(0x00966FD4);
item_list &control_selectable = var<item_list>(0x0096600C);

enum row_t { ROW_X, ROW_Y, ROW_VIBRATION, ROW_COUNT };

constexpr float STRENGTHS[]{0.0f, 0.5f, 1.0f, 1.6f, 2.5f};
constexpr int STRENGTH_COUNT = static_cast<int>(std::size(STRENGTHS));

void *g_items[ROW_COUNT]{};
add_t g_next_add = nullptr;
sound_t g_next_left = nullptr;
sound_t g_next_right = nullptr;

template <typename T>
T &part(void *item, size_t offset)
{
    return *reinterpret_cast<T *>(static_cast<char *>(item) + offset);
}

template <typename... Args>
void call_virtual(void *item, size_t offset, Args... args)
{
    using function_t = void(__fastcall *)(void *, void *, Args...);
    reinterpret_cast<function_t>(part<void **>(item, 0)[offset / 4])(item, nullptr, args...);
}

int value_count(int row)
{
    return row == ROW_VIBRATION ? STRENGTH_COUNT : 2;
}

int current_value(int row)
{
    gamepad_options options;
    gamepad_get_options(options);
    if (row != ROW_VIBRATION) {
        return (row == ROW_X ? options.invert_x : options.invert_y) ? 1 : 0;
    }

    // The ini file may contain any number.
    const auto *nearest = std::min_element(std::begin(STRENGTHS), std::end(STRENGTHS), [&](float a, float b) {
        return std::abs(a - options.vibration) < std::abs(b - options.vibration);
    });
    return static_cast<int>(nearest - STRENGTHS);
}

void choose(int row, int value)
{
    gamepad_options options;
    gamepad_get_options(options);
    if (row == ROW_X) {
        options.invert_x = value != 0;
    } else if (row == ROW_Y) {
        options.invert_y = value != 0;
    } else {
        options.vibration = STRENGTHS[std::clamp(value, 0, STRENGTH_COUNT - 1)];
    }
    gamepad_set_options(options);
}

int row_of(const void *item)
{
    const auto *found = std::find(std::begin(g_items), std::end(g_items), item);
    return item != nullptr && found != std::end(g_items) ? static_cast<int>(found - g_items) : -1;
}

// Click with the mouse; the game itself goes to the next value.
void __cdecl on_item_event(void *item, int message, void *user)
{
    reinterpret_cast<callback_t>(0x005A4080)(item, message, user);
    if (const int row = row_of(item); row >= 0 && message == MESSAGE_CLICK && part<bool>(item, ITEM_VISIBLE)) {
        choose(row, part<int>(item, ITEM_SELECTED));
    }
}

void step_current(int direction)
{
    void *item = var<void *>(0x0096192C);
    const int row = row_of(item);
    if (row < 0 || !part<bool>(item, ITEM_VISIBLE) || var<item_list *>(0x00961928) != &control_selectable) {
        return;
    }

    const int count = value_count(row);
    const int value = (current_value(row) + direction + count) % count;
    using show_t = void(__fastcall *)(void *, void *, int);
    reinterpret_cast<show_t>(0x0059E4C0)(item, nullptr, value);
    choose(row, value);
}

void *__cdecl on_left(void *result, uint32_t name, uint32_t volume, uint32_t pitch)
{
    step_current(-1);
    return g_next_left(result, name, volume, pitch);
}

void *__cdecl on_right(void *result, uint32_t name, uint32_t volume, uint32_t pitch)
{
    step_current(1);
    return g_next_right(result, name, volume, pitch);
}

const char *label(int row)
{
    switch (row) {
    case ROW_X:
        return tr<"Controller: Invert left/right", "Manette : inverser gauche/droite", "Controller: links/rechts umkehren",
                  "Mando: invertir izquierda/derecha", "Controller: inverti sinistra/destra">();
    case ROW_Y:
        return tr<"Controller: Invert up/down", "Manette : inverser haut/bas", "Controller: oben/unten umkehren",
                  "Mando: invertir arriba/abajo", "Controller: inverti su/giù">();
    default:
        return tr<"Controller: Vibration", "Manette : vibrations", "Controller: Vibration", "Mando: vibración",
                  "Controller: vibrazione">();
    }
}

void *create_item(void *dialog, int row)
{
    const char *off = tr<"Off", "Non", "Aus", "No", "No">();
    const char *switches[]{off, tr<"On", "Oui", "An", "Sí", "Sì">()};
    const char *levels[]{off, tr<"Light", "Légère", "Leicht", "Suave", "Leggera">(), tr<"Normal", "Normale", "Normal", "Normal", "Normale">(),
                         tr<"Strong", "Forte", "Stark", "Fuerte", "Forte">(), tr<"Maximum", "Maximale", "Maximal", "Máxima", "Massima">()};
    static_assert(std::size(levels) == std::size(STRENGTHS));

    const auto allocate = reinterpret_cast<void *(__cdecl *)(size_t)>(0x00822046);
    const auto count = static_cast<size_t>(value_count(row));

    // Passed by value; the constructor frees the buffer with the delete of the game.
    item_list values{};
    values.begin = static_cast<void **>(allocate(count * sizeof(char *)));
    void *memory = allocate(ITEM_SIZE);
    if (values.begin == nullptr || memory == nullptr) {
        return nullptr;
    }

    std::memcpy(values.begin, row == ROW_VIBRATION ? levels : switches, count * sizeof(char *));
    values.end = values.begin + count;
    values.capacity = values.end;

    using constructor_t = void *(__fastcall *)(void *, void *, void *, int, const char *, item_list, int, int);
    void *item = reinterpret_cast<constructor_t>(0x005A3260)(memory, nullptr, dialog, UNUSED_SELECTOR_ID,
                                                             "data\\packs\\select_btn.dat", values, current_value(row), 0x32);
    call_virtual(item, 0x2C, label(row));
    call_virtual(item, 0x24, 0x13, 0x17C + 0x1E * row, 0x259, 0x1D);  // only without the new look of the options
    part<callback_t>(item, ITEM_CALLBACK) = on_item_event;
    part<void *>(item, ITEM_USER) = nullptr;
    call_virtual(item, 0x18, 0);
    call_virtual(item, 0x4C, 0);
    call_virtual(item, 0x34, 0xFFE6823Fu);
    call_virtual(item, 0x38, 0xFFE6D03Fu);
    call_virtual(item, 0x44, 1.25f, 1.25f);
    return item;
}

void __fastcall add_last_row(item_list *list, void *, void **row)
{
    g_next_add(list, nullptr, row);

    std::fill(std::begin(g_items), std::end(g_items), nullptr);
    void *camera_row = var<void *>(0x00961938);  // "invert camera" of the game, up and down
    if (camera_row == nullptr || list != &control_selectable) {
        return;
    }

    const auto push = reinterpret_cast<add_t>(0x005B6330);
    for (int i = 0; i < ROW_COUNT; ++i) {
        void *item = create_item(part<void *>(camera_row, ITEM_DIALOG), i);
        if (item == nullptr) {
            break;
        }

        g_items[i] = item;
        push(&control_items, nullptr, &item);
        push(list, nullptr, &item);
        // To the camera, after the rows that are there already
        auto **place = std::find(list->begin, list->end, camera_row);
        if (list->end - place > i + 2) {
            std::rotate(place + 1 + i, list->end - 1, list->end);
        }
    }
}

template <typename Function>
void chain(uint32_t address, Function hook, Function &next)
{
    int32_t distance;
    std::memcpy(&distance, reinterpret_cast<const void *>(address + 1), sizeof(distance));
    next = reinterpret_cast<Function>(address + 5 + static_cast<uint32_t>(distance));
    REDIRECT(static_cast<std::ptrdiff_t>(address), hook);
}

}  // namespace

void controller_menu_patch()
{
    gamepad_options options;
    if (!gamepad_get_options(options) || modern_ini::get_int("Controller", "MenuEntry", 1) == 0) {
        return;
    }

    static constexpr uint8_t BEFORE_ADD[]{0xB9, 0x0C, 0x60, 0x96, 0x00};  // mov ecx, the list
    bool known = modern_ini::bytes_match(0x005A94C5, BEFORE_ADD, sizeof(BEFORE_ADD));
    for (const uint32_t address : {ADD_CALL, LEFT_CALL, RIGHT_CALL}) {
        known = known && *reinterpret_cast<const uint8_t *>(address) == 0xE8;
    }
    if (!known) {
        sp_log("controller_menu: unexpected bytes, no rows in the options");
        return;
    }

    chain(ADD_CALL, &add_last_row, g_next_add);
    chain(LEFT_CALL, &on_left, g_next_left);
    chain(RIGHT_CALL, &on_right, g_next_right);
}
