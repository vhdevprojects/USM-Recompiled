#pragma once

#include "float.hpp"
#include "matrix4x4.h"

struct nglTexture;

struct shadow_t {
    matrix4x4 field_0;
    float field_40;
    nglTexture *field_44;
    bool field_48;
};

inline Var<shadow_t[2]> g_shadow{0x00966EB0};

extern void send_shadow_projectors();

struct conglomerate;
struct vector3d;

extern bool render_projected_shadow(conglomerate &a1, Float a2, const vector3d &a3, const vector3d &a4, Float radius,
                                    Float fade);
