// See menu_view.h

#include "menu_view.h"

#include "menu_canvas.h"
#include "menu_city.h"
#include "menu_parts.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <utility>

namespace menu_view {

namespace parts {

//------------------------------------------------------------------------------------- background

// Darkens the game behind a menu.
void build_veil(mesh &m, const frame &f)
{
    constexpr color C0 = 0xB316132B;
    constexpr color C1 = 0x7A4B1D66;
    constexpr color C2 = 0x598E1C5A;
    const float middle = f.w * 0.6f;
    gradient(&m, {{0, 0}, {middle, 0}, {0, f.h}, {middle, f.h}}, {C0, C1, C0, C1});
    gradient(&m, {{middle, 0}, {f.w, 0}, {middle, f.h}, {f.w, f.h}}, {C1, C2, C1, C2});
    halftone(
        &m, 0.0f, f.h * 0.55f, f.w, f.h + 18.0f * f.u, 18.0f * f.u, 0x8C0B0A14,
        [&](float, float y) { return (y - f.h * 0.6f) / (f.h * 0.5f); }, no_limit);
}

// The slanted area on the left. right: x of its edge without the slant.
void build_panel(mesh &m, const frame &f, float right, bool web)
{
    const float u = f.u;
    const float top = right + 130.0f * u;
    const float bottom = right - 60.0f * u;
    const float left = -f.w * 0.25f - 40.0f * u;
    for (const auto &[offset, c] : {std::pair{26.0f, CYAN}, {17.0f, MAGENTA}, {7.0f, INK}, {0.0f, NIGHT}}) {
        const float d = offset * u;
        const point points[4]{{left, -9.0f}, {top + d, -9.0f}, {bottom + d, f.h + 9.0f}, {left, f.h + 9.0f}};
        polygon(&m, points, 4, c);
    }

    const auto edge = [&](float y) { return mix(top, bottom, (y + 9.0f) / (f.h + 18.0f)); };
    halftone(
        &m, 0.0f, 0.0f, top, f.h, 17.0f * u, NIGHT_DOTS,
        [&](float x, float) { return (x - right + 330.0f * u) / (520.0f * u) * 0.9f; }, edge);

    if (!web) {
        return;
    }

    constexpr color THREAD = 0x17F7F1E3;
    const auto thread = [&](point a, point b) {
        // Cut off at the edge of the area
        const float inset = 2.0f * u;
        if (a.x > edge(a.y) - inset) {
            std::swap(a, b);
        }
        if (a.x > edge(a.y) - inset) {
            return;
        }
        if (b.x > edge(b.y) - inset) {
            const float da = edge(a.y) - inset - a.x;
            const float db = b.x - edge(b.y) + inset;
            const float t = da / std::max(da + db, 0.001f);
            b = {mix(a.x, b.x, t), mix(a.y, b.y, t)};
        }
        line(&m, a, b, 2.5f * u, THREAD);
    };

    constexpr int SPOKES = 9;
    for (int i = 0; i <= SPOKES; ++i) {
        const float angle = static_cast<float>(i) / SPOKES * PI * 0.5f;
        thread({0.0f, 0.0f}, {std::cos(angle) * 1500.0f * u, std::sin(angle) * 1500.0f * u});
    }

    for (float radius = 90.0f; radius < 1500.0f; radius += 95.0f + radius * 0.05f) {
        for (int i = 0; i < SPOKES; ++i) {
            const float a = static_cast<float>(i) / SPOKES * PI * 0.5f;
            const float b = static_cast<float>(i + 1) / SPOKES * PI * 0.5f;
            const float middle = (a + b) * 0.5f;
            const float r = radius * u;
            const float inner = r * 0.93f;
            point last{std::cos(a) * r, std::sin(a) * r};
            constexpr int STEPS = 6;
            for (int k = 1; k <= STEPS; ++k) {
                const float t = static_cast<float>(k) / STEPS;
                const float s = 1.0f - t;
                const point next{s * s * std::cos(a) * r + 2.0f * s * t * std::cos(middle) * inner + t * t * std::cos(b) * r,
                                 s * s * std::sin(a) * r + 2.0f * s * t * std::sin(middle) * inner + t * t * std::sin(b) * r};
                thread(last, next);
                last = next;
            }
        }
    }
}

namespace {

struct random {
    uint32_t state;

    float operator()()
    {
        state = (state ^ (state >> 15)) * 2246822519u + 0x9E3779B9u;
        return static_cast<float>(static_cast<double>(state) / 4294967296.0);
    }
};

struct buildings {
    uint32_t seed;
    float base, height_min, height_max, width_min, width_max;
    color wall;
    float window_step, window_share;  // 0 = no windows
    color window, window_rare;
    float outline;
    color edge;
};

void build_houses(mesh &m, const frame &f, const buildings &b)
{
    const float u = f.u;
    random r{b.seed};
    float x = -40.0f * u - r() * 60.0f * u;
    while (x < f.w + 20.0f * u) {
        const float w = (b.width_min + r() * (b.width_max - b.width_min)) * u;
        const float h = (b.height_min + r() * (b.height_max - b.height_min)) * u;
        const float y = b.base * f.h - h;
        rectangle(&m, x, y, x + w, f.h, b.wall);

        const auto triangle = [&](point p0, point p1, point p2) {
            const point points[3]{p0, p1, p2};
            polygon(&m, points, 3, b.wall);
        };

        const float roof = r();
        if (roof < 0.3f) {
            rectangle(&m, x + w * 0.3f, y - h * 0.1f, x + w * 0.7f, y, b.wall);
            rectangle(&m, x + w * 0.48f, y - h * 0.2f, x + w * 0.48f + 4.0f * u, y - h * 0.08f, b.wall);
        } else if (roof < 0.5f) {
            triangle({x + w * 0.2f, y}, {x + w * 0.5f, y - w * 0.4f}, {x + w * 0.8f, y});
        } else if (roof < 0.66f) {
            rectangle(&m, x + w * 0.3f, y - 26.0f * u, x + w * 0.3f + 3.0f * u, y, b.wall);
            rectangle(&m, x + w * 0.62f, y - 26.0f * u, x + w * 0.62f + 3.0f * u, y, b.wall);
            rectangle(&m, x + w * 0.26f, y - 60.0f * u, x + w * 0.68f, y - 22.0f * u, b.wall);
            triangle({x + w * 0.24f, y - 60.0f * u}, {x + w * 0.47f, y - 78.0f * u}, {x + w * 0.7f, y - 60.0f * u});
        }

        if (b.edge != 0) {
            rectangle(&m, x + w - 7.0f * u, y, x + w, f.h, b.edge);
        }

        if (b.window_step > 0.0f) {
            const float sx = b.window_step * u;
            const float sy = b.window_step * 1.45f * u;
            for (float yy = y + sy; yy < f.h; yy += sy) {
                for (float xx = x + sx * 0.8f; xx < x + w - sx * 1.2f; xx += sx) {
                    if (r() < b.window_share) {
                        const color c = r() < 0.14f ? b.window_rare : b.window;
                        rectangle(&m, xx, yy, xx + sx * 0.46f, yy + sy * 0.5f, c);
                    }
                }
            }
        }

        if (b.outline > 0.0f) {
            const float half = b.outline * u * 0.5f;
            rectangle(&m, x - half, y - half, x + w + half, y + half, INK);
            rectangle(&m, x - half, y - half, x + half, f.h, INK);
            rectangle(&m, x + w - half, y - half, x + w + half, f.h, INK);
        }

        x += w + (r() < 0.25f ? r() * 30.0f * u : 0.0f);
    }
}

void circle(mesh *to, float x, float y, float radius, color c)
{
    constexpr int POINTS = 160;
    point points[POINTS];
    for (int i = 0; i < POINTS; ++i) {
        const float angle = static_cast<float>(i) / POINTS * 2.0f * PI;
        points[i] = {x + std::cos(angle) * radius, y + std::sin(angle) * radius};
    }

    polygon(to, points, POINTS, c);
}

}  // namespace

namespace {

void build_city(mesh &m, const frame &f, float moon_x)
{
    static constexpr std::pair<float, color> SKY[]{
        {0.0f, 0xFF120E2E}, {0.35f, 0xFF3A1A66}, {0.62f, 0xFFC01E63}, {0.82f, 0xFFFF6A3D}, {1.0f, 0xFFFFC23C}};
    for (size_t i = 0; i + 1 < std::size(SKY); ++i) {
        const auto &[y0, c0] = SKY[i];
        const auto &[y1, c1] = SKY[i + 1];
        gradient(&m, {{0.0f, y0 * f.h}, {f.w, y0 * f.h}, {0.0f, y1 * f.h}, {f.w, y1 * f.h}}, {c0, c0, c1, c1});
    }

    const float u = f.u;
    halftone(
        &m, 0.0f, 0.0f, f.w, f.h * 0.7f, 16.0f * u, 0xFF0E0B24, [&](float, float y) { return 0.75f - y / (f.h * 0.62f); },
        no_limit);

    const float y = f.h * 0.47f;
    const float r = f.h * 0.36f;
    circle(&m, moon_x - 10.0f * u, y + 4.0f * u, r, CYAN);
    circle(&m, moon_x + 10.0f * u, y - 2.0f * u, r, MAGENTA);
    circle(&m, moon_x, y, r, 0xFFFFE9B0);
    halftone(
        &m, moon_x - r, y - r, moon_x + r, y + r, 17.0f * u, 0xFFFF8A4C,
        [&](float px, float py) {
            const float wanted = std::clamp((py - y) / r * 0.75f + 0.15f, 0.0f, 1.0f);
            const float room = (r - std::hypot(px - moon_x, py - y)) / (17.0f * u * 0.52f);
            return std::min(wanted, room);
        },
        no_limit);

    build_houses(m, f, {11, 0.86f, 120, 400, 50, 130, 0xFF7A1F63, 0, 0, 0, 0, 0, 0});
    build_houses(m, f, {5, 0.92f, 160, 520, 80, 170, 0xFF47195C, 18, 0.3f, 0xFFFF8A4C, YELLOW, 0, 0xFF7A2470});
    build_houses(m, f, {23, 1.02f, 170, 470, 130, 260, 0xFF1D1540, 26, 0.26f, 0xFFFFB13B, CYAN, 5, 0xFF3A2470});
}

}  // namespace

void draw_city(mesh &m, const frame &f, float moon_x, double now, bool motion)
{
    if (menu_city::draw(f.w, f.h, now, motion)) {
        return;
    }

    if (needs_build(m, f.w, f.h)) {
        build_city(m, f, moon_x);
    }
    draw_static(m);
}

//------------------------------------------------------------------------------------------ parts

const text_image *fitting_text(const std::wstring &string, float size, float room, face kind, float &scale)
{
    scale = 1.0f;
    const auto *image = text(string, size, kind);
    if (image != nullptr && image->width > room) {
        image = text(string, std::max(std::floor(size * room / image->width), 8.0f), kind);
        if (image != nullptr && image->width > room) {
            scale = room / image->width;
        }
    }

    return image;
}

void slanted_box(float x0, float y0, float x1, float y1, color c)
{
    const float shift = (y1 - y0) * 0.5f * SLANT;
    const point points[4]{{x0 + shift, y0}, {x1 + shift, y0}, {x1 - shift, y1}, {x0 - shift, y1}};
    polygon(nullptr, points, 4, c);
}

void draw_title(const std::wstring &string, const frame &f, float room)
{
    const float u = f.u;
    float scale = 1.0f;
    const auto *title = fitting_text(string, 92.0f * u, room, face::title, scale);
    if (title != nullptr) {
        const float x = f.margin;
        const float baseline = (62.0f + 44.0f) * u + static_cast<float>(title->size) * scale * CAP;
        draw_text(title, x + 3.0f * u, baseline + 2.0f * u, scale, SLANT, MAGENTA);
        draw_text(title, x - 3.0f * u, baseline, scale, SLANT, CYAN);
        draw_text(title, x, baseline, scale, SLANT, PAPER);
    }
}

// Red area behind the selected entry
void selection(const frame &f, float x0, float y0, float x1, float y1, float alpha)
{
    const float u = f.u;
    const float border = 5.0f * u;
    slanted_box(x0 - 9.0f * u, y0 + 8.0f * u, x1 - 9.0f * u, y1 + 8.0f * u, fade(CYAN, alpha));
    slanted_box(x0, y0, x1, y1, fade(INK, alpha));
    slanted_box(x0 + border, y0 + border, x1 - border, y1 - border, fade(RED, alpha));

    const float step = 11.0f * u;
    const float right = x1 - 13.0f * u;
    const float left = right - (x1 - x0) * 0.36f;
    const float middle = (y0 + y1) * 0.5f;
    for (float y = y0 + 12.0f * u; y < y1 - 9.0f * u; y += step) {
        const float shift = (middle - y) * SLANT;
        for (float x = right; x > left; x -= step) {
            dot(nullptr, x + shift, y, 3.7f * u, fade(RED_DARK, alpha * (x - left) / (right - left)));
        }
    }
}

}  // namespace parts

namespace {

using namespace parts;

// Height of the complete list. It does not depend on the selection, only on the number of entries.
float list_height(const list_model &list, const frame &f)
{
    int count = 0;
    for (int i = 0; i < list.count; ++i) {
        count += list.entries[i].visible;
    }

    return (static_cast<float>(count) * 70.0f + 32.0f) * f.u;
}

void draw_list(const list_model &list, const frame &f, float x, float top, float room, animation &state, float step,
               area (&out)[MAX_ENTRIES])
{
    const float u = f.u;
    float y = top;
    int rows = 0;
    for (int i = 0; i < list.count; ++i) {
        rows += list.entries[i].visible;
    }
    // From 11 entries on they move together, so the hints at the bottom stay free.
    const float lower = rows > 10 ? 7.0f : 0.0f;
    for (int i = 0; i < MAX_ENTRIES; ++i) {
        out[i] = {};
        if (i >= list.count || !list.entries[i].visible) {
            state.selected[i] = 0.0f;
            continue;
        }

        const auto &item = list.entries[i];
        approach(state.selected[i], i == list.selected ? 1.0f : 0.0f, step);
        // One grows as much as the other shrinks, so the entries below stay in place.
        const float a = i == list.selected ? ease(state.selected[i]) : 1.0f - ease(1.0f - state.selected[i]);
        const float height = (mix(66.0f, 84.0f, a) - lower) * u;
        const float left = x + 18.0f * u * a;
        y += 4.0f * u * a;

        // The two sizes are drawn as they are, in between the nearer one is scaled.
        const bool large = a > 0.5f;
        const float text_room = room - mix(52.0f, 104.0f, a) * u;
        float scale = 1.0f;
        const auto *image = fitting_text(item.text, (large ? 58.0f : 44.0f) * u, text_room, face::title, scale);
        if (a > 0.0f && a < 1.0f) {
            scale *= mix(44.0f, 58.0f, a) / (large ? 58.0f : 44.0f);
        }

        const float width = image != nullptr ? image->width * scale : 0.0f;
        const float middle = y + height * 0.5f;
        const float baseline = middle + (image != nullptr ? static_cast<float>(image->size) * scale * CAP : 0.0f);
        const float box = std::max(480.0f * u, width + 86.0f * u);
        if (a > 0.0f) {
            selection(f, left, y, left + box * mix(0.6f, 1.0f, a), y + height, a);
        }

        const float text_x = left + 22.0f * u;
        const color c = item.disabled ? mix(MUTED, 0xFFD0B4C4, a) : PAPER;
        draw_text(image, text_x, baseline + 3.0f * u, scale, 0.0f, fade(0xD90B0A14, 1.0f - a));
        draw_text(image, text_x, baseline, scale, 0.0f, c);

        out[i] = {x, y - 2.0f * u, x + std::max(box, 480.0f * u) + 18.0f * u, y + height + 2.0f * u};
        y += height + (14.0f * a + 4.0f) * u;
    }
}

}  // namespace

namespace parts {

area draw_hints(const std::vector<hint> &hints, const frame &f, float x, float middle, float room)
{
    float u = f.u;
    const float first = x;
    std::vector<size_t> breaks;
    if (room > 0) {
        // The largest size with which everything fits into two lines
        for (float size = 1.0f; size > 0.55f; size -= 0.05f) {
            u = f.u * size;
            breaks.clear();
            float at = 0.0f;
            bool fits = true;
            for (size_t i = 0; i < hints.size(); ++i) {
                const auto &h = hints[i];
                const auto *name = h.texture == nullptr ? text(h.key, 21.0f * u, face::text) : nullptr;
                const auto *label = text(h.label, 24.0f * u, face::text);
                const float width = (h.texture != nullptr ? 38.0f * u * h.aspect : std::max(38.0f * u, (name != nullptr ? name->width : 0.0f) + 22.0f * u)) +
                                    11.0f * u + (label != nullptr ? label->width : 0.0f);
                if (at > 0.0f && at + width > room) {
                    breaks.push_back(i);
                    at = 0.0f;
                }
                fits = fits && width <= room;
                at += width + 26.0f * u;
            }
            if (fits && breaks.size() <= 1) {
                break;
            }
        }
        middle -= breaks.empty() ? 0.0f : 38.0f * u;
    }

    area last;
    for (size_t i = 0; i < hints.size(); ++i) {
        const auto &h = hints[i];
        if (std::find(breaks.begin(), breaks.end(), i) != breaks.end()) {
            x = first;
            middle += 46.0f * u;
        }
        const float size = 38.0f * u;
        const float start = x;
        float width = size;
        if (h.texture != nullptr) {
            width = size * h.aspect;
            picture(h.texture, x, middle - size * 0.5f, x + width, middle + size * 0.5f, h.u0, h.v0, h.u1, h.v1);
        } else {
            const auto *name = text(h.key, 21.0f * u, face::text);
            const float name_width = name != nullptr ? name->width : 0.0f;
            width = std::max(size, name_width + 22.0f * u);
            rounded(nullptr, x, middle - size * 0.5f, x + width, middle + size * 0.5f, 10.0f * u, PAPER);
            const float border = 3.0f * u;
            rounded(nullptr, x + border, middle - size * 0.5f + border, x + width - border, middle + size * 0.5f - border,
                    7.0f * u, INK);
            draw_text(name, x + (width - name_width) * 0.5f, middle + 21.0f * u * CAP, 1.0f, 0.0f, PAPER);
        }

        x += width + 11.0f * u;
        const auto *label = text(h.label, 24.0f * u, face::text);
        if (label != nullptr) {
            draw_text(label, x, middle + 24.0f * u * CAP + 2.0f * u, 1.0f, 0.0f, INK);
            draw_text(label, x, middle + 24.0f * u * CAP, 1.0f, 0.0f, PAPER);
            x += label->width;
        }

        last = {start - 8.0f * u, middle - 28.0f * u, x + 8.0f * u, middle + 28.0f * u};
        x += 26.0f * u;
    }

    return last;
}

void draw_dialog(const pause_model &model, const frame &f, float shown, areas &out)
{
    const float u = f.u;
    const float a = ease(shown);
    rectangle(nullptr, -10.0f, -10.0f, f.w + 10.0f, f.h + 10.0f, fade(0xA60B0A14, a));

    const float width = std::min(880.0f * u, f.w - 96.0f * u);
    const float padding = 48.0f * u;
    const float line_height = std::min(46.0f * u, f.h * 0.6f / static_cast<float>(model.dialog_text.size() + 1));
    const bool bar = model.dialog_progress >= 0.0f;
    const size_t choices = std::min(model.choices.size(), std::size(out.choices));
    const float choice_step = 84.0f * u;
    const bool buttons = !model.buttons[0].empty() || !model.buttons[1].empty();
    const float title = model.dialog_title.empty() ? 0.0f : 70.0f * u;
    const float height =
        padding * 2.0f + title + static_cast<float>(model.dialog_text.size()) * line_height + (bar ? 70.0f * u : 0.0f) +
        (choices > 0 ? static_cast<float>(choices) * choice_step + 32.0f * u : 0.0f) +
        (buttons ? 126.0f * u : 0.0f);
    const float x = (f.w - width) * 0.5f;
    const float y = (f.h - height) * 0.5f + (1.0f - a) * 26.0f * u;
    const float border = 5.0f * u;

    rectangle(nullptr, x + 10.0f * u, y + 10.0f * u, x + width + 10.0f * u, y + height + 10.0f * u, fade(0x8C0B0A14, a));
    rectangle(nullptr, x, y, x + width, y + height, fade(INK, a));
    rectangle(nullptr, x + border, y + border, x + width - border, y + height - border, fade(NIGHT, a));
    rectangle(nullptr, x + border, y + border, x + width - border, y + border + 6.0f * u, fade(CYAN, a));

    if (title > 0.0f) {
        float scale = 1.0f;
        const auto *image = fitting_text(model.dialog_title, 46.0f * u, width - padding * 2.0f, face::title, scale);
        if (image != nullptr) {
            draw_text(image, x + (width - image->width * scale) * 0.5f, y + padding + 24.0f * u + 46.0f * u * scale * CAP,
                      scale, 0.0f, fade(YELLOW, a));
        }
    }

    float baseline = y + padding + title + line_height * 0.5f + 34.0f * u * CAP;
    for (const auto &part : model.dialog_text) {
        float scale = 1.0f;
        const auto *image = fitting_text(part, 34.0f * u, width - padding * 2.0f, face::text, scale);
        if (image != nullptr) {
            draw_text(image, x + (width - image->width * scale) * 0.5f, baseline, scale, 0.0f, fade(PAPER, a));
        }
        baseline += line_height;
    }

    if (bar) {
        const float left = x + padding;
        const float right = x + width - padding;
        const float middle = y + padding + title + static_cast<float>(model.dialog_text.size()) * line_height + 42.0f * u;
        slanted_box(left, middle - 14.0f * u, right, middle + 14.0f * u, fade(INK, a));
        const float filled = (right - left - 10.0f * u) * std::min(model.dialog_progress, 1.0f);
        if (filled >= 1.0f) {
            slanted_box(left + 5.0f * u, middle - 9.0f * u, left + 5.0f * u + filled, middle + 9.0f * u, fade(YELLOW, a));
        }
    }

    for (size_t i = 0; i < choices; ++i) {
        const float left = x + padding + 40.0f * u;
        const float right = x + width - padding - 40.0f * u;
        const float top = y + height - padding - static_cast<float>(choices - i) * choice_step + 12.0f * u;
        const float bottom = top + 68.0f * u;
        const bool chosen = static_cast<int>(i) == model.selected_choice;
        if (chosen) {
            selection(f, left, top, right, bottom, a);
        } else {
            slanted_box(left, top, right, bottom, fade(INK, a));
            slanted_box(left + border, top + border, right - border, bottom - border, fade(NIGHT_DOTS, a));
        }

        float scale = 1.0f;
        const auto *image = fitting_text(model.choices[i], 42.0f * u, right - left - 60.0f * u, face::title, scale);
        if (image != nullptr) {
            draw_text(image, (left + right - image->width * scale) * 0.5f,
                      (top + bottom) * 0.5f + static_cast<float>(image->size) * scale * CAP, scale, 0.0f,
                      fade(chosen ? PAPER : 0xFFA9A3C4, a));
        }
        out.choices[i] = {left, top, right, bottom};
    }

    if (!buttons) {
        return;
    }

    const float button_width = (width - padding * 2.0f - 40.0f * u) * 0.5f;
    const float top = y + height - padding - 76.0f * u;
    for (int i = 0; i < 2; ++i) {
        if (model.buttons[i].empty()) {
            continue;
        }

        const bool single = model.buttons[1 - i].empty();
        const float left =
            single ? x + (width - button_width) * 0.5f : x + padding + static_cast<float>(i) * (button_width + 40.0f * u);
        const bool chosen = i == model.selected_button;
        if (chosen) {
            selection(f, left, top, left + button_width, top + 76.0f * u, a);
        } else {
            slanted_box(left, top, left + button_width, top + 76.0f * u, fade(INK, a));
            slanted_box(left + border, top + border, left + button_width - border, top + 76.0f * u - border,
                        fade(NIGHT_DOTS, a));
        }

        float scale = 1.0f;
        const auto *image = fitting_text(model.buttons[i], 46.0f * u, button_width - 50.0f * u, face::title, scale);
        if (image != nullptr) {
            draw_text(image, left + (button_width - image->width * scale) * 0.5f,
                      top + 38.0f * u + static_cast<float>(image->size) * scale * CAP, scale, 0.0f,
                      fade(chosen ? PAPER : 0xFFA9A3C4, a));
        }

        out.buttons[i] = {left, top, left + button_width, top + 76.0f * u};
    }
}

// Seconds since the last picture. A longer pause means the menu was opened again.
float advance(animation &state, const settings &options, double now, int selected)
{
    const double passed = now - state.time;
    state.time = now;
    const bool fresh = passed > 0.3 || passed < 0.0;
    if (fresh) {
        state = {};
        state.time = now;
        // The entry selected at the beginning does not have to grow first.
        if (selected >= 0 && selected < MAX_ENTRIES) {
            state.selected[selected] = 1.0f;
        }
    }

    return !options.motion ? 10.0f : fresh ? 0.0f : static_cast<float>(passed);
}

}  // namespace parts

std::vector<std::wstring> wrap_text(const std::wstring &string, size_t length)
{
    std::vector<std::wstring> lines;
    std::wstring line;
    for (size_t at = 0; at < string.size();) {
        const size_t end = std::min(string.find(L' ', at), string.size());
        const auto word = string.substr(at, end - at);
        at = end + 1;
        if (word.empty()) {
            continue;
        }

        if (!line.empty() && line.size() + 1 + word.size() > length) {
            lines.push_back(line);
            line.clear();
        }
        line += (line.empty() ? L"" : L" ") + word;
    }

    if (!line.empty()) {
        lines.push_back(line);
    }

    return lines;
}

void draw_pause(const pause_model &model, const settings &options, animation &state, areas &out, float width, float height,
                double now)
{
    static mesh s_back;
    static mesh s_panel;

    const frame f{width, height, options};
    const float u = f.u;
    const float passed = advance(state, options, now, model.list.selected);
    approach(state.shown, model.open ? 1.0f : 0.0f, passed / (model.open ? 0.18f : 0.12f));
    approach(state.dialog, model.open && model.dialog ? 1.0f : 0.0f, passed / 0.12f);
    out = {};
    out.width = width;
    out.height = height;
    if (state.shown <= 0.0f && !model.open) {
        return;
    }

    const float right = f.margin + 560.0f * u;
    if (needs_build(s_back, width, height)) {
        build_veil(s_back, f);
    }
    if (needs_build(s_panel, width, height, right)) {
        build_panel(s_panel, f, right, false);
    }

    const float a = ease(state.shown);
    set_transform(0.0f, 0.0f, a);
    draw_static(s_back);

    const float shift = -(right + 170.0f * u) * (1.0f - a);
    set_transform(shift, 0.0f, 1.0f);
    draw_static(s_panel);

    draw_title(model.title, f, 600.0f * u);
    draw_list(model.list, f, f.margin, 212.0f * u, 520.0f * u, state, passed / 0.12f, out.entries);
    if (!model.dialog) {
        // Not beyond the slanted edge of the panel, which is 60 units further left at the bottom
        draw_hints(model.list.hints, f, f.margin, height - 67.0f * u, right - 72.0f * u - f.margin);
    }

    if (state.dialog > 0.0f) {
        set_transform(0.0f, 0.0f, 1.0f);
        draw_dialog(model, f, state.dialog, out);
        draw_hints(model.dialog_hints, f, f.margin, height - 67.0f * u);
    }
}

void draw_notice(const std::vector<std::wstring> &lines, float width, float height)
{
    const float u = height / 1080.0f;
    constexpr color BACK = 0xFF16132B;  // as behind the city that comes next
    set_transform(0.0f, 0.0f, 1.0f);
    rectangle(nullptr, 0.0f, 0.0f, width, height, BACK);
    const float step = 48.0f * u;
    float y = height * 0.5f - step * 0.5f * static_cast<float>(lines.size()) + 34.0f * u;
    for (const auto &line : lines) {
        float scale = 1.0f;
        const auto *image = fitting_text(line, 32.0f * u, width * 0.9f, face::text, scale);
        if (image != nullptr) {
            draw_text(image, (width - image->width * scale) * 0.5f, y, scale, 0.0f, PAPER);
        }
        y += step;
    }
}

void draw_main(const main_model &model, const settings &options, animation &state, areas &out, float width, float height,
               double now)
{
    static mesh s_city;
    static mesh s_panel;

    const frame f{width, height, options};
    const float u = f.u;
    const float passed = advance(state, options, now, model.start ? -1 : model.list.selected);
    approach(state.shown, 1.0f, passed / 0.18f);
    out = {};
    out.width = width;
    out.height = height;

    const float center = width * (f.aspect < 1.5f ? 0.66f : 0.6f);
    const float right = f.margin + 590.0f * u;
    if (needs_build(s_panel, width, height, right)) {
        build_panel(s_panel, f, right, true);
    }

    draw_city(s_city, f, center, now, options.motion);

    const float a = ease(state.shown);
    set_transform(-(right + 170.0f * u) * (1.0f - a), 0.0f, 1.0f);
    draw_static(s_panel);

    // The title picture stays in front of the area, as in the design.
    set_transform(0.0f, 0.0f, 1.0f);
    if (model.logo != nullptr) {
        const float w = (f.aspect < 1.5f ? 690.0f : f.aspect < 2.0f ? 800.0f : 900.0f) * u;
        const float h = w * 1252.0f / 1430.0f;
        const float x = center - w * 0.5f + 30.0f * u;
        const float y = height * 0.47f - h * 0.5f;
        picture(model.logo, x, y, x + w, y + h, model.u0, model.v0, model.u1, model.v1);
    }

    set_transform(-(right + 170.0f * u) * (1.0f - a), 0.0f, 1.0f);
    const float bottom = height - 150.0f * u;
    if (!model.start) {
        draw_list(model.list, f, f.margin, bottom - list_height(model.list, f), 560.0f * u, state, passed / 0.12f, out.entries);
        draw_hints(model.list.hints, f, f.margin, height - 67.0f * u);
        return;
    }

    float y = bottom;
    if (!model.prompt.empty()) {
        float scale = 1.0f;
        const auto *image = fitting_text(model.prompt, 50.0f * u, 440.0f * u, face::title, scale);
        const float text_width = image != nullptr ? image->width * scale : 0.0f;
        const float left = f.margin + 18.0f * u;
        selection(f, left, y - 84.0f * u, left + std::max(480.0f * u, text_width + 86.0f * u), y, 1.0f);
        if (image != nullptr) {
            const float pulse = options.motion ? 0.86f + 0.14f * static_cast<float>(std::cos(std::fmod(now, 2.0) * 3.14159265)) : 1.0f;
            draw_text(image, left + 22.0f * u, y - 42.0f * u + static_cast<float>(image->size) * scale * CAP, scale, 0.0f,
                      fade(PAPER, pulse));
        }
        y -= 130.0f * u;
    }

    if (model.progress >= 0.0f) {
        const float bar = 480.0f * u;
        slanted_box(f.margin, y - 20.0f * u, f.margin + bar, y, INK);
        const float filled = (bar - 8.0f * u) * std::clamp(model.progress, 0.0f, 1.0f);
        if (filled >= 1.0f) {
            slanted_box(f.margin + 4.0f * u, y - 16.0f * u, f.margin + 4.0f * u + filled, y - 4.0f * u, YELLOW);
        }
        y -= 52.0f * u;
    }

    for (size_t i = model.status.size(); i-- > 0;) {
        float scale = 1.0f;
        const auto *image = fitting_text(model.status[i], 28.0f * u, 520.0f * u, face::text, scale);
        draw_text(image, f.margin, y, scale, 0.0f, PAPER);
        y -= 38.0f * u;
    }
}

}  // namespace menu_view
