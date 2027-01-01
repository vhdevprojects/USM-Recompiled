#pragma once

#include "capsule.h"
#include "collision_geometry.h"

struct actor;

struct collision_capsule : collision_geometry {
    capsule rel_cap;

    collision_capsule();

    collision_capsule(actor *a2);

    capsule get_abs_capsule(const po &a3);

    void compute_dimensions();

    void validate();

    /* virtual */ ~collision_capsule() = default;

    /* virtual */ collision_geometry *make_instance(actor *a2) /* override */;

    /* virtual */ vector3d get_local_space_bounding_sphere_center() /* override */;

    /* virtual */ float get_bounding_sphere_radius() /* override */;

    /* virtual */ float get_core_radius() /* override */;

    /* virtual */ int get_type() /* override */;

    /* virtual */ void un_mash(generic_mash_header *a1, void *a2, generic_mash_data_ptrs *a3) /* override */;

    /* virtual */ void render(const po &a1);
};

extern std::intptr_t &collision_capsule_v_table;

extern void collision_capsule_patch();
