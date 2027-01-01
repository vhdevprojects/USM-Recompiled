#pragma once

#include "info_node.h"
#include "physical_interface.h"
#include "string_hash.h"
#include "variable.h"

struct entity_base;
struct vector3d;
struct po;
struct from_mash_in_place_constructor;

namespace ai {

struct physics_inode : info_node {
    physical_interface *field_1C;

    physics_inode(from_mash_in_place_constructor *a2);

    bool get_collided_last_frame() const;

    vector3d get_abs_position();

    vector3d get_last_collision_normal() const;

    po &get_abs_po();

    vector3d &get_y_facing();

    vector3d &get_z_facing();

    void setup_for_crawl_zip();

    void setup_for_bounce();

    void set_adv_standing(bool a2);

    void set_always_standing(bool a2);

    void set_stationary(bool a2);

    void setup_for_jump(const vector3d &a2);

    void set_gravity_multiplier(Float a2);

    float get_gravity_multiplier();

    [[nodiscard]] vector3d get_velocity();

    void set_velocity(const vector3d &a2, bool a3);

    void setup_for_walk();

    void cleanup_from_swing();

    void setup_for_swing();

    void setup_for_pole_swing();

    void set_collisions_active(bool a1, bool a2);

    void suspend();

    void unsuspend();

    void enable(bool a2);

    void disable();

    void set_gravity(bool a2);

    //virtual
    void apply_force_increment(const vector3d &a2, physical_interface::force_type a3, const vector3d &a4, int a5);

    //virtual
    void _activate(ai_core *a2);

    static const inline string_hash default_id{static_cast<int>(to_hash("physics"))};
};
}  // namespace ai

extern void physics_inode_patch();
