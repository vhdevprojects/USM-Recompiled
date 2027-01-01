#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>

// Which preset the new renderer (64 bit version, Graphics = Remastered) gets by itself. Card and number of pixels decide.
// Measured on a GeForce RTX 5070 Ti, all other cards are estimated from their general speed (RTX 5070 Ti = 100).
namespace quality_city {

struct speed_of {
    const char *name;  // part of the name in small letters, the longer names first
    int speed;
};

constexpr speed_of CARDS[] = {
    {"rtx 5090", 170}, {"rtx 5080", 115}, {"rtx 5070 ti", 100}, {"rtx 5070", 80}, {"rtx 5060 ti", 57}, {"rtx 5060", 48}, {"rtx 5050", 34},
    {"rtx 4090", 140}, {"rtx 4080", 105}, {"rtx 4070 ti", 83}, {"rtx 4070 super", 75}, {"rtx 4070", 62}, {"rtx 4060 ti", 48}, {"rtx 4060", 38}, {"rtx 4050", 28},
    {"rtx 3090", 72}, {"rtx 3080", 64}, {"rtx 3070", 48}, {"rtx 3060 ti", 43}, {"rtx 3060", 31}, {"rtx 3050", 21},
    {"rtx 2080 ti", 48}, {"rtx 2080", 38}, {"rtx 2070", 33}, {"rtx 2060", 27}, {"gtx 1660", 19}, {"gtx 1650", 12}, {"gtx 1630", 8},
    {"gtx 1080 ti", 33}, {"gtx 1080", 25}, {"gtx 1070", 21}, {"gtx 1060", 14}, {"gtx 1050", 7}, {"gtx 9", 12},
    {"rx 9070 xt", 92}, {"rx 9070", 82}, {"rx 9060", 48},
    {"rx 7900 xtx", 105}, {"rx 7900 xt", 90}, {"rx 7900", 72}, {"rx 7800", 66}, {"rx 7700", 55}, {"rx 7600", 35},
    {"rx 6950", 72}, {"rx 6900", 66}, {"rx 6800 xt", 62}, {"rx 6800", 53}, {"rx 6750", 42}, {"rx 6700 xt", 41}, {"rx 6700", 35}, {"rx 6650", 32}, {"rx 6600", 28}, {"rx 6500", 12}, {"rx 6400", 9},
    {"rx 5700", 27}, {"rx 5600", 23}, {"rx 5500", 14}, {"rx 5", 12}, {"rx vega", 20},
    {"b580", 40}, {"b570", 34}, {"a770", 30}, {"a750", 27}, {"a580", 24}, {"a380", 9},
};

// 0 = not in the list. name in small letters
inline int speed(const std::string &name)
{
    for (const auto &c : CARDS) {
        if (name.find(c.name) != std::string::npos) {
            const bool small = name.find("laptop") != std::string::npos || name.find("mobile") != std::string::npos || name.find("max-q") != std::string::npos ||
                               name.find("with max") != std::string::npos;
            return small ? c.speed * 8 / 10 : c.speed;
        }
    }
    return 0;
}

// 0 = low, 1 = medium, 2 = high, 3 = ultra. memory in MB, 0 = unknown, pixels in millions
inline int level(const std::string &name, uint32_t memory, bool integrated, double pixels)
{
    if (integrated || (memory != 0 && memory < 3500)) {
        return 0;
    }
    if (pixels <= 0) {
        pixels = 1920 * 1080 / 1000000.0;
    }
    int highest = pixels > 1920 * 1080 / 1000000.0 + 0.001 ? 2 : 3;  // ultra never by itself above 1920x1080
    if (memory < 5500) {                                             // high needs 6 GB
        highest = 1;
    }
    const int fast = speed(name);
    if (fast == 0) {  // a card nobody knew when this was written: only its memory tells something
        return std::min(highest, (memory >= 11000 ? 1 : 0) + (pixels < 4.0 ? 1 : 0));
    }
    // Card time of a picture at 3440x1440, mean. A part of it does not depend on the number of pixels.
    constexpr double TIME[] = {4.8, 5.5, 6.4, 8.6};
    constexpr double MOST = 11.5;  // ms: the game needs 2 to 4 ms on top, 60 pictures a second = 16.7
    for (int i = highest; i > 0; --i) {
        if (TIME[i] * (1.26 + 0.71 * pixels) / (1.26 + 0.71 * 4.95) * 100.0 / fast <= MOST) {
            return i;
        }
    }
    return 0;
}

}  // namespace quality_city
