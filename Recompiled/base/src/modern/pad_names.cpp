#include "pad_names.h"

#include "controller.h"
#include "language.h"
#include "menu_shared.h"

#include <cctype>
#include <cstring>

namespace {

struct button_info {
    const char *button;
    language::phrase sony;
    language::phrase xbox;
    language::phrase nintendo;
};

constexpr button_info BUTTONS[]{
    {"cross", buttons::CROSS, same_words<"A">, same_words<"B">},
    {"circle", buttons::CIRCLE, same_words<"B">, same_words<"A">},
    {"square", buttons::SQUARE, same_words<"X">, same_words<"Y">},
    {"triangle", buttons::TRIANGLE, same_words<"Y">, same_words<"X">},
    {"l1", same_words<"L1">, same_words<"LB">, same_words<"L">},
    {"r1", same_words<"R1">, same_words<"RB">, same_words<"R">},
    {"l2", same_words<"L2">, same_words<"LT">, same_words<"ZL">},
    {"r2", same_words<"R2">, same_words<"RT">, same_words<"ZR">},
    {"l3", same_words<"L3">, same_words<"LS">, same_words<"LS">},
    {"r3", same_words<"R3">, same_words<"RS">, same_words<"RS">},
    {"options", same_words<"OPTIONS">, same_words<"MENU">, same_words<"PLUS">},
    {"create", same_words<"CREATE">, same_words<"VIEW">, same_words<"MINUS">},
    {"dpad_up", buttons::UP, buttons::UP, buttons::UP},
    {"dpad_down", buttons::DOWN, buttons::DOWN, buttons::DOWN},
    {"dpad_left", buttons::LEFT, buttons::LEFT, buttons::LEFT},
    {"dpad_right", buttons::RIGHT, buttons::RIGHT, buttons::RIGHT},
    {"touchpad", buttons::TOUCHPAD, buttons::TOUCHPAD, same_words<"CAPTURE">},
    {"ps", same_words<"PS">, same_words<"GUIDE">, same_words<"HOME">},
};

void replace_all(std::string &text, const std::string &from, const std::string &to)
{
    for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) {
        text.replace(at, from.size(), to);
    }
}

}  // namespace

const char *pad_button_name(const char *button, pad_style style)
{
    for (const auto &info : BUTTONS) {
        if (std::strcmp(info.button, button) != 0) {
            continue;
        }

        switch (style) {
        case pad_style::xbox:
            return info.xbox.get();
        case pad_style::nintendo:
            // Buttons by name: the same letters as on the Xbox pad
            return gamepad_nintendo_labels() && info.nintendo.get()[1] == '\0' && std::strchr("ABXY", *info.nintendo.get()) != nullptr
                       ? info.xbox.get()
                       : info.nintendo.get();
        case pad_style::dualshock4:
            return std::strcmp(button, "create") == 0 ? "SHARE" : info.sony.get();
        default:
            return info.sony.get();
        }
    }

    static std::string s_other;
    s_other = button;
    for (auto &c : s_other) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }

    return s_other.c_str();
}

std::string pad_hint(const std::string &text, pad_style style)
{
    if (style == pad_style::keyboard) {
        return text;
    }

    std::string result = text;
    static constexpr struct {
        const char *mark;
        const char *button;
    } PAIRS[]{{" / A", "cross"}, {" / B", "circle"}, {" / X", "square"}, {" / Y", "triangle"}};
    for (const auto &pair : PAIRS) {
        for (size_t at = 0; (at = result.find(pair.mark, at)) != std::string::npos;) {
            const size_t end = at + 4;
            if (end < result.size() && result[end] != ':' && result[end] != ' ') {
                at = end;
                continue;
            }

            // The PlayStation name in front of it stays as it is written.
            if (style == pad_style::dualsense || style == pad_style::dualshock4) {
                result.erase(at, 4);
                continue;
            }

            const size_t gap = result.rfind("  ", at);
            const size_t start = gap == std::string::npos ? 0 : gap + 2;
            const std::string name = pad_button_name(pair.button, style);
            result.replace(start, end - start, name);
            at = start + name.size();
        }
    }

    if (style == pad_style::xbox || style == pad_style::nintendo) {
        for (const char *button : {"l1", "r1", "l2", "r2", "l3", "r3"}) {
            replace_all(result, pad_button_name(button, pad_style::dualsense), pad_button_name(button, style));
        }
    }

    return result;
}

std::string pad_hint(const std::string &text)
{
    return pad_hint(text, menu_shared::current_style(true));
}
