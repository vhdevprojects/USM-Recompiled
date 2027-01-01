#pragma once

#include "mstring.h"
#include "string_hash.h"

struct from_mash_in_place_constructor;

struct camera_setup_entry {
    mString field_0;
    mString field_10;
    string_hash field_20;
    int field_24;
    int field_28;
    int field_2C;
    int field_30;
    int field_34;

    camera_setup_entry(from_mash_in_place_constructor *a2);

    void destruct_mashed_class();
};
