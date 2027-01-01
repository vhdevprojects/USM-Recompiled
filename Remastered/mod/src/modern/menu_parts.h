#pragma once

#include "menu_canvas.h"
#include "menu_view.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// Building blocks of the new menus, shared by menu_view.cpp and menu_pages.cpp.
namespace menu_view::parts {

using namespace menu_canvas;

inline constexpr color INK = 0xFF0B0A14;
inline constexpr color NIGHT = 0xFF16132B;
inline constexpr color NIGHT_DOTS = 0xFF2A2350;
inline constexpr color PAPER = 0xFFF7F1E3;
inline constexpr color RED = 0xFFE9213B;
inline constexpr color RED_DARK = 0xFFA50F2C;
inline constexpr color CYAN = 0xFF22D3EE;
inline constexpr color MAGENTA = 0xFFFF2E93;
inline constexpr color YELLOW = 0xFFFFD21F;
inline constexpr color MUTED = 0xFF8D87A8;

inline constexpr float SLANT = 0.158f;  // tan 9 degrees
inline constexpr float CAP = 0.35f;     // half of the height of capital letters, relative to the font size
inline constexpr float PI = 3.14159265f;

// Screen in units of 1/1080 of its height
struct frame {
    float w, h;    // pixels
    float u;       // pixels per unit
    float aspect;
    float margin;  // of the content, pixels from the true edge

    frame(float width, float height, const settings &options) : w(width), h(height), u(height / 1080.0f), aspect(width / height)
    {
        const float content = options.safe_width > 0.0f ? std::min(w, h * std::max(options.safe_width, 4.0f / 3.0f)) : w;
        margin = (w - content) * 0.5f + std::clamp(content / u * 0.045f, 48.0f, 96.0f) * u;
    }
};

inline float mix(float a, float b, float t)
{
    return a + (b - a) * t;
}

inline color mix(color a, color b, float t)
{
    color result = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        result |= static_cast<color>(mix(static_cast<float>((a >> shift) & 255), static_cast<float>((b >> shift) & 255), t) + 0.5f) << shift;
    }

    return result;
}

inline float ease(float t)
{
    t = 1.0f - std::clamp(t, 0.0f, 1.0f);
    return 1.0f - t * t * t;
}

inline void approach(float &value, float target, float step)
{
    value = value < target ? std::min(value + step, target) : std::max(value - step, target);
}

// Dots of growing size, strength: 0..1. limit: x that must not be crossed.
template <typename Strength, typename Limit>
void halftone(mesh *to, float x0, float y0, float x1, float y1, float step, color c, Strength &&strength, Limit &&limit)
{
    int row = 0;
    for (float y = y0; y < y1; y += step * 0.5f, ++row) {
        const float edge = limit(y);
        for (float x = x0 + static_cast<float>(row % 2) * step * 0.5f; x < x1; x += step) {
            const float radius = std::min(std::clamp(strength(x, y), 0.0f, 1.0f) * step * 0.52f, edge - x);
            if (radius > 0.4f) {
                dot(to, x, y, radius, c);
            }
        }
    }
}

inline float no_limit(float)
{
    return 1.0e6f;
}

const text_image *fitting_text(const std::wstring &string, float size, float room, face kind, float &scale);

void slanted_box(float x0, float y0, float x1, float y1, color c);
// Red area behind the selected entry
void selection(const frame &f, float x0, float y0, float x1, float y1, float alpha);
void draw_title(const std::wstring &title, const frame &f, float room);
// Returns the place of the last one. With less room they get a second line above and become smaller if needed.
area draw_hints(const std::vector<hint> &hints, const frame &f, float x, float middle, float room = 0);
void draw_dialog(const pause_model &model, const frame &f, float shown, areas &out);
void build_veil(mesh &m, const frame &f);
// The slanted area on the left. right: x of its edge without the slant.
void build_panel(mesh &m, const frame &f, float right, bool web);
// Whole picture behind the pages of the main menu: the city of the game, without its files a drawn one (kept in m)
void draw_city(mesh &m, const frame &f, float moon_x, double now, bool motion);

// Seconds since the last picture. A longer pause means the menu was opened again.
float advance(animation &state, const settings &options, double now, int selected);

}  // namespace menu_view::parts
