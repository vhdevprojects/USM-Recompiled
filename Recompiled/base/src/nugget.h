#pragma once

#include "mash_virtual_base.h"

struct nugget : mash_virtual_base {
    bool field_4;

    nugget();

    //virtual
    bool is_from_mash() const;

    bool _is_from_mash() const;
};
