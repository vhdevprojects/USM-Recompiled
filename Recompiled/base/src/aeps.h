#pragma once

#include "variable.h"

#include "float.hpp"

struct pfx_entity;


namespace aeps {
struct PfxStruct {
    char field_0[0x10];
    void *field_10;

    static PfxStruct *Load(char **a1, char **a2, uint32_t a3, pfx_entity *a4);
};

void FrameAdvance(Float a1);

void RefreshDevOptions();

void FrameSetupRenderAndThenRender();

extern Var<void *> s_activeStructs;

void Reset();

void Init();

extern pfx_entity *&s_currentEntity;

}  // namespace aeps

extern void aeps_patch();
