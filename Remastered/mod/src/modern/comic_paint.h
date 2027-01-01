#pragma once

// Paints the comic words of heavy hits in cut-out letters.
// Halftone dots, ink edges and misplaced colours, all drawn here. No access to the game, may run in any thread.

#include <cstdint>
#include <vector>

namespace comic_paint {

struct palette {
    uint32_t light;   // upper part of the letters
    uint32_t dots;    // dots that grow downwards
    uint32_t first;   // misplaced print, 0xRRGGBB
    uint32_t second;
};

// Four poses in a 2 x 2 grid: impact, full, full with other dots, dissolving
constexpr int POSE_WIDTH = 768;
constexpr int POSE_HEIGHT = 432;
constexpr int WIDTH = POSE_WIDTH * 2;
constexpr int HEIGHT = POSE_HEIGHT * 2;

// 0xAARRGGBB, not multiplied by alpha. Empty if something is missing.
std::vector<uint32_t> paint(const char *word, const palette &colors, uint32_t seed);

}  // namespace comic_paint
