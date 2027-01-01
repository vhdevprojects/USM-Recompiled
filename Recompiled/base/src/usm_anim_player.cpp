#include "usm_anim_player.h"

#include "common.h"
#include "func_wrapper.h"
#include "nal_anim.h"
#include <nal_anim_comp.h>
#include <nal_instance.h>
#include "nal_system.h"
#include "ngl.h"
#include "base/include/tl_system.h"
#include "utility.h"
#include "vtbl.h"

using type = usm_anim_player<nalAnimClass<nalAnyPose>, 3>;

VALIDATE_SIZE(type, 0x2C);
VALIDATE_OFFSET(type::nalAnimState, field_28, 0x28);

//@aux
void linear_interpolator::setup(Float a2, Float a3)
{
    this->field_0 = a2;
    this->field_4 = a3;
}

//@done
//0x00492940
bool linear_interpolator::update(Float a2)
{
    this->field_0 = (this->field_4 * a2) + this->field_0;
    if (this->field_0 < 1.0) {
        if (this->field_0 > 0.0) {
            return equal(this->field_4, 0.0f);
        } else {
            this->field_0 = 0.0;
            return this->field_4 <= 0.0;
        }
    } else {
        this->field_0 = 1.0;
        return this->field_4 >= 0.0;
    }
}

template <>
bool usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimCallback::Invoke(
    usm_anim_player<nalAnimClass<nalAnyPose>, 3> *a1)
{
    bool(__fastcall * func)(void *, void *edx, void *) = CAST(func, get_vfunc(m_vtbl, 0x0));
    return func(this, nullptr, a1);
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimCallback::Reference()
{
    void(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x4));
    func(this);
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimCallback::Release()
{
    void(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x8));
    func(this);
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState::sub_853C80(nalAnyPose &a2, nalAnyPose &a3,
                                                                            const nalAnyPose &a4)
{
    GetPose(this->instance, this->field_18, this->field_1C, a3, a4);
    Blend(a2, this->field_20.field_0, a2, a3);
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPlayMethod::Advance(
    usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *a1, Float a2)
{
    void(__fastcall * func)(void *, void *edx, nalAnimState *, Float) = CAST(func, get_vfunc(m_vtbl, 0x0));
    func(this, nullptr, a1, a2);
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPlayMethod::_Advance(
    usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *a1, Float a2)
{
    a1->field_18 = a1->instance->field_8 * a1->field_4 * a2 + a1->field_18;
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPlayMethod::Compose(
    usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *a2, nalAnyPose &a3, nalAnyPose &a4,
    const nalAnyPose &a5)
{
    if constexpr (0) {
        a2->sub_853C80(a3, a4, a5);
    } else {
        void(__fastcall * func)(void *,
                                void *edx,
                                usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *,
                                nalAnyPose *,
                                nalAnyPose *,
                                const nalAnyPose *) = CAST(func, get_vfunc(m_vtbl, 0x4));
        func(this, nullptr, a2, &a3, &a4, &a5);
    }
}

template <>
nalAnimClass<nalAnyPose>::nalInstance *
usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPlayMethod::CreateInstance(nalAnimClass<nalAnyPose> *a1,
                                                                            nalBaseSkeleton *a2, void *a3)
{
    nalAnimClass<nalAnyPose>::nalInstance *(__fastcall * func)(
        void *, void *edx, nalAnimClass<nalAnyPose> *, nalBaseSkeleton *, void *) = CAST(func, get_vfunc(m_vtbl, 0x8));
    return func(this, nullptr, a1, a2, a3);
}

template <>
nalAnimClass<nalAnyPose>::nalInstance *
usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPlayMethod::_CreateInstance(nalAnimClass<nalAnyPose> *a1,
                                                                             nalBaseSkeleton *a2, void *)
{
    return a1->CreateInstance(a2);
}


template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPlayMethod::Reference(
    usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *a2)
{
    void(__fastcall * func)(void *, void *edx, usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *) =
        CAST(func, get_vfunc(m_vtbl, 0xC));
    func(this, nullptr, a2);
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPlayMethod::Release()
{
    void(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x10));
    func(this);
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState::sub_853CF0(nalAnyPose &a2, nalAnyPose &a3)
{
    TRACE("sub_853CF0");

    auto &v3 = this->the_player->DefaultPose;
    if (this->play_method != nullptr) {
        this->play_method->Compose(this, a2, a3, v3);
    } else {
        this->sub_853C80(a2, a3, v3);
    }

    this->field_1C = this->field_18;
}

//@orig
//0x004AD850
template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState::Setup(
    nalAnimClass<nalAnyPose> *a2, nalBaseSkeleton *a3, Float a4,
    usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPlayMethod *a5, Float a6,
    usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimCallback *a7, Float a8,
    usm_anim_player<nalAnimClass<nalAnyPose>, 3> *a9, void *a10, bool a11, Float a12)
{
    TRACE("nalAnimState::Setup");

    this->the_player = a9;

    nalInstance *v13 = nullptr;
    if (a5 != nullptr) {
        v13 = a5->CreateInstance(a2, a3, a10);
    } else {
        v13 = a2->CreateInstance(a3);
    }

    float v14 = 0.0f;
    this->instance = v13;
    this->field_4 = a8;

    float v15;
    if (equal<float>(a2->field_38, v14)) {
        v15 = 0.0f;
    } else {
        v15 = 1.0f / a2->field_38;
    }

    this->callback = a7;
    this->field_8 = v15 * a6 + 1.0f;
    if (a7 != nullptr) {
        a7->Reference();
    }

    auto v16 = equal<float>(a4, 0.0f);
    this->field_18 = a12;
    this->play_method = a5;
    this->field_1C = a12;
    this->state = 1;
    this->field_34 = -a11;
    if (v16) {
        this->field_20.setup(1.0, a4);
    } else {
        this->field_20.setup(0.0, a4);
    }

    auto *v17 = this->play_method;
    if (v17 != nullptr) {
        v17->Reference(this);
    }
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState::Stop()
{
    this->state = 2;

    auto *v5 = this->callback;
    if (v5 != nullptr) {
        v5->Release();
    }

    this->callback = nullptr;
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState::Release()
{
    if (this->callback != nullptr) {
        this->callback->Release();
    }

    if (this->play_method != nullptr) {
        this->play_method->Release();
    }

    if (this->instance != nullptr) {
        void(__fastcall * finalize)(void *, void *, bool) =
            CAST(finalize, get_vfunc(this->instance->m_vtbl, 0x0));
        finalize(this->instance, nullptr, true);
    }
}

//@aux
template <>
bool usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState::Update(
    usm_anim_player<nalAnimClass<nalAnyPose>, 3> *a2, Float a3)
{
    TRACE("nalAnimState::Update");

    if (this->play_method != nullptr) {
        this->play_method->Advance(this, a3);
    } else {
        this->field_18 = this->instance->field_8 * this->field_4 * a3 + this->field_18;
    }

    if (this->callback != nullptr && this->field_18 >= this->field_8) {
        auto *v4 = this->callback;
        this->callback = nullptr;

        v4->Invoke(a2);
        v4->Release();
    }

    return this->field_20.update(a3);
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState::sub_4AFFB0(nalAnyPose &a2, nalAnyPose &a3)
{
    auto *v4 = this->the_player;
    auto *v5 = this->play_method;
    auto &v6 = v4->DefaultPose;
    if (v5 != nullptr) {
        v5->Compose(this, a2, a3, v6);
    } else {
        [](nalAnimState *self, nalAnyPose &a2, nalAnyPose &a3, nalAnyPose &a4) {
            GetPose(self->instance, self->field_18, self->field_1C, a3, a4);
            Blend(a2, self->field_20.field_0, a2, a3);
        }(this, a2, a3, v6);
    }

    this->field_1C = this->field_18;
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPartialAnimState::Kill()
{
    this->Stop();
    this->state = 3;
    this->field_20.setup(0.0, 0.0);
}

//@orig
//0x004B0020
template <>
bool usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPartialAnimState::Update(
    usm_anim_player<nalAnimClass<nalAnyPose>, 3> *a2, Float a3)
{
    TRACE("nalPartialAnimState::Update");

    if constexpr (0) {
        auto *v4 = this->play_method;
        if (v4 != nullptr) {
            v4->Advance(this, a3);
        } else {
            this->field_18 = this->instance->field_8 * this->field_4 * a3 + this->field_18;
        }

        auto *v5 = this->callback;
        if (v5 != nullptr && this->field_18 >= this->field_8) {
            auto v6 = this->state;
            this->callback = 0;
            this->state = 2;
            if (!v5->Invoke(a2) && this->state == 2) {
                this->state = v6;
            }

            v5->Release();
        }

        auto v7 = this->state;
        switch (v7) {
        case 0:
            if (this->field_20.update(a3)) {
                auto type = this->field_50;
                if (type == 1 || type == 2) {
                    a2->_KillModifiers(this);
                }

                this->state = 1;
            }

            return false;
        case 2:
            this->field_20.setup(this->field_20.field_0, -this->field_4C);
            if (equal(this->field_4C, 0.0f)) {
                return true;
            }

            this->state = 3;
            break;
        case 3:
            break;
        default:
            return false;
        }

        return this->field_20.update(a3);
    } else {
        bool(__fastcall * func)(void *, void *edx, usm_anim_player<nalAnimClass<nalAnyPose>, 3> *, Float) =
            CAST(func, 0x004B0020);
        return func(this, nullptr, a2, a3);
    }
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPartialAnimState::Compose(nalAnyPose &a2, nalAnyPose &a3)
{
    TRACE("nalPartialAnimState::Compose");

    nalAnyPose *v3 = &a2;
    if (this->field_50 == 2) {
        v3 = &this->the_player->DefaultPose;
    }

    if (this->play_method != nullptr) {
        this->play_method->Compose(this, a2, a3, *v3);
    } else {
        this->sub_853C80(a2, a3, *v3);
    }

    this->field_1C = this->field_18;
}

template <>
usm_anim_player<nalAnimClass<nalAnyPose>, 3>::usm_anim_player(nalBaseSkeleton *a2)
    : Skeleton(a2), BackgroundPose(a2->VirtualGetDefaultPose(), true), tmpPose(a2),
      DefaultPose(a2->VirtualGetDefaultPose(), true)
{
    if constexpr (1) {
        this->QueueSize = 0;
        this->PartialAnimStates = nullptr;
        this->field_24 = nullptr;
        this->AdvanceCount = 0;

        for (int i = 0; i < 3; ++i) {
            // released by the game through tlMemFree
            auto *mem = tlMemAlloc(sizeof(nalAnimState), 8, 0);
            this->AnimStates[i] = new (mem) nalAnimState{};
        }
    } else {
        void(__fastcall * func)(void *, void *edx, nalBaseSkeleton *) = CAST(func, 0x004AE020);
        func(this, nullptr, a2);
    }
}

//@orig
//0x004AE5F0
template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::_KillModifiers(
    usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalPartialAnimState *a2)
{
    auto v3 = a2->field_44;
    auto v4 = a2->field_48;
    for (auto *ps = this->PartialAnimStates; ps != nullptr; ps = ps->next) {
        if ((v3 & ps->field_44) == ps->field_44 && ps != a2 && v4 >= ps->field_48) {
            ps->Kill();
        }
    }
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::PlayModifier(nalAnimClass<nalAnyPose> *a2,
                                                                usm_anim_player_modifier_type a3, Float a4, uint32_t a5,
                                                                bool a6, Float a7, Float a8, nalPlayMethod *a9,
                                                                Float a10, nalAnimCallback *a11, Float a12, bool a13,
                                                                void *a14)
{
    if constexpr (0) {
    } else {
        void(__fastcall * func)(void *,
                                void *edx,
                                nalAnimClass<nalAnyPose> *,
                                usm_anim_player_modifier_type,
                                Float,
                                uint32_t,
                                bool,
                                Float,
                                Float,
                                nalPlayMethod *,
                                Float,
                                nalAnimCallback *,
                                Float,
                                bool,
                                void *) = CAST(func, 0x004AFD90);
        func(this, nullptr, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14);
    }
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::PlayModifier(nalAnimClass<nalAnyPose> *a2,
                                                                usm_anim_player_modifier_type a3, Float a4,
                                                                nalPlayMethod *a5, Float a6, int a7, Float a8, void *a9,
                                                                bool a10, void *a11)
{
    TRACE("usm_anim_player::PlayModifier");

    if constexpr (1) {
        nalAnimClass<nalAnyPose> *v13 = nullptr;
        if (this->QueueSize <= 0) {
            a4 = 0.0f;
        } else {
            v13 = this->AnimStates[0]->instance->GetAnim();
        }

        if (a3 != usm_anim_player_modifier_type{0} || a2 != v13 ||
            (a7 && this->AnimStates[0]->callback == nullptr)) {
            if (this->QueueSize == 3) {
                this->AnimStates[2]->sub_4AFFB0(this->BackgroundPose, this->tmpPose);
                auto *v14 = this->AnimStates[2];
                auto *v15 = v14->callback;
                if (v15 != nullptr) {
                    v15->Release();
                }

                auto *v16 = v14->play_method;
                if (v16 != nullptr) {
                    v16->Release();
                }

                if (v14->instance != nullptr) {
                    void(__fastcall * finalize)(void *, void *, bool) =
                        CAST(finalize, get_vfunc(v14->instance->m_vtbl, 0x0));
                    finalize(v14->instance, nullptr, true);
                }
            } else {
                ++this->QueueSize;
            }

            auto v17 = this->QueueSize;
            auto *v18 = (nalAnimState *)*(&this->QueueSize + v17);
            auto v19 = v17 - 1;
            if (v17 - 1 > 0) {
                auto **v20 = &this->AnimStates[v19];
                do {
                    *v20 = *(v20 - 1);
                    --v20;
                    --v19;
                } while (v19 != 0);
            }

            float v21 = 0.0f;
            this->AnimStates[0] = v18;
            float v22 = (equal<float>(a4, v21) ? 0.0f : 1.0f / a4);

            v18->Setup(a2,
                       this->Skeleton,
                       v22,
                       a5,
                       a6,
                       bit_cast<nalAnimCallback *>(a7),
                       a8,
                       this,
                       a11,
                       a10,
                       bit_cast<float>(a9));
            if ((a2->field_34 & 1) != 0 && v13 && (v13->field_34 & 1) != 0 && a3 == usm_anim_player_modifier_type{0}) {
                this->AnimStates[0]->field_8 = this->AnimStates[1]->field_18 + this->AnimStates[0]->field_8;
                this->AnimStates[0]->field_18 = this->AnimStates[1]->field_18;
                if (a2 == v13) {
                    this->AnimStates[0]->field_1C = this->AnimStates[1]->field_1C;
                } else {
                    this->AnimStates[0]->field_1C = this->AnimStates[0]->field_18;
                }
            }
        }
    } else {
        THISCALL(0x004B0530, this, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11);
    }
}

LARGE_INTEGER &qword_9770D0 = var<LARGE_INTEGER>(0x009770D0);

//@orig
//0x004B06A0
template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::Advance(Float a2)
{
    TRACE("usm_anim_player<nalAnimClass<nalAnyPose>, 3>::Advance");

    if constexpr (1) {
        auto perf_counter = query_perf_counter();
        auto **v4 = &this->PartialAnimStates;
        ++this->AdvanceCount;

        auto *ps = this->PartialAnimStates;
        auto v22 = perf_counter;
        while (ps != nullptr) {
            if (ps->CreationAdvanceCount != this->AdvanceCount) {
                if (ps->Update(this, a2)) {
                    while (*v4 != ps) {
                        v4 = &(*v4)->next;
                    }

                    *v4 = ps->next;
                    ps->Release();

                    ps->next = this->field_24;
                    this->field_24 = ps;
                } else {
                    v4 = &ps->next;
                }

                ps = *v4;
            }
        }

        int idx = 0;
        for (; idx < this->QueueSize; ++idx) {
            auto *v11 = this->AnimStates[idx];
            auto v14 = v11->Update(this, a2);
            while (idx < this->QueueSize && this->AnimStates[idx] != v11) {
                ++idx;
            }

            if (v14 && idx < this->QueueSize) {
                ++idx;
                break;
            }
        }

        auto a2a = idx;
        for (; idx < this->QueueSize; ++idx) {
            this->AnimStates[idx]->Release();
        }

        this->QueueSize = a2a;
        qword_9770D0.QuadPart += query_perf_counter().QuadPart - v22.QuadPart;
    } else {
        THISCALL(0x004B06A0, this, a2);
    }
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::sub_4B0860(nalAnyPose &pose)
{
    TRACE("sub_4B0860");

    if constexpr (1) {
        auto perf_counter = query_perf_counter();

        pose = this->BackgroundPose;

        nalPartialAnimState *v2 = nullptr;
        for (auto *ps = this->PartialAnimStates; ps != nullptr; ps = ps->next) {
            if (ps->field_50 == 2 && ps->field_20.field_0 >= 1.0) {
                v2 = ps;
            }
        }

        if (v2 == nullptr) {
            for (auto j = this->QueueSize - 1; j >= 0; --j) {
                this->AnimStates[j]->sub_853CF0(pose, this->tmpPose);
            }

            v2 = this->PartialAnimStates;
        }

        for (auto *k = v2; k != nullptr; k = k->next) {
            k->Compose(pose, this->tmpPose);
        }

        nalPlayerGetPoseTicks.QuadPart += query_perf_counter().QuadPart - perf_counter.QuadPart;
    } else {
        THISCALL(0x004B0860, this, &pose);
    }
}

template <>
void usm_anim_player<nalAnimClass<nalAnyPose>, 3>::sub_4AE210()
{
    THISCALL(0x004AE210, this);
}

//@orig
//0x004AD7F0
template <>
usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState *
usm_anim_player<nalAnimClass<nalAnyPose>, 3>::FindAnimFromPriority(Float a2)
{
    if constexpr (0) {
    } else {
        return (nalAnimState *)THISCALL(0x004AD7F0, this, a2);
    }
}

template <>
bool usm_anim_player<nalAnimClass<nalAnyPose>, 3>::IsIdle()
{
    for (auto *ps = this->PartialAnimStates; ps != nullptr; ps = ps->next) {
        if (ps->field_34 != 0) {
            return true;
        }
    }

    for (int i = 0; i < this->QueueSize; ++i) {
        if (this->AnimStates[i]->field_34 != 0) {
            return true;
        }
    }

    return false;
}

void usm_anim_player_patch()
{
    {
        auto func = &usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState::Update;
        FUNC_ADDRESS(address, func);
        REDIRECT(0x004B06D7, address);
    }

    if constexpr (0) {
        auto func = &usm_anim_player<nalAnimClass<nalAnyPose>, 3>::nalAnimState::Setup;
        FUNC_ADDRESS(address, func);
        REDIRECT(0x004AFF2E, address);
        REDIRECT(0x004B063A, address);
    }

    {
        using type = usm_anim_player<nalAnimClass<nalAnyPose>, 3>;
        FUNC_ADDRESS(address, &type::sub_4B0860);
        REDIRECT(0x004A6172, address);
    }
}
