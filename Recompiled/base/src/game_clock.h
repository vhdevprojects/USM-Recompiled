#pragma once

#include "float.hpp"
#include "variable.h"

struct game_clock {
    static void frame_advance(Float a1);

    static inline auto &ticks = var<Float>(0x00965AC4);
};
