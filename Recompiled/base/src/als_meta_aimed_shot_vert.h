#pragma once

#include "als_meta_anim_base.h"

struct from_mash_in_place_constructor;
struct nalAnyPose;

template <typename T>
struct nalAnimClass;

namespace als {

struct meta_aimed_shot_vert : als_meta_anim_base {
    nalAnimClass<nalAnyPose> *field_28;
    void *field_2C;

    meta_aimed_shot_vert();

    meta_aimed_shot_vert(from_mash_in_place_constructor *a2);

    //virtual
    void _unmash(mash_info_struct *a2, void *a3);

    //virtual
    int _get_virtual_type_enum() const;

    //virtual
    bool _is_anim_looping() const;

    //virtual
    bool _is_anim_trajectory_relative() const;

    //virtual
    float _get_anim_duration() const;

    //virtual
    nalBaseSkeleton *_get_skeleton();

    //virtual
    nalAnimClass<nalAnyPose>::nalInstanceClass *_create_anim_inst(nalBaseSkeleton *a2, nalAnimClass<nalAnyPose> *,
                                                                  als::animation_logic_system *, als::state_machine *);

    //virtual
    int _get_mash_sizeof() const;

    static inline void *g_vtbl[] = {nullptr,
                                    func_address(&meta_aimed_shot_vert::_unmash),
                                    nullptr,
                                    func_address(&meta_aimed_shot_vert::_get_virtual_type_enum),
                                    nullptr,
                                    func_address(&mash_virtual_base::_is_or_is_subclass_of),
                                    func_address(&als_meta_anim_base::_get_anim_name),
                                    func_address(&meta_aimed_shot_vert::_is_anim_looping),
                                    func_address(&meta_aimed_shot_vert::_is_anim_trajectory_relative),
                                    func_address(&meta_aimed_shot_vert::_get_anim_duration),
                                    func_address(&meta_aimed_shot_vert::_get_skeleton),
                                    func_address(&meta_aimed_shot_vert::_create_anim_inst),
                                    nullptr,
                                    nullptr,
                                    func_address(&meta_aimed_shot_vert::_get_mash_sizeof)};
};
}  // namespace als

extern void als_meta_aimed_shot_vert_patch();
