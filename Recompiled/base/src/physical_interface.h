#pragma once

#include "entity_base_vhandle.h"
#include "entity.h"
#include "float.hpp"
#include "mstring.h"
#include "string_hash.h"
#include "variable.h"
#include "vector3d.h"

#include <vector.hpp>

struct actor;
struct biped_system;
struct pendulum;
struct resource_key;
struct signaller;
struct generic_mash_header;
struct generic_mash_data_ptrs;
struct entity_base_vhandle;
struct rocket_guidance_sys;

extern inline constexpr auto PHYS_IFC_MAX_PENDULUM_CONSTRAINTS = 5;

struct physical_interface {
    enum biped_physics_body_types {};

    enum force_type {};

    enum { _PHYS_ENABLED = 0x00000001, _PHYS_SUSPENDED = 0x00000002, _PHYS_GRAVITY = 0x00000004 };

    std::intptr_t m_vtbl;
    actor *field_4;
    bool dynamic;
    char empty0[3];

protected:
    uint32_t flags;
    int mass;

public:
    int field_14;
    int field_18;
    int field_1C;
    vector3d m_velocity;
    vector3d field_2C;
    vector3d field_38;
    vector3d field_44;
    vector3d field_50;
    vector3d field_5C;
    vector3d field_68;
    vector3d field_74;
    int field_80;
    vhandle_type<entity, vhandle_type<signaller, entity_base_vhandle>> field_84;
    string_hash field_88;
    float field_8C;
    float field_90;
    float field_94;
    int field_98;
    float field_9C;
    float field_A0;
    int field_A4;
    vector3d field_A8;
    vector3d field_B4;
    int field_C0;
    int field_C4;
    float field_C8;
    float field_CC;
    float m_gravity_multiplier;
    float field_D4;
    int field_D8;
    int field_DC;
    int field_E0;
    float field_E4;
    rocket_guidance_sys *field_E8;
    float field_EC;
    float field_F0;
    int field_F4;
    int field_F8;
    int field_FC;
    vector3d field_100;
    float field_10C;
    pendulum *pendulums[PHYS_IFC_MAX_PENDULUM_CONSTRAINTS];
    int field_124;
    int field_128;
    int field_12C;
    int field_130;
    int field_134;
    int field_138;
    int field_13C;
    int field_140;
    int field_144;
    int field_148;
    int field_14C;
    int field_150;
    int field_154;
    bool field_158;
    float field_15C;
    float field_160;
    float field_164;
    float field_168;
    float field_16C;
    int field_170;
    int *field_174;
    biped_system *m_bp_sys;
    char field_17C;
    char field_17D;
    float field_180;
    bool field_184;
    char field_185;
    char field_186;
    mString field_188;
    mString field_198;
    int field_1A8;
    float field_1AC;

    physical_interface(actor *a2);

    pendulum *get_pendulum(int num);

    float get_mass() const
    {
        return this->mass;
    }

    bool is_flagged(uint32_t a2) const
    {
        return (a2 & this->flags) != 0;
    }

    void set_flag(uint32_t a3, bool a4)
    {
        if (a4) {
            this->flags |= a3;
        } else {
            this->flags &= ~a3;
        }
    }

    actor *get_actor()
    {
        return this->field_4;
    }

    bool is_enabled() const;

    int get_num_active_pendulums() const;

    void get_parent_terrain_type(string_hash *a2);

    float cancel_all_velocity();

    bool is_effectively_standing();

    void manage_standing(bool a2);

    bool set_ifc_num(const resource_key &a2, Float a3, bool a4);

    bool get_ifc_num(const resource_key &a2, float &a3, bool a4);

    bool is_biped_physics_running() const;

    bool is_prop_physics_running() const
    {
        return this->field_174 != nullptr;
    }

    biped_system *get_biped_system() const;

    void add_to_phys_ifc_list();

    vector3d get_velocity() const;

    void set_pendulum(int a2, pendulum *a3);

    void set_gravity(bool a2);

    void set_current_gravity_vector(const vector3d &a2);

    float get_floor_offset();

    void suspend(bool a2);

    static vector3d calculate_perfect_force_vector(const vector3d &start, const vector3d &target, Float max_y,
                                                   Float gravity_multiplier);

    static void calculate_force_vector(Float a1, Float a2, float *a3, float *a4, Float a5);

    void enable(bool a2);

    void set_velocity(const vector3d &new_velocity, bool a3);

    void set_control_parent(entity *a2);

    void start_biped_physics(physical_interface::biped_physics_body_types a2);

    bool allow_manage_standing() const;

    void set_allow_manage_standing(bool a2);

    void stop_biped_physics(bool a2);

    void un_mash(generic_mash_header *a2, void *a3, void *a4, generic_mash_data_ptrs *a5);

    vector3d apply_positional_constraints(Float a3, const vector3d &a4, bool a5);

    void apply_force_increment_in_biped_physics_mode(const vector3d &a2, force_type a3, const vector3d &a4, int a5);

    void stop_prop_physics(bool a2);

    void remove_from_phys_ifc_list();

    //virtual
    void release_ifc();


    //virtual
    void apply_force_increment(const vector3d &a2, force_type arg4, const vector3d &a4, int a5);

    void _apply_force_increment(const vector3d &a2, force_type arg4, const vector3d &a4, int a5);

    static void frame_advance_all_phys_interfaces(Float a1);

    static vector3d calculate_force_vector_2(const vector3d *a2, const vector3d *a3, Float a4, Float a5);

    static void clear_static_lists();

    static inline auto &all_phys_interfaces = var<_std::vector<physical_interface *> *>(0x0095A6B0);

    static std::reference_wrapper<int[512]> rotators;
    static int &rotators_num;
};

static inline float &g_gravity = var<float>(0x00921E3C);

extern void physical_interface_patch();
