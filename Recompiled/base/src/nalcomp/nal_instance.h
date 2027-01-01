#pragma once

#include "nal_anim.h"
#include "nal_system.h"

#include <float.hpp>

namespace nalComp {

struct nalCompAnim;
struct nalCompSkeleton;
struct nalCompPose;

struct nalCompInstance : nalBaseInstance {
    using nalPose = nalCompPose;

    struct vtbl {
        void *finalize;
        void *VirtualGetPose;
        void *BuildDirectMapping;
        void *BuildSkelRemapping;
        void *BuildEmptyPoseArray;
        void *BuildPerInstData;
    };

    struct Internal {
        int field_0;
        int field_4;
        int field_8;
        void *field_C;
        bool field_10;
        bool field_11;
        char field_12;
        char field_13;
    };

    Internal *field_14;
    int field_18;
    void *field_1C;

    nalCompInstance(nalCompAnim *a2, nalCompSkeleton *a3);

    void ConstructInstance();

    nalCompSkeleton *GetSkeleton();

    nalCompAnim *GetAnim();

    //virtual
    ~nalCompInstance();

    //virtual
    void finalize(bool a2);

    //virtual
    void _VirtualGetPose(Float a1, Float a2, nalBasePose *a3, const nalBasePose *a4);

    void _BuildDirectMapping();

    //virtual
    void BuildDirectMapping();

    void _BuildSkelRemapping();

    //virtual
    void BuildSkelRemapping();

    void _BuildEmptyPoseArray();

    //virtual
    void BuildEmptyPoseArray();

    void _BuildPerInstData();

    //virtual
    void BuildPerInstData();

    void GetPose(Float a2, Float a3, nalCompPose &a4, const nalCompPose &a5);
};

}  // namespace nalComp

extern void nalCompInstance_patch();
