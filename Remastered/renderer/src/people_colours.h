#pragma once
// Colours of a passer-by, mixed at run time from hand-picked palettes. The whole person is one 32-bit code: it is chosen once when the
// passer-by appears and kept with him, so distance versions, turning away and coming back show the same colours.
// No game code in here. Tested by walk/colours_test.cpp; the mixing itself is in people_tint.hlsli.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace people_colours {

struct rgb { std::uint8_t r, g, b; };
struct skin { rgb lit, shade; std::uint8_t dark_hair; };
struct outfit { rgb top, second, bottom, shoes, extra, pattern; std::uint8_t often, tone; bool strong; };
struct figure { bool woman, older; std::uint8_t often, first, count, patterns, body; };

#include "people_palettes.inc"

// people_colours.txt beside people.bin: "skin N r g b  r g b", "hair N r g b", "outfit N" and six colours: top second bottom shoes extra pattern. What is missing stays
inline void colours(const std::string &file)
{
    FILE *h = fopen(file.c_str(), "rb"); if (!h) return;
    char line[400], word[16];
    while (fgets(line, sizeof line, h)) {
        int n = -1, at = 0, used = 0, v = 0, k = 0; rgb c[6]{};
        if (sscanf(line, " %15[a-z] %d%n", word, &n, &at) != 2 || n < 0) continue;
        std::uint8_t *to = reinterpret_cast<std::uint8_t *>(c);
        for (; k < 18 && sscanf(line + at, " %d%n", &v, &used) == 1; ++k, at += used) to[k] = std::uint8_t(v < 0 ? 0 : v > 255 ? 255 : v);
        const std::string w = word;
        if (w == "skin" && k == 6 && n < int(sizeof SKINS / sizeof *SKINS)) SKINS[n].lit = c[0], SKINS[n].shade = c[1];
        else if (w == "hair" && k == 3 && n < int(sizeof HAIRS / sizeof *HAIRS)) HAIRS[n] = c[0];
        else if (w == "outfit" && k == 18 && n < int(sizeof OUTFITS / sizeof *OUTFITS)) { auto &o = OUTFITS[n]; o.top = c[0]; o.second = c[1]; o.bottom = c[2]; o.shoes = c[3]; o.extra = c[4]; o.pattern = c[5]; }
        else printf("people_colours.txt, left out: %s", line);
    }
    fclose(h);
}

constexpr int FIGURE_COUNT = sizeof(FIGURES) / sizeof(FIGURES[0]), SKIN_COUNT = sizeof(SKINS) / sizeof(SKINS[0]);

// bits: 0-4 figure, 5-8 skin, 9-12 hair, 13-18 outfit, 19-20 pattern (0 none, 1, 2), 21-24 brightness of the clothes, 25-28 height, 31 set = valid
using code = std::uint32_t;
struct parts { int figure, skin, hair, outfit, pattern, light, tall; };
inline parts open(code c) { return {int(c & 31), int(c >> 5 & 15), int(c >> 9 & 15), int(c >> 13 & 63), int(c >> 19 & 3), int(c >> 21 & 15), int(c >> 25 & 15)}; }
inline code close(const parts &p) { return 0x80000000u | code(p.figure) | code(p.skin) << 5 | code(p.hair) << 9 | code(p.outfit) << 13 | code(p.pattern) << 19 | code(p.light) << 21 | code(p.tall) << 25; }

inline std::uint32_t scramble(std::uint32_t h)
{
    h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu;
    return h ^ h >> 16;
}
// eye picture of the figure: 0 dark, 1 hazel, 2 light. Dark skin has dark eyes, the others follow from the code itself.
inline int eyes(code c) { const auto p = open(c); return SKINS[p.skin].dark_hair ? (p.light < 2 ? 1 : 0) : int(scramble(c) % 3u); }

struct neighbour { float x, z; code who; };  // who 0 = none

struct dice {
    std::uint32_t s;
    std::uint32_t next() { return scramble(s += 0x9E3779B9u); }
    int below(int n) { return int((std::uint64_t(next()) * unsigned(n)) >> 32); }
};

inline parts throw_one(bool woman, dice &d)
{
    parts p{};
    int sum = 0;
    for (const auto &f : FIGURES) sum += f.woman == woman ? f.often : 0;
    int k = d.below(sum);
    for (int i = 0; i < FIGURE_COUNT; ++i) if (FIGURES[i].woman == woman && (k -= FIGURES[i].often) < 0) { p.figure = i; break; }
    const auto &f = FIGURES[p.figure];
    p.skin = d.below(SKIN_COUNT);
    // natural hair; grey mostly for older people, one in 40 of the younger ones has dyed hair
    const int h = d.below(100), n = d.below(100);
    if (f.older) p.hair = h < 82 ? 8 + d.below(3) : SKINS[p.skin].dark_hair ? d.below(2) : 1 + d.below(4);
    else if (h < 4) p.hair = 8;
    else if (n < 3) p.hair = 11 + d.below(2);
    else p.hair = SKINS[p.skin].dark_hair ? (d.below(10) < 6 ? 0 : 1 + d.below(2)) : d.below(8);
    sum = 0;
    for (int i = 0; i < f.count; ++i) sum += OUTFITS[f.first + i].often;
    k = d.below(sum);
    for (int i = 0; i < f.count; ++i) if ((k -= OUTFITS[f.first + i].often) < 0) { p.outfit = f.first + i; break; }
    p.pattern = f.patterns && d.below(100) < 60 ? 1 + d.below(f.patterns) : 0;
    p.light = d.below(16);
    p.tall = (d.below(16) + d.below(16)) / 2;  // most people are near the middle
    if (f.older && p.tall > 9) p.tall -= 5;
    return p;
}

// Twelve throws from the fixed number of the passer-by; the one that differs most from the people around him wins.
inline code choose(bool woman, std::uint32_t id, float x, float z, const neighbour *others, int count)
{
    dice d{scramble(id ^ 0x5BD1E995u)};
    code best = 0;
    float least = 1e9f;
    for (int t = 0; t < 12; ++t) {
        const parts p = throw_one(woman, d);
        float cost = 0.01f * float(t);
        for (int i = 0; i < count; ++i) {
            if (!others[i].who) continue;
            const float m = std::hypot(others[i].x - x, others[i].z - z);
            const parts o = open(others[i].who);
            const float w18 = m < 18 ? 1.2f - m / 18 : 0, w7 = m < 7 ? 1.2f - m / 7 : 0;
            if (o.figure == p.figure) cost += 12 * w18 + (o.outfit == p.outfit && m < 60 ? 20 * (1.2f - m / 60) : 0);
            else if (FIGURES[o.figure].body == FIGURES[p.figure].body) cost += 7 * w18;
            if (o.outfit == p.outfit) cost += 6 * w18;
            if (OUTFITS[o.outfit].tone == OUTFITS[p.outfit].tone) cost += 3 * w7;
            if (o.hair == p.hair) cost += 0.6f * w7;
            if (o.skin == p.skin) cost += 0.6f * w7;
        }
        if (cost < least) { least = cost; best = close(p); }
    }
    return best;
}

// Drawing only: scale around the soles, 0.93 to 1.06. Pelvis goes up by SOLE * (height - 1), everything else follows from the scale.
// A longer leg makes a longer step: play the walk at speed / height, so that the feet stay on the ground at the speed of the game.
// Use 1 for a person who touches somebody or something placed by the game (missions, selfies for two, sitting).
constexpr float SOLE = 1.08f;
inline float height(code c) { return 0.93f + 0.13f * float(open(c).tall) / 15; }
inline float walk_rate(code c, float rate) { return rate / height(c); }
// to = world matrix of the drawn person (rows, translation last), origin at the pelvis
inline void scale_around_soles(float (&m)[4][4], float h)
{
    for (int q = 0; q < 3; ++q) m[3][q] += m[1][q] * SOLE * (h - 1);
    for (int r = 0; r < 3; ++r) for (int q = 0; q < 3; ++q) m[r][q] *= h;
}

// The eight colours for the shader, lit and shade, 0..1. Order: fixed, skin, hair, top, second, bottom, shoes, extra.
struct tint { float lit[8][4], shade[8][4], pattern[4]; };  // pattern[3] = 0, 1 or 2
inline tint mix(code c)
{
    const parts p = open(c);
    const auto &s = SKINS[p.skin];
    const auto &o = OUTFITS[p.outfit];
    const float light = 0.90f + 0.20f * float(p.light) / 15;
    const bool dyed = FIGURES[p.figure].count > 3;  // working clothes keep their exact colour
    const rgb lit[8] = {{255, 255, 255}, s.lit, HAIRS[p.hair], o.top, o.second, o.bottom, o.shoes, o.extra};
    tint t{};
    for (int i = 0; i < 8; ++i) {
        const float k = dyed && (i == 3 || i == 5) ? light : 1.0f;
        const rgb d = i == 1 ? s.shade : lit[i];
        const float a[3] = {lit[i].r / 255.0f, lit[i].g / 255.0f, lit[i].b / 255.0f}, b[3] = {d.r / 255.0f, d.g / 255.0f, d.b / 255.0f};
        for (int q = 0; q < 3; ++q) { t.lit[i][q] = a[q] * k > 1 ? 1 : a[q] * k; t.shade[i][q] = b[q] * k > 1 ? 1 : b[q] * k; }
    }
    t.pattern[0] = o.pattern.r / 255.0f; t.pattern[1] = o.pattern.g / 255.0f; t.pattern[2] = o.pattern.b / 255.0f; t.pattern[3] = float(p.pattern);
    return t;
}

}  // namespace people_colours
