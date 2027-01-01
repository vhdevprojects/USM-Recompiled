#pragma once

#include "nal_anim_comp.h"
#include "nal_instance.h"

#include "charcomponentbase.h"

struct nalBasePose;

namespace nalChar {

struct nalCharSkeleton;
struct nalCharInstance;
struct nalCharPose;

struct nalCharAnim : nalComp::nalCompAnim {
private:
    int field_50;
    float field_54;

public:
    nalCharAnim();

    nalChar::nalCharInstance *CreateInstance(nalCharSkeleton *a1);

    //virtual
    void _Process();

    //virtual
    void _Release();

    //virtual
    bool _CheckVersion() const;

    //virtual
    nalComp::nalCompInstance *_VirtualCreateInstance(nalBaseSkeleton *a1);

    auto *GetSkeleton()
    {
        return bit_cast<nalCharSkeleton *>(this->field_30);
    }

    void *GetPerAnimDataByName(CharComponentBase::Names a2);

    void ComputeFrameValues(float &a2, uint32_t &a3, uint32_t &a4, float &a5, Float a6) const;

    auto GetTotalFrames() const
    {
        return this->field_50;
    }

    auto GetAnimQuantScale() const
    {
        return this->field_54;
    }

    bool IsSceneAnim() const
    {
        return (0x20000u & this->field_34) != 0;
    }

    static int &vtbl_ptr;
};

struct nalCharInstance : nalComp::nalCompInstance {
    void finalize(bool);

    struct vtbl {
        void *finalize;
        void *VirtualGetPose;
        void *BuildDirectMapping;
        void *BuildSkelRemapping;
        void *BuildEmptyPoseArray;
        void *BuildPerInstData;
    };

    nalCharInstance(nalCharAnim *a2, nalCharSkeleton *a3);

    //virtual
    ~nalCharInstance();

    //virtual
    void _VirtualGetPose(Float a1, Float a2, nalBasePose *a3, const nalBasePose *a4);

    //virtual
    void _BuildPerInstData();

    void GetPose(Float a2, Float a3, nalChar::nalCharPose *a4, const nalChar::nalCharPose *a5);

    nalCharSkeleton *GetSkeleton();

    nalCharAnim *GetAnim();
};


}  // namespace nalChar

extern void nalCharInstance_patch();
