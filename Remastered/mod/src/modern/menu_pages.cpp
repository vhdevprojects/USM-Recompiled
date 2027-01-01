// See menu_pages.h

#include "menu_pages.h"

#include "menu_canvas.h"
#include "menu_parts.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace menu_view {

namespace {

using namespace parts;

constexpr color HEADER = 0xFF241A4A;
constexpr color SOFT = 0xFFA9A3C4;  // texts that are not selected
constexpr float FLAT = 0.07f;       // tan 4 degrees, long rows

void flat_box(float x0, float y0, float x1, float y1, color c)
{
    const float shift = (y1 - y0) * 0.5f * FLAT;
    const point points[4]{{x0 + shift, y0}, {x1 + shift, y0}, {x1 - shift, y1}, {x0 - shift, y1}};
    polygon(nullptr, points, 4, c);
}

// Red area behind the selected row
void row_selection(const frame &f, float x0, float y0, float x1, float y1, float alpha)
{
    const float u = f.u;
    const float border = 4.0f * u;
    flat_box(x0 - 7.0f * u, y0 + 7.0f * u, x1 - 7.0f * u, y1 + 7.0f * u, fade(CYAN, alpha));
    flat_box(x0, y0, x1, y1, fade(INK, alpha));
    flat_box(x0 + border, y0 + border, x1 - border, y1 - border, fade(RED, alpha));

    const float step = 11.0f * u;
    const float right = x1 - 12.0f * u;
    const float left = right - std::min((x1 - x0) * 0.4f, 460.0f * u);
    for (float y = y0 + 11.0f * u; y < y1 - 8.0f * u; y += step) {
        const float shift = ((y0 + y1) * 0.5f - y) * FLAT;
        for (float x = right; x > left; x -= step) {
            dot(nullptr, x + shift, y, 3.7f * u, fade(RED_DARK, alpha * (x - left) / (right - left)));
        }
    }
}

enum class align { left, middle, right };

// Text of one line that fits into its place. y: middle of the capital letters.
float put(const std::wstring &string, float x, float y, float size, float room, face kind, color c, align place = align::left)
{
    float scale = 1.0f;
    const auto *image = fitting_text(string, size, room, kind, scale);
    if (image == nullptr) {
        return 0.0f;
    }

    const float width = image->width * scale;
    x -= place == align::left ? 0.0f : place == align::middle ? width * 0.5f : width;
    draw_text(image, x, y + static_cast<float>(image->size) * scale * CAP, scale, 0.0f, c);
    return width;
}

void arrow(float x, float y, float size, bool right, color c)
{
    const float d = right ? size : -size;
    const point points[3]{{x + d, y}, {x - d * 0.6f, y - size}, {x - d * 0.6f, y + size}};
    polygon(nullptr, points, 3, c);
}

void build_options_back(mesh &m, const frame &f)
{
    const float u = f.u;
    rectangle(&m, 0.0f, 0.0f, f.w, f.h, NIGHT);
    halftone(
        &m, 0.0f, f.h * 0.4f, f.w + 18.0f * u, f.h + 18.0f * u, 18.0f * u, NIGHT_DOTS,
        [&](float x, float y) { return (x / f.w - 0.35f) * 0.8f + (y / f.h - 0.75f) * 1.1f; }, no_limit);

    const float left = 248.0f * u;
    const float right = 202.0f * u;
    for (const auto &[offset, c] : {std::pair{20.0f, CYAN}, {13.0f, MAGENTA}, {5.0f, INK}, {0.0f, HEADER}}) {
        const float d = offset * u;
        const point points[4]{{-9.0f, -9.0f}, {f.w + 9.0f, -9.0f}, {f.w + 9.0f, right + d}, {-9.0f, left + d}};
        polygon(&m, points, 4, c);
    }

    const float start = f.w * 0.45f;
    halftone(
        &m, start, 0.0f, f.w + 16.0f * u, left, 16.0f * u, RED,
        [&](float x, float y) {
            const float bottom = mix(left, right, x / f.w) - y - 4.0f * u;
            return std::min((x - start) / (f.w - start) * 0.95f - 0.05f, bottom / (16.0f * u * 0.52f));
        },
        no_limit);
}

void draw_tabs(const options_model &model, const frame &f, options_areas &out)
{
    const float u = f.u;
    const float room = f.w - 2.0f * f.margin;
    float widths[3]{};
    float total = 0.0f;
    float size = 38.0f * u;
    for (int pass = 0; pass < 2; ++pass) {
        total = 0.0f;
        for (int i = 0; i < 3; ++i) {
            widths[i] = text_width(model.tabs[i], size, face::title) + 56.0f * u;
            total += widths[i] + 14.0f * u;
        }
        if (total <= room) {
            break;
        }
        size *= std::max((room - 210.0f * u) / (total - 210.0f * u), 0.4f);
    }

    const float y0 = 148.0f * u;
    const float y1 = 204.0f * u;
    float x = f.margin;
    for (int i = 0; i < 3; ++i) {
        const float right = x + widths[i];
        const bool active = i == model.tab;
        if (active) {
            const bool chosen = model.tabs_selected;
            if (chosen) {
                slanted_box(x - 7.0f * u, y0 + 6.0f * u, right - 7.0f * u, y1 + 6.0f * u, CYAN);
            }
            slanted_box(x, y0, right, y1, INK);
            slanted_box(x + 4.0f * u, y0 + 4.0f * u, right - 4.0f * u, y1 - 4.0f * u, chosen ? RED : PAPER);
        }

        put(model.tabs[i], (x + right) * 0.5f, (y0 + y1) * 0.5f, size, widths[i], face::title,
            !active ? SOFT : model.tabs_selected ? PAPER : INK, align::middle);
        out.tabs[i] = {x, y0 - 6.0f * u, right + 8.0f * u, y1 + 6.0f * u};
        x = right + 14.0f * u;
    }

    if (model.tabs_selected) {
        arrow(f.margin - 24.0f * u, (y0 + y1) * 0.5f, 10.0f * u, false, PAPER);
        arrow(x + 12.0f * u, (y0 + y1) * 0.5f, 10.0f * u, true, PAPER);
    }
}

void draw_row(const option_row &row, const frame &f, float x0, float y0, float x1, float height, float a, bool line,
              area &area_out, area &slider_out)
{
    const float u = f.u;
    const float middle = y0 + height * 0.5f;
    if (line) {
        rectangle(nullptr, x0, y0 + height - 1.0f * u, x1, y0 + height + 1.0f * u, fade(0x24F7F1E3, 1.0f - a));
    }
    if (a > 0.0f) {
        const float grow = std::min(7.0f * u, height * 0.09f);
        row_selection(f, x0, y0 - grow, mix(x0 + (x1 - x0) * 0.7f, x1, a), y0 + height + grow, a);
    }

    const color text_color = row.disabled ? MUTED : mix(0xFFE4DEEC, PAPER, a);
    const color value_color = row.disabled ? MUTED : a > 0.5f ? PAPER : SOFT;
    const float value_width = std::min(390.0f * u, (x1 - x0) * 0.42f);
    const float value_x1 = x1 - 28.0f * u;
    const float value_x0 = value_x1 - value_width;
    const bool has_value = row.slider || row.arrows || !row.value.empty();
    const float label_room = has_value ? value_x0 - x0 - 54.0f * u : x1 - x0 - 60.0f * u;
    // A slider with a value of its own needs both: the value goes behind the label.
    const float extra = row.slider && !row.value.empty() ? std::min(190.0f * u, label_room * 0.36f) : 0.0f;
    put(row.label, x0 + 30.0f * u, middle, mix(33.0f, 36.0f, a) * u, label_room - extra, face::text, text_color);
    area_out = {x0, y0, x1, y0 + height};
    slider_out = {};

    if (row.slider) {
        if (extra > 0.0f) {
            put(row.value, value_x0 - 24.0f * u, middle, 28.0f * u, extra - 20.0f * u, face::text, value_color, align::right);
        }

        const bool named = !row.low.empty() || !row.high.empty();
        const bool number_shown = !named && row.value.empty();
        const float side = named ? 0.0f : number_shown ? 76.0f * u : 14.0f * u;
        const float track_x0 = value_x0;
        const float track_x1 = value_x1 - side;
        const float track_y = named ? middle - 11.0f * u : middle;
        const float amount = std::clamp(row.amount, 0.0f, 1.0f);
        const float knob = mix(track_x0, track_x1, amount);
        flat_box(track_x0 - 6.0f * u, track_y - 9.0f * u, track_x1 + 6.0f * u, track_y + 9.0f * u, INK);
        if (amount > 0.01f) {
            flat_box(track_x0 - 2.0f * u, track_y - 5.0f * u, knob, track_y + 5.0f * u, row.disabled ? MUTED : YELLOW);
        }
        slanted_box(knob - 11.0f * u, track_y - 18.0f * u, knob + 11.0f * u, track_y + 18.0f * u, INK);
        slanted_box(knob - 7.0f * u, track_y - 14.0f * u, knob + 7.0f * u, track_y + 14.0f * u, row.disabled ? MUTED : PAPER);
        if (named) {
            const float room = (track_x1 - track_x0) * 0.46f;
            put(row.low, track_x0 - 4.0f * u, middle + 22.0f * u, 21.0f * u, room, face::text, value_color);
            put(row.high, track_x1 + 4.0f * u, middle + 22.0f * u, 21.0f * u, room, face::text, value_color, align::right);
        } else if (number_shown) {
            const auto number = std::to_wstring(static_cast<int>(amount * 100.0f + 0.5f));
            put(number, value_x1, middle, 30.0f * u, side - 20.0f * u, face::text, value_color, align::right);
        }

        // The game takes the place of the knob from the middle part of the area.
        const float spare = (track_x1 - track_x0) * (1.0f / std::clamp(row.range, 0.5f, 1.0f) - 1.0f) * 0.5f;
        slider_out = {track_x0 - spare, y0 + 2.0f, std::min(track_x1 + spare, x1), y0 + height - 2.0f};
        return;
    }

    if (row.arrows) {
        const color c = a > 0.5f ? PAPER : MUTED;
        arrow(value_x0 + 14.0f * u, middle, 11.0f * u, false, c);
        arrow(value_x1 - 14.0f * u, middle, 11.0f * u, true, c);
        put(row.value, (value_x0 + value_x1) * 0.5f, middle, 32.0f * u, value_width - 76.0f * u, face::text, value_color,
            align::middle);
    } else {
        put(row.value, value_x1, middle, 32.0f * u, value_width, face::text, value_color, align::right);
    }
}

// Returns the lower edge.
float draw_table(const options_model &model, const frame &f, float x0, float y0, float x1, options_areas &out)
{
    const float u = f.u;
    const int places = std::max(model.line_count, 1);
    const float header = std::floor(38.0f * u);
    const float line_height = std::max(std::floor(476.0f * u / static_cast<float>(places)), 8.0f);
    const float bar = 26.0f * u;
    const float right = std::floor(x1 - bar - 10.0f * u);
    x0 = std::floor(x0);
    y0 = std::floor(y0);
    const float bottom = y0 + header + line_height * static_cast<float>(places);

    static constexpr float COLUMNS[5]{0.0f, 0.4f, 0.6f, 0.8f, 1.0f};
    const float w = right - x0;
    rectangle(nullptr, x0, y0, right, bottom, 0x990B0A14);
    rectangle(nullptr, x0, y0, right, y0 + header, HEADER);
    rectangle(nullptr, x0, y0 + header - 3.0f * u, right, y0 + header, CYAN);
    for (int c = 0; c < 4; ++c) {
        const float left = x0 + COLUMNS[c] * w;
        const float room = (COLUMNS[c + 1] - COLUMNS[c]) * w - 24.0f * u;
        if (c == 0) {
            put(model.columns[c], left + 16.0f * u, y0 + header * 0.5f - 1.0f * u, 24.0f * u, room, face::text, SOFT);
        } else {
            put(model.columns[c], left + (COLUMNS[c + 1] - COLUMNS[c]) * w * 0.5f, y0 + header * 0.5f - 1.0f * u, 24.0f * u,
                room, face::text, SOFT, align::middle);
        }
    }

    for (size_t i = 0; i < model.lines.size() && static_cast<int>(i) < places; ++i) {
        const float top = y0 + header + static_cast<float>(i) * line_height;
        const float middle = top + line_height * 0.5f;
        const bool chosen = static_cast<int>(i) == model.line;
        if (i % 2 == 1) {
            rectangle(nullptr, x0, top, right, top + line_height, 0x14F7F1E3);
        }
        if (chosen) {
            rectangle(nullptr, x0, top, right, top + line_height, 0x40E9213B);
        }

        for (int c = 0; c < 4; ++c) {
            const auto &cell = model.lines[i][static_cast<size_t>(c)];
            const float left = x0 + COLUMNS[c] * w;
            const float column_width = (COLUMNS[c + 1] - COLUMNS[c]) * w;
            const float size = std::min(24.0f * u, line_height * 0.74f);
            if (c == 0) {
                put(cell.text, left + 16.0f * u, middle, size, column_width - 24.0f * u, face::text, chosen ? PAPER : 0xFFE4DEEC);
                continue;
            }

            const bool cell_chosen = chosen && c == model.column;
            if (cell_chosen) {
                flat_box(left + 3.0f * u, top - 1.0f * u, left + column_width - 3.0f * u, top + line_height + 1.0f * u, INK);
                flat_box(left + 6.0f * u, top + 2.0f * u, left + column_width - 6.0f * u, top + line_height - 2.0f * u, RED);
            }

            const color text_color = cell_chosen ? PAPER : SOFT;
            const float room = column_width - 24.0f * u;
            const float tag_size = size * 0.72f;
            const float tag = cell.device.empty() ? 0.0f : text_width(cell.device, tag_size, face::text) + 14.0f * u;
            const float gap = tag > 0.0f ? 8.0f * u : 0.0f;
            const float text_room = std::max(room - tag - gap, 10.0f * u);
            const float used = std::min(text_width(cell.text, size, face::text), text_room);
            float x = left + (column_width - used - tag - gap) * 0.5f;
            if (tag > 0.0f) {
                rounded(nullptr, x, middle - line_height * 0.36f, x + tag, middle + line_height * 0.36f, 5.0f * u,
                        cell_chosen ? PAPER : MUTED);
                put(cell.device, x + tag * 0.5f, middle, tag_size, tag, face::text, INK, align::middle);
                x += tag + gap;
            }
            put(cell.text, x, middle, size, text_room, face::text, text_color);
        }
    }

    for (int c = 1; c < 4; ++c) {
        const float x = x0 + COLUMNS[c] * w;
        rectangle(nullptr, x - 0.8f * u, y0 + header, x + 0.8f * u, bottom, 0x24F7F1E3);
    }

    // Scroll bar: the ends of the area belong to the arrows of the original, as high as the bar is wide.
    const float bar_x0 = right + 10.0f * u;
    rectangle(nullptr, bar_x0, y0, x1, bottom, INK);
    const float track_y0 = y0 + bar;
    const float track = bottom - y0 - 2.0f * bar;
    const float middle = (bar_x0 + x1) * 0.5f;
    const auto triangle = [&](float y, float d) {
        const point points[3]{{middle, y - d}, {middle - 7.0f * u, y + d * 0.7f}, {middle + 7.0f * u, y + d * 0.7f}};
        polygon(nullptr, points, 3, PAPER);
    };
    triangle(y0 + bar * 0.5f, 7.0f * u);
    triangle(bottom - bar * 0.5f, -7.0f * u);
    const float thumb = std::clamp(model.thumb, 0.05f, 1.0f);
    const float top = track_y0 + std::clamp(model.scroll, 0.0f, 1.0f - thumb) * track;
    rectangle(nullptr, bar_x0 + 5.0f * u, top, x1 - 5.0f * u, top + thumb * track, YELLOW);

    out.table = {x0, y0, right, bottom};
    out.header_height = header;
    out.line_height = line_height;
    std::copy(std::begin(COLUMNS), std::end(COLUMNS), out.columns);
    out.scrollbar = {bar_x0, y0, x1, bottom};
    return bottom;
}

// count: all rows, first: number of the first visible one
void draw_scrollbar(const frame &f, float x0, float y0, float y1, int first, int count, int visible, areas &out)
{
    const float u = f.u;
    const float x1 = x0 + 26.0f * u;
    const float middle = (x0 + x1) * 0.5f;
    rectangle(nullptr, x0, y0, x1, y1, INK);
    for (const auto &[y, d] : {std::pair{y0 + 14.0f * u, 7.0f * u}, {y1 - 14.0f * u, -7.0f * u}}) {
        const point points[3]{{middle, y - d}, {middle - 7.0f * u, y + d * 0.7f}, {middle + 7.0f * u, y + d * 0.7f}};
        polygon(nullptr, points, 3, PAPER);
    }

    const float track_y0 = y0 + 28.0f * u;
    const float track = y1 - y0 - 56.0f * u;
    const auto all = static_cast<float>(count);
    const auto shown = static_cast<float>(visible);
    const float thumb = std::max(shown / all, 0.06f);
    const float place = std::clamp(static_cast<float>(first) / (all - shown), 0.0f, 1.0f);
    const float top = track_y0 + place * (1.0f - thumb) * track;
    rectangle(nullptr, x0 + 5.0f * u, top, x1 - 5.0f * u, top + thumb * track, YELLOW);
    out.choices[0] = {x0 - 8.0f * u, y0, x1 + 8.0f * u, (y0 + y1) * 0.5f};
    out.choices[1] = {x0 - 8.0f * u, (y0 + y1) * 0.5f, x1 + 8.0f * u, y1};
}

void question(const pause_model &model, const frame &f, animation &state, float passed, areas &out)
{
    approach(state.dialog, model.dialog ? 1.0f : 0.0f, passed / 0.12f);
    if (state.dialog > 0.0f && model.dialog) {
        set_transform(0.0f, 0.0f, 1.0f);
        draw_dialog(model, f, state.dialog, out);
        draw_hints(model.dialog_hints, f, f.margin, f.h - 67.0f * f.u);
    }
}

}  // namespace

void draw_options(const options_model &model, const settings &options, animation &state, options_areas &out, float width,
                  float height, double now)
{
    static mesh s_back;

    const frame f{width, height, options};
    const float u = f.u;
    const float passed = advance(state, options, now, model.tabs_selected ? -1 : model.selected);
    out = {};
    out.rows.resize(model.rows.size());
    out.sliders.resize(model.rows.size());

    set_transform(0.0f, 0.0f, 1.0f);
    if (needs_build(s_back, width, height)) {
        build_options_back(s_back, f);
    }
    draw_static(s_back);

    draw_title(model.title, f, width - 2.0f * f.margin);
    draw_tabs(model, f, out);

    const float x0 = f.margin;
    const float room = width - 2.0f * f.margin;
    const float x1 = x0 + std::min(room, 1500.0f * u);
    float y = 296.0f * u;
    if (model.table) {
        y = draw_table(model, f, x0, 276.0f * u, x1, out) + 22.0f * u;
    }

    const float bottom = height - 118.0f * u;
    const float row_height =
        std::min((model.table ? 62.0f : 78.0f) * u, (bottom - y) / static_cast<float>(std::max<size_t>(model.rows.size(), 1)));
    for (size_t i = 0; i < model.rows.size(); ++i) {
        const bool chosen = !model.tabs_selected && static_cast<int>(i) == model.selected;
        float a = chosen ? 1.0f : 0.0f;
        if (i < MAX_ENTRIES) {
            approach(state.selected[i], a, passed / 0.12f);
            a = ease(state.selected[i]);
        }
        const bool line = i + 1 < model.rows.size() && static_cast<int>(i) + 1 != model.selected;
        draw_row(model.rows[i], f, x0, y + static_cast<float>(i) * row_height, x1, row_height, a, line, out.rows[i],
                 out.sliders[i]);
    }

    draw_hints(model.hints, f, f.margin, height - 67.0f * u);
}

void draw_question(const pause_model &model, const settings &options, animation &state, areas &out, float width,
                   float height, double now)
{
    const frame f{width, height, options};
    const float passed = advance(state, options, now, -1);
    out = {};
    out.width = width;
    out.height = height;
    question(model, f, state, passed, out);
}

void draw_save(const save_model &model, const settings &options, animation &state, areas &out, float width, float height,
               double now)
{
    static mesh s_veil;
    static mesh s_city;
    static mesh s_panel;

    const frame f{width, height, options};
    const float u = f.u;
    const float passed = advance(state, options, now, model.selected);
    const bool open = model.open || model.main_menu;  // in the main menu it stays until the next picture is there
    approach(state.shown, open ? 1.0f : 0.0f, passed / (open ? 0.18f : 0.12f));
    out = {};
    out.width = width;
    out.height = height;

    if (model.slots.empty()) {
        set_transform(0.0f, 0.0f, 1.0f);
        if (!model.on_picture) {
            draw_city(s_city, f, width * (f.aspect < 1.5f ? 0.66f : 0.72f), now, options.motion);
        }
        question(model.question, f, state, passed, out);
        return;
    }

    const float card_width = std::min(1080.0f * u, width - 2.0f * f.margin - 90.0f * u);
    const float right = f.margin + card_width + 40.0f * u;
    if (needs_build(s_panel, width, height, right)) {
        build_panel(s_panel, f, right, model.main_menu);
    }

    const float a = ease(state.shown);
    if (model.main_menu) {
        set_transform(0.0f, 0.0f, 1.0f);
        draw_city(s_city, f, width * (f.aspect < 1.5f ? 0.66f : 0.72f), now, options.motion);
    } else {
        if (needs_build(s_veil, width, height)) {
            build_veil(s_veil, f);
        }
        set_transform(0.0f, 0.0f, a);
        draw_static(s_veil);
    }

    // In the main menu it grows out of the area of the list
    set_transform(-(right + (model.main_menu ? -f.margin - 590.0f * u : 170.0f * u)) * (1.0f - a), 0.0f, 1.0f);
    draw_static(s_panel);
    draw_title(model.title, f, card_width);

    const float card = 158.0f * u;
    const float step = 194.0f * u;
    float y = std::max(230.0f * u, (height - step * static_cast<float>(model.slots.size())) * 0.5f);
    for (size_t i = 0; i < model.slots.size() && i < MAX_ENTRIES; ++i, y += step) {
        const auto &slot = model.slots[i];
        approach(state.selected[i], static_cast<int>(i) == model.selected ? 1.0f : 0.0f, passed / 0.12f);
        const float chosen = ease(state.selected[i]);
        const float x0 = f.margin + 12.0f * u + 14.0f * u * chosen;
        const float x1 = x0 + card_width - 40.0f * u;
        const float border = 5.0f * u;
        if (chosen < 1.0f) {
            slanted_box(x0, y, x1, y + card, INK);
            slanted_box(x0 + border, y + border, x1 - border, y + card - border, HEADER);
        }
        if (chosen > 0.0f) {
            selection(f, x0, y, x1, y + card, chosen);
        }

        // Number in a slanted box of its own, as on the back of a comic
        const float middle = y + card * 0.5f;
        const float number_x = x0 + 78.0f * u;
        slanted_box(number_x - 40.0f * u, middle - 42.0f * u, number_x + 40.0f * u, middle + 42.0f * u, INK);
        slanted_box(number_x - 35.0f * u, middle - 37.0f * u, number_x + 35.0f * u, middle + 37.0f * u,
                    slot.disabled ? MUTED : mix(CYAN, YELLOW, chosen));
        put(std::to_wstring(i + 1), number_x, middle, 58.0f * u, 60.0f * u, face::title, INK, align::middle);

        const float text_x = x0 + 152.0f * u;
        const float room = x1 - text_x - 50.0f * u;
        const color name_color = slot.disabled ? MUTED : PAPER;
        const color detail_color = slot.disabled ? MUTED : mix(SOFT, PAPER, chosen);
        if (slot.detail.empty()) {
            put(slot.name, text_x, middle, 48.0f * u, room, face::title, name_color);
        } else {
            put(slot.name, text_x, middle - 30.0f * u, 48.0f * u, room, face::title, name_color);
            put(slot.detail, text_x, middle + 32.0f * u, 28.0f * u, room, face::text, detail_color);
        }

        out.entries[i] = {x0, y - 6.0f * u, x1, y + card + 6.0f * u};
    }

    if (!model.question.dialog) {
        draw_hints(model.hints, f, f.margin, height - 67.0f * u);
    }
    question(model.question, f, state, passed, out);
}

void draw_name(const name_model &model, const settings &options, animation &state, areas &out, float width, float height,
               double now)
{
    static mesh s_city;
    static mesh s_panel;

    const frame f{width, height, options};
    const float u = f.u;
    const float passed = advance(state, options, now, model.selected);
    approach(state.shown, 1.0f, passed / 0.18f);  // stays until the next picture is there
    out = {};
    out.width = width;
    out.height = height;

    // The same place as the slots of the page before
    const float card_width = std::min(1080.0f * u, width - 2.0f * f.margin - 90.0f * u);
    const float right = f.margin + card_width + 40.0f * u;
    if (needs_build(s_panel, width, height, right)) {
        build_panel(s_panel, f, right, true);
    }
    set_transform(0.0f, 0.0f, 1.0f);
    draw_city(s_city, f, width * (f.aspect < 1.5f ? 0.66f : 0.72f), now, options.motion);

    // Grows out of the area of the list, the city is never without it
    set_transform(-(right - f.margin - 590.0f * u) * (1.0f - ease(state.shown)), 0.0f, 1.0f);
    draw_static(s_panel);
    draw_title(model.title, f, card_width);

    const float gap = 14.0f * u;
    const float x0 = f.margin + 12.0f * u;
    const float box = (card_width - 40.0f * u - gap * static_cast<float>(NAME_LETTERS - 1)) / static_cast<float>(NAME_LETTERS);
    const float tall = std::min(box * 1.35f, 168.0f * u);
    const float y0 = height * 0.5f - tall * 0.5f - 20.0f * u;
    const float middle = y0 + tall * 0.5f;
    for (int i = 0; i < NAME_LETTERS; ++i) {
        approach(state.selected[i], i == model.selected ? 1.0f : 0.0f, passed / 0.12f);
        const float chosen = ease(state.selected[i]);
        const float left = x0 + static_cast<float>(i) * (box + gap);
        const float border = 5.0f * u;
        if (chosen < 1.0f) {
            slanted_box(left, y0, left + box, y0 + tall, INK);
            slanted_box(left + border, y0 + border, left + box - border, y0 + tall - border, HEADER);
        }
        if (chosen > 0.0f) {
            selection(f, left, y0, left + box, y0 + tall, chosen);
        }
        if (model.letters[i].empty()) {
            const float line_y = y0 + tall * 0.74f;
            slanted_box(left + box * 0.26f, line_y, left + box * 0.70f, line_y + 6.0f * u, mix(MUTED, PAPER, chosen));
        } else {
            put(model.letters[i], left + box * 0.5f, middle, mix(76.0f, 88.0f, chosen) * u, box - 20.0f * u, face::title,
                mix(SOFT, PAPER, chosen), align::middle);
        }
        out.entries[i] = {left, y0, left + box, y0 + tall};

        if (i == model.selected) {
            const float x = left + box * 0.5f;
            const float d = 15.0f * u;
            for (const auto &[y, k, place] : {std::tuple{y0 - 34.0f * u, 1.0f, 0}, {y0 + tall + 40.0f * u, -1.0f, 1}}) {
                const float shift = (middle - y) * SLANT;
                const point points[3]{{x + shift, y - d * k}, {x + shift - d, y + d * 0.7f * k}, {x + shift + d, y + d * 0.7f * k}};
                polygon(nullptr, points, 3, YELLOW);
                out.choices[place] = {x + shift - box * 0.5f, y - 28.0f * u, x + shift + box * 0.5f, y + 28.0f * u};
            }
        }
    }

    if (!model.accept.empty()) {
        const float size = 44.0f * u;
        const float w = std::min(std::max(text_width(model.accept, size, face::title) + 90.0f * u, 240.0f * u), card_width - 40.0f * u);
        const float top = y0 + tall + 104.0f * u;
        const float bottom = top + 78.0f * u;
        const float border = 5.0f * u;
        slanted_box(x0, top, x0 + w, bottom, INK);
        slanted_box(x0 + border, top + border, x0 + w - border, bottom - border, YELLOW);
        put(model.accept, x0 + w * 0.5f, (top + bottom) * 0.5f, size, w - 50.0f * u, face::title, INK, align::middle);
        out.buttons[0] = {x0, top, x0 + w, bottom};
    }

    draw_hints(model.hints, f, f.margin, height - 67.0f * u);
}

void draw_messages(const message_model &model, const settings &options, animation &state, areas &out, float width,
                   float height, double now)
{
    static mesh s_veil;
    static mesh s_panel;

    const frame f{width, height, options};
    const float u = f.u;
    const float passed = advance(state, options, now, model.selected);
    approach(state.shown, model.open ? 1.0f : 0.0f, passed / (model.open ? 0.18f : 0.12f));
    out = {};
    out.width = width;
    out.height = height;

    const float list_width = std::min(1180.0f * u, width - 2.0f * f.margin - 90.0f * u);
    const float right = f.margin + list_width + 40.0f * u;
    if (needs_build(s_veil, width, height)) {
        build_veil(s_veil, f);
    }
    if (needs_build(s_panel, width, height, right)) {
        build_panel(s_panel, f, right, false);
    }

    const float a = ease(state.shown);
    set_transform(0.0f, 0.0f, a);
    draw_static(s_veil);
    set_transform(-(right + 170.0f * u) * (1.0f - a), 0.0f, 1.0f);
    draw_static(s_panel);
    draw_title(model.title, f, list_width);

    const float step = 84.0f * u;
    const float x0 = f.margin;
    const float x1 = x0 + list_width - 60.0f * u;
    const float y0 = std::max(218.0f * u, (height - step * MESSAGE_ROWS) * 0.5f);
    for (int i = 0; i < MESSAGE_ROWS && i < static_cast<int>(model.rows.size()); ++i) {
        const bool chosen = i == model.selected;
        approach(state.selected[i], chosen ? 1.0f : 0.0f, passed / 0.12f);
        const float s = ease(state.selected[i]);
        const float top = y0 + static_cast<float>(i) * step;
        const float middle = top + step * 0.5f;
        rectangle(nullptr, x0, top + step - 1.0f * u, x1, top + step + 1.0f * u, fade(0x24F7F1E3, 1.0f - s));
        if (s > 0.0f) {
            row_selection(f, x0, top - 3.0f * u, mix(x0 + (x1 - x0) * 0.7f, x1, s), top + step + 3.0f * u, s);
        }

        const float number = 64.0f * u;
        put(std::to_wstring(model.first + i + 1), x0 + 24.0f * u + number * 0.5f, middle, 32.0f * u, number, face::title,
            mix(CYAN, YELLOW, s), align::middle);
        put(model.rows[static_cast<size_t>(i)], x0 + 112.0f * u, middle, mix(33.0f, 36.0f, s) * u, x1 - x0 - 150.0f * u,
            face::text, mix(0xFFE4DEEC, PAPER, s));
        out.entries[i] = {x0, top, x1, top + step};
    }

    if (model.count > MESSAGE_ROWS) {
        draw_scrollbar(f, x1 + 20.0f * u, y0, y0 + step * MESSAGE_ROWS, model.first, model.count, MESSAGE_ROWS, out);
    }

    if (!model.question.dialog) {
        const auto back = draw_hints(model.hints, f, f.margin, height - 67.0f * u);
        out.entries[MESSAGE_ROWS] = back;
        if (model.back_selected) {
            rectangle(nullptr, back.x0 + 8.0f * u, back.y1 - 4.0f * u, back.x1 - 8.0f * u, back.y1, RED);
        }
    }
    question(model.question, f, state, passed, out);
}

//------------------------------------------------------------------------- awards, status, city goals

void draw_status(const status_model &model, const settings &options, animation &state, areas &out, float width,
                 float height, double now)
{
    static mesh s_veil;
    static mesh s_panel;

    const frame f{width, height, options};
    const float u = f.u;
    const float passed = advance(state, options, now, model.selected);
    approach(state.shown, model.open ? 1.0f : 0.0f, passed / (model.open ? 0.18f : 0.12f));
    out = {};
    out.width = width;
    out.height = height;

    const float list_width = std::min(1180.0f * u, width - 2.0f * f.margin - 90.0f * u);
    const float right = f.margin + list_width + 40.0f * u;
    if (needs_build(s_veil, width, height)) {
        build_veil(s_veil, f);
    }
    if (needs_build(s_panel, width, height, right)) {
        build_panel(s_panel, f, right, false);
    }

    const float a = ease(state.shown);
    set_transform(0.0f, 0.0f, a);
    draw_static(s_veil);
    set_transform(-(right + 170.0f * u) * (1.0f - a), 0.0f, 1.0f);
    draw_static(s_panel);
    draw_title(model.title, f, list_width);

    const int rows = std::min(static_cast<int>(model.rows.size()), STATUS_ROWS);
    const bool bars = std::any_of(model.rows.begin(), model.rows.end(), [](const auto &row) { return row.progress >= 0.0f; });
    const float step = (bars ? 106.0f : 82.0f) * u;
    const float x0 = f.margin;
    const float x1 = x0 + list_width - 60.0f * u;
    const float y0 = 212.0f * u;
    for (int i = 0; i < rows; ++i) {
        const auto &row = model.rows[static_cast<size_t>(i)];
        const bool chosen = i == model.selected;
        approach(state.selected[i], chosen ? 1.0f : 0.0f, passed / 0.12f);
        const float s = ease(state.selected[i]);
        const float top = y0 + static_cast<float>(i) * step;
        const bool bar = row.progress >= 0.0f;
        const float middle = top + step * (bar ? 0.36f : 0.5f);
        rectangle(nullptr, x0, top + step - 1.0f * u, x1, top + step + 1.0f * u, fade(0x24F7F1E3, 1.0f - s));
        if (s > 0.0f) {
            row_selection(f, x0, top - 3.0f * u, mix(x0 + (x1 - x0) * 0.7f, x1, s), top + step + 3.0f * u, s);
        }

        const float left = x0 + 28.0f * u;
        const float end = x1 - 34.0f * u;
        const float size = mix(33.0f, 36.0f, s) * u;
        const color c = row.reached ? mix(MUTED, 0xFFE0C4D0, s) : mix(0xFFE4DEEC, PAPER, s);
        const float value_room = (end - left) * 0.42f;
        const float value = put(row.value, end, middle, size, value_room, face::title,
                                row.reached ? c : mix(CYAN, YELLOW, s), align::right);
        put(row.label, left, middle, size, end - left - value - 36.0f * u, face::text, c);
        if (bar) {
            const float y = top + step * 0.74f;
            flat_box(left, y - 9.0f * u, end, y + 9.0f * u, INK);
            const float filled = mix(left + 4.0f * u, end - 4.0f * u, std::min(row.progress, 1.0f));
            if (filled > left + 6.0f * u) {
                flat_box(left + 4.0f * u, y - 5.0f * u, filled, y + 5.0f * u, row.progress >= 1.0f ? YELLOW : CYAN);
            }
        }
        out.entries[i] = {x0, top, x1, top + step};
    }

    if (model.count > STATUS_ROWS) {
        draw_scrollbar(f, x1 + 20.0f * u, y0, y0 + step * STATUS_ROWS, model.first, model.count, STATUS_ROWS, out);
    }

    // Below the longest list, so nothing moves when the page is scrolled
    float y = y0 + static_cast<float>(model.count > STATUS_ROWS ? STATUS_ROWS : std::max(rows, 1)) * step + 26.0f * u;
    if (!model.banner.empty()) {
        flat_box(x0 - 7.0f * u, y + 7.0f * u, x1 - 7.0f * u, y + 65.0f * u, MAGENTA);
        flat_box(x0, y, x1, y + 58.0f * u, INK);
        flat_box(x0 + 4.0f * u, y + 4.0f * u, x1 - 4.0f * u, y + 54.0f * u, YELLOW);
        put(model.banner, (x0 + x1) * 0.5f, y + 29.0f * u, 36.0f * u, x1 - x0 - 60.0f * u, face::title, INK, align::middle);
        y += 88.0f * u;
    }

    if (!model.explanation.empty()) {
        const float bottom = height - 108.0f * u;
        const float room = x1 - x0 - 62.0f * u;
        float size = 30.0f * u;
        auto lines = wrap_text(model.explanation, 66);
        while (static_cast<float>(lines.size()) * size * 1.3f > bottom - y - 32.0f * u && size > 18.0f * u) {
            size -= 2.0f * u;
            lines = wrap_text(model.explanation, static_cast<size_t>(66.0f * 30.0f * u / size));
        }

        const float line_height = size * 1.3f;
        const float box = std::min(static_cast<float>(lines.size()) * line_height + 32.0f * u, bottom - y);
        rectangle(nullptr, x0, y, x1, y + box, INK);
        rectangle(nullptr, x0, y, x0 + 8.0f * u, y + box, CYAN);
        for (size_t i = 0; i < lines.size(); ++i) {
            put(lines[i], x0 + 34.0f * u, y + 16.0f * u + (static_cast<float>(i) + 0.5f) * line_height, size, room, face::text,
                PAPER);
        }
    }

    const auto back = draw_hints(model.hints, f, f.margin, height - 67.0f * u);
    out.entries[STATUS_ROWS] = back;
    if (model.back_selected) {
        rectangle(nullptr, back.x0 + 8.0f * u, back.y1 - 4.0f * u, back.x1 - 8.0f * u, back.y1, RED);
    }
}

//---------------------------------------------------------------------------------------- unlockables

namespace {

void draw_locked(const frame &f, float x0, float y0, float x1, float y1)
{
    rectangle(nullptr, x0, y0, x1, y1, HEADER);
    const float size = std::min((y1 - y0) * 0.72f, 420.0f * f.u);
    const float x = (x0 + x1) * 0.5f;
    const float y = (y0 + y1) * 0.5f;
    put(L"?", x + size * 0.02f, y + size * 0.02f, size, x1 - x0, face::title, INK, align::middle);
    put(L"?", x, y, size, x1 - x0, face::title, MAGENTA, align::middle);
}

// Paper with a dark outline and two shadows, the picture lies inside.
void draw_frame(const frame &f, const area &a, float border)
{
    const float u = f.u;
    const float shadow = border * 1.2f;
    rectangle(nullptr, a.x0 - border - shadow, a.y0 - border + shadow, a.x1 + border - shadow, a.y1 + border + shadow, CYAN);
    rectangle(nullptr, a.x0 - border + shadow, a.y0 - border + shadow, a.x1 + border + shadow, a.y1 + border + shadow, MAGENTA);
    const float line = 3.0f * u;
    rectangle(nullptr, a.x0 - border - line, a.y0 - border - line, a.x1 + border + line, a.y1 + border + line, INK);
    rectangle(nullptr, a.x0 - border, a.y0 - border, a.x1 + border, a.y1 + border, PAPER);
    rectangle(nullptr, a.x0 - line, a.y0 - line, a.x1 + line, a.y1 + line, INK);
}

// Middle of the image, cut to the shape of the place
void draw_backdrop(const image &i, const area &a)
{
    const float share = (a.x1 - a.x0) / (a.y1 - a.y0) / i.aspect;
    if (i.turned) {
        // cut: across the picture is along v, down is along u
        const float across = (i.v1 - i.v0) * (1.0f - std::min(share, 1.0f)) * 0.5f;
        const float down = (i.u1 - i.u0) * (1.0f - std::min(1.0f / share, 1.0f)) * 0.5f;
        const float left = i.v1 - across, right = i.v0 + across, top = i.u0 + down, bottom = i.u1 - down;
        textured(i.texture, {{a.x0, a.y0, 0.0f, 0xFFFFFFFF, top, left}, {a.x1, a.y0, 0.0f, 0xFFFFFFFF, top, right},
                             {a.x0, a.y1, 0.0f, 0xFFFFFFFF, bottom, left}, {a.x1, a.y1, 0.0f, 0xFFFFFFFF, bottom, right}});
        return;
    }
    const float du = (i.u1 - i.u0) * (1.0f - std::min(share, 1.0f)) * 0.5f;
    const float dv = (i.v1 - i.v0) * (1.0f - std::min(1.0f / share, 1.0f)) * 0.5f;
    picture(i.texture, a.x0, a.y0, a.x1, a.y1, i.u0 + du, i.v0 + dv, i.u1 - du, i.v1 - dv);
}

// Name and number on the dummy text box of a concept picture, see gallery_model::label. It is as large as that box and
// stands out a little over the frame, like the caption of a comic panel.
void draw_label(const frame &f, const gallery_model &model, const area &place)
{
    constexpr float BOX_LEFT = 0.512f;  // place of the box in the texture
    constexpr float BOX_BOTTOM = 0.113f;
    const float u = f.u;
    const auto &i = model.picture;
    const float x0 = mix(place.x0, place.x1, (BOX_LEFT - i.u0) / (i.u1 - i.u0));
    const float x1 = place.x1 + 18.0f * u;
    const float y0 = place.y0 - 18.0f * u;
    const float y1 = mix(place.y0, place.y1, (BOX_BOTTOM - i.v0) / (i.v1 - i.v0));
    const float line = 4.0f * u;
    rectangle(nullptr, x0 - 5.0f * u, y0 + 6.0f * u, x1 - 5.0f * u, y1 + 6.0f * u, CYAN);
    rectangle(nullptr, x0 + 5.0f * u, y0 + 6.0f * u, x1 + 5.0f * u, y1 + 6.0f * u, MAGENTA);
    rectangle(nullptr, x0, y0, x1, y1, INK);
    rectangle(nullptr, x0 + line, y0 + line, x1 - line, y1 - line, NIGHT);

    const float middle = (y0 + y1) * 0.5f;
    const float size = std::min(40.0f * u, (y1 - y0) * 0.6f);
    const auto number = std::to_wstring(model.number) + L" / " + std::to_wstring(model.count);
    const float taken = put(number, x1 - 24.0f * u, middle, size * 0.85f, 180.0f * u, face::title, YELLOW, align::right);
    put(model.name, x0 + 24.0f * u, middle, size, x1 - x0 - taken - 76.0f * u, face::title, PAPER);
}

void draw_image(const image &i, const area &a)
{
    if (i.turned) {
        textured(i.texture, {{a.x0, a.y0, 0.0f, 0xFFFFFFFF, i.u0, i.v1}, {a.x1, a.y0, 0.0f, 0xFFFFFFFF, i.u0, i.v0},
                             {a.x0, a.y1, 0.0f, 0xFFFFFFFF, i.u1, i.v1}, {a.x1, a.y1, 0.0f, 0xFFFFFFFF, i.u1, i.v0}});
        return;
    }
    picture(i.texture, a.x0, a.y0, a.x1, a.y1, i.u0, i.v0, i.u1, i.v1);
}

}  // namespace

void draw_gallery(const gallery_model &model, const settings &options, animation &state, areas &out, float width,
                  float height, double now)
{
    static mesh s_back;

    const frame f{width, height, options};
    const float u = f.u;
    const float passed = advance(state, options, now, model.selected);
    approach(state.shown, 1.0f, passed / 0.18f);
    out = {};
    out.width = width;
    out.height = height;

    if (needs_build(s_back, width, height)) {
        build_options_back(s_back, f);
    }
    set_transform(0.0f, 0.0f, 1.0f);
    draw_static(s_back);
    draw_title(model.title, f, width * (model.has_figure ? 0.42f : 0.6f));

    const float content = width - 2.0f * f.margin;
    const int rows = std::min(static_cast<int>(model.rows.size()), GALLERY_ROWS);
    const float x0 = f.margin;
    const float list = rows > 0 ? std::clamp(content * (model.has_figure ? 0.3f : 0.42f), 430.0f * u, 700.0f * u) : 0.0f;
    const float y0 = 292.0f * u;
    const float y1 = height - 116.0f * u;
    const float step = std::min((y1 - y0) / static_cast<float>(std::max(rows, 1)), 112.0f * u);
    for (int i = 0; i < rows; ++i) {
        const auto &row = model.rows[static_cast<size_t>(i)];
        approach(state.selected[i], i == model.selected ? 1.0f : 0.0f, passed / 0.12f);
        const float s = ease(state.selected[i]);
        const float top = y0 + static_cast<float>(i) * step;
        const float middle = top + step * 0.5f;
        const float x1 = x0 + list;
        rectangle(nullptr, x0, top + step - 1.0f * u, x1, top + step + 1.0f * u, fade(0x24F7F1E3, 1.0f - s));
        if (s > 0.0f) {
            row_selection(f, x0, top + 1.0f * u, mix(x0 + list * 0.7f, x1, s), top + step - 1.0f * u, s);
        }

        const float half = step * 0.5f - 12.0f * u;
        const float icon_x = x0 + 24.0f * u;
        const area icon{icon_x, middle - half, icon_x + half * 2.0f, middle + half};
        rectangle(nullptr, icon.x0 - 3.0f * u, icon.y0 - 3.0f * u, icon.x1 + 3.0f * u, icon.y1 + 3.0f * u, INK);
        if (row.locked) {
            draw_locked(f, icon.x0, icon.y0, icon.x1, icon.y1);
        } else if (row.icon.texture != nullptr) {
            draw_image(row.icon, icon);
        }

        float text_end = x1 - 26.0f * u;
        if (row.number > 0) {
            put(std::to_wstring(row.number), text_end, middle, 28.0f * u, 60.0f * u, face::title, mix(CYAN, YELLOW, s),
                align::right);
            text_end -= 62.0f * u;
        }

        // Long names take two lines.
        const float text_x = icon.x1 + 22.0f * u;
        const float room = text_end - text_x;
        const color c = row.locked ? mix(MUTED, 0xFFD0B4C4, s) : mix(0xFFE4DEEC, PAPER, s);
        const float size = 34.0f * u;
        const float line = text_width(row.label, size, face::title);
        auto lines = line > room ? wrap_text(row.label, row.label.size() / 2 + 3) : std::vector<std::wstring>{row.label};
        if (lines.size() > 2) {
            lines = {row.label};
        }
        for (size_t k = 0; k < lines.size(); ++k) {
            const float y = middle + (static_cast<float>(k) - static_cast<float>(lines.size() - 1) * 0.5f) * 35.0f * u;
            put(lines[k], text_x, y, lines.size() > 1 ? 30.0f * u : size, room, face::title, c);
        }
        out.entries[i] = {x0, top, x1, top + step};
    }

    if (model.ring) {
        for (const auto &[y, d] : {std::pair{y0 - 9.0f * u, 7.0f * u}, {y0 + step * static_cast<float>(rows) + 9.0f * u, -7.0f * u}}) {
            const float x = x0 + 24.0f * u + step * 0.5f - 12.0f * u;
            const point points[3]{{x, y - d}, {x - 12.0f * u, y + d * 0.7f}, {x + 12.0f * u, y + d * 0.7f}};
            polygon(nullptr, points, 3, YELLOW);
        }
    }

    if (model.has_figure) {
        // The figure is cut off at the lower edge of its place, there the frame ends as well. It may stand out at the top.
        const float middle = (model.figure.x0 + model.figure.x1) * 0.5f * width;
        const float half = std::min({middle - x0 - list - 50.0f * u, width - f.margin - 14.0f * u - middle, 680.0f * u});
        const area stage{middle - half, 276.0f * u, middle + half, model.figure.y1 * height};
        set_transform(0.0f, 0.0f, ease(state.shown));
        draw_frame(f, stage, 10.0f * u);
        if (model.locked || model.picture.texture == nullptr) {
            draw_locked(f, stage.x0, stage.y0, stage.x1, stage.y1);
        } else {
            draw_backdrop(model.picture, stage);
        }
        out.entries[GALLERY_PICTURE] = stage;

        // Name in the header, above the place of the figure
        const float y = std::min(106.0f * u, model.figure.y0 * height - 34.0f * u);
        const auto number = std::to_wstring(model.number) + L" / " + std::to_wstring(model.count);
        const float x = width - f.margin;
        for (const auto &[d, name, digits] : {std::tuple{3.0f * u, INK, INK}, {0.0f, PAPER, YELLOW}}) {
            const float taken = put(number, x, y + d, 36.0f * u, 180.0f * u, face::title, digits, align::right);
            put(model.name, x - taken - 26.0f * u, y + d, 58.0f * u, width * 0.42f - taken, face::title, name, align::right);
        }
        set_transform(0.0f, 0.0f, 1.0f);
        out.entries[GALLERY_LEAVE] = draw_hints(model.hints, f, f.margin, height - 58.0f * u);
        return;
    }

    // The picture as large as possible beside the rows
    const float left = x0 + list + (rows > 0 ? 64.0f : 0.0f) * u;
    const float right = width - f.margin - 24.0f * u;
    const float bottom = y1 - 62.0f * u;
    const float room_x = right - left - 24.0f * u;
    const float room_y = bottom - y0 - 12.0f * u;
    const float aspect = std::clamp(model.picture.aspect, 0.3f, 4.0f);
    const float shown_height = std::min(room_y, room_x / aspect);
    const float shown_width = shown_height * aspect;
    const float x = (left + right - shown_width) * 0.5f;
    const float y = (y0 + bottom - shown_height) * 0.5f;
    const area place{x, y, x + shown_width, y + shown_height};
    set_transform(0.0f, 0.0f, ease(state.shown));
    draw_frame(f, place, 10.0f * u);
    if (model.locked) {
        draw_locked(f, place.x0, place.y0, place.x1, place.y1);
    } else if (model.picture.texture != nullptr) {
        draw_image(model.picture, place);
    }
    out.entries[GALLERY_PICTURE] = place;
    if (model.label && !model.locked && model.picture.texture != nullptr) {
        draw_label(f, model, place);
        set_transform(0.0f, 0.0f, 1.0f);
        out.entries[GALLERY_LEAVE] = draw_hints(model.hints, f, f.margin, height - 58.0f * u);
        return;
    }

    const float caption = place.y1 + 58.0f * u;
    const auto number = model.number > 0 ? std::to_wstring(model.number) + L" / " + std::to_wstring(model.count) : std::wstring{};
    const float line_x0 = std::min(place.x0, (left + right) * 0.5f - 260.0f * u);
    const float line_x1 = std::max(place.x1, (left + right) * 0.5f + 260.0f * u);
    const float number_width = put(number, line_x1, caption, 34.0f * u, 180.0f * u, face::title, CYAN, align::right);
    put(model.name, line_x0, caption, 40.0f * u, line_x1 - line_x0 - number_width - 30.0f * u, face::title,
        model.locked ? MUTED : PAPER);
    set_transform(0.0f, 0.0f, 1.0f);

    out.entries[GALLERY_LEAVE] = draw_hints(model.hints, f, f.margin, height - 58.0f * u);
}

}  // namespace menu_view
