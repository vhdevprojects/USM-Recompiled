#pragma once

#include "entity_base.h"

struct signaller : entity_base {
    using base_type = entity_base_vhandle;

    int field_44;

    signaller() = default;

    signaller(bool a2);

    signaller(const string_hash &a2, uint32_t a3, bool a4);

    ~signaller();

    bool sub_48AE20();

    //virtual
    int _get_entity_size();

    void release_mem();
};
