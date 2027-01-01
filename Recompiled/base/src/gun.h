#pragma once

#include "handheld_item.h"

#include "beam.h"
#include "cached_special_effect.h"
#include "combat_inode.h"
#include "gun_beam.h"
#include "simple_timer.h"

struct gun : handheld_item {
    int field_114;
    float field_118;
    int field_11C;
    int field_120;
    int field_124;
    bool field_128;
    bool field_129;
    bool field_12A;
    bool field_12B;
    int field_12C;
    float field_130;
    simple_timer field_134;
    simple_timer field_138;
    float field_13C;
    int field_140;
    float field_144;
    float field_148;
    entity *field_14C;
    ai::combat_inode::incoming_move *field_150;
    float field_154;
    int field_158;
    int field_15C;
    int field_160;
    int field_164;
    vector3d field_168;
    vector3d field_174;
    vector3d field_180;
    mString field_18C;
    mString field_19C;
    cached_special_effect field_1AC;
    cached_special_effect field_1EC;
    cached_special_effect field_22C;
    cached_special_effect field_26C;
    cached_special_effect field_2AC;
    float field_2EC;
    float field_2F0;
    int field_2F4;
    gun_beam field_2F8;
    int field_328;
    gun_beam field_32C;
    int field_35C;
    int field_360;
    bool field_364;
    bool field_365;
    bool field_366;
    int field_368;
    int field_36C;
    int field_370;

    gun(const string_hash &a2, unsigned int a3);
};
