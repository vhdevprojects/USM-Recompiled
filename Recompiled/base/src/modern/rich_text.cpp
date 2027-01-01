#include "rich_text.h"

#include "language.h"
#include "menu_shared.h"
#include "prompt_glyphs.h"

#include "ngl.h"
#include "ngl_font.h"
#include "utility.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <utility>

namespace rich_text {

namespace {

using menu_shared::field;

constexpr uint32_t MULTI_LINE_TEXT = 0x0087AE58;  // vtable
constexpr size_t TEXT_STRING = 0x24;              // characters of FEText
constexpr size_t TEXT_LINE_COUNT = 0x80;          // FEMultiLineText
constexpr size_t TEXT_LINES = 0x88;
constexpr size_t LINE_SIZE = 0x28;                // MultiLineString
constexpr size_t LINE_STRING = 0x18;
constexpr size_t LINE_BUTTONS = 0x20;             // pairs of character and pixel: start and end of each symbol
constexpr size_t LINE_BUTTON_COUNT = 0x24;
constexpr int MAX_LINES = 16;

constexpr float KEY_SIZE = 0.8f;  // letters on a key

bool same_text(const char *a, const char *b, size_t length)
{
    return _strnicmp(a, b, length) == 0;
}

// quoted: with both quotation marks. The names of the assigned keys lie in the table of 0x0060A4A0, with quotation
// marks as well.
bool is_key(const char *quoted, size_t length)
{
    if (length == 3) {
        return true;
    }

    for (uint32_t address = 0x00965C24; address <= 0x00965C58; address += 4) {
        const auto *name = var<const char *>(address);
        if (name != nullptr && std::strlen(name) == length && same_text(name, quoted, length)) {
            return true;
        }
    }

    for (const auto *button : buttons::ALL) {
        const char *name = button->get();
        if (std::strlen(name) + 2 == length && same_text(name, quoted + 1, length - 2)) {
            return true;
        }
    }

    // Fixed ones of the game and the pad buttons without a symbol (prompts.cpp)
    static constexpr const char *NAMES[] = {
        "SPACE", "ENTER", "RETURN", "ESC", "UP & DOWN", "LEFT & RIGHT", "D-PAD", "CROSS", "CIRCLE", "SQUARE", "TRIANGLE",
        "L1", "L2", "L3", "R1", "R2", "R3", "LB", "LT", "LS", "RB", "RT", "RS", "OPTIONS", "CREATE", "SHARE", "MENU", "VIEW",
        "UP", "DOWN", "LEFT", "RIGHT", "TOUCHPAD", "PS", "GUIDE", "ZL", "ZR", "PLUS", "MINUS", "CAPTURE", "HOME"};
    return std::any_of(std::begin(NAMES), std::end(NAMES), [quoted, length](const char *name) {
        return std::strlen(name) + 2 == length && same_text(name, quoted + 1, length - 2);
    });
}

bool make_symbol(piece &out, char glyph)
{
    // The symbols stay as they are until the text itself changes to the keyboard.
    static pad_style s_style = pad_style::keyboard;
    if (const auto style = menu_shared::current_style(); style != pad_style::keyboard) {
        s_style = style;
    }

    auto *original = var<nglFont *>(0x00937B10);
    auto *font = s_style != pad_style::keyboard && original != nullptr ? prompt_font(s_style, original) : nullptr;
    font = font != nullptr ? font : original;
    if (font == nullptr || font->field_24 == nullptr || font->field_24->DXTexture == nullptr || font->field_4C == nullptr) {
        return false;
    }

    const int index = static_cast<uint8_t>(glyph) - font->Header.FirstGlyph;
    if (index < 0 || index >= font->Header.NumGlyphs) {
        return false;
    }

    const auto &uv = font->field_4C[index];
    const float width = (uv.field_8 - uv.field_0) * static_cast<float>(font->field_24->m_width);
    const float height = (uv.field_C - uv.field_4) * static_cast<float>(font->field_24->m_height);
    if (width <= 0 || height <= 0) {
        return false;
    }

    out.kind = piece::symbol;
    out.texture = font->field_24->DXTexture;
    out.uv0 = {uv.field_0, uv.field_4};
    out.uv1 = {uv.field_8, uv.field_C};
    out.aspect = width / height;
    return true;
}

struct button_t {
    int16_t character;
    int16_t pixel;
};

// Adds the words of a line. space: there is one before the first word
void add_line(paragraph &out, const char *text, const button_t *buttons, int button_count, bool space)
{
    const int length = static_cast<int>(std::strlen(text));
    std::string word;
    const auto finish = [&]() {
        if (!word.empty()) {
            piece p;
            p.text = std::move(word);
            p.space = std::exchange(space, false);
            out.push_back(std::move(p));
            word.clear();
        }
    };

    for (int i = 0; i < length;) {
        const button_t *symbol = nullptr;
        for (int b = 0; b + 1 < button_count; b += 2) {
            if (buttons[b].character == i && buttons[b + 1].character > i) {
                symbol = &buttons[b];
            }
        }

        if (symbol != nullptr) {
            finish();
            for (; i < std::min<int>(symbol[1].character, length); ++i) {
                piece p;
                if (make_symbol(p, text[i])) {
                    p.space = std::exchange(space, false);
                    out.push_back(std::move(p));
                }
            }
            continue;
        }

        if (text[i] == '"') {
            const char *end = std::strchr(text + i + 1, '"');
            const auto quoted = end != nullptr ? static_cast<size_t>(end - text - i + 1) : 0;
            if (quoted > 2 && is_key(text + i, quoted)) {
                finish();
                piece p;
                p.kind = piece::key;
                p.text.assign(text + i + 1, quoted - 2);
                p.space = std::exchange(space, false);
                out.push_back(std::move(p));
                i += static_cast<int>(quoted);
                continue;
            }
        }

        if (static_cast<uint8_t>(text[i]) <= ' ') {
            finish();
            space = true;
        } else {
            word += text[i];
        }
        ++i;
    }
    finish();
}

bool ends_sentence(const paragraph &text)
{
    if (text.empty()) {
        return true;
    }

    const auto &last = text.back();
    return last.kind == piece::word && std::strchr(".!?:", last.text.back()) != nullptr;
}

float piece_width(const ui::canvas &canvas, const piece &p, float size)
{
    switch (p.kind) {
    case piece::key:
        return key_width(canvas, p.text, size);
    case piece::symbol:
        return size * 1.2f * p.aspect;
    default:
        return canvas.text_width(ui::FONT_TEXT, p.text.c_str(), size);
    }
}

}  // namespace

void refresh(void *element)
{
    const auto scene = var<uint32_t>(0x00971F00);
    if (element == nullptr || scene == 0) {
        return;
    }

    struct lists_t {
        uint32_t values[4];
    };
    auto &lists = *reinterpret_cast<lists_t *>(scene + 0x340);
    const lists_t saved = lists;
    using draw_t = void(__fastcall *)(void *, void *);
    reinterpret_cast<draw_t>(get_vfunc(field<uint32_t>(element, 0), 0x54))(element, nullptr);
    lists = saved;
}

std::vector<paragraph> read(void *element)
{
    std::vector<paragraph> result;
    if (element == nullptr) {
        return result;
    }

    if (field<uint32_t>(element, 0) != MULTI_LINE_TEXT) {
        result.emplace_back();
        if (const auto *text = field<const char *>(element, TEXT_STRING); text != nullptr) {
            add_line(result.back(), text, nullptr, 0, false);
        }
    } else if (auto *lines = field<uint8_t *>(element, TEXT_LINES); lines != nullptr) {
        const int count = std::clamp(field<int>(element, TEXT_LINE_COUNT), 0, MAX_LINES);
        for (int i = 0; i < count; ++i) {
            auto *line = lines + static_cast<size_t>(i) * LINE_SIZE;
            const auto *text = field<const char *>(line, LINE_STRING);
            const auto *buttons = field<const button_t *>(line, LINE_BUTTONS);
            if (text == nullptr) {
                continue;
            }

            paragraph words;
            add_line(words, text, buttons, buttons != nullptr ? field<int>(line, LINE_BUTTON_COUNT) : 0, false);
            if (words.empty() || result.empty() || ends_sentence(result.back())) {
                result.push_back(std::move(words));
            } else {
                words.front().space = true;
                auto &target = result.back();
                target.insert(target.end(), std::make_move_iterator(words.begin()), std::make_move_iterator(words.end()));
            }
        }
    }

    while (!result.empty() && result.back().empty()) {
        result.pop_back();
    }
    while (!result.empty() && result.front().empty()) {
        result.erase(result.begin());
    }
    return result;
}

bool pad_symbol(piece &out, char glyph)
{
    return make_symbol(out, glyph);
}

std::string plain(void *element)
{
    std::string result;
    for (const auto &part : read(element)) {
        for (const auto &p : part) {
            if (p.kind != piece::symbol) {
                result += (result.empty() || !p.space ? "" : " ") + p.text;
            }
        }
    }
    return result;
}

layout arrange(const ui::canvas &canvas, const std::vector<paragraph> &text, float size, float width)
{
    layout result;
    result.size = size;
    const float space = canvas.text_width(ui::FONT_TEXT, " ", size);
    for (const auto &part : text) {
        result.lines.emplace_back();
        for (size_t i = 0; i < part.size();) {
            // Pieces without a space between them stay together ("SPACE"!).
            size_t end = i + 1;
            float needed = piece_width(canvas, part[i], size);
            for (; end < part.size() && !part[end].space; ++end) {
                needed += piece_width(canvas, part[end], size);
            }

            auto *line = &result.lines.back();
            const bool gap = part[i].space && !line->items.empty();
            if (!line->items.empty() && line->width + (gap ? space : 0) + needed > width) {
                result.lines.emplace_back();
                line = &result.lines.back();
            } else if (gap) {
                line->width += space;
            }

            for (; i < end; ++i) {
                const float w = piece_width(canvas, part[i], size);
                line->items.push_back({part[i], line->width, w});
                line->width += w;
            }
            result.width = std::max(result.width, line->width);
        }
    }

    result.height = static_cast<float>(result.lines.size()) * size * LINE_HEIGHT;
    return result;
}

void draw_hint(ui::canvas &canvas, const std::string &hint, float x, float baseline, float size, float room, uint32_t color, float align)
{
    static constexpr struct {
        const char *end;
        char glyph;
    } BUTTONS[]{{" / A", '"'}, {" / B", '%'}, {" / X", '#'}, {" / Y", '$'}};
    paragraph words;
    const auto add_text = [&words](const std::string &text, bool space) {
        piece p;
        p.text = text;
        p.space = space;
        words.push_back(std::move(p));
    };
    const auto add_symbol = [&](char glyph, const char *name, bool space) {
        piece p;
        p.space = space;
        if (!pad_symbol(p, glyph)) {
            p.kind = piece::key;
            p.text = name;
        }
        words.push_back(std::move(p));
    };
    for (size_t at = 0; at < hint.size();) {
        const size_t gap = std::min(hint.find("     ", at), hint.size());
        const std::string part = hint.substr(at, gap - at);
        at = std::min(hint.find_first_not_of(' ', gap), hint.size());
        const size_t colon = part.find(':');
        if (!words.empty()) {
            add_text("  ", true);
        }
        if (colon == std::string::npos) {
            add_text(part, true);
            continue;
        }
        std::string keys = part.substr(0, colon);
        while (!keys.empty() && (keys.back() == ' ' || keys.back() == '\xA0')) {
            keys.pop_back();  // French
        }
        bool done = false;
        for (const auto &b : BUTTONS) {
            if (keys.size() > 4 && keys.compare(keys.size() - 4, 4, b.end) == 0) {
                add_symbol(b.glyph, b.end + 3, true);
                done = true;
            }
        }
        if (keys == "L1 / R1") {
            add_symbol('(', "L1", true);
            add_symbol('\'', "R1", true);
        } else if (!done) {
            for (size_t from = 0; from < keys.size();) {
                const size_t slash = std::min(keys.find(" / ", from), keys.size());
                piece p;
                p.kind = piece::key;
                p.text = keys.substr(from, slash - from);
                p.space = true;
                words.push_back(std::move(p));
                from = slash + 3;
            }
        }
        const size_t label = part.find_first_not_of(' ', colon + 1);
        if (label != std::string::npos) {
            add_text(part.substr(label), true);
        }
    }
    auto line = arrange(canvas, {words}, size, 100000);
    if (line.width > room && room > 0) {
        size *= room / line.width;
        line = arrange(canvas, {words}, size, 100000);
    }
    draw(canvas, line, x - line.width * align, baseline - size * (LINE_HEIGHT * 0.5f + 0.35f), color);
}

float key_width(const ui::canvas &canvas, const std::string &name, float size)
{
    return std::max(canvas.text_width(ui::FONT_TEXT, name.c_str(), size * KEY_SIZE) + size * 0.62f, size * 1.16f);
}

void draw_key(ui::canvas &canvas, const std::string &name, float x, float baseline, float size)
{
    const float gap = size * 0.12f;
    const float w = key_width(canvas, name, size) - gap * 2;
    const float h = size * 1.06f;
    const float top = baseline - size * 0.35f - h * 0.5f;
    canvas.box(x + gap + size * 0.07f, top + size * 0.09f, w, h, ui::TILT, ui::MAGENTA);
    canvas.box(x + gap, top, w, h, ui::TILT, ui::PAPER);
    canvas.frame(x + gap, top, w, h, ui::TILT, size * 0.08f, ui::INK);
    canvas.text(ui::FONT_TEXT, name.c_str(), x + gap + w * 0.5f, baseline - size * 0.35f + size * KEY_SIZE * 0.35f,
                size * KEY_SIZE, ui::INK, 0.5f);
}

void draw(ui::canvas &canvas, const layout &text, float x, float y, uint32_t color, float align)
{
    const float step = text.size * LINE_HEIGHT;
    float baseline = y + step * 0.5f + text.size * 0.35f;
    for (const auto &line : text.lines) {
        const float left = x - line.width * align;
        for (const auto &[what, offset, width] : line.items) {
            const float at = left + offset;
            if (what.kind == piece::key) {
                draw_key(canvas, what.text, at, baseline, text.size);
            } else if (what.kind == piece::symbol) {
                const float half = text.size * 0.6f;
                const float middle = baseline - text.size * 0.35f;
                canvas.image(what.texture, {{at, middle - half}, {at + width, middle - half}, {at, middle + half}, {at + width, middle + half}},
                             {what.uv0, {what.uv1.x, what.uv0.y}, {what.uv0.x, what.uv1.y}, what.uv1});
            } else {
                canvas.text(ui::FONT_TEXT, what.text.c_str(), at, baseline, text.size, color);
            }
        }
        baseline += step;
    }
}

}  // namespace rich_text
