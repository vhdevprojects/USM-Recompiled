#pragma once

#include "city_pose.h"

#include <iterator>

// The phone of the people in the streets: a small mesh in flat colours with an ink line around it. Everything in the frame
// of the phone: x = right, y = up, z = out of the screen, metres. No dependency on the game, work\phone shows it as pictures.
// Larger than a real one, as the hands of the figures are (26 cm from the wrist to the fingertips).
namespace city_phone {

using city_pose::vec;

inline constexpr float HALF_W = 0.053f, HALF_H = 0.106f, HALF_D = 0.009f;
inline constexpr float CORNER = 0.022f;
inline constexpr vec LENS{-0.026f, 0.077f, -HALF_D - 0.006f};
inline constexpr vec FRONT_LENS{0, 0.092f, HALF_D + 0.002f};

inline constexpr uint32_t CASES[][2] = {  // back, edge
    {0xFFE8413A, 0xFFA82230}, {0xFF27B5A6, 0xFF14766F}, {0xFFF5B62E, 0xFFBC7B16}, {0xFF7A58D6, 0xFF4B349A}};
inline constexpr uint32_t INK = 0xFF0B0A14, FRAME = 0xFF1A1B2A, GLASS = 0xFF7CE4FF, SHINE = 0xFFD9F8FF, BUTTON = 0xFFFFFFFF;
inline constexpr uint32_t ISLAND = 0xFF20223A, RING = 0xFFF7F1E3, FLASH = 0xFFFFE9A0;

inline constexpr int STEPS = 4;                 // per corner
inline constexpr int POINTS = 4 * (STEPS + 1);  // of an outline

// Outline of a rectangle with round corners, counterclockwise seen from +z
inline void outline(vec (&to)[POINTS], vec middle, float w, float h, float corner)
{
    int n = 0;
    for (int side = 0; side < 4; ++side) {
        const float x = side == 0 || side == 3 ? w - corner : corner - w;
        const float y = side < 2 ? h - corner : corner - h;
        for (int i = 0; i <= STEPS; ++i) {
            const float a = (static_cast<float>(side) + static_cast<float>(i) / STEPS) * 1.5707963f;
            to[n++] = middle + vec{x + std::cos(a) * corner, y + std::sin(a) * corner, 0};
        }
    }
}

// line: thickness of the ink around it. eye: the camera in the frame of the phone. add(a, b, c, color) gets the triangles;
// the ink is a larger body of which only the far side is drawn.
template <typename Add>
void build(int look, float line, vec eye, Add &&add)
{
    const auto &colors = CASES[static_cast<unsigned>(look) % std::size(CASES)];

    const auto plate = [&](vec middle, float w, float h, float corner, uint32_t color) {
        vec p[POINTS];
        outline(p, middle, w, h, corner);
        for (int i = 2; i < POINTS; ++i) {
            add(p[0], p[i - 1], p[i], color);
        }
    };
    const auto body = [&](float more, bool ink) {
        vec a[POINTS], b[POINTS];
        const float d = HALF_D + more;
        outline(a, {0, 0, d}, HALF_W + more, HALF_H + more, CORNER + more);
        outline(b, {0, 0, -d}, HALF_W + more, HALF_H + more, CORNER + more);
        const auto shown = [&](vec at, vec normal) { return (dot(eye - at, normal) > 0) != ink; };
        for (int i = 0; i < POINTS; ++i) {
            const int k = (i + 1) % POINTS;
            const vec along = a[k] - a[i];
            if (shown(a[i], {along.y, -along.x, 0})) {
                add(a[i], b[i], b[k], ink ? INK : colors[1]);
                add(a[i], b[k], a[k], ink ? INK : colors[1]);
            }
        }
        if (shown(a[0], {0, 0, 1})) {
            plate({0, 0, d}, HALF_W + more, HALF_H + more, CORNER + more, ink ? INK : FRAME);
        }
        if (shown(b[0], {0, 0, -1})) {
            plate({0, 0, -d}, HALF_W + more, HALF_H + more, CORNER + more, ink ? INK : colors[0]);
        }
    };
    body(line, true);
    body(0, false);

    if (eye.z > HALF_D) {
        const float z = HALF_D + 0.002f;
        const float w = HALF_W - 0.006f, h = HALF_H - 0.009f;
        plate({0, 0, z}, w, h, CORNER - 0.007f, GLASS);
        const vec shine[] = {{-w, -0.018f, z + 0.002f}, {w, 0.05f, z + 0.002f}, {w, 0.078f, z + 0.002f}, {-w, 0.01f, z + 0.002f}};
        add(shine[0], shine[1], shine[2], SHINE);
        add(shine[0], shine[2], shine[3], SHINE);
        plate({0, -h + 0.02f, z + 0.002f}, 0.012f, 0.012f, 0.012f, BUTTON);
    } else if (eye.z < -HALF_D) {
        const float z = -HALF_D - 0.002f;
        plate({LENS.x + 0.004f, LENS.y - 0.016f, z}, 0.021f, 0.036f, 0.012f, ISLAND);
        for (const float y : {LENS.y, LENS.y - 0.031f}) {
            plate({LENS.x + 0.004f, y, z - 0.002f}, 0.0125f, 0.0125f, 0.0125f, RING);
            plate({LENS.x + 0.004f, y, z - 0.004f}, 0.007f, 0.007f, 0.007f, INK);
        }
        plate({LENS.x + 0.036f, LENS.y + 0.002f, z}, 0.006f, 0.006f, 0.006f, FLASH);
    }
}

}  // namespace city_phone
