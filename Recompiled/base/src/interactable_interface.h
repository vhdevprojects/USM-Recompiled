#pragma once

#include "float.hpp"
#include "mash.h"
#include "mvector.h"
#include "variable.h"

#include <vector.hpp>

struct interaction;
struct actor;
struct from_mash_in_place_constructor;
struct mash_info_struct;

struct interactable_interface {
    actor *field_0;
    mVector<interaction> field_4;
    bool field_18;

    interactable_interface(actor *act);

    interactable_interface(from_mash_in_place_constructor *a2);

    ~interactable_interface();

    void finalize(mash::allocation_scope a2);

    void destruct_mashed_class();

    static void add_interface_to_list(interactable_interface *who_to_add);

    void frame_advance(Float a2);

    void update_registrations();

    void sub_4DAE90(actor *a2);

    void unmash(mash_info_struct *a2, void *);

    static void frame_advance_all(Float a1);

    static Var<_std::vector<interactable_interface *>> all_ifcs;
};

extern void interactable_interface_patch();
