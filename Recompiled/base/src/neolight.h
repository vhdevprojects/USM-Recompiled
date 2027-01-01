#pragma once

#include "entity.h"

#include "vector3d.h"

struct neolight : entity {
    mString field_68;
    int field_78;
    int field_7C;
    color field_80;
    float field_90;
    float field_94;
    float field_98;
    float field_9C;
    int field_A0;
    vector3d field_A4;
    int field_B0;
    int field_B4;
    float field_B8;

    neolight(const string_hash &a2, unsigned int a3);

    void init_defaults();
};
