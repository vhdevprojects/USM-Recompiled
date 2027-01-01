#pragma once

#include "entity_base_vhandle.h"
#include "handheld_item.h"
#include "mash.h"

struct actor;
struct combo_system_weapon;
struct from_mash_in_place_constructor;

namespace ai {

struct weapon_instance {
    vhandle_type<handheld_item> field_0;
    int field_4;

    weapon_instance(from_mash_in_place_constructor *a2);

    void initialize(mash::allocation_scope a2, const combo_system_weapon *a3, actor *a4);

    void destruct_mashed_class();
};

}  // namespace ai
