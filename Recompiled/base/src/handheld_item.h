#pragma once

#include "item.h"

#include "visual_item.h"

struct handheld_item : item {
    using base_type = vhandle_type<item>;

    int field_100;
    vhandle_type<visual_item> field_104;
    actor *field_108;
    int field_10C;
    bool field_110;

    handheld_item(const string_hash &a2, unsigned int a3);

    //virtual
    actor *get_owner();

    actor *_get_owner();
};
