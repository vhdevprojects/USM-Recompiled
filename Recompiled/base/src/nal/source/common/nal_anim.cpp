#include "nal_anim.h"

#include "common.h"
#include "nal_anim_comp.h"
#include "nal_skeleton.h"
#include "nal_system.h"
#include "trace.h"

VALIDATE_SIZE(nalAnimClass<nalAnyPose>::nalInstanceClass, 0x14);

template <>
nalAnimClass<nalAnyPose>::nalInstanceClass::nalInstanceClass(nalAnimClass<nalAnyPose> *a2, nalBaseSkeleton *a3)
{
    this->m_vtbl = 0x0087E688;

    float v3 = a2->field_38;
    this->field_4 = a2->field_38;
    float v4;
    if (equal(v3, 0.0f)) {
        v4 = 0.0f;
    } else {
        v4 = 1.0f / v3;
    }

    auto *Skeleton = a3;
    this->field_8 = v4;
    if (a3 == nullptr) {
        Skeleton = CAST(Skeleton, a2->Skeleton);
    }

    this->field_C = Skeleton;
    this->Anim = a2;
    ++a2->InstanceCount;
}

template <>
void *nalAnimClass<nalAnyPose>::nalInstanceClass::operator new(size_t size)
{
    return tlMemAlloc(size, 8u, 0);
}

template <>
void nalAnimClass<nalAnyPose>::nalInstanceClass::operator delete(void *ptr)
{
    tlMemFree(ptr);
}

template <>
nalAnimClass<nalAnyPose>::nalInstanceClass::~nalInstanceClass()
{
    this->m_vtbl = 0x0087E688;
    if (this->Anim != nullptr) {
        --this->Anim->InstanceCount;
    }
}

//0x00796D50
template <>
void nalAnimClass<nalAnyPose>::nalInstanceClass::finalize(bool a2)
{
    this->~nalInstanceClass();

    if ((a2 & 1) != 0) {
        tlMemFree(this);
    }
}

template <>
void nalAnimClass<nalAnyPose>::nalInstanceClass::VirtualGetPose(Float a1, Float a2, nalBasePose &a3,
                                                                const nalBasePose &a4)
{
    void(__fastcall * func)(void *, void *edx, Float, Float, nalBasePose *, const nalBasePose *) =
        CAST(func, get_vfunc(m_vtbl, 0x4));
    func(this, nullptr, a1, a2, &a3, &a4);
}


template <>
void nalAnimClass<nalAnyPose>::nalInstanceClass::GetPose(Float a2, Float a3, nalAnyPose &pose,
                                                         const nalAnyPose &defaultPose)
{
    assert(this->GetSkeleton() == pose.GetSkeleton() && this->GetSkeleton() == defaultPose.GetSkeleton() &&
           "pose skeleton types do not match");

    const nalBasePose &v9 = defaultPose;
    nalBasePose &v7 = pose;
    this->VirtualGetPose(a2, a3, v7, v9);
}

nalAnyPose::nalAnyPose(nalBaseSkeleton *a2)
{
    TRACE("nalAnyPose::nalAnyPose");

    this->pose = a2->VirtualCreatePose();
}

nalAnyPose::nalAnyPose(const nalBasePose &a2, bool a3)
{
    TRACE("nalAnyPose::nalAnyPose");

    auto *skel = a2.GetSkeleton();
    this->pose = skel->VirtualCreatePose();
    if (a3) {
        auto *v4 = this->GetSkeleton();
        v4->VirtualCopyPose(*this->pose, a2);
    }
}

nalAnyPose::~nalAnyPose()
{
    GetSkeleton()->VirtualDestroyPose(pose);
}


const nalBaseSkeleton *nalAnyPose::GetSkeleton() const
{
    return this->pose->GetSkeleton();
}

void nalAnyPose::operator=(const nalAnyPose &a2)
{
    this->GetSkeleton()->VirtualCopyPose(*this->pose, a2);
}

void nalAnyPose::GetBoneMatrices(nalMatrix4x4 *a2)
{
    auto *pose = this->pose;
    auto *v2 = this->GetSkeleton();
    return v2->VirtualGetBoneMatrices(pose, a2);
}

void nalAnyPose::GetTrajectoryUpdate(nalPositionOrientation *a2)
{
    auto *pose = this->pose;
    auto *v2 = this->GetSkeleton();
    v2->VirtualGetTrajectoryUpdate(pose, a2);
}

//@aux
void nalAnyPose::Blend(nalBasePose &dst, Float blend, const nalBasePose &src0, const nalBasePose &src1)
{
    assert(dst.GetSkeleton() == src0.GetSkeleton() && dst.GetSkeleton() == src1.GetSkeleton() &&
           "attempting to blend incompatible skeletons");

    auto *v7 = dst.GetSkeleton();
    v7->VirtualBlend(dst, blend, src0, src1);
}

template <>
void nalAnimClass<nalAnyPose>::Release()
{
    void(__fastcall * func)(void *) = CAST(func, get_vfunc(m_vtbl, 0x8));
    func(this);
}

template <>
nalAnimClass<nalAnyPose>::nalInstanceClass *nalAnimClass<nalAnyPose>::VirtualCreateInstance(nalBaseSkeleton *Skel)
{
    nalInstanceClass *(__fastcall * func)(void *, void *, nalBaseSkeleton *) = CAST(func, get_vfunc(m_vtbl, 0x10));
    return func(this, nullptr, Skel);
}

template <>
nalAnimClass<nalAnyPose>::nalInstanceClass *nalAnimClass<nalAnyPose>::CreateInstance(nalBaseSkeleton *skeleton)
{
    if (skeleton != nullptr) {
        assert((skeleton == nullptr || Compatible(GetSkeleton(), skeleton)) &&
               "attempt to create an instance without a compatible skeleton");
    }

    return this->VirtualCreateInstance(skeleton);
}

bool Compatible(nalBaseSkeleton *a1, nalBaseSkeleton *a2)
{
    return (a2->m_vtbl == a1->m_vtbl);
}

nalBaseInstance::nalBaseInstance(nalAnimClass<nalAnyPose> *a2, nalBaseSkeleton *a3)
    : nalAnimClass<nalAnyPose>::nalInstanceClass(a2, a3)
{
    this->m_vtbl = 0x008AA28C;
}

//@aux
void Blend(nalAnyPose &a1, Float blend, const nalAnyPose &a3, const nalAnyPose &a4)
{
    nalAnyPose::Blend(a1, blend, a3, a4);
}
