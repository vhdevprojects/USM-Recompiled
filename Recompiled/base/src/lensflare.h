#pragma once

#include "entity.h"

#include "color.h"

struct lensflare : entity {
    float field_68;
    float field_6C;
    int field_70;
    struct {
        int field_0;
        int field_4;
        int field_8;
        int field_C;
        color field_10{1.0f, 1.0f, 1.0f, 1.0f};
    } field_74[16];

    lensflare(const string_hash &a2, unsigned int a3);

    void init_defaults();
};
