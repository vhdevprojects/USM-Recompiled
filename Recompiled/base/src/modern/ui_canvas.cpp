#include "ui_canvas.h"

#include "ui_shader.h"

#include "func_wrapper.h"
#include "variable.h"

#include <windows.h>

#include <d3d9.h>
#include <d3dcommon.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>

namespace ui {

namespace {

[[gnu::format(printf, 1, 2)]] void log_line(const char *format, ...)
{
    static const std::string path = [] {
        char exe[MAX_PATH]{};
        GetModuleFileNameA(nullptr, exe, MAX_PATH - 1);
        std::string result{exe};
        const auto pos = result.find_last_of("\\/");
        return (pos == std::string::npos ? std::string{} : result.substr(0, pos + 1)) + "usm_modern.log";
    }();
    if (FILE *file = std::fopen(path.c_str(), "a")) {
        std::fprintf(file, "%10lu [Ui] ", GetTickCount());
        va_list args;
        va_start(args, format);
        std::vfprintf(file, format, args);
        va_end(args);
        std::fputc('\n', file);
        std::fclose(file);
    }
}

template <typename T>
void release(T *&object)
{
    if (object != nullptr) {
        object->lpVtbl->Release(object);
        object = nullptr;
    }
}

// ---------------------------------------------------------------------------------------------
// One texture with all letters (distance fields) and symbols, independent of the resolution

constexpr int ATLAS_WIDTH = 2048;
constexpr int LEVELS = 4;                // mip levels, so all places are multiples of 8
constexpr float FONT_SIZE = 64;          // pixels in the atlas
constexpr int FINE = 4;                  // letters are measured this much larger
constexpr int SPREAD = 11;               // distance around the letters in pixels
constexpr float SYMBOL_SIZES[SYM_COUNT] = {72, 72, 48, 36, 40, 32, 32, 40, 40, 40, 40, 72, 72, 40};  // half width

struct cell {
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
    float x = 0, y = 0;  // from the pen position to the left top edge
    float w = 0, h = 0;
    float advance = 0;
};

struct atlas_t {
    int height = 0;
    std::vector<uint32_t> pixels;
    cell glyphs[FONT_COUNT][256];
    cell symbols[SYM_COUNT];
    int shelf_x = 0, shelf_y = 0, shelf_h = 0;

    std::pair<int, int> place(int w, int h)
    {
        w = (w + 15) & ~7;
        h = (h + 15) & ~7;
        if (shelf_x + w > ATLAS_WIDTH) {
            shelf_x = 0;
            shelf_y += shelf_h;
            shelf_h = 0;
        }

        const std::pair<int, int> result{shelf_x + 4, shelf_y + 4};
        shelf_x += w;
        shelf_h = std::max(shelf_h, h);
        height = std::max(height, shelf_y + shelf_h);
        pixels.resize(static_cast<size_t>(ATLAS_WIDTH) * height);
        return result;
    }

    uint32_t &at(int x, int y) { return pixels[static_cast<size_t>(y) * ATLAS_WIDTH + x]; }
};

// Squared distance to the nearest zero entry of a line (Felzenszwalb, Huttenlocher)
void distance_line(float *f, int n, int step, std::vector<float> &g, std::vector<int> &v, std::vector<float> &z)
{
    for (int i = 0; i < n; ++i) {
        g[i] = f[i * step];
    }

    int k = 0;
    v[0] = 0;
    z[0] = -1e20f;
    z[1] = 1e20f;
    const auto square = [](int x) { return static_cast<float>(x) * static_cast<float>(x); };
    for (int q = 1; q < n; ++q) {
        float s = 0;
        while (true) {
            s = ((g[q] + square(q)) - (g[v[k]] + square(v[k]))) / static_cast<float>(2 * (q - v[k]));
            if (s > z[k] || k == 0) {
                break;
            }
            --k;
        }
        if (s > z[k]) {
            ++k;
        }
        v[k] = q;
        z[k] = (k == 0 ? -1e20f : s);
        z[k + 1] = 1e20f;
    }

    k = 0;
    for (int q = 0; q < n; ++q) {
        while (z[k + 1] < static_cast<float>(q)) {
            ++k;
        }
        f[q * step] = square(q - v[k]) + g[v[k]];
    }
}

void distance_field(std::vector<float> &f, int w, int h)
{
    const auto n = static_cast<size_t>(std::max(w, h)) + 2;
    std::vector<float> g(n);
    std::vector<int> v(n);
    std::vector<float> z(n);
    for (int x = 0; x < w; ++x) {
        distance_line(f.data() + x, h, w, g, v, z);
    }
    for (int y = 0; y < h; ++y) {
        distance_line(f.data() + static_cast<size_t>(y) * w, w, 1, g, v, z);
    }
}

void add_font(atlas_t &atlas, HDC dc, int font)
{
    constexpr const char *NAMES[FONT_COUNT] = {"Bahnschrift", "Bahnschrift Condensed"};
    auto *handle = CreateFontA(-static_cast<int>(FONT_SIZE) * FINE, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET,
                               OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH | FF_SWISS, NAMES[font]);
    auto *old = SelectObject(dc, handle);
    char face[64]{};
    GetTextFaceA(dc, sizeof(face), face);
    if (std::strncmp(face, "Bahnschrift", 11) != 0) {
        SelectObject(dc, old);
        DeleteObject(handle);
        handle = CreateFontA(-static_cast<int>(FONT_SIZE) * FINE, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET,
                             OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH | FF_SWISS, "Segoe UI");
        SelectObject(dc, handle);
    }

    MAT2 identity{};
    identity.eM11.value = 1;
    identity.eM22.value = 1;
    std::vector<uint8_t> source;
    std::vector<float> outside;
    std::vector<float> inside;

    for (int ch = 32; ch < 256; ++ch) {
        GLYPHMETRICS gm{};
        const DWORD bytes = GetGlyphOutlineA(dc, static_cast<UINT>(ch), GGO_GRAY8_BITMAP, &gm, 0, nullptr, &identity);
        auto &g = atlas.glyphs[font][ch];
        if (bytes == GDI_ERROR) {
            continue;
        }

        g.advance = static_cast<float>(gm.gmCellIncX) / FINE;
        if (bytes == 0 || ch == ' ' || ch == 0xA0) {
            continue;
        }

        source.assign(bytes, 0);
        GetGlyphOutlineA(dc, static_cast<UINT>(ch), GGO_GRAY8_BITMAP, &gm, bytes, source.data(), &identity);
        const int gw = static_cast<int>(gm.gmBlackBoxX);
        const int gh = static_cast<int>(gm.gmBlackBoxY);
        const int pitch = (gw + 3) & ~3;
        const int w = (gw + FINE - 1) / FINE + 2 * SPREAD;
        const int h = (gh + FINE - 1) / FINE + 2 * SPREAD;
        const int fw = w * FINE;
        const int fh = h * FINE;
        outside.assign(static_cast<size_t>(fw) * fh, 1e12f);
        inside.assign(static_cast<size_t>(fw) * fh, 0);
        for (int y = 0; y < gh; ++y) {
            for (int x = 0; x < gw; ++x) {
                if (source[static_cast<size_t>(y) * pitch + x] >= 32) {
                    const auto i = static_cast<size_t>(y + SPREAD * FINE) * fw + x + SPREAD * FINE;
                    outside[i] = 0;
                    inside[i] = 1e12f;
                }
            }
        }
        distance_field(outside, fw, fh);
        distance_field(inside, fw, fh);

        const auto [left, top] = atlas.place(w, h);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                // Mean of the four fine pixels around the middle
                float d = 0;
                for (int k = 0; k < 4; ++k) {
                    const auto i = static_cast<size_t>(y * FINE + FINE / 2 - (k >> 1)) * fw + x * FINE + FINE / 2 - (k & 1);
                    d += std::sqrt(inside[i]) - std::sqrt(outside[i]);
                }
                const float value = std::clamp(d / (4.0f * FINE * SPREAD) * 0.5f + 0.5f, 0.0f, 1.0f);
                const auto byte = static_cast<uint32_t>(value * 255 + 0.5f);
                atlas.at(left + x, top + y) = 0xFF000000u | byte * 0x10101u;
            }
        }

        g.x = static_cast<float>(gm.gmptGlyphOrigin.x) / FINE - SPREAD;
        g.y = static_cast<float>(-gm.gmptGlyphOrigin.y) / FINE - SPREAD;
        g.w = static_cast<float>(w);
        g.h = static_cast<float>(h);
        g.u0 = static_cast<float>(left);
        g.v0 = static_cast<float>(top);
    }

    SelectObject(dc, old);
    DeleteObject(handle);
}

// Small picture, coordinates from -1 to 1 with y downwards
struct sketch {
    using line_t = std::vector<vec2>;

    int size;
    float radius;  // pixels per unit
    std::vector<std::array<float, 4>> data;  // colours multiplied by alpha

    sketch(int n, float r) : size(n), radius(r), data(static_cast<size_t>(n) * n) {}

    template <typename Distance>
    void fill(uint32_t color, Distance distance, const line_t *clip = nullptr)
    {
        const float rgb[3] = {static_cast<float>((color >> 16) & 255) / 255, static_cast<float>((color >> 8) & 255) / 255,
                              static_cast<float>(color & 255) / 255};
        const float opacity = static_cast<float>(color >> 24) / 255;
        const float half = static_cast<float>(size) * 0.5f;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                const vec2 p{(static_cast<float>(x) + 0.5f - half) / radius, (static_cast<float>(y) + 0.5f - half) / radius};
                float a = std::clamp(0.5f - distance(p) * radius, 0.0f, 1.0f) * opacity;
                if (a > 0 && clip != nullptr) {
                    a *= std::clamp(0.5f - polygon(*clip, p) * radius, 0.0f, 1.0f);
                }
                if (a > 0) {
                    auto &d = data[static_cast<size_t>(y) * size + x];
                    for (int i = 0; i < 3; ++i) {
                        d[i] = rgb[i] * a + d[i] * (1 - a);
                    }
                    d[3] = a + d[3] * (1 - a);
                }
            }
        }
    }

    static float segment(vec2 p, vec2 a, vec2 b)
    {
        const vec2 e{b.x - a.x, b.y - a.y};
        const vec2 w{p.x - a.x, p.y - a.y};
        const float t = std::clamp((w.x * e.x + w.y * e.y) / std::max(e.x * e.x + e.y * e.y, 1e-9f), 0.0f, 1.0f);
        return std::hypot(w.x - e.x * t, w.y - e.y * t);
    }

    static float polygon(const line_t &points, vec2 p)
    {
        float d = 1e9f;
        bool inside = false;
        for (size_t i = 0, j = points.size() - 1; i < points.size(); j = i++) {
            const auto a = points[i];
            const auto b = points[j];
            d = std::min(d, segment(p, a, b));
            if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) {
                inside = !inside;
            }
        }
        return (inside ? -d : d);
    }

    void shape(const line_t &points, uint32_t color, float outline = 0, const line_t *clip = nullptr)
    {
        if (outline > 0) {
            fill(INK, [&](vec2 p) { return polygon(points, p) - outline; }, clip);
        }
        fill(color, [&](vec2 p) { return polygon(points, p); }, clip);
    }

    void line(vec2 a, vec2 b, float width, uint32_t color, const line_t *clip = nullptr)
    {
        fill(color, [&](vec2 p) { return segment(p, a, b) - width * 0.5f; }, clip);
    }

    void ring(float r, float width, uint32_t color)
    {
        fill(color, [&](vec2 p) { return std::abs(std::hypot(p.x, p.y) - r) - width * 0.5f; });
    }

    void disc(float r, uint32_t color)
    {
        fill(color, [&](vec2 p) { return std::hypot(p.x, p.y) - r; });
    }
};

void add_curve(std::vector<vec2> &out, vec2 a, vec2 b, vec2 c, vec2 d)
{
    for (int i = 0; i < 12; ++i) {
        const float t = static_cast<float>(i) / 12;
        const float s = 1 - t;
        const float k[4] = {s * s * s, 3 * s * s * t, 3 * s * t * t, t * t * t};
        out.push_back({a.x * k[0] + b.x * k[1] + c.x * k[2] + d.x * k[3], a.y * k[0] + b.y * k[1] + c.y * k[2] + d.y * k[3]});
    }
}

std::vector<vec2> head_outline()
{
    std::vector<vec2> head;
    add_curve(head, {0, 1}, {-0.55f, 0.8f}, {-0.82f, 0.15f}, {-0.78f, -0.3f});
    add_curve(head, {-0.78f, -0.3f}, {-0.7f, -1.15f}, {0.7f, -1.15f}, {0.78f, -0.3f});
    add_curve(head, {0.78f, -0.3f}, {0.82f, 0.15f}, {0.55f, 0.8f}, {0, 1});
    return head;
}

// Simple own drawings: an egg-shaped head with two eyes
void draw_head(sketch &c, bool venom)
{
    const auto head = head_outline();
    c.shape(head, venom ? 0xFF1B1A26 : RED, 0.11f);

    if (!venom) {
        c.shape({{0.25f, -1.2f}, {1.2f, -1.2f}, {1.2f, 1.2f}, {0.25f, 1.2f}}, 0x733C0014, 0, &head);
        const vec2 middle{0, 0.08f};
        vec2 spokes[10];
        for (int i = 0; i < 10; ++i) {
            const float a = static_cast<float>(i) * 0.62831853f;
            spokes[i] = {std::cos(a), std::sin(a)};
            c.line(middle, {spokes[i].x * 1.3f, middle.y + spokes[i].y * 1.3f}, 0.045f, 0xC00A050F, &head);
        }
        for (const float r : {0.35f, 0.65f, 0.98f}) {
            for (int i = 0; i < 10; ++i) {
                const auto a = spokes[i];
                const auto b = spokes[(i + 1) % 10];
                c.line({a.x * r, middle.y + a.y * r}, {b.x * r, middle.y + b.y * r}, 0.045f, 0xC00A050F, &head);
            }
        }
    }

    for (const float s : {-1.0f, 1.0f}) {
        c.shape(venom ? sketch::line_t{{0.1f * s, 0.12f}, {0.72f * s, -0.52f}, {0.66f * s, 0}, {0.4f * s, 0.26f}}
                      : sketch::line_t{{0.12f * s, 0.14f}, {0.66f * s, -0.36f}, {0.64f * s, 0.06f}, {0.36f * s, 0.3f}},
                0xFFFFFFFF, 0.1f);
    }

    if (venom) {
        sketch::line_t teeth;
        for (int i = 0; i <= 8; ++i) {
            teeth.push_back({-0.48f + static_cast<float>(i) * 0.12f, (i % 2 != 0 ? 0.62f : 0.42f)});
        }
        teeth.push_back({0.4f, 0.4f});
        teeth.push_back({-0.4f, 0.4f});
        c.shape(teeth, 0xFFFFFFFF, 0.04f);
    }
}

// Red head with black strands, ragged eyes and a wide mouth
void draw_carnage(sketch &c)
{
    constexpr uint32_t BLACK = 0xFF12060C;
    constexpr uint32_t WHITE = 0xFFFFFFFF;
    const auto head = head_outline();
    c.shape(head, 0xFFC4142B, 0.11f);
    c.shape({{0.3f, -1.2f}, {1.2f, -1.2f}, {1.2f, 1.2f}, {0.3f, 1.2f}}, 0x663C0014, 0, &head);
    const sketch::line_t strands[] = {{{-0.08f, -1.1f}, {0.1f, -1.1f}, {0.02f, -0.66f}, {0.12f, -0.36f}, {-0.05f, -0.1f}, {-0.02f, -0.6f}},
                                      {{-0.5f, -1.1f}, {-0.3f, -1.1f}, {-0.36f, -0.78f}, {-0.2f, -0.5f}, {-0.46f, -0.72f}},
                                      {{0.32f, -1.1f}, {0.54f, -1.1f}, {0.42f, -0.76f}, {0.26f, -0.52f}, {0.33f, -0.8f}},
                                      {{-0.95f, 0.1f}, {-0.6f, 0.2f}, {-0.44f, 0.4f}, {-0.66f, 0.34f}, {-0.95f, 0.42f}},
                                      {{0.95f, 0.05f}, {0.62f, 0.18f}, {0.46f, 0.4f}, {0.68f, 0.32f}, {0.95f, 0.4f}},
                                      {{-0.14f, 1.1f}, {0.02f, 0.86f}, {0.2f, 1.1f}}};
    for (const auto &s : strands) {
        c.shape(s, BLACK, 0, &head);
    }

    for (const float s : {-1.0f, 1.0f}) {
        c.shape({{0.08f * s, 0.12f}, {0.2f * s, -0.12f}, {0.32f * s, -0.1f}, {0.4f * s, -0.36f}, {0.52f * s, -0.28f},
                 {0.76f * s, -0.62f}, {0.68f * s, -0.12f}, {0.6f * s, -0.1f}, {0.56f * s, 0.14f}, {0.42f * s, 0.08f},
                 {0.34f * s, 0.24f}, {0.24f * s, 0.1f}},
                WHITE, 0.08f);
    }

    c.shape({{-0.52f, 0.36f}, {-0.2f, 0.42f}, {0.2f, 0.42f}, {0.52f, 0.36f}, {0.34f, 0.72f}, {0, 0.84f}, {-0.34f, 0.72f}}, BLACK, 0.03f);
    sketch::line_t upper{{-0.46f, 0.39f}};
    sketch::line_t lower{{-0.3f, 0.7f}};
    for (int i = 0; i < 7; ++i) {
        const float x = -0.4f + static_cast<float>(i) * 0.133f;
        upper.push_back({x, (i % 2 == 0 ? 0.6f : 0.44f)});
        if (i > 0 && i < 6) {
            lower.push_back({x * 0.8f, (i % 2 == 0 ? 0.74f : 0.62f)});
        }
    }
    upper.push_back({0.46f, 0.39f});
    upper.push_back({0.2f, 0.42f});
    upper.push_back({-0.2f, 0.42f});
    lower.push_back({0.3f, 0.7f});
    lower.push_back({0, 0.81f});
    c.shape(upper, WHITE);
    c.shape(lower, WHITE);
}

void draw_peter(sketch &c)
{
    constexpr uint32_t HAIR = 0xFF5A3420;
    const auto head = head_outline();
    c.shape(head, 0xFFF2BE94, 0.11f);
    c.shape({{0.34f, -1.2f}, {1.2f, -1.2f}, {1.2f, 1.2f}, {0.2f, 1.2f}}, 0x40A04A3C, 0, &head);
    c.shape({{-0.84f, -0.1f}, {-0.86f, -0.6f}, {-0.6f, -1.0f}, {-0.1f, -1.16f}, {0.5f, -1.08f}, {0.86f, -0.6f}, {0.82f, -0.06f},
             {0.66f, -0.44f}, {0.4f, -0.36f}, {0.3f, -0.56f}, {0.0f, -0.3f}, {-0.14f, -0.54f}, {-0.46f, -0.3f}, {-0.6f, -0.46f}},
            HAIR, 0.09f);
    for (const float s : {-1.0f, 1.0f}) {
        c.line({0.2f * s, -0.14f}, {0.5f * s, -0.18f}, 0.1f, 0xFF3A2016);
        c.shape({{0.2f * s, 0.02f}, {0.36f * s, -0.05f}, {0.52f * s, 0.02f}, {0.36f * s, 0.12f}}, 0xFFFFFFFF, 0.05f);
        c.line({0.35f * s, 0.02f}, {0.35f * s, 0.06f}, 0.12f, INK);
    }
    c.line({0.02f, 0.14f}, {0.08f, 0.32f}, 0.05f, 0xFFA8603F);
    c.line({-0.2f, 0.56f}, {0.22f, 0.52f}, 0.07f, 0xFF7A2E28);
}

void draw_symbol(sketch &c, int id)
{
    constexpr uint32_t WHITE = 0xFFFFFFFF;
    switch (id) {
    case SYM_SPIDER: draw_head(c, false); break;
    case SYM_VENOM: draw_head(c, true); break;
    case SYM_FLAG:
        c.shape({{-0.9f, -0.9f}, {0.95f, -0.9f}, {0.95f, 0.25f}, {-0.55f, 0.25f}, {-0.55f, 0.95f}, {-0.9f, 0.95f}}, INK, 0.05f);
        for (int i = 0; i < 8; ++i) {
            const float x = -0.52f + 0.35f * static_cast<float>(i % 4);
            const float y = -0.78f + 0.45f * static_cast<float>(i / 4);
            if ((i % 4 + i / 4) % 2 == 0) {
                c.shape({{x, y}, {x + 0.35f, y}, {x + 0.35f, y + 0.45f}, {x, y + 0.45f}}, PAPER);
            }
        }
        break;
    case SYM_CLOCK:
        c.ring(0.72f, 0.24f, WHITE);
        c.line({}, {0, -0.42f}, 0.2f, WHITE);
        c.line({}, {0.3f, 0.12f}, 0.2f, WHITE);
        break;
    case SYM_GEM: c.shape({{0, -0.78f}, {0.78f, 0}, {0, 0.78f}, {-0.78f, 0}}, WHITE, 0.2f); break;
    case SYM_DOT:
        c.disc(0.9f, INK);
        c.disc(0.62f, WHITE);
        break;
    case SYM_TRIANGLE: c.shape({{0, -0.7f}, {0.65f, 0.5f}, {-0.65f, 0.5f}}, WHITE, 0.22f); break;
    case SYM_ARROW:
        c.shape({{0, -0.82f}, {0.6f, 0.64f}, {0, 0.32f}, {-0.6f, 0.64f}}, WHITE, 0.16f);
        c.shape({{0, -0.82f}, {0.6f, 0.64f}, {0, 0.32f}}, 0xFFBDB6D8);
        break;
    case SYM_POINTER: c.shape({{0, -0.8f}, {0.62f, 0.2f}, {-0.62f, 0.2f}}, WHITE, 0.17f); break;
    case SYM_CROSS:
        for (const auto &[width, color] : {std::pair<float, uint32_t>{0.62f, INK}, std::pair<float, uint32_t>{0.3f, WHITE}}) {
            c.line({-0.55f, -0.55f}, {0.55f, 0.55f}, width, color);
            c.line({-0.55f, 0.55f}, {0.55f, -0.55f}, width, color);
        }
        break;
    case SYM_WEB:
        for (const auto &[width, color] : {std::pair<float, uint32_t>{0.36f, INK}, std::pair<float, uint32_t>{0.13f, WHITE}}) {
            for (int i = 0; i < 6; ++i) {
                const float a = static_cast<float>(i) * 1.04719755f;
                const float b = a + 1.04719755f;
                c.line({}, {std::cos(a) * 0.8f, std::sin(a) * 0.8f}, width, color);
                for (const float r : {0.4f, 0.75f}) {
                    c.line({std::cos(a) * r, std::sin(a) * r}, {std::cos(b) * r, std::sin(b) * r}, width, color);
                }
            }
        }
        break;
    case SYM_PETER: draw_peter(c); break;
    case SYM_CARNAGE: draw_carnage(c); break;
    case SYM_CLAW:
        for (int i = 0; i < 3; ++i) {
            const float x = -0.5f + 0.5f * static_cast<float>(i);
            c.shape({{x + 0.3f, -0.8f}, {x + 0.2f, 0.1f}, {x - 0.28f, 0.8f}, {x, 0}}, WHITE, 0.15f);
        }
        break;
    default: break;
    }
}

void build_atlas(atlas_t &atlas)
{
    atlas.pixels.reserve(static_cast<size_t>(ATLAS_WIDTH) * 1536);
    auto *dc = CreateCompatibleDC(nullptr);
    for (int i = 0; i < FONT_COUNT; ++i) {
        add_font(atlas, dc, i);
    }
    DeleteDC(dc);

    for (int i = 0; i < SYM_COUNT; ++i) {
        const float half = SYMBOL_SIZES[i];
        const int size = static_cast<int>(std::ceil(half * 2.3f)) + 2;
        sketch c{size, half};
        draw_symbol(c, i);
        const auto [left, top] = atlas.place(size, size);
        const auto byte = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f); };
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                const auto &d = c.data[static_cast<size_t>(y) * size + x];
                atlas.at(left + x, top + y) = (byte(d[3]) << 24) | (byte(d[0]) << 16) | (byte(d[1]) << 8) | byte(d[2]);
            }
        }

        auto &g = atlas.symbols[i];
        g.u0 = static_cast<float>(left);
        g.v0 = static_cast<float>(top);
        g.w = g.h = static_cast<float>(size);
    }

    const auto finish = [&atlas](cell &c) {
        c.u1 = (c.u0 + c.w) / static_cast<float>(ATLAS_WIDTH);
        c.v1 = (c.v0 + c.h) / static_cast<float>(atlas.height);
        c.u0 /= static_cast<float>(ATLAS_WIDTH);
        c.v0 /= static_cast<float>(atlas.height);
    };
    for (auto &font : atlas.glyphs) {
        std::for_each(std::begin(font), std::end(font), finish);
    }
    std::for_each(std::begin(atlas.symbols), std::end(atlas.symbols), finish);
}

// ---------------------------------------------------------------------------------------------
// Resources

enum shader_id { S_VERTEX, S_SHAPES, S_MAP, S_COUNT };

struct job_t {
    HANDLE thread = nullptr;
    ID3DBlob *code[S_COUNT]{};
    bool ok = false;
    atlas_t atlas;
};

struct {
    IDirect3DVertexShader9 *vertex = nullptr;
    IDirect3DPixelShader9 *shapes = nullptr;
    IDirect3DPixelShader9 *map = nullptr;
    IDirect3DVertexDeclaration9 *layout = nullptr;
    IDirect3DTexture9 *atlas = nullptr;
    bool failed = false;
    bool ready = false;
} g_gpu;

job_t *g_job = nullptr;
atlas_t g_atlas;  // without pixels

DWORD WINAPI prepare_thread(void *data)
{
    auto &job = *static_cast<job_t *>(data);
    using compile_t = HRESULT(WINAPI *)(const void *, SIZE_T, const char *, const void *, void *, const char *, const char *,
                                        UINT, UINT, ID3DBlob **, ID3DBlob **);
    auto *module = LoadLibraryA("d3dcompiler_47.dll");
    const auto compile = (module != nullptr ? reinterpret_cast<compile_t>(reinterpret_cast<void *>(
                                                  GetProcAddress(module, "D3DCompile")))
                                            : nullptr);
    if (compile == nullptr) {
        log_line("d3dcompiler_47.dll is missing");
        return 0;
    }

    constexpr const char *NAMES[S_COUNT] = {"vs_main", "ps_shapes", "ps_map"};
    for (int i = 0; i < S_COUNT; ++i) {
        ID3DBlob *errors = nullptr;
        const bool ok = SUCCEEDED(compile(UI_HLSL, std::strlen(UI_HLSL), "ui", nullptr, nullptr, NAMES[i],
                                          (i == S_VERTEX ? "vs_3_0" : "ps_3_0"), 1u << 15, 0, &job.code[i], &errors));
        if (!ok) {
            log_line("shader: %s", errors != nullptr ? static_cast<const char *>(errors->lpVtbl->GetBufferPointer(errors)) : "?");
        }
        release(errors);
        if (!ok) {
            return 0;
        }
    }

    build_atlas(job.atlas);
    job.ok = true;
    return 0;
}

bool create_shaders(IDirect3DDevice9 *dev, job_t &job)
{
    const auto code = [&job](int i) {
        return static_cast<const DWORD *>(job.code[i]->lpVtbl->GetBufferPointer(job.code[i]));
    };
    constexpr D3DVERTEXELEMENT9 LAYOUT[] = {{0, 0, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_POSITION, 0},
                                            {0, 16, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_TEXCOORD, 0},
                                            {0, 32, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_TEXCOORD, 1},
                                            {0, 48, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_COLOR, 0},
                                            {0, 52, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_COLOR, 1},
                                            D3DDECL_END()};
    return SUCCEEDED(IDirect3DDevice9_CreateVertexShader(dev, code(S_VERTEX), &g_gpu.vertex)) &&
           SUCCEEDED(IDirect3DDevice9_CreatePixelShader(dev, code(S_SHAPES), &g_gpu.shapes)) &&
           SUCCEEDED(IDirect3DDevice9_CreatePixelShader(dev, code(S_MAP), &g_gpu.map)) &&
           SUCCEEDED(IDirect3DDevice9_CreateVertexDeclaration(dev, LAYOUT, &g_gpu.layout));
}

bool create_atlas(IDirect3DDevice9 *dev, atlas_t &atlas)
{
    if (FAILED(IDirect3DDevice9_CreateTexture(dev, ATLAS_WIDTH, static_cast<UINT>(atlas.height), LEVELS, 0, D3DFMT_A8R8G8B8,
                                              D3DPOOL_MANAGED, &g_gpu.atlas, nullptr))) {
        return false;
    }

    auto pixels = std::move(atlas.pixels);
    int w = ATLAS_WIDTH;
    int h = atlas.height;
    for (UINT level = 0; level < LEVELS; ++level) {
        D3DLOCKED_RECT area{};
        if (FAILED(IDirect3DTexture9_LockRect(g_gpu.atlas, level, &area, nullptr, 0))) {
            release(g_gpu.atlas);
            return false;
        }
        for (int y = 0; y < h; ++y) {
            std::memcpy(static_cast<uint8_t *>(area.pBits) + y * area.Pitch, &pixels[static_cast<size_t>(y) * w],
                        static_cast<size_t>(w) * 4);
        }
        IDirect3DTexture9_UnlockRect(g_gpu.atlas, level);

        // Next level: mean of four pixels
        const int nw = w / 2;
        const int nh = h / 2;
        for (int y = 0; y < nh; ++y) {
            for (int x = 0; x < nw; ++x) {
                const auto *a = &pixels[static_cast<size_t>(2 * y) * w + 2 * x];
                const uint32_t p[4] = {a[0], a[1], a[w], a[w + 1]};
                uint32_t sum[4]{};
                for (const auto v : p) {
                    for (int i = 0; i < 4; ++i) {
                        sum[i] += (v >> (8 * i)) & 255;
                    }
                }
                pixels[static_cast<size_t>(y) * nw + x] = ((sum[0] + 2) / 4) | ((sum[1] + 2) / 4 << 8) |
                                                          ((sum[2] + 2) / 4 << 16) | ((sum[3] + 2) / 4 << 24);
            }
        }
        w = nw;
        h = nh;
    }

    g_atlas = std::move(atlas);
    return true;
}

void __cdecl render_node(void *data)
{
    if (auto *dev = device(); dev != nullptr) {
        static_cast<const canvas *>(data)->render(dev);
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------

uint32_t with_alpha(uint32_t color, float alpha)
{
    return (color & 0xFFFFFFu) |
           (static_cast<uint32_t>(static_cast<float>(color >> 24) * std::clamp(alpha, 0.0f, 1.0f) + 0.5f) << 24);
}

IDirect3DDevice9 *device()
{
    return var<IDirect3DDevice9 *>(0x00971F94);
}

vec2 screen_size()
{
    return {static_cast<float>(var<int>(0x00972688)), static_cast<float>(var<int>(0x0097268C))};
}

float standard_margin(float width, float height)
{
    const float unit = height / 1080;
    return std::clamp(width * 0.045f, 48 * unit, 96 * unit);
}

void prepare()
{
    if (g_job != nullptr || g_gpu.ready || g_gpu.failed) {
        return;
    }

    g_job = new job_t;
    g_job->thread = CreateThread(nullptr, 0, prepare_thread, g_job, 0, nullptr);
    if (g_job->thread == nullptr) {
        delete g_job;
        g_job = nullptr;
        g_gpu.failed = true;
    }
}

bool ready(IDirect3DDevice9 *dev)
{
    if (g_gpu.ready || g_gpu.failed || dev == nullptr) {
        return g_gpu.ready;
    }

    prepare();
    if (g_job == nullptr) {
        return false;
    }

    if (WaitForSingleObject(g_job->thread, 0) == WAIT_OBJECT_0) {
        CloseHandle(g_job->thread);
        D3DDEVICE_CREATION_PARAMETERS created{};
        IDirect3DDevice9_GetCreationParameters(dev, &created);
        const bool pure = (created.BehaviorFlags & D3DCREATE_PUREDEVICE) != 0;  // states cannot be read
        if (pure) {
            log_line("pure device (patch group 34 off), new drawing not possible");
        }
        g_gpu.ready = !pure && g_job->ok && create_shaders(dev, *g_job) && create_atlas(dev, g_job->atlas);
        g_gpu.failed = !g_gpu.ready;
        for (auto *&code : g_job->code) {
            release(code);
        }
        delete g_job;
        g_job = nullptr;
        if (g_gpu.ready) {
            log_line("ready, atlas %d x %d", ATLAS_WIDTH, g_atlas.height);
        } else {
            log_line("preparation failed");
        }
    }

    return g_gpu.ready;
}

// ---------------------------------------------------------------------------------------------

void canvas::begin(float scale)
{
    vertices_.clear();
    batches_.clear();
    const auto size = screen_size();
    width = std::max(size.x, 1.0f);
    height = std::max(size.y, 1.0f);
    u = height / 1080 * scale;
    alpha = 1;
}

void canvas::quad(const vec2 (&p)[4], const float (&a)[4][4], const float (&b)[4], uint32_t color, uint32_t second,
                  IDirect3DTexture9 *texture, bool map)
{
    if (batches_.empty() || batches_.back().texture != texture || batches_.back().map != map) {
        batches_.push_back({texture, map, vertices_.size(), 0});
    }
    batches_.back().count += 6;

    color = with_alpha(color, alpha);
    for (const int i : {0, 1, 2, 2, 1, 3}) {
        vertices_.push_back({{(p[i].x - 0.5f) * 2 / width - 1, 1 - (p[i].y - 0.5f) * 2 / height, 0, 1},
                             {a[i][0], a[i][1], a[i][2], a[i][3]},
                             {b[0], b[1], b[2], b[3]},
                             color,
                             second});
    }
}

void canvas::shape(float x, float y, float w, float h, float slant, uint32_t color, float ring, float mode, float param,
                   uint32_t second)
{
    const vec2 half{w * 0.5f, h * 0.5f};
    const vec2 m{x + half.x, y + half.y};
    const float k = half.y * slant;
    const vec2 e{half.x + std::abs(k) + 1.5f, half.y + 1.5f};
    const vec2 p[4] = {{m.x - e.x, m.y - e.y}, {m.x + e.x, m.y - e.y}, {m.x - e.x, m.y + e.y}, {m.x + e.x, m.y + e.y}};
    const float a[4][4] = {{-e.x, -e.y, half.x, half.y}, {e.x, -e.y, half.x, half.y},
                           {-e.x, e.y, half.x, half.y}, {e.x, e.y, half.x, half.y}};
    quad(p, a, {k, ring, mode, param}, color, second);
}

void canvas::box(float x, float y, float w, float h, float slant, uint32_t color)
{
    shape(x, y, w, h, slant, color, 0, 0, 0, 0);
}

void canvas::frame(float x, float y, float w, float h, float slant, float thickness, uint32_t color)
{
    // Distance t to all four edges, corners stay sharp
    const float t = thickness;
    const float side = t * std::sqrt(1 + slant * slant);
    shape(x - side, y - t, w + 2 * side, h + 2 * t, slant, color, t + 0.75f, 0, 0, 0);  // small overlap, no gap to the box
}

void canvas::dots(float x, float y, float w, float h, float slant, uint32_t color, uint32_t dot_color, float cell, bool to_right)
{
    shape(x, y, w, h, slant, color, 0, 1, (to_right ? -cell : cell), dot_color);
}

void canvas::bar(float x, float y, float w, float h, float slant, float value, uint32_t color, bool from_right)
{
    if (value > 0) {
        shape(x, y, w, h, slant, color, 0, 2, (from_right ? -value : value), 0);
    }
}

void canvas::ticks(float x, float y, float w, float h, float slant, int count, uint32_t color)
{
    shape(x, y, w, h, slant, color, 0, 3, static_cast<float>(count), 0);
}

void canvas::panel(float x, float y, float w, float h, float slant, uint32_t color, bool shadow)
{
    if (shadow) {
        box(x + 10 * u, y + 10 * u, w + 5 * u, h + 5 * u, slant, with_alpha(INK, 0.5f));
    }
    box(x, y, w, h, slant, color);
    frame(x, y, w, h, slant, 5 * u, INK);
}

// A box that lies along the line. Its shader only looks at the distance to its own middle, so it may be turned.
void canvas::line(vec2 from, vec2 to, float thickness, uint32_t color)
{
    const float length = std::hypot(to.x - from.x, to.y - from.y);
    if (length < 0.01f) {
        return;
    }
    const vec2 along{(to.x - from.x) / length, (to.y - from.y) / length};
    const vec2 half{(length + thickness * 0.5f) * 0.5f, thickness * 0.5f};  // small overlap at the ends, no gaps in a bend
    const vec2 e{half.x + 1.5f, half.y + 1.5f};
    const vec2 m{(from.x + to.x) * 0.5f, (from.y + to.y) * 0.5f};
    const float a[4][4] = {{-e.x, -e.y, half.x, half.y}, {e.x, -e.y, half.x, half.y}, {-e.x, e.y, half.x, half.y}, {e.x, e.y, half.x, half.y}};
    vec2 p[4];
    for (int i = 0; i < 4; ++i) {
        p[i] = {m.x + a[i][0] * along.x - a[i][1] * along.y, m.y + a[i][0] * along.y + a[i][1] * along.x};
    }
    quad(p, a, {0, 0, 0, 0}, color, 0);
}

void canvas::keyline(float x, float y, float w, float h, float slant)
{
    const float side = 5 * u * std::sqrt(1 + slant * slant);
    frame(x - side, y - 5 * u, w + 2 * side, h + 10 * u, slant, 5 * u, INK);
    frame(x - side, y - 5 * u, w + 2 * side, h + 10 * u, slant, 2.5f * u, PAPER);
}

void canvas::misprint(float x, float y, float w, float h, float slant, float distance)
{
    box(x - distance, y + distance * 0.8f, w, h, slant, CYAN);
    box(x + distance, y + distance, w, h, slant, MAGENTA);
}

void canvas::disc(vec2 m, float r, uint32_t color, float inner, float sector)
{
    const float e = r + 1.5f;
    const vec2 p[4] = {{m.x - e, m.y - e}, {m.x + e, m.y - e}, {m.x - e, m.y + e}, {m.x + e, m.y + e}};
    const float a[4][4] = {{-e, -e, r, 0}, {e, -e, r, 0}, {-e, e, r, 0}, {e, e, r, 0}};
    quad(p, a, {0, inner, 6, sector}, color, 0);
}

float canvas::text_width(font f, const char *text, float size, float spacing) const
{
    float w = 0;
    const float s = size / FONT_SIZE;
    for (; *text != '\0'; ++text) {
        w += g_atlas.glyphs[f][static_cast<uint8_t>(*text)].advance * s + spacing;
    }
    return w;
}

void canvas::text(font f, const char *text, float x, float y, float size, uint32_t color, float align, const text_style &style)
{
    const float s = size / FONT_SIZE;
    x -= text_width(f, text, size, style.spacing) * align;
    const float b[4] = {0, std::min(style.outline, (SPREAD - 1) * s), 4, SPREAD * s};
    for (; *text != '\0'; ++text) {
        const auto &c = g_atlas.glyphs[f][static_cast<uint8_t>(*text)];
        if (c.w > 0) {
            const float left = x + c.x * s;
            const float top = c.y * s;
            const float bottom = top + c.h * s;
            const float w = c.w * s;
            const vec2 p[4] = {{left - top * style.lean, y + top}, {left + w - top * style.lean, y + top},
                               {left - bottom * style.lean, y + bottom}, {left + w - bottom * style.lean, y + bottom}};
            const float a[4][4] = {{c.u0, c.v0, 0, 0}, {c.u1, c.v0, 0, 0}, {c.u0, c.v1, 0, 0}, {c.u1, c.v1, 0, 0}};
            quad(p, a, b, color, style.outline_color);
        }
        x += c.advance * s + style.spacing;
    }
}

void canvas::title(const char *str, float x, float y, float size, float distance, float align)
{
    const text_style lean{0, INK, TILT, 0};
    text(FONT_NARROW, str, x - distance, y + distance * 0.5f, size, CYAN, align, lean);
    text(FONT_NARROW, str, x + distance, y + distance * 0.8f, size, MAGENTA, align, lean);
    text(FONT_NARROW, str, x, y, size, PAPER, align, lean);
}

void canvas::symbol(symbol_id id, vec2 m, float half, uint32_t color, float angle)
{
    const auto &c = g_atlas.symbols[id];
    const float e = c.w * 0.5f * half / SYMBOL_SIZES[id];
    const float cs = std::cos(angle) * e;
    const float sn = std::sin(angle) * e;
    const vec2 p[4] = {{m.x - cs + sn, m.y - sn - cs}, {m.x + cs + sn, m.y + sn - cs},
                       {m.x - cs - sn, m.y - sn + cs}, {m.x + cs - sn, m.y + sn + cs}};
    const float a[4][4] = {{c.u0, c.v0, 0, 0}, {c.u1, c.v0, 0, 0}, {c.u0, c.v1, 0, 0}, {c.u1, c.v1, 0, 0}};
    quad(p, a, {0, 0, 5, 0}, color, 0);
}

void canvas::image(IDirect3DTexture9 *texture, const vec2 (&corners)[4], const vec2 (&uv)[4], uint32_t color)
{
    if (texture != nullptr) {
        const float a[4][4] = {{uv[0].x, uv[0].y, 0, 0}, {uv[1].x, uv[1].y, 0, 0}, {uv[2].x, uv[2].y, 0, 0}, {uv[3].x, uv[3].y, 0, 0}};
        quad(corners, a, {0, 0, 7, 0}, color, 0, texture);
    }
}

void canvas::two_tone(IDirect3DTexture9 *texture, const vec2 (&corners)[4], const vec2 (&uv)[4], uint32_t dark, uint32_t light)
{
    if (texture != nullptr) {
        const float a[4][4] = {{uv[0].x, uv[0].y, 0, 0}, {uv[1].x, uv[1].y, 0, 0}, {uv[2].x, uv[2].y, 0, 0}, {uv[3].x, uv[3].y, 0, 0}};
        quad(corners, a, {0, 0, 7, 1}, light, dark, texture);
    }
}

void canvas::map_tile(IDirect3DTexture9 *texture, const vec2 (&corners)[4], const vec2 (&uv)[4], vec2 middle, float radius,
                      uint32_t water)
{
    if (texture == nullptr) {
        return;
    }

    float a[4][4];
    for (int i = 0; i < 4; ++i) {
        a[i][0] = uv[i].x;
        a[i][1] = uv[i].y;
        a[i][2] = corners[i].x - middle.x;
        a[i][3] = corners[i].y - middle.y;
    }
    quad(corners, a, {radius, 0, 0, 0}, 0xFFFFFFFF, water, texture, true);
}

void canvas::add_to_scene(float distance)
{
    // nglListAddCustomNode: the function gets the data pointer only. Sorted as transparent.
    struct {
        int type;
        float distance;
    } const sort{1, distance};
    CDECL_CALL(0x0076C3A0, &render_node, this, &sort);
}

void canvas::add_own_scene()
{
    CDECL_CALL(0x0076C970, 1);  // nglListBeginScene
    CDECL_CALL(0x00769DB0, 0);  // nglSetClearFlags: keep the picture
    add_to_scene();
    CDECL_CALL(0x0076A030);  // nglListEndScene
}

void canvas::render(IDirect3DDevice9 *dev) const
{
    if (batches_.empty() || !g_gpu.ready || dev == nullptr) {
        return;
    }

    static constexpr std::pair<D3DRENDERSTATETYPE, DWORD> STATES[] = {
        {D3DRS_ZENABLE, FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ALPHABLENDENABLE, TRUE},
        {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}, {D3DRS_BLENDOP, D3DBLENDOP_ADD},
        {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
        {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_FOGENABLE, FALSE},
        {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_FILLMODE, D3DFILL_SOLID},
        {D3DRS_SHADEMODE, D3DSHADE_GOURAUD}, {D3DRS_WRAP0, 0}, {D3DRS_WRAP1, 0}, {D3DRS_COLORWRITEENABLE, 7}};
    static constexpr std::pair<D3DSAMPLERSTATETYPE, DWORD> SAMPLER[] = {
        {D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP}, {D3DSAMP_MINFILTER, D3DTEXF_LINEAR},
        {D3DSAMP_MAGFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MIPFILTER, D3DTEXF_LINEAR}, {D3DSAMP_SRGBTEXTURE, FALSE},
        {D3DSAMP_MIPMAPLODBIAS, 0}, {D3DSAMP_MAXMIPLEVEL, 0}};

    DWORD old_states[std::size(STATES)]{};
    DWORD old_sampler[std::size(SAMPLER)]{};
    IDirect3DBaseTexture9 *old_texture = nullptr;
    IDirect3DVertexShader9 *old_vertex = nullptr;
    IDirect3DPixelShader9 *old_pixel = nullptr;
    IDirect3DVertexDeclaration9 *old_layout = nullptr;
    IDirect3DVertexBuffer9 *old_stream = nullptr;
    UINT old_offset = 0;
    UINT old_stride = 0;
    UINT old_frequency = 1;
    DWORD old_fvf = 0;
    D3DVIEWPORT9 old_viewport{};
    for (size_t i = 0; i < std::size(STATES); ++i) {
        IDirect3DDevice9_GetRenderState(dev, STATES[i].first, &old_states[i]);
        IDirect3DDevice9_SetRenderState(dev, STATES[i].first, STATES[i].second);
    }
    for (size_t i = 0; i < std::size(SAMPLER); ++i) {
        IDirect3DDevice9_GetSamplerState(dev, 0, SAMPLER[i].first, &old_sampler[i]);
        IDirect3DDevice9_SetSamplerState(dev, 0, SAMPLER[i].first, SAMPLER[i].second);
    }
    IDirect3DDevice9_GetTexture(dev, 0, &old_texture);
    IDirect3DDevice9_GetVertexShader(dev, &old_vertex);
    IDirect3DDevice9_GetPixelShader(dev, &old_pixel);
    IDirect3DDevice9_GetFVF(dev, &old_fvf);
    IDirect3DDevice9_GetVertexDeclaration(dev, &old_layout);
    IDirect3DDevice9_GetStreamSource(dev, 0, &old_stream, &old_offset, &old_stride);
    IDirect3DDevice9_GetStreamSourceFreq(dev, 0, &old_frequency);
    IDirect3DDevice9_GetViewport(dev, &old_viewport);

    const D3DVIEWPORT9 viewport{0, 0, static_cast<DWORD>(width), static_cast<DWORD>(height), 0, 1};
    IDirect3DDevice9_SetViewport(dev, &viewport);
    IDirect3DDevice9_SetStreamSourceFreq(dev, 0, 1);
    IDirect3DDevice9_SetVertexDeclaration(dev, g_gpu.layout);
    IDirect3DDevice9_SetVertexShader(dev, g_gpu.vertex);
    for (const auto &b : batches_) {
        IDirect3DDevice9_SetPixelShader(dev, (b.map ? g_gpu.map : g_gpu.shapes));
        auto *texture = (b.texture != nullptr ? b.texture : g_gpu.atlas);
        IDirect3DDevice9_SetTexture(dev, 0, reinterpret_cast<IDirect3DBaseTexture9 *>(texture));
        IDirect3DDevice9_DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, static_cast<UINT>(b.count / 3), &vertices_[b.start],
                                         sizeof(vertex));
    }

    IDirect3DDevice9_SetViewport(dev, &old_viewport);
    IDirect3DDevice9_SetStreamSourceFreq(dev, 0, old_frequency);
    IDirect3DDevice9_SetStreamSource(dev, 0, old_stream, old_offset, old_stride);
    if (old_fvf != 0) {
        IDirect3DDevice9_SetFVF(dev, old_fvf);
    } else {
        IDirect3DDevice9_SetVertexDeclaration(dev, old_layout);
    }
    IDirect3DDevice9_SetVertexShader(dev, old_vertex);
    IDirect3DDevice9_SetPixelShader(dev, old_pixel);
    IDirect3DDevice9_SetTexture(dev, 0, old_texture);
    for (size_t i = 0; i < std::size(SAMPLER); ++i) {
        IDirect3DDevice9_SetSamplerState(dev, 0, SAMPLER[i].first, old_sampler[i]);
    }
    for (size_t i = 0; i < std::size(STATES); ++i) {
        IDirect3DDevice9_SetRenderState(dev, STATES[i].first, old_states[i]);
    }

    release(old_texture);
    release(old_vertex);
    release(old_pixel);
    release(old_layout);
    release(old_stream);
}

}  // namespace ui
