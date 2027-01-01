#pragma once

#include "nal_anim_controller.h"

#include "arbitrarypocharcomp.h"
#include "vector3d.h"

struct character_anim_controller : nal_anim_controller {
    struct gen_std_play_method : std_play_method {
        nal_anim_controller *field_4;

        gen_std_play_method(character_anim_controller *a2) : field_4(a2)
        {
            this->m_vtbl = 0x00880B70;
        }

        //virtual
        void _Compose(usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *a2, nalAnyPose &a3, nalAnyPose &a4,
                      const nalAnyPose &a5);

        void Reference(usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *a1);

        //virtual
        bool ShouldFireSignals(usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *a1);  // = 0;
    };

    struct gen_base_play_method : gen_std_play_method {
        gen_base_play_method(character_anim_controller *a2) : gen_std_play_method(a2)
        {
            this->m_vtbl = 0x00880B88;
        }

        //virtual
        bool ShouldFireSignals(usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *a1);
    };

    struct gen_mod_play_method : gen_std_play_method {
        gen_mod_play_method(character_anim_controller *a2) : gen_std_play_method(a2)
        {
            this->m_vtbl = 0x00880BA0;
        }

        //virtual
        bool ShouldFireSignals(usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *a1);
    };

    gen_base_play_method field_54;
    gen_mod_play_method field_5C;
    ArbitraryPOCharComp::BoneData *field_64;
    ArbitraryPOCharComp::BoneData *field_68;
    nalBaseSkeleton *field_6C;

    character_anim_controller(actor *a2, nalBaseSkeleton *new_skel, unsigned int a4,
                              const als::als_meta_anim_table_shared *a5);


    void *operator new(size_t sz);

    void *operator new(size_t size, void *);

    void operator delete(void *ptr, size_t sz);

    //virtual
    void _play_layer_anim(nalAnimClass<nalAnyPose> *a2, Float a3, Float a4, uint32_t a5, bool a6, bool a7, void *a8);

    //virtual
    void _play_base_layer_anim(nalAnimClass<nalAnyPose> *a2, Float a3, Float a4, bool a5, bool a6, void *a7);

    //virtual
    float _get_tentacle_width(string_hash a2);

    //virtual
    float _get_tentacle_activity(string_hash a2);

    //virtual
    float _get_tentacle_pull_factor(string_hash a2);

    //virtual
    void _get_camera_root_rel_po(po &a2);

    //virtual
    void _get_shake_root_rel_po(po &a2);

    //virtual
    bool _will_have_hint_token_scale(string_hash);

    //virtual
    vector3d _get_hint_token_scale(string_hash a2);

    //virtual
    void _post_get_pose_in_scene_anims(uint32_t &a2, nalAnimClass<nalAnyPose> *a3, nalAnyPose &a4);
};

inline constexpr auto CHARACTER_ANIMTYPE_NAME = "Character";

extern void character_anim_controller_patch();
