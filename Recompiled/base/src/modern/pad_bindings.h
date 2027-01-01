#pragma once

#include "pad_reports.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Which button does what: names, layouts, conflicts. No dependency on the game or Windows, so it can be tested on its own.
// Menus use the functions of controller.h, which apply and store the result.
namespace pad_bindings {

// The triggers, all other sources are a pad_button.
inline constexpr uint32_t SOURCE_L2 = 1u << 30;
inline constexpr uint32_t SOURCE_R2 = 1u << 31;

enum action_t {
    ACTION_JUMP,
    ACTION_STICK_TO_WALLS,  // also grab, throw, use
    ACTION_PUNCH,
    ACTION_KICK,
    ACTION_WEB_SHOOT,
    ACTION_WEB_SWING,
    ACTION_CAMERA_LOCK_L,
    ACTION_CAMERA_LOCK_R,
    ACTION_PAUSE,
    ACTION_BACK,
    ACTION_L3,
    ACTION_CAMERA_CENTER,
    ACTION_DPAD_UP,
    ACTION_DPAD_DOWN,
    ACTION_DPAD_LEFT,
    ACTION_DPAD_RIGHT,
    ACTION_DODGE,  // not in the original
    ACTION_COUNT
};

// classic: as in the original, modern: as in present-day games of this kind, custom: the lines of usm_modern.ini
enum class layout_t { classic, modern, custom };

using sources_t = std::vector<uint32_t>;  // the first one is shown in hints

struct table_t {
    sources_t of[ACTION_COUNT];

    bool operator==(const table_t &) const = default;
};

const char *action_key(int action);             // "Jump", as in usm_modern.ini
int find_action(const std::string &key);        // -1 = unknown
uint32_t find_source(const std::string &name);  // "cross", "l2", also Xbox names. 0 = unknown
const char *source_name(uint32_t source);       // PlayStation name, nullptr = not a single button
uint32_t mask_of(const sources_t &sources);

// "r1, l2" or "none"; unknown names are collected in unknown (may be null)
sources_t parse(const std::string &text, std::string *unknown = nullptr);
std::string format(const sources_t &sources);

const table_t &preset(layout_t layout);  // classic or modern

// Other actions that already use the button
std::vector<int> conflicts(const table_t &table, int action, uint32_t source);

enum class on_conflict {
    swap,   // the other action gets the button that is replaced here
    take,   // the other action loses it
    share,  // both keep it
};

// Puts the source at the place slot (0 = main button, 1 = second one, ...). The pause button cannot be lost.
// False = not possible, nothing changed.
bool assign(table_t &table, int action, size_t slot, uint32_t source, on_conflict mode);
bool remove(table_t &table, int action, size_t slot);

// "Press the button for ...": waits until everything is let go, then for the first button.
class capture
{
public:
    enum class state { off, waiting, done, cancelled };

    void start(double now, double timeout);
    void cancel();

    // Buttons of the pad. True = the game must not see them.
    bool step(uint32_t sources, double now);

    state current() const { return m_state; }
    uint32_t source() const { return m_source; }

private:
    state m_state = state::off;
    bool m_released = false;
    bool m_block = false;
    uint32_t m_source = 0;
    double m_end = 0.0;
};

}  // namespace pad_bindings
