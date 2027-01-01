#pragma once

#include "actor.h"
#include "mashable_vector.h"
#include "variable.h"

struct animation_interface;
struct skeleton_interface;
struct script_data_interface;
struct tentacle_interface;
struct decal_data_interface;
struct variant_interface;
struct als_res_data;
struct light_manager;
struct light_source;
struct nglMeshParams;
struct nglShaderParamSet_Pool;

template <typename T>
struct nglParamSet;

namespace als {
struct animation_logic_system;
}

struct conglomerate : actor {
    mashable_vector<entity_base *> members;
    mashable_vector<entity_base *> skin_bones;
    mashable_vector<po> member_abs_po;
    mashable_vector<po> all_rel_po;
    mashable_vector<po> all_model_po;
    mashable_vector<uint8_t> member_parents;
    mashable_vector<uint8_t> skin_bone_parents;
    light_manager *lightmgr;
    _std::list<actor *> *collision_members;
    _std::list<light_source *> *light_members;
    _std::list<void *> *field_104;
    float field_108;
    float field_10C;
    uint32_t field_110;
    als_res_data *field_114;
    skeleton_interface *m_skeleton_ifc;
    animation_interface *m_animation_ifc;
    script_data_interface *m_script_data_ifc;
    tentacle_interface *m_tentacle_interface;
    decal_data_interface *my_decal_data_interface;
    variant_interface *m_variant_interface;

    conglomerate(const string_hash &a2, unsigned int a3);

    //virtual
    ~conglomerate();

    bool render_complex_shadow(Float camera_distance);

    void render_simple_shadow(Float arg0, Float arg4);

    void debug_render();

    void create_parentage_tree();

    void create_variant_ifc();

    void apply_render_params(nglParamSet<nglShaderParamSet_Pool> &a2);

    void apply_variant_ifc(nglMeshParams &a2, nglParamSet<nglShaderParamSet_Pool> &ShaderParams);

    void destroy_variant_ifc();

    void destroy_decal_data_ifc();

    void destroy_tentacle_ifc();

    void destroy_script_data_ifc();

    void destroy_animation_ifc();

    void destroy_skeleton_ifc();

    void add_member_lights_to_region(region *a1);

    void remove_member_lights_from_region(region *a2);

    entity_base *get_member(const string_hash &a2, bool a3);

    entity_base *get_bone(const string_hash &a2, bool a3);

    void sub_4D0E00();

    als::animation_logic_system *get_my_als();

    //virtual
    void release_mem();

    //virtual
    void _un_mash(generic_mash_header *a2, void *a3, generic_mash_data_ptrs *a4);

    //virtual
    void _render(Float a2);

    //virtual
    void _set_render_alpha_mod(Float a2);

    //virtual
    float get_colgeom_radius();

    //virtual
    vector3d get_colgeom_center();

    //virtual
    void radius_changed(bool a2);

    //virtual
    light_manager *get_light_set() const;

    bool has_tentacle_ifc();

    tentacle_interface *tentacle_ifc();

    bool has_variant_ifc();

    variant_interface *variant_ifc();

    void init_member_data();

    bool is_cloned_conglomerate() const
    {
        return (this->field_110 & 0x40) != 0;
    }

    po *get_model_po_matrices()
    {
        return this->all_model_po.m_data;
    }

    const po *get_model_po_matrices() const
    {
        return this->all_model_po.m_data;
    }

    void create_decal_data_ifc();

    void create_tentacle_ifc();

    void create_skeleton_ifc();

    void create_script_data_ifc();

    void create_animation_ifc();

    void create_facial_expression_ifc();
};

inline Var<actor *> global_transfer_variable_the_conglom{0x00959570};

extern void conglomerate_patch();
