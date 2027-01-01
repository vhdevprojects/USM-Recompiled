#pragma once

#include "entity_base_interface.h"

#include "float.hpp"
#include "vector3d.h"

#include <vector.hpp>

#include <cstdint>

struct generic_mash_header;
struct generic_mash_data_ptrs;
struct shared_sound_interface_info;

struct sound_emitter_id {
    int field_0;
};

struct sound_interface : entity_base_interface {
    sound_emitter_id field_C;
    shared_sound_interface_info *field_10;
    vector3d field_14;
    float field_20;
    float field_24;

    sound_interface(entity_base *);

    ~sound_interface();

    //virtual
    void _un_mash(generic_mash_header *a2, void *a3, void *a4, generic_mash_data_ptrs *a5);

    //virtual
    void _release_ifc();

    void add_to_snd_ifc_list();

    void remove_from_snd_ifc_list();

    static void frame_advance_all_sound_ifc(Float a3);
};

extern _std::vector<sound_interface *> *&all_sound_interfaces;

extern void sound_interface_patch();
