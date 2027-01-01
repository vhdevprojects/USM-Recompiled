#pragma once

#include "city_pose.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

// The pizza box: shape, print, the webbing that holds it on the back and where it is held. No dependency on the game, so
// work\pizza\tools can draw the same box and check that it does not go through the body in the poses of the game.
namespace pizza_model {

using city_pose::vec;

constexpr float SIZE = 0.37f;   // metres
constexpr float HIGH = 0.045f;
constexpr float STEP = 0.047f;  // from box to box in a stack

// Place of a box: middle, x = right of the print, y = out of the lid, z = top of the print
struct frame {
    city_pose::rotation turn;
    vec at;

    vec point(vec p) const { return p * turn + at; }
    vec direction(vec d) const { return d * turn; }
};

inline frame operator*(const frame &a, const frame &b)
{
    return {a.turn * b.turn, b.point(a.at)};
}

struct vertex {
    float x, y, z;
    uint32_t color;  // ARGB
    float u, v;
};

// ---------------------------------------------------------------------------------------------
// Print. One picture for everything: the lid, a strip for its edge, one for the lower part, plain colours

constexpr int PICTURE = 512;
constexpr int LID = 440;

struct area {
    float x, y, w, h;  // pixels
};
constexpr area LID_AREA{4, 4, LID, LID};
constexpr area EDGE_AREA{4, 452, LID, 20};
constexpr area BASE_AREA{4, 480, LID, 24};
constexpr area BOTTOM_AREA{456, 4, 48, 48};
constexpr area WHITE_AREA{456, 64, 48, 48};

class painter {
public:
    painter() : data_(static_cast<size_t>(PICTURE) * PICTURE * 3, 1.0f) {}

    void clip(const area &a) { clip_ = a; }

    // distance(x, y) in pixels, below 0 = inside. Only the given part is visited
    template <typename F>
    void fill(float x0, float y0, float x1, float y1, vec color, F distance)
    {
        const int left = static_cast<int>(std::max(x0 - 1, clip_.x)), right = static_cast<int>(std::min(x1 + 1, clip_.x + clip_.w));
        const int top = static_cast<int>(std::max(y0 - 1, clip_.y)), bottom = static_cast<int>(std::min(y1 + 1, clip_.y + clip_.h));
        for (int y = top; y < bottom; ++y) {
            for (int x = left; x < right; ++x) {
                const float a = std::clamp(0.5f - distance(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f), 0.0f, 1.0f);
                if (a > 0) {
                    float *p = &data_[static_cast<size_t>(y * PICTURE + x) * 3];
                    p[0] += (color.x - p[0]) * a;
                    p[1] += (color.y - p[1]) * a;
                    p[2] += (color.z - p[2]) * a;
                }
            }
        }
    }

    void box(float x, float y, float w, float h, vec color)
    {
        fill(x, y, x + w, y + h, color,
             [=](float px, float py) { return std::max({x - px, px - x - w, y - py, py - y - h}); });
    }

    void disc(float x, float y, float r, vec color)
    {
        fill(x - r, y - r, x + r, y + r, color, [=](float px, float py) { return std::hypot(px - x, py - y) - r; });
    }

    void line(vec a, vec b, float r, vec color)
    {
        const float dx = b.x - a.x, dy = b.y - a.y, ll = std::max(dx * dx + dy * dy, 1e-6f);
        fill(std::min(a.x, b.x) - r, std::min(a.y, b.y) - r, std::max(a.x, b.x) + r, std::max(a.y, b.y) + r, color, [=](float px, float py) {
            const float t = std::clamp(((px - a.x) * dx + (py - a.y) * dy) / ll, 0.0f, 1.0f);
            return std::hypot(px - a.x - dx * t, py - a.y - dy * t) - r;
        });
    }

    // Bold letters made of lines, x, y = upper left corner. Returns the width
    float text(const char *letters, float x, float y, float height, float r, vec color, bool draw = true)
    {
        struct glyph {
            char letter;
            float width;
            std::initializer_list<std::initializer_list<float>> lines;
        };
        static const glyph GLYPHS[] = {
            {'P', .60f, {{0, 1, 0, 0, .40f, 0, .57f, .10f, .60f, .28f, .57f, .46f, .40f, .56f, 0, .56f}}},
            {'I', .02f, {{0.01f, 0, 0.01f, 1}}},
            {'Z', .60f, {{0, 0, .60f, 0, 0, 1, .60f, 1}}},
            {'A', .66f, {{0, 1, .33f, 0, .66f, 1}, {.13f, .66f, .53f, .66f}}},
            {'H', .58f, {{0, 0, 0, 1}, {.58f, 0, .58f, 1}, {0, .5f, .58f, .5f}}},
            {'O', .64f, {{.2f, 0, .44f, 0, .6f, .16f, .64f, .5f, .6f, .84f, .44f, 1, .2f, 1, .04f, .84f, 0, .5f, .04f, .16f, .2f, 0}}},
            {'T', .62f, {{0, 0, .62f, 0}, {.31f, 0, .31f, 1}}},
            {'&', .66f, {{.66f, 1, .14f, .34f, .13f, .1f, .28f, 0, .43f, .1f, .41f, .3f, .05f, .64f, .04f, .86f, .2f, 1, .42f, .96f, .64f, .6f}}},
            {'F', .54f, {{0, 1, 0, 0, .54f, 0}, {0, .48f, .44f, .48f}}},
            {'R', .60f, {{0, 1, 0, 0, .40f, 0, .57f, .10f, .60f, .28f, .57f, .46f, .40f, .56f, 0, .56f}, {.32f, .56f, .62f, 1}}},
            {'E', .54f, {{.54f, 0, 0, 0, 0, 1, .54f, 1}, {0, .5f, .44f, .5f}}},
            {'S', .58f, {{.57f, .15f, .44f, 0, .15f, 0, .01f, .13f, .01f, .34f, .14f, .46f, .45f, .54f, .58f, .67f, .58f, .86f, .44f, 1, .14f, 1, 0, .85f}}},
        };
        const float start = x;
        for (const char *c = letters; *c != '\0'; ++c) {
            if (*c == ' ') {
                x += height * 0.42f;
                continue;
            }
            for (const auto &g : GLYPHS) {
                if (g.letter != *c) {
                    continue;
                }
                for (const auto &points : g.lines) {
                    const float *p = points.begin();
                    for (size_t i = 0; draw && i + 3 < points.size(); i += 2) {
                        line({x + p[i] * height, y + p[i + 1] * height}, {x + p[i + 2] * height, y + p[i + 3] * height}, r, color);
                    }
                }
                x += g.width * height + height * 0.34f;
            }
        }
        return x - start - height * 0.34f;
    }

    // B, G, R, A as Direct3D wants it
    std::vector<uint32_t> pixels() const
    {
        std::vector<uint32_t> result(data_.size() / 3);
        for (size_t i = 0; i < result.size(); ++i) {
            const auto part = [&](size_t k) { return static_cast<uint32_t>(std::clamp(data_[i * 3 + k], 0.0f, 1.0f) * 255 + 0.5f); };
            result[i] = 0xFF000000u | part(0) << 16 | part(1) << 8 | part(2);
        }
        return result;
    }

private:
    std::vector<float> data_;
    area clip_{0, 0, PICTURE, PICTURE};
};

inline std::vector<uint32_t> paint()
{
    constexpr vec INK{0.07f, 0.06f, 0.09f}, PAPER{0.98f, 0.93f, 0.80f}, SHADE{0.93f, 0.83f, 0.64f}, RED{0.85f, 0.13f, 0.12f},
        WHITE{1, 1, 1}, CARD{0.80f, 0.62f, 0.40f}, CARD_DARK{0.62f, 0.45f, 0.27f}, CRUST{0.90f, 0.62f, 0.25f}, CHEESE{1.0f, 0.83f, 0.30f},
        CHEESE_DARK{0.96f, 0.70f, 0.18f}, GREEN{0.22f, 0.56f, 0.20f};
    painter p;
    const float s = LID_AREA.w;
    const float ox = LID_AREA.x, oy = LID_AREA.y;

    // Lid: checked border, paper with printed dots
    p.clip({ox - 4, oy - 4, s + 8, s + 8});
    p.box(ox - 4, oy - 4, s + 8, s + 8, WHITE);
    constexpr int CHECKS = 16;
    const float c = s / CHECKS;
    for (int y = 0; y < CHECKS; ++y) {
        for (int x = 0; x < CHECKS; ++x) {
            if ((x == 0 || y == 0 || x == CHECKS - 1 || y == CHECKS - 1) && (x + y) % 2 == 0) {
                p.box(ox + static_cast<float>(x) * c, oy + static_cast<float>(y) * c, c, c, RED);
            }
        }
    }
    p.box(ox + c, oy + c, s - 2 * c, s - 2 * c, INK);
    const float in = c + 5;
    p.box(ox + in, oy + in, s - 2 * in, s - 2 * in, PAPER);
    p.clip({ox + in, oy + in, s - 2 * in, s - 2 * in});
    for (int y = 0; y < 34; ++y) {
        for (int x = 0; x < 34; ++x) {
            const float px = ox + in + static_cast<float>(x) * 11.6f + (y % 2 == 0 ? 0 : 5.8f), py = oy + in + static_cast<float>(y) * 11.6f;
            const float r = 5.2f * (static_cast<float>(x + y) / 66 - 0.42f) * 1.6f;
            if (r > 0.6f) {
                p.disc(px, py, r, SHADE);
            }
        }
    }

    // Pizza with one slice pulled out
    const float mx = ox + s * 0.5f, my = oy + s * 0.60f, big = s * 0.225f;
    constexpr float FROM = -1.15f, TO = -0.35f;  // the slice, angles with y downwards
    const auto slice = [](float dx, float dy) {
        const float a = std::atan2(dy, dx);
        return a > FROM && a < TO;
    };
    const float mid = (FROM + TO) * 0.5f, out = s * 0.045f;
    const auto pizza = [&](float x0, float y0, bool part) {
        const auto round = [&](float r, vec color) {
            p.fill(x0 - r - 8, y0 - r - 8, x0 + r + 8, y0 + r + 8, color, [&](float px, float py) {
                const float dx = px - x0, dy = py - y0;
                const float wave = r > big * 0.95f ? std::sin(std::atan2(dy, dx) * 13) * 1.6f : std::sin(std::atan2(dy, dx) * 9) * 2.4f;
                const float d = std::hypot(dx, dy) - r + wave;
                return slice(dx, dy) == part ? d : 1.0f;
            });
        };
        round(big + 6, INK);
        round(big, CRUST);
        round(big * 0.86f, RED);
        round(big * 0.80f, CHEESE);
        static constexpr float TOPPING[][2] = {{0.02f, 0.05f}, {-0.45f, 0.10f}, {-0.22f, -0.45f}, {0.40f, 0.30f}, {-0.05f, 0.52f},
                                               {-0.52f, -0.22f}, {0.46f, -0.40f}, {-0.42f, 0.47f}, {0.60f, 0.02f}};
        for (const auto &t : TOPPING) {
            const float tx = t[0] * big, ty = t[1] * big;
            if (slice(tx, ty) == part) {
                p.disc(x0 + tx, y0 + ty, big * 0.125f + 3, INK);
                p.disc(x0 + tx, y0 + ty, big * 0.125f, RED);
                p.disc(x0 + tx - 3, y0 + ty - 3, big * 0.04f, {1, 0.55f, 0.45f});
            }
        }
        static constexpr float LEAF[][2] = {{-0.18f, 0.24f}, {0.18f, 0.55f}, {-0.02f, -0.24f}, {0.27f, -0.02f}, {-0.66f, 0.02f}, {0.30f, -0.52f}};
        for (const auto &t : LEAF) {
            const float tx = t[0] * big, ty = t[1] * big;
            if (slice(tx, ty) == part) {
                p.line({x0 + tx - 5, y0 + ty}, {x0 + tx + 5, y0 + ty - 4}, 3.4f, GREEN);
            }
        }
        if (part) {  // melted cheese hangs from the slice
            for (int i = 0; i < 3; ++i) {
                const float a = mid + (static_cast<float>(i) - 1) * 0.22f, r = big * (0.32f + 0.12f * static_cast<float>(i));
                p.line({x0 + std::cos(a) * r, y0 + std::sin(a) * r}, {x0 + std::cos(a) * r, y0 + std::sin(a) * r + 9}, 3, CHEESE_DARK);
            }
        }
    };
    pizza(mx, my, false);
    pizza(mx + std::cos(mid) * out, my + std::sin(mid) * out, true);

    // Words
    const float tall = s * 0.175f;
    const float wide = p.text("PIZZA", 0, 0, tall, 1, INK, false);
    const float tx = ox + (s - wide) * 0.5f, ty = oy + s * 0.115f;
    p.text("PIZZA", tx + 5, ty + 6, tall, 17, INK);
    p.text("PIZZA", tx, ty, tall, 16, INK);
    p.text("PIZZA", tx, ty, tall, 10.5f, RED);
    const float small = s * 0.050f;
    const float line = p.text("HOT & FRESH", 0, 0, small, 1, INK, false);
    p.text("HOT & FRESH", ox + (s - line) * 0.5f, oy + s * 0.868f, small, 3.2f, INK);

    // Edges, bottom
    p.clip({0, EDGE_AREA.y - 4, LID + 8, EDGE_AREA.h + 8});
    p.box(0, EDGE_AREA.y - 4, LID + 8, EDGE_AREA.h + 8, WHITE);
    for (int x = 0; x < CHECKS; x += 2) {
        p.box(EDGE_AREA.x + static_cast<float>(x) * c, EDGE_AREA.y - 4, c, EDGE_AREA.h + 8, RED);
    }
    p.box(0, EDGE_AREA.y + EDGE_AREA.h - 3, LID + 8, 8, INK);
    p.clip({0, BASE_AREA.y - 4, LID + 8, BASE_AREA.h + 12});
    p.box(0, BASE_AREA.y - 4, LID + 8, BASE_AREA.h + 12, CARD);
    p.box(EDGE_AREA.x + s * 0.40f, BASE_AREA.y + 6, s * 0.2f, 40, CARD_DARK);
    p.clip({448, 0, 64, 60});
    p.box(448, 0, 64, 60, CARD);
    p.clip({448, 60, 64, 60});
    p.box(448, 60, 64, 60, WHITE);
    return p.pixels();
}

// ---------------------------------------------------------------------------------------------
// Shape

struct light_t {
    vec sun{-0.5588f, 0.7112f, -0.4267f};  // direction to it
    vec color{1, 1, 1};
};

inline uint32_t shaded(vec color, vec normal, const light_t &light)
{
    // Two steps, as the figures have them
    const float lit = city_pose::dot(normal, light.sun) > 0.08f ? 1.0f : 0.70f;
    const auto part = [](float f) { return static_cast<uint32_t>(std::clamp(f, 0.0f, 1.0f) * 255 + 0.5f); };
    return 0xFF000000u | part(color.x * light.color.x * lit) << 16 | part(color.y * light.color.y * lit) << 8 |
           part(color.z * light.color.z * lit);
}

class builder {
public:
    // eye: position of the camera in the same space as the frames
    builder(std::vector<vertex> &to, vec eye, const light_t &light) : to_(to), eye_(eye), light_(light) {}

    // damage: 0 = as new, 1 = squashed
    void add_box(const frame &f, float damage, int number)
    {
        constexpr float H = SIZE / 2, LOW = -HIGH / 2, TOP = HIGH / 2;
        constexpr float BELOW = H - 0.004f, RIM = TOP - 0.017f;
        const float distance = city_pose::length(f.at - eye_);
        const float ink = std::clamp(distance * 0.0016f, 0.0045f, 0.05f);

        // Lower part and edge of the lid
        for (int side = 0; side < 4; ++side) {
            const vec out = side == 0 ? vec{0, 0, -1} : side == 1 ? vec{1, 0, 0} : side == 2 ? vec{0, 0, 1} : vec{-1, 0, 0};
            const vec along = side == 0 ? vec{1, 0, 0} : side == 1 ? vec{0, 0, 1} : side == 2 ? vec{-1, 0, 0} : vec{0, 0, -1};
            const auto wall = [&](float d, float low, float high, const area &a) {
                const vec l = out * d - along * d, r = out * d + along * d;
                quad(f, l + vec{0, high, 0}, r + vec{0, high, 0}, r + vec{0, low, 0}, l + vec{0, low, 0}, out, a);
            };
            wall(BELOW, LOW, RIM, BASE_AREA);
            wall(H, RIM, TOP, EDGE_AREA);
        }
        quad(f, {-BELOW, LOW, -BELOW}, {BELOW, LOW, -BELOW}, {BELOW, LOW, BELOW}, {-BELOW, LOW, BELOW}, {0, -1, 0}, BOTTOM_AREA);

        // The lid gives way in the middle of its fields when it was hit
        constexpr int N = 6;
        const auto top = [&](int x, int z) {
            const float px = static_cast<float>(x) / N, pz = static_cast<float>(z) / N;
            const float edge = std::min({px, 1 - px, pz, 1 - pz}) * 4;
            const float noise = std::sin(px * 9.1f + static_cast<float>(number) * 2.3f) * std::cos(pz * 7.7f + static_cast<float>(number)) * 0.5f + 0.5f;
            const float deep = damage * std::min(edge, 1.0f) * (0.004f + 0.017f * noise);
            return vec{-H + SIZE * px, TOP - deep, H - SIZE * pz};
        };
        for (int z = 0; z < N; ++z) {
            for (int x = 0; x < N; ++x) {
                const vec a = top(x, z), b = top(x + 1, z), c = top(x + 1, z + 1), d = top(x, z + 1);
                const vec n = city_pose::unit(city_pose::cross(d - b, c - a));
                const float u = LID_AREA.w / N;
                quad(f, a, b, c, d, n.y < 0 ? n * -1 : n,
                     {LID_AREA.x + static_cast<float>(x) * u, LID_AREA.y + static_cast<float>(z) * u, u, u}, false);
            }
        }

        // Ink: a slightly larger black box, only the sides that look away from the camera
        const vec g{H + ink, TOP + ink, H + ink};
        for (int axis = 0; axis < 3; ++axis) {
            for (const float sign : {-1.0f, 1.0f}) {
                const vec n = axis == 0 ? vec{sign, 0, 0} : axis == 1 ? vec{0, sign, 0} : vec{0, 0, sign};
                const vec a = axis == 0 ? vec{0, 1, 0} : vec{1, 0, 0}, b = axis == 2 ? vec{0, 1, 0} : vec{0, 0, 1};
                const auto corner = [&](float p, float q) {
                    const vec c = n + a * p + b * q;
                    return f.point({c.x * g.x, c.y * g.y, c.z * g.z});
                };
                if (city_pose::dot(f.direction(n), eye_ - corner(0, 0)) < 0) {
                    plain(corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1), 0xFF0B0A10);
                }
            }
        }
    }

    // A thread of web with ink around it. up: away from what it lies on
    void add_thread(vec a, vec b, vec up, float width)
    {
        const vec along = city_pose::unit(b - a, {1, 0, 0});
        const vec aside = city_pose::unit(city_pose::cross(up, along), {0, 0, 1});
        const vec n = city_pose::unit(city_pose::cross(along, aside));
        const float edge = std::clamp(city_pose::length(a - eye_) * 0.0008f, 0.003f, 0.02f);
        const auto band = [&](float half, float lift, uint32_t color) {
            const vec s = aside * half, l = n * lift;
            plain(a - s + l, b - s + l, b + s + l, a + s + l, color);
        };
        band(width + edge, 0.0010f, 0xFF0B0A10);
        band(width, 0.0028f, shaded({0.97f, 0.97f, 1.0f}, {0, 1, 0}, light_));
    }

    // A net over the stack, tied to the shoulders and the waist. f: the outermost box, anchors in the space of the frames:
    // left and right shoulder, right and left side below
    void add_net(const frame &f, const vec (&anchors)[4], int boxes)
    {
        constexpr float H = SIZE / 2;
        constexpr float TOP = HIGH / 2 + 0.002f;
        const float bottom = TOP - static_cast<float>(boxes) * STEP;
        const vec up = f.direction({0, 1, 0});
        static constexpr float CORNER[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
        const vec middle = f.point({0, TOP, 0});
        for (int i = 0; i < 4; ++i) {
            const float x = CORNER[i][0], z = CORNER[i][1], nx = CORNER[(i + 1) % 4][0], nz = CORNER[(i + 1) % 4][1];
            // Over the lid, over the edge near the corner, to the body
            constexpr float CLOSE = 0.80f;
            const vec edge = f.point({x * H * CLOSE, TOP, z * H}), below = f.point({x * H * CLOSE, bottom, z * (H + 0.004f)});
            add_thread(middle, edge, up, 0.0050f);
            add_thread(edge, below, f.direction({0, 0, z}), 0.0050f);
            add_thread(below, anchors[i], f.direction({0, 0, z}), 0.0050f);
            for (const float r : {0.48f, 0.93f}) {
                // Sags between the threads that hold it
                const vec a{x * H * CLOSE * r, TOP, z * H * r}, b{nx * H * CLOSE * r, TOP, nz * H * r};
                const vec c = (a + b) * 0.5f * 0.80f + vec{0, TOP * 0.2f, 0};
                add_thread(f.point(a), f.point(c), up, 0.0032f);
                add_thread(f.point(c), f.point(b), up, 0.0032f);
            }
        }
    }

private:
    void put(vec p, uint32_t color, float u, float v)
    {
        to_.push_back({p.x - eye_.x, p.y - eye_.y, p.z - eye_.z, color, u / PICTURE, v / PICTURE});
    }

    void quad(const frame &f, vec a, vec b, vec c, vec d, vec normal, const area &t, bool inset = true)
    {
        const uint32_t color = shaded({1, 1, 1}, f.direction(normal), light_);
        const float i = inset ? 0.5f : 0;
        const float l = t.x + i, r = t.x + t.w - i, o = t.y + i, u = t.y + t.h - i;
        const vec p[4] = {f.point(a), f.point(b), f.point(c), f.point(d)};
        const float at[4][2] = {{l, o}, {r, o}, {r, u}, {l, u}};
        for (const int k : {0, 1, 2, 0, 2, 3}) {
            put(p[k], color, at[k][0], at[k][1]);
        }
    }

    void plain(vec a, vec b, vec c, vec d, uint32_t color)
    {
        for (const auto &p : {a, b, c, a, c, d}) {
            put(p, color, WHITE_AREA.x + WHITE_AREA.w / 2, WHITE_AREA.y + WHITE_AREA.h / 2);
        }
    }

    std::vector<vertex> &to_;
    vec eye_;
    light_t light_;
};

// ---------------------------------------------------------------------------------------------
// On the back. In the space of the figure standing with its arms out (hips = 0); the chest bone takes it from there

struct back_t {
    float middle = 0.285f;   // height
    float behind = 0.150f;   // inner side of the first box
    float tilt = 0.0f;       // lower edge further away, radians
};

inline frame on_back(const back_t &b, int number)
{
    const float s = std::sin(b.tilt), c = std::cos(b.tilt);
    const vec out{0, s, -c};
    const vec top{0, c, s};
    return {{{{1, 0, 0}, out, top}}, vec{0, b.middle, -b.behind} + out * (HIGH / 2 + static_cast<float>(number) * STEP)};
}

inline constexpr vec ANCHORS[4] = {{-0.10f, 0.505f, -0.055f}, {0.10f, 0.505f, -0.055f}, {0.070f, 0.080f, -0.058f}, {-0.070f, 0.080f, -0.058f}};

// Chest and lowest spine bone (Spine2 and Spine, number 3 and 1 in all figures of the player): rows of the inverse bind matrix
using bind_t = float[4][3];
inline constexpr int CHEST = 3, WAIST = 1;
inline constexpr bind_t CHEST_BIND = {{0, -1, 0}, {-0.9915f, 0, -0.1297f}, {0.1297f, 0, -0.9915f}, {0.2751f, 0, 0.0492f}};
inline constexpr bind_t WAIST_BIND = {{0, -1, 0}, {-0.9961f, 0, 0.0879f}, {-0.0879f, 0, -0.9961f}, {0.0859f, 0, -0.0077f}};

inline vec to_bone(vec p, const bind_t &b)
{
    return {p.x * b[0][0] + p.y * b[1][0] + p.z * b[2][0] + b[3][0], p.x * b[0][1] + p.y * b[1][1] + p.z * b[2][1] + b[3][1],
            p.x * b[0][2] + p.y * b[1][2] + p.z * b[2][2] + b[3][2]};
}

// From the standing figure to the pose
inline frame posed_frame(const city_pose::matrix &bone, const bind_t &b)
{
    const frame posed{city_pose::axes(bone), city_pose::position(bone)};
    const vec o = to_bone({0, 0, 0}, b);
    const frame bind{{{to_bone({1, 0, 0}, b) - o, to_bone({0, 1, 0}, b) - o, to_bone({0, 0, 1}, b) - o}}, o};
    return bind * posed;
}

// The ends of the net on the body: shoulders follow the chest, the others the waist
inline void tie(const city_pose::matrix *bones, vec (&anchors)[4])
{
    const frame chest = posed_frame(bones[CHEST], CHEST_BIND), waist = posed_frame(bones[WAIST], WAIST_BIND);
    for (int i = 0; i < 4; ++i) {
        anchors[i] = (i < 2 ? chest : waist).point(ANCHORS[i]);
    }
}

// ---------------------------------------------------------------------------------------------
// In the hands, in the space of the figure

// Figures with fingers of their own (city_gmu_...): one skeleton, but long hair is one more bone in front of the arms
inline city_pose::skeleton people(int more)
{
    const auto b = [more](int bone) { return static_cast<uint8_t>(bone + more); };
    return {59 + more, {1, 2, 3}, 4, 6, b(6), 1, b(50),
            {{b(7), b(8), b(9), b(10), {b(10), b(26)}, {0, 0, b(27), b(28)}, b(14)},
             {b(29), b(30), b(31), b(32), {b(32), b(48)}, {0, 0, b(49), b(50)}, b(36)}},
            {{b(51), b(52), b(53), b(54)}, {b(55), b(56), b(57), b(58)}}, {0, 0, 0, 0}};
}

inline vec shoulders(const city_pose::skeleton &s, const city_pose::matrix *m)
{
    return (city_pose::position(m[s.arm[0].upper]) + city_pose::position(m[s.arm[1].upper])) * 0.5f;
}

// Both hands, before the belly
inline frame in_hands(const city_pose::skeleton &s, const city_pose::matrix *m)
{
    const vec c = shoulders(s, m);
    return {{}, {c.x, c.y - 0.27f, c.z + 0.38f}};
}

// On the flat right hand beside the shoulder, as waiters do it: people wave with the left one
inline frame on_palm(const city_pose::skeleton &s, const city_pose::matrix *m)
{
    const vec c = city_pose::position(m[s.arm[1].upper]);
    return {{}, {c.x + 0.22f, c.y + 0.11f, c.z + 0.14f}};
}

// Offered to somebody with the right hand
inline frame offered(const city_pose::skeleton &s, const city_pose::matrix *m)
{
    const vec c = shoulders(s, m);
    return {{}, {c.x + 0.14f, c.y - 0.20f, c.z + 0.46f}};
}

inline void reach(city_pose::arm_goal &g, const city_pose::skeleton &s, const city_pose::matrix *m, int side, vec hand)
{
    const auto &a = s.arm[side];
    const vec shoulder = city_pose::position(m[a.upper]);
    const float whole = city_pose::length(city_pose::position(m[a.fore]) - shoulder) +
                        city_pose::length(city_pose::position(m[a.hand]) - city_pose::position(m[a.fore]));
    g.hand = (hand - shoulder) * (1 / std::max(whole, 0.1f));
}

inline city_pose::pose_goal hold_with_both(const city_pose::skeleton &s, const city_pose::matrix *m, float weight)
{
    city_pose::pose_goal goal;
    const vec at = in_hands(s, m).at;
    for (int side = 0; side < 2; ++side) {
        const float k = side == 0 ? -1.0f : 1.0f;
        auto &g = goal.arm[side];
        g.weight = weight;
        // Flat hands below the edges
        reach(g, s, m, side, at + vec{k * 0.178f, -HIGH / 2 - 0.028f, -0.13f});
        g.elbow = {k * 0.7f, -1, -0.35f};
        g.fingers = {-k * 0.15f, 0, 1};
        g.palm = {0, 1, 0};
        g.open = 1;
    }
    return goal;
}

inline city_pose::pose_goal hold_on_palm(const city_pose::skeleton &s, const city_pose::matrix *m, float weight)
{
    city_pose::pose_goal goal;
    auto &g = goal.arm[city_pose::RIGHT];
    g.weight = weight;
    reach(g, s, m, city_pose::RIGHT, on_palm(s, m).at + vec{-0.02f, -HIGH / 2 - 0.028f, -0.07f});
    g.elbow = {0.5f, -1, 0.1f};
    g.fingers = {0.35f, 0, 1};
    g.palm = {0, 1, 0};
    g.open = 1;
    return goal;
}

inline city_pose::pose_goal hold_out(const city_pose::skeleton &s, const city_pose::matrix *m, float weight)
{
    city_pose::pose_goal goal;
    auto &g = goal.arm[city_pose::RIGHT];
    g.weight = weight;
    reach(g, s, m, city_pose::RIGHT, offered(s, m).at + vec{0.03f, -HIGH / 2 - 0.030f, -0.09f});
    g.elbow = {0.5f, -1, -0.2f};
    g.fingers = {-0.1f, 0, 1};
    g.palm = {0, 1, 0};
    g.open = 1;
    return goal;
}

// Half way between two places, t from 0 to 1
inline frame between(const frame &a, const frame &b, float t)
{
    const auto way = city_pose::inverse(a.turn) * b.turn;
    return {a.turn * city_pose::part_of(way, t), city_pose::mix(a.at, b.at, t)};
}

}  // namespace pizza_model
