#pragma once

#include "generic_interface.h"

struct entity_base;

struct entity_base_interface : generic_interface {
    entity_base *field_4;
    bool dynamic;

    entity_base_interface(entity_base *);

    //virtual
    const char *get_ifc_type_str() const;
};
