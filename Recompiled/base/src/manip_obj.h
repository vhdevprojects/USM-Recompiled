#pragma once

#include "actor.h"

#include "cached_special_effect.h"
#include "entity.h"
#include "entity_base_vhandle.h"
#include "float.hpp"
#include "vector3d.h"

struct manip_obj : actor {
    int field_C0;
    int field_C4;
    vector3d field_C8;
    vector3d field_D4;
    bool field_E0;
    bool field_E1;
    bool field_E2;
    bool field_E3;
    bool field_E4;
    bool field_E5;
    bool field_E6;
    bool field_E7;
    char field_E8[0x1C];
    float field_104;
    cached_special_effect field_108;
    int field_148;
    vector3d field_14C;
    vhandle_type<entity> field_158;

    manip_obj(const string_hash &a2, unsigned int a3);

    static void frame_advance_all_manip_objs(Float a1);
};
