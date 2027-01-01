#include "pad_bindings.h"

#include <algorithm>
#include <cctype>
#include <iterator>

namespace pad_bindings {

namespace {

struct source_info {
    const char *name;
    uint32_t source;
};

// PlayStation names first
constexpr source_info SOURCES[]{
    {"cross", PAD_CROSS},    {"circle", PAD_CIRCLE},  {"square", PAD_SQUARE},  {"triangle", PAD_TRIANGLE},
    {"l1", PAD_L1},          {"r1", PAD_R1},          {"l2", SOURCE_L2},       {"r2", SOURCE_R2},
    {"l3", PAD_L3},          {"r3", PAD_R3},          {"options", PAD_START},  {"create", PAD_BACK},
    {"dpad_up", PAD_UP},     {"dpad_down", PAD_DOWN}, {"dpad_left", PAD_LEFT}, {"dpad_right", PAD_RIGHT},
    {"touchpad", PAD_TOUCH}, {"ps", PAD_GUIDE},       {"a", PAD_CROSS},        {"b", PAD_CIRCLE},
    {"x", PAD_SQUARE},       {"y", PAD_TRIANGLE},     {"lb", PAD_L1},          {"rb", PAD_R1},
    {"lt", SOURCE_L2},       {"rt", SOURCE_R2},       {"ls", PAD_L3},          {"rs", PAD_R3},
    {"start", PAD_START},    {"back", PAD_BACK},      {"share", PAD_BACK},
};

struct action_info {
    const char *key;
    const char *classic;
    const char *modern;
};

// Modern: circle dodges, so grabbing moves to L1 and walls are held without a button (wall_stick.cpp). The right shoulder
// button shoots webs, L2 as well because L2 + R2 pulls him to a point.
constexpr action_info ACTIONS[ACTION_COUNT]{
    {"Jump", "cross", "cross"},
    {"StickToWalls", "circle", "l1"},
    {"Punch", "square", "square"},
    {"Kick", "triangle", "triangle"},
    {"WebShoot", "l2", "r1, l2"},
    {"WebSwing", "r2", "r2"},
    {"CameraLockL", "l1", "none"},
    {"CameraLockR", "none", "none"},
    {"Pause", "options", "options"},
    {"BackButton", "create", "create, touchpad"},
    {"L3", "l3", "l3"},
    {"CameraCenter", "r3", "r3"},
    {"DPadUp", "dpad_up", "dpad_up"},
    {"DPadDown", "dpad_down", "dpad_down"},
    {"DPadLeft", "dpad_left", "dpad_left"},
    {"DPadRight", "dpad_right", "dpad_right"},
    {"Dodge", "r1", "circle"},
};

bool contains(const sources_t &sources, uint32_t source)
{
    return std::find(sources.begin(), sources.end(), source) != sources.end();
}

table_t build(bool modern)
{
    table_t table;
    for (int i = 0; i < ACTION_COUNT; ++i) {
        table.of[i] = parse(modern ? ACTIONS[i].modern : ACTIONS[i].classic);
    }

    return table;
}

}  // namespace

const char *action_key(int action)
{
    return action >= 0 && action < ACTION_COUNT ? ACTIONS[action].key : nullptr;
}

int find_action(const std::string &key)
{
    const auto *found = std::find_if(std::begin(ACTIONS), std::end(ACTIONS), [&](const auto &a) { return key == a.key; });
    return found != std::end(ACTIONS) ? static_cast<int>(found - ACTIONS) : -1;
}

uint32_t find_source(const std::string &name)
{
    const auto *found = std::find_if(std::begin(SOURCES), std::end(SOURCES), [&](const auto &s) { return name == s.name; });
    return found != std::end(SOURCES) ? found->source : 0;
}

const char *source_name(uint32_t source)
{
    const auto *found =
        std::find_if(std::begin(SOURCES), std::end(SOURCES), [&](const auto &s) { return source == s.source; });
    return found != std::end(SOURCES) ? found->name : nullptr;
}

uint32_t mask_of(const sources_t &sources)
{
    uint32_t mask = 0;
    for (const auto source : sources) {
        mask |= source;
    }

    return mask;
}

sources_t parse(const std::string &text, std::string *unknown)
{
    sources_t result;
    std::string name;
    for (const char c : text + ",") {
        if (c != ',') {
            if (c != ' ' && c != '\t') {
                name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }

            continue;
        }

        if (const auto source = find_source(name); source != 0) {
            if (!contains(result, source)) {
                result.push_back(source);
            }
        } else if (!name.empty() && name != "none" && unknown != nullptr) {
            *unknown += (unknown->empty() ? "" : ", ") + name;
        }

        name.clear();
    }

    return result;
}

std::string format(const sources_t &sources)
{
    std::string result;
    for (const auto source : sources) {
        if (const char *name = source_name(source); name != nullptr) {
            result += (result.empty() ? "" : ", ") + std::string{name};
        }
    }

    return result.empty() ? "none" : result;
}

const table_t &preset(layout_t layout)
{
    static const table_t s_classic = build(false);
    static const table_t s_modern = build(true);
    return layout == layout_t::modern ? s_modern : s_classic;
}

std::vector<int> conflicts(const table_t &table, int action, uint32_t source)
{
    std::vector<int> result;
    for (int i = 0; i < ACTION_COUNT; ++i) {
        if (i != action && contains(table.of[i], source)) {
            result.push_back(i);
        }
    }

    return result;
}

bool assign(table_t &table, int action, size_t slot, uint32_t source, on_conflict mode)
{
    if (action < 0 || action >= ACTION_COUNT || source_name(source) == nullptr) {
        return false;
    }

    table_t result = table;
    auto &own = result.of[action];
    slot = std::min(slot, own.size());
    const uint32_t replaced = slot < own.size() ? own[slot] : 0;

    // Already on another place of the same action: both change places.
    if (const auto twin = std::find(own.begin(), own.end(), source); twin != own.end()) {
        if (replaced != 0) {
            *twin = replaced;
            own[slot] = source;
        }

        table = result;
        return true;
    }

    if (replaced != 0) {
        own[slot] = source;
    } else {
        own.push_back(source);
    }

    if (mode != on_conflict::share) {
        bool given = false;
        for (const int other : conflicts(result, action, source)) {
            auto &list = result.of[other];
            const auto place = std::find(list.begin(), list.end(), source);
            if (mode == on_conflict::swap && replaced != 0 && !given && !contains(list, replaced)) {
                *place = replaced;
                given = true;
            } else {
                list.erase(place);
            }
        }
    }

    if (result.of[ACTION_PAUSE].empty()) {
        return false;
    }

    table = result;
    return true;
}

bool remove(table_t &table, int action, size_t slot)
{
    if (action < 0 || action >= ACTION_COUNT || slot >= table.of[action].size() ||
        (action == ACTION_PAUSE && table.of[action].size() == 1)) {
        return false;
    }

    table.of[action].erase(table.of[action].begin() + static_cast<std::ptrdiff_t>(slot));
    return true;
}

void capture::start(double now, double timeout)
{
    m_state = state::waiting;
    m_released = false;
    m_block = true;
    m_source = 0;
    m_end = now + timeout;
}

void capture::cancel()
{
    if (m_state == state::waiting) {
        m_state = state::cancelled;
    }
}

bool capture::step(uint32_t sources, double now)
{
    if (m_state == state::waiting) {
        if (now >= m_end) {
            m_state = state::cancelled;
        } else if (sources == 0) {
            m_released = true;
        } else if (m_released) {
            for (uint32_t bit = 1; bit != 0 && m_source == 0; bit <<= 1) {
                if ((sources & bit) != 0 && source_name(bit) != nullptr) {
                    m_source = bit;
                    m_state = state::done;
                }
            }
        }

        return true;
    }

    // The menu must not react to the button that was just chosen.
    const bool blocked = m_block;
    m_block = m_block && sources != 0;
    return blocked;
}

}  // namespace pad_bindings
