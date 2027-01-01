#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>

// Other colours for a drawn texture: brightness decides between ink, paint and highlight, so the lines of the drawing
// stay. Works on the two colours of each DXT block, alpha is never touched. No Windows, no Direct3D: can be tested alone.
namespace web_color {

struct paint {
    float ink[3];
    float body[3];
    float light[3];
    float knee;  // brightness (0..1 of the brightest parts) that gets "body", above it goes to "light"
};

inline float brightness(uint16_t c)
{
    return 0.3f * static_cast<float>(c >> 11) / 31 + 0.55f * static_cast<float>(c >> 5 & 63) / 63 + 0.15f * static_cast<float>(c & 31) / 31;
}

inline float luminance(const float (&c)[3])
{
    return 0.3f * c[0] + 0.55f * c[1] + 0.15f * c[2];
}

inline void mix(const paint &p, float l, float out[3])
{
    l = std::clamp(l, 0.0f, 1.0f);
    const bool low = l < p.knee;
    const float t = low ? l / p.knee : (l - p.knee) / (1 - p.knee);
    for (int i = 0; i < 3; ++i) {
        out[i] = low ? p.ink[i] + (p.body[i] - p.ink[i]) * t : p.body[i] + (p.light[i] - p.body[i]) * t * t;
    }
}

inline uint16_t change(uint16_t c, const paint &p, float gain)
{
    float rgb[3];
    mix(p, brightness(c) * gain, rgb);
    return static_cast<uint16_t>(static_cast<int>(rgb[0] * 31 + 0.5f) << 11 | static_cast<int>(rgb[1] * 63 + 0.5f) << 5 |
                                 static_cast<int>(rgb[2] * 31 + 0.5f));
}

// The colours of a block start behind its alpha in DXT3 and DXT5. "step" = bytes of a block, "color" = place in it
struct histogram {
    uint32_t count[64]{};
    uint32_t total = 0;

    void add(const uint8_t *block, bool dxt1)
    {
        uint16_t c[2];
        uint32_t indices;
        std::memcpy(c, block, 4);
        std::memcpy(&indices, block + 4, 4);
        const bool four = !dxt1 || c[0] > c[1];
        const float a = brightness(c[0]);
        const float b = brightness(c[1]);
        const float level[4] = {a, b, four ? (2 * a + b) / 3 : (a + b) / 2, four ? (a + 2 * b) / 3 : -1};
        for (int i = 0; i < 16; ++i, indices >>= 2) {
            const float l = level[indices & 3];
            if (l >= 0.02f) {  // neither transparent nor plain ink
                ++count[std::min(static_cast<int>(l * 64), 63)];
                ++total;
            }
        }
    }

    // Factor that brings the brightest parts of the picture to 1
    float gain() const
    {
        uint32_t above = 0;
        for (int i = 63; i > 0; --i) {
            above += count[i];
            if (above * 50 > total) {
                return std::clamp(64.0f / static_cast<float>(i + 1), 1.0f, 3.0f);
            }
        }
        return 1;
    }
};

inline void change_block(uint8_t *block, bool dxt1, const paint &p, float gain)
{
    uint16_t c[2];
    uint32_t indices;
    std::memcpy(c, block, 4);
    std::memcpy(&indices, block + 4, 4);
    const bool four = c[0] > c[1];
    c[0] = change(c[0], p, gain);
    c[1] = change(c[1], p, gain);
    if (dxt1) {
        // The order of the two colours decides whether the block has transparent pixels, it has to stay as it was.
        if (four && c[0] < c[1]) {
            std::swap(c[0], c[1]);
            indices ^= 0x55555555u;  // 0 <-> 1, 2 <-> 3
        } else if (four && c[0] == c[1]) {
            indices = 0;
        } else if (!four && c[0] > c[1]) {
            std::swap(c[0], c[1]);
            indices ^= ~(indices >> 1) & 0x55555555u;  // 0 <-> 1, the others stay
        }
    }
    std::memcpy(block, c, 4);
    std::memcpy(block + 4, &indices, 4);
}

// Colours of the webs. Black is the ink of the symbiote with a cold shine, otherwise nobody would see it at night.
inline constexpr paint BLACK = {{0, 0, 0}, {0.08f, 0.085f, 0.11f}, {0.46f, 0.52f, 0.62f}, 0.68f};
inline constexpr paint RED = {{0.03f, 0, 0.01f}, {0.78f, 0.04f, 0.07f}, {1, 0.66f, 0.60f}, 0.72f};
inline constexpr paint GOLD = {{0.05f, 0.02f, 0}, {0.93f, 0.60f, 0.07f}, {1, 0.96f, 0.70f}, 0.72f};
// The violet of the game: Venom (venom_body, venom_spider) and the black suit (usm_blacksuit) are painted with the same
// 172 112 228. A figure is drawn darker than its picture and a web is not, so the paint is this colour at three quarters.
inline constexpr paint VIOLET = {{0.05f, 0, 0.10f}, {0.51f, 0.33f, 0.68f}, {0.88f, 0.75f, 1}, 0.72f};
inline constexpr paint GREEN = {{0, 0.04f, 0.01f}, {0.22f, 0.86f, 0.10f}, {0.86f, 1, 0.70f}, 0.72f};

// For the drawings of the mod (web_style.cpp). White is as cold as the ink around it.
inline constexpr paint WHITE = {{0.07f, 0.075f, 0.13f}, {0.80f, 0.84f, 0.93f}, {1, 1, 1}, 0.70f};
// For the splats of the game in white. Their pictures are dark grey, only the line is white by itself: everything but the ink becomes light.
inline constexpr paint SPLAT_WHITE = {{0.12f, 0.12f, 0.15f}, {0.88f, 0.90f, 0.94f}, {1, 1, 1}, 0.28f};
// The living mass is painted darker than threads: white and black need other tones there. DARK is what symbiote costumes get by
// themselves, nearly black with a violet light.
inline constexpr paint LIVING_WHITE = {{0.16f, 0.17f, 0.26f}, {0.90f, 0.92f, 1}, {1, 1, 1}, 0.60f};
inline constexpr paint LIVING_BLACK = {{0, 0, 0.01f}, {0.13f, 0.14f, 0.19f}, {0.66f, 0.74f, 0.88f}, 0.60f};
inline constexpr paint DARK = {{0, 0, 0.015f}, {0.15f, 0.10f, 0.26f}, {0.66f, 0.48f, 1}, 0.50f};

}  // namespace web_color
