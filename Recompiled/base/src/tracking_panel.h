#pragma once

#include "mstring.h"
#include "resource_key.h"
#include "string_hash.h"

struct from_mash_in_place_constructor;

struct tracking_panel {
    mString field_0;
    resource_key field_4;
    string_hash field_18;
    int field_1C;
    int field_20;
    int field_24;
    int field_28;
    int field_2C;
    int field_30;
    int field_34;
    int field_38;
    int field_3C;
    int field_40;
    int field_44;
    int field_48;
    int field_4C;
    int field_50;
    int field_54;
    int field_58;
    int field_5C;
    int field_60;
    int field_64;
    int field_68;
    int field_6C;
    int field_70;
    int field_74;
    int field_78;

    tracking_panel(from_mash_in_place_constructor *a2);

    void destruct_mashed_class();
};
