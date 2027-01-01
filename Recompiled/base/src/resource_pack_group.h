#pragma once

#include "fixedstring.h"
#include "mashable_vector.h"
#include "resource_key.h"

struct generic_mash_header;
struct generic_mash_data_ptrs;
struct mString;

struct resource_pack_group {
    resource_key field_0;
    mashable_vector<fixedstring<4>> field_8;
    int *field_10;
    int *field_14;
    int field_18;
    int field_1C;

    int get_first_free_slot();

    int get_pack_slot(const mString &a2);

    int get_num_free_slots() const;

    void un_mash(generic_mash_header *a2, void *a3, generic_mash_data_ptrs *a4);
};
