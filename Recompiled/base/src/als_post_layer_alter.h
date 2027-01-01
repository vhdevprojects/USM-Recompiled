#pragma once

#include "mvector.h"
#include "string_hash.h"

struct from_mash_in_place_constructor;
struct mash_info_struct;

namespace als {
struct alter_conditions;

struct post_layer_alter {
    int field_0;
    mVector<alter_conditions> field_4;
    string_hash field_18;

    post_layer_alter(from_mash_in_place_constructor *a2);

    void destruct_mashed_class();

    void unmash(mash_info_struct *, void *);
};
}  // namespace als
