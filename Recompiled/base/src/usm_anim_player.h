#pragma once

#include <nal_anim.h>

#include "float.hpp"
#include "nal_system.h"

#include <cstdint>

struct nalBaseSkeleton;

struct linear_interpolator {
    float field_0;
    float field_4;

    bool update(Float a2);

    void setup(Float a2, Float a3);
};

namespace nalComp {
struct nalCompInstance;
}

template <typename nalAnim_t, uint32_t QueueMax>
struct usm_anim_player {
    using nalAnim = nalAnim_t;
    using nalInstance = typename nalAnim::nalInstance;

    enum class usm_anim_player_modifier_type : uint8_t {};

    struct nalAnimState;

    struct nalAnimCallback {
        int m_vtbl;

        //virtual
        bool Invoke(usm_anim_player<nalAnim_t, QueueMax> *a1);

        //virtual
        void Release();

        //virtual
        void Reference();
    };

    struct nalPlayMethod {
        int m_vtbl;

        //virtual
        void Advance(nalAnimState *a1, Float a2);

        void _Advance(nalAnimState *a1, Float a2);

        //virtual
        void Compose(nalAnimState *a2, nalAnyPose &a3, nalAnyPose &a4, const nalAnyPose &a5);

        //virtual
        nalInstance *CreateInstance(nalAnimClass<nalAnyPose> *a1, nalBaseSkeleton *a2, void *a3);

        nalInstance *_CreateInstance(nalAnimClass<nalAnyPose> *a1, nalBaseSkeleton *a2, void *a3);

        //virtual
        void Reference(nalAnimState *a2);

        //virtual
        void Release();
    };

    struct nalAnimState {
        nalInstance *instance;
        float field_4;
        float field_8;
        nalAnimCallback *callback;
        nalPlayMethod *play_method;
        usm_anim_player *the_player;
        float field_18;
        float field_1C;
        linear_interpolator field_20;
        uint32_t field_28;
        int field_2C;
        int field_30;
        int field_34;
        int state;

        nalAnimState() : instance(nullptr), callback(nullptr), play_method(nullptr) {}

        void sub_853CF0(nalAnyPose &a2, nalAnyPose &a3);

        void sub_853C80(nalAnyPose &a2, nalAnyPose &a3, const nalAnyPose &a4);

        bool Update(usm_anim_player *a2, Float a3);

        void Release();

        void Setup(nalAnimClass<nalAnyPose> *a2, nalBaseSkeleton *a3, Float a4, usm_anim_player::nalPlayMethod *a5,
                   Float a6, usm_anim_player::nalAnimCallback *a7, Float a8, usm_anim_player *a9, void *a10, bool a11,
                   Float a12);

        void Stop();

        void sub_4AFFB0(nalAnyPose &a2, nalAnyPose &a3);
    };

    struct nalPartialAnimState : nalAnimState {
        int CreationAdvanceCount;
        nalPartialAnimState *next;
        int field_44;
        float field_48;
        float field_4C;
        int field_50;

        void Kill();

        bool Update(usm_anim_player *a2, Float a3);

        void Compose(nalAnyPose &a2, nalAnyPose &a3);
    };

    nalBaseSkeleton *Skeleton;
    nalAnyPose BackgroundPose;
    nalAnyPose tmpPose;
    nalAnyPose DefaultPose;
    int QueueSize;
    nalAnimState *AnimStates[QueueMax];
    nalPartialAnimState *PartialAnimStates;
    nalPartialAnimState *field_24;
    int AdvanceCount;

    explicit usm_anim_player(nalBaseSkeleton *a2);

    void PlayModifier(nalAnim_t *a2, usm_anim_player_modifier_type a3, Float a4, uint32_t a5, bool a6, Float a7,
                      Float a8, nalPlayMethod *a9, Float a10, nalAnimCallback *a11, Float a12, bool a13, void *a14);

    void PlayModifier(nalAnim_t *a2, usm_anim_player_modifier_type a3, Float a4, nalPlayMethod *a5, Float a6, int a7,
                      Float a8, void *a9, bool a10, void *a11);

    bool IsAnimActive(Float a1)
    {
        return this->FindAnimFromPriority(a1) != nullptr;
    }

    bool IsIdle();

    nalAnim *GetModifierAnim(Float a2)
    {
        auto *v3 = this->FindAnimFromPriority(a2);
        if (v3 != nullptr) {
            return v3->instance->GetAnim();
        } else {
            return nullptr;
        }
    }

    nalAnim *GetBaseAnim()
    {
        if (this->AnimStates[0]->instance != nullptr) {
            return this->AnimStates[0]->instance->GetAnim();
        } else {
            return nullptr;
        }
    }

    nalAnimState *FindAnimFromPriority(Float a2);

    void Advance(Float a2);

    void sub_4B0860(nalAnyPose &a2);

    void _KillModifiers(nalPartialAnimState *a2);

    void sub_4AE210();
};

extern void usm_anim_player_patch();
