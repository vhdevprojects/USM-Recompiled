#pragma once

#include "conglomerate_interface.h"

#include "mstring.h"
#include "vector3d.h"

struct conglomerate;

struct script_data_interface : conglomerate_interface {
    int field_C;
    int field_10;
    int field_14;
    int field_18;
    int field_1C;
    int field_20;
    int field_24;
    int field_28;
    int field_2C;
    int field_30;
    mString field_34;
    mString field_44;
    mString field_54;
    mString field_64;
    vector3d field_74;
    vector3d field_80;

    script_data_interface(conglomerate *a2);

    void _un_mash(generic_mash_header *a2, void *a3, void *a4, generic_mash_data_ptrs *a5);

    //virtual
    void release_ifc();
};

extern void script_data_interface_patch();
