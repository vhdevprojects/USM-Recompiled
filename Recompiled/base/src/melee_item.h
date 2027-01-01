#pragma once

#include "handheld_item.h"

#include "entity_base_vhandle.h"
#include "marker.h"

struct melee_item : handheld_item {
    int field_114;
    int field_118;
    vhandle_type<marker> field_11C;
    vhandle_type<marker> field_120;
    int field_124;
    int field_128;
    vector3d field_12C;
    vector3d field_138;
    int field_144;
    bool field_148;
    bool field_149;
    bool field_14A;
    bool field_14B;

    melee_item(const string_hash &a2, unsigned int a3);
};
