#pragma once

#include "actor.h"
#include "entity_base_vhandle.h"
#include "interaction_type_enum.h"
#include "mash_virtual_base.h"
#include "mvector.h"
#include "mVectorBasic.h"
#include "string_hash.h"
#include "trigger_region.h"

#include <cstdint>

struct from_mash_in_place_constructor;
struct mash_info_struct;

struct interaction : mash_virtual_base {
    mVector<trigger_region> field_4;
    mVectorBasic<vhandle_type<actor>> field_18;
    interaction_type_enum field_28;
    string_hash field_2C;
    int field_30;
    int field_34;
    float field_38;
    int field_3C;
    int field_40;
    bool field_44;
    bool field_45;

    interaction(from_mash_in_place_constructor *a2);

    interaction(interaction_type_enum a2, string_hash a3);

    int get_approach();

    void set_enabled(bool a2);

    //virtual
    void _destruct_mashed_class();

    //virtual
    void unmash(mash_info_struct *a1, void *a3);

    //virtual
    int get_virtual_type_enum();

    //virtual
    int get_mash_sizeof() const;
};
