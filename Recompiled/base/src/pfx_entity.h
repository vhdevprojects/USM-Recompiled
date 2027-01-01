#pragma once

#include "entity.h"

namespace aeps {
struct PfxStruct;
}

struct generic_mash_header;
struct generic_mash_data_ptrs;

struct pfx_entity : entity {
    aeps::PfxStruct *field_68;

    pfx_entity(const string_hash &a2, unsigned int a3);

    //virtual
    void _un_mash(generic_mash_header *a2, void *a3, generic_mash_data_ptrs *a4);
};
