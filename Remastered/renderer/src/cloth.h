// Coats and capes that hang loose (CastIn::cloth). The game moves the corners of the old piece; each refined corner lies on a triangle of it (cloth\<model>.cloth, made by cloth.js) and goes with it.
#pragma once
#include "scene.h"
#include <cstring>
struct Cloth {
    struct Hang { uint32_t corner, on[3]; float a, b, off; V3 p, n; uint8_t bone[4], weight[4]; uint32_t none[5]; }; uint32_t corners = 0; std::vector<uint16_t> bones; std::vector<std::vector<Hang>> step; struct Under { uint32_t corner; std::vector<uint32_t> cape; }; std::vector<Under> under; /* lies below the cape: held back when it would stand out through it */ double ms = 0;
    bool read(const std::vector<uint8_t>& b, uint32_t figureBones);
    bool bend(float* moves, uint32_t level, uint32_t room, const float* moved, uint32_t n, const float* pose); // moves: 8 floats a corner (fig.comp); moved: 16 floats a corner, vertex of the game; pose: matrices in the world. false = left as it is
private:
    struct At { V3 p, n; uint32_t when = 0; }; std::vector<At> at; uint32_t now = 0;
};
