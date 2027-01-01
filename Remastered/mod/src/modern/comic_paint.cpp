#include "comic_paint.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace comic_paint {

namespace {

constexpr int FINE = 2;  // painted this much larger
constexpr int W = POSE_WIDTH * FINE;
constexpr int H = POSE_HEIGHT * FINE;
constexpr uint32_t INK = 0x0B0A14;
constexpr uint32_t PAPER = 0xFFFBEF;

struct point {
    float x, y;
};
using contour = std::vector<point>;
using shape = std::vector<contour>;

struct random_t {
    uint32_t value;
    float next(float low, float high)
    {
        value = value * 1664525u + 1013904223u;
        return low + (high - low) * static_cast<float>(value >> 12) / 1048575.0f;
    }
};

// Letter as polygons, few corners per curve so that it looks cut with a knife. y downwards, height of the font = 1
shape letter(HDC dc, char ch, float &advance)
{
    constexpr float EM = 512;
    MAT2 identity{};
    identity.eM11.value = 1;
    identity.eM22.value = 1;
    GLYPHMETRICS gm{};
    shape result;
    const DWORD size = GetGlyphOutlineA(dc, static_cast<UINT>(ch), GGO_NATIVE, &gm, 0, nullptr, &identity);
    advance = 0;
    if (size == GDI_ERROR) {
        return result;
    }
    advance = static_cast<float>(gm.gmCellIncX) / EM;
    std::vector<uint8_t> data(size);
    GetGlyphOutlineA(dc, static_cast<UINT>(ch), GGO_NATIVE, &gm, size, data.data(), &identity);
    const auto to_point = [](const POINTFX &p) {
        return point{(static_cast<float>(p.x.value) + static_cast<float>(p.x.fract) / 65536.0f) / EM,
                     -(static_cast<float>(p.y.value) + static_cast<float>(p.y.fract) / 65536.0f) / EM};
    };
    for (DWORD at = 0; at + sizeof(TTPOLYGONHEADER) <= size;) {
        TTPOLYGONHEADER head{};
        std::memcpy(&head, &data[at], sizeof(head));
        if (head.cb < sizeof(head) || at + head.cb > size) {
            break;
        }
        contour line{to_point(head.pfxStart)};
        for (DWORD pos = at + sizeof(head); pos + 4 <= at + head.cb;) {
            WORD type = 0;
            WORD count = 0;
            std::memcpy(&type, &data[pos], 2);
            std::memcpy(&count, &data[pos + 2], 2);
            pos += 4;
            std::vector<POINTFX> points(count);
            std::memcpy(points.data(), &data[pos], count * sizeof(POINTFX));
            pos += count * sizeof(POINTFX);
            if (type == TT_PRIM_LINE) {
                for (const auto &p : points) {
                    line.push_back(to_point(p));
                }
                continue;
            }
            for (int i = 0; i + 1 < count; ++i) {
                const point control = to_point(points[i]);
                point end = to_point(points[i + 1]);
                if (i + 2 < count) {
                    end = {(control.x + end.x) * 0.5f, (control.y + end.y) * 0.5f};
                }
                const point start = line.back();
                line.push_back({start.x * 0.25f + control.x * 0.5f + end.x * 0.25f, start.y * 0.25f + control.y * 0.5f + end.y * 0.25f});
                line.push_back(end);
            }
        }
        result.push_back(line);
        at += head.cb;
    }
    return result;
}

shape word_shape(const char *word, random_t &random, float width, float height, point middle, float angle)
{
    shape all;
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT font = CreateFontA(-512, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET, OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS,
                             ANTIALIASED_QUALITY, VARIABLE_PITCH | FF_SWISS, "Impact");
    auto *old = SelectObject(dc, font);
    const int count = static_cast<int>(std::strlen(word));
    float pen = 0;
    for (int i = 0; i < count; ++i) {
        float advance = 0;
        const auto parts = letter(dc, word[i], advance);
        const float t = count > 1 ? static_cast<float>(i) / static_cast<float>(count - 1) : 0.5f;
        // Grows towards the end, every second letter leans the other way
        const float size = 0.80f + 0.42f * t + random.next(-0.05f, 0.05f);
        const float turn = (i % 2 == 0 ? -1.0f : 1.0f) * random.next(0.03f, 0.09f);
        const float drop = (i % 2 == 0 ? 1.0f : -1.0f) * random.next(0.01f, 0.045f);
        const float cs = std::cos(turn) * size;
        const float sn = std::sin(turn) * size;
        for (const auto &part : parts) {
            contour moved;
            for (const auto &p : part) {
                const float x = p.x - advance * 0.5f + random.next(-0.007f, 0.007f);
                const float y = p.y + 0.4f + random.next(-0.007f, 0.007f);
                moved.push_back({pen + advance * size * 0.5f + x * cs - y * sn - y * 0.16f * size, x * sn + y * cs + drop});
            }
            all.push_back(moved);
        }
        pen += advance * size * 0.99f;
    }
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);

    // Turn, then fit into the place
    const float cs = std::cos(angle);
    const float sn = std::sin(angle);
    point low{1e9f, 1e9f};
    point high{-1e9f, -1e9f};
    for (auto &part : all) {
        for (auto &p : part) {
            p = {p.x * cs - p.y * sn, p.x * sn + p.y * cs};
            low = {std::min(low.x, p.x), std::min(low.y, p.y)};
            high = {std::max(high.x, p.x), std::max(high.y, p.y)};
        }
    }
    if (all.empty()) {
        return all;
    }
    const float scale = std::min(width / (high.x - low.x), height / (high.y - low.y));
    for (auto &part : all) {
        for (auto &p : part) {
            p = {middle.x + (p.x - (low.x + high.x) * 0.5f) * scale, middle.y + (p.y - (low.y + high.y) * 0.5f) * scale};
        }
    }
    return all;
}

// Signed distance to the edge in fine pixels, negative inside
class field {
public:
    explicit field(const shape &s) : d_(static_cast<size_t>(W) * H)
    {
        std::vector<uint8_t> mask(d_.size());
        fill(s, mask);
        std::vector<float> inside(d_.size());
        for (size_t i = 0; i < d_.size(); ++i) {
            d_[i] = mask[i] != 0 ? 0 : 1e12f;
            inside[i] = mask[i] != 0 ? 1e12f : 0;
        }
        transform(d_);
        transform(inside);
        for (size_t i = 0; i < d_.size(); ++i) {
            d_[i] = std::sqrt(d_[i]) - std::sqrt(inside[i]);
        }
    }

    float at(int x, int y) const
    {
        return d_[static_cast<size_t>(std::clamp(y, 0, H - 1)) * W + static_cast<size_t>(std::clamp(x, 0, W - 1))];
    }

private:
    std::vector<float> d_;

    static void fill(const shape &s, std::vector<uint8_t> &mask)
    {
        std::vector<std::pair<float, int>> cuts;
        for (int y = 0; y < H; ++y) {
            cuts.clear();
            const float line = static_cast<float>(y) + 0.5f;
            for (const auto &c : s) {
                for (size_t i = 0, j = c.size() - 1; i < c.size(); j = i++) {
                    const point a = c[j];
                    const point b = c[i];
                    if ((a.y <= line) != (b.y <= line)) {
                        cuts.emplace_back(a.x + (line - a.y) / (b.y - a.y) * (b.x - a.x), b.y > a.y ? 1 : -1);
                    }
                }
            }
            std::sort(cuts.begin(), cuts.end());
            int winding = 0;
            for (size_t i = 0; i + 1 < cuts.size(); ++i) {
                winding += cuts[i].second;
                if (winding != 0) {
                    const int from = std::clamp(static_cast<int>(std::ceil(cuts[i].first - 0.5f)), 0, W);
                    const int to = std::clamp(static_cast<int>(std::ceil(cuts[i + 1].first - 0.5f)), 0, W);
                    for (int x = from; x < to; ++x) {
                        mask[static_cast<size_t>(y) * W + x] = 1;
                    }
                }
            }
        }
    }

    // Squared distance to the nearest zero (Felzenszwalb, Huttenlocher)
    static void transform(std::vector<float> &f)
    {
        std::vector<float> g(W + 1);
        std::vector<float> z(W + 2);
        std::vector<int> v(W + 1);
        const auto run = [&](float *data, int n, int step) {
            for (int i = 0; i < n; ++i) {
                g[i] = data[i * step];
            }
            const auto square = [](int x) { return static_cast<float>(x) * static_cast<float>(x); };
            int k = 0;
            v[0] = 0;
            z[0] = -1e20f;
            z[1] = 1e20f;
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
                z[k] = k == 0 ? -1e20f : s;
                z[k + 1] = 1e20f;
            }
            k = 0;
            for (int q = 0; q < n; ++q) {
                while (z[k + 1] < static_cast<float>(q)) {
                    ++k;
                }
                data[q * step] = square(q - v[k]) + g[v[k]];
            }
        };
        for (int x = 0; x < W; ++x) {
            run(&f[static_cast<size_t>(x)], H, W);
        }
        for (int y = 0; y < H; ++y) {
            run(&f[static_cast<size_t>(y) * W], W, 1);
        }
    }
};

struct pixel {
    float r = 0, g = 0, b = 0, a = 0;  // multiplied by alpha

    void over(uint32_t color, float cover)
    {
        if (cover <= 0) {
            return;
        }
        const float rest = 1 - cover;
        r = static_cast<float>(color >> 16 & 255) * cover + r * rest;
        g = static_cast<float>(color >> 8 & 255) * cover + g * rest;
        b = static_cast<float>(color & 255) * cover + b * rest;
        a = cover + a * rest;
    }
};

float edge(float d)
{
    return std::clamp(0.5f - d, 0.0f, 1.0f);
}

// Dots on a turned grid. amount 0 = none, 1 = everything covered
float dots(int x, int y, float cell, float angle, float shift, float amount)
{
    if (amount <= 0) {
        return 0;
    }
    const float cs = std::cos(angle);
    const float sn = std::sin(angle);
    const float u = (static_cast<float>(x) * cs + static_cast<float>(y) * sn) / cell + shift;
    const float v = (static_cast<float>(y) * cs - static_cast<float>(x) * sn) / cell + shift * 0.5f;
    const float d = std::hypot(u - std::floor(u) - 0.5f, v - std::floor(v) - 0.5f) * cell;
    return edge(d - amount * 0.74f * cell);
}

}  // namespace

std::vector<uint32_t> paint(const char *word, const palette &colors, uint32_t seed)
{
    constexpr float F = FINE;
    const point middle{W * 0.5f, H * 0.5f};
    random_t random{seed * 7919u + 17u};

    const shape front = word_shape(word, random, W * 0.84f, H * 0.62f, middle, -0.12f);
    if (front.empty()) {
        return {};
    }

    const field letters(front);
    constexpr float ink = 8 * F;
    constexpr float cell = 11 * F;

    std::vector<uint32_t> result(static_cast<size_t>(WIDTH) * HEIGHT);
    std::vector<pixel> fine(static_cast<size_t>(W) * H);
    for (int pose = 0; pose < 4; ++pose) {
        const bool impact = pose == 0;
        const bool fading = pose == 3;
        const int off = static_cast<int>((impact ? 13.0f : fading ? 11.0f : pose == 1 ? 7.0f : 8.5f) * F);
        const float shift = pose == 2 ? 0.37f : 0;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                pixel p{};
                const float d = letters.at(x, y);
                const float down = static_cast<float>(y) / H;
                // Misplaced colours below everything, the second one beyond the ink block
                p.over(colors.first, edge(letters.at(x + off, y - off / 2) - ink));
                p.over(colors.second, edge(letters.at(x - off - 12 * FINE, y - off * 3 / 4) - ink));
                // Ink block below the letters
                float block = d;
                for (int k = 2; k <= 12; k += 2) {
                    block = std::min(block, letters.at(x - k * FINE, y - k * FINE));
                }
                p.over(INK, edge(block - ink));

                const float inside = edge(d);
                if (inside > 0) {
                    if (impact) {
                        p.over(PAPER, inside);
                    } else {
                        p.over(colors.light, inside);
                        p.over(colors.dots, inside * dots(x, y, cell, 0.35f, shift, std::clamp((down - 0.30f) * 1.55f, 0.0f, 1.0f)));
                        // Light edge at the upper left
                        constexpr int s = 4 * FINE;
                        p.over(PAPER, inside * edge(-3.0f - letters.at(x - s, y - s)));
                    }
                }
                if (fading) {
                    const float along = static_cast<float>(x) / W * 0.6f + down * 0.4f;
                    const float keep = dots(x, y, cell * 1.35f, 0.35f, 0, 0.78f - 0.55f * along);
                    p.r *= keep;
                    p.g *= keep;
                    p.b *= keep;
                    p.a *= keep;
                }
                fine[static_cast<size_t>(y) * W + x] = p;
            }
        }

        for (int y = 0; y < POSE_HEIGHT; ++y) {
            for (int x = 0; x < POSE_WIDTH; ++x) {
                pixel sum{};
                for (int k = 0; k < FINE * FINE; ++k) {
                    const auto &p = fine[static_cast<size_t>(y * FINE + k / FINE) * W + static_cast<size_t>(x * FINE + k % FINE)];
                    sum.r += p.r;
                    sum.g += p.g;
                    sum.b += p.b;
                    sum.a += p.a;
                }
                uint32_t color = 0;
                if (sum.a > 0.01f) {
                    const auto byte = [&](float v) { return static_cast<uint32_t>(std::clamp(v / sum.a, 0.0f, 255.0f) + 0.5f); };
                    color = static_cast<uint32_t>(sum.a / (FINE * FINE) * 255 + 0.5f) << 24 | byte(sum.r) << 16 | byte(sum.g) << 8 | byte(sum.b);
                }
                result[static_cast<size_t>(y + (pose / 2) * POSE_HEIGHT) * WIDTH + static_cast<size_t>(x + (pose % 2) * POSE_WIDTH)] = color;
            }
        }
    }
    return result;
}

}  // namespace comic_paint
