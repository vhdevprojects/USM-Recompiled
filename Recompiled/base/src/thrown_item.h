#pragma once

#include "handheld_item.h"

#include "cached_special_effect.h"
#include "resource_key.h"

struct grenade;
struct grenade_cache;

struct thrown_item : handheld_item {
    int field_114;
    int field_118;
    int field_11C;
    int field_120;
    int field_124;
    float field_128;
    int field_12C;
    int field_130;
    int field_134;
    int field_138;
    int field_13C;
    cached_special_effect field_140;
    cached_special_effect field_180;
    cached_special_effect field_1C0;
    cached_special_effect field_200;
    cached_special_effect field_240;
    int field_280;
    int field_284;
    int field_288;
    int field_28C;
    int field_290;
    vector3d field_294;
    int field_2A0;
    int field_2A4;
    int field_2A8;
    grenade *field_2AC;
    grenade *field_2B0;
    int field_2B4;
    resource_key field_2B8;
    int field_2C0;
    char field_2C4[0x54];

    grenade_cache *field_318;
    int field_31C;
    int field_320;
    int field_324;
    float field_328;
    float field_32C;
    int field_330;
    float field_334;
    bool field_338;
    int *field_33C;
    mString field_340;

    thrown_item(const string_hash &a2, unsigned int a3);

    void init_defaults();

    static inline Var<_std::vector<grenade *>> all_grenades{0x0095FF84};
};
