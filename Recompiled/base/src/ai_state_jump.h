#pragma once

#include "base_state.h"
#include "enhanced_state.h"
#include "float.hpp"
#include "mash_virtual_base.h"
#include "string_hash.h"
#include "vector3d.h"

struct from_mash_in_place_constructor;

namespace ai {

struct hero_inode;
struct ai_state_machine;
struct mashed_state;
struct param_block;
struct info_node_desc_list;

struct jump_param_t {
    jump_param_t(const char *a1, const char *a2) : m_height(a1), m_distance(a2), field_8(), field_C() {}

    string_hash m_height;
    string_hash m_distance;
    string_hash field_8;
    string_hash field_C;
};

struct jump_state : enhanced_state {
    hero_inode *field_30;
    vector3d field_34;
    vector3d field_40;
    vector3d field_4C;
    float field_58;
    float field_5C;
    float field_60;
    vector3d field_64;
    float field_70;
    float field_74;
    float field_78;
    int field_7C;

    bool field_80;
    bool field_81;

    int field_84[8];

    jump_state(from_mash_in_place_constructor *a2);

    void apply_jets(Float a1);

    bool process_flying(Float a2);

    void initiate();

    bool check_for_dive_fall();

    void initiate_from_wall();

    void initiate_from_ground();

    void initiate_super_jump();

    void initiate_from_swing();

    void initiate_from_pole_swing();

    void initiate_from_air();

    vector3d compute_force(vector3d a3, vector3d a4) const;

    void set_gravity_vector(const vector3d &a2, Float a3);

    vector3d calculate_jump_vector(vector3d a3, vector3d a6, Float a9, Float a10) const;

    //virtual
    int frame_advance_jump_type_specifics(Float a2);

    /* virtual */ int frame_advance(Float a2);

    //virtual
    int get_info_node_list(info_node_desc_list &a1);

    //virtual
    int get_mash_sizeof();

    //virtual
    bool is_subclass_of(mash::virtual_types_enum a2);

    //virtual
    int activate(ai_state_machine *a2, const mashed_state *a3, const mashed_state *a4, const param_block *a5,
                 base_state::activate_flag_e a6);

    //virtual
    void deactivate(const ai::mashed_state *a1);

    /* virtual */ uint32_t get_virtual_type_enum();

    static const inline string_hash default_id{to_hash("jump")};
};
}  // namespace ai

extern void jump_state_patch();
