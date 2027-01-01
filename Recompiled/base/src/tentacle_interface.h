#pragma once

#include "conglomerate_interface.h"

#include "mashable_vector.h"
#include "vector3d.h"

struct conglomerate;
struct entity;
struct generic_mash_header;
struct generic_mash_data_ptrs;

struct tentacle_info {
    char field_0[0x3C];
    mashable_vector<void *> field_3C;
    mashable_vector<uint64_t> field_44;

    ~tentacle_info();

    void un_mash(generic_mash_header *a2, void *a3, generic_mash_data_ptrs *a4);
};

struct tentacle_interface : conglomerate_interface {
    bool field_C;
    char field_D[3];
    vector3d field_10;
    mashable_vector<tentacle_info> field_1C;
    entity **field_24;
    int field_28;
    int field_2C;
    int field_30;
    int field_34;

    tentacle_interface(conglomerate *a2);

    //virtual
    ~tentacle_interface();

    void initialize_polytubes();

    void begin_zip(const vector3d &a2);

    void tentacle_zip_event_fired();

    void cancel_zip();

    void render(Float a2);

    //virtual
    void _un_mash(generic_mash_header *a2, void *a3, void *a4, generic_mash_data_ptrs *a5);

    //virtual
    void _release_ifc();
};

extern void tentacle_interface_patch();
