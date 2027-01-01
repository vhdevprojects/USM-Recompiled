#pragma once

#include "generic_interface.h"

struct conglomerate;

struct conglomerate_interface : generic_interface {
    conglomerate *my_conglomerate;
    bool dynamic;
    char _padding[3];

    conglomerate_interface(conglomerate *a2);

    ~conglomerate_interface();

    //virtual
    const char *get_ifc_type_str() const;

    //virtual
    void release_ifc();
};
